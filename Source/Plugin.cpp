#include <juce_audio_utils/juce_audio_utils.h>
#include "ControlHelp.h"
#include "KeyboardChoice.h"
#include "NumericSlider.h"
#include "ReviewTextEditor.h"
#include "Engine.h"
#include "ControlPages.h"

namespace harmonicthread {
namespace {
const juce::StringArray instrumentModes {"Synth", "Drum kit"};
juce::String choiceText(size_t index, float value) {
    if (index >= modDestination && index <= pressureDestination)
        return destinationNames[static_cast<size_t>(juce::jlimit(0, 9, juce::roundToInt(value)))];
    if (index == wheelTarget) {
        constexpr std::array names {"Off", "Vibrato depth", "Vibrato rate"};
        return names[static_cast<size_t>(juce::jlimit(0, 2, juce::roundToInt(value)))];
    }
    if (index == voicing)
        return voicings[static_cast<size_t>(juce::jlimit(0, static_cast<int>(voicings.size()) - 1, juce::roundToInt(value)))].name;
    return {};
}

juce::String valueText(float value, const Definition& d) {
    const auto number = juce::String(std::abs(value), d.decimals);
    const auto spokenUnit = juce::String(d.unit) == "/s" ? "per second" : juce::String(d.unit);
    return (value < 0 ? "minus " : juce::String()) + number + " " + spokenUnit;
}

float parseParameter(size_t index, juce::String value) {
    value = value.trim().replaceCharacter(',', '.');
    if (index == wheelTarget || index == voicing || (index >= modDestination && index <= pressureDestination))
        for (int i = 0; i <= static_cast<int>(definitions[index].maximum); ++i)
            if (value.equalsIgnoreCase(choiceText(index, static_cast<float>(i)))) return static_cast<float>(i);
    if (value.startsWithIgnoreCase("minus ")) return -value.substring(6).getFloatValue();
    if (value.startsWithIgnoreCase("plus ")) return value.substring(5).getFloatValue();
    return value.getFloatValue();
}

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    for (size_t i = 0; i < definitions.size(); ++i) {
        const auto& d = definitions[i];
        auto range = NormalisableRange<float>(d.minimum, d.maximum, d.step);
        if (i == attack || i == release) range.setSkewForCentre(i == attack ? 20.f : 100.f);
        // Logic remembers AU parameter indices. Add new controls after the earlier versions.
        const int parameterVersion = i < subLevel ? 1 : i < tomLevel ? 2 : i < gmMode ? 3 : i < reverbSend ? 4 : i < voicing ? 5 : 6;
        if (i == gmMode) {
            layout.add(std::make_unique<AudioParameterBool>(ParameterID{d.id, parameterVersion}, d.title, false));
            continue;
        }
        if (i >= modDestination && i <= pressureDestination) {
            StringArray names;
            for (int j = 0; j <= static_cast<int>(d.maximum); ++j) names.add(destinationNames[static_cast<size_t>(j)]);
            layout.add(std::make_unique<AudioParameterChoice>(ParameterID{d.id, parameterVersion}, d.title,
                names, static_cast<int>(singKeys[i])));
            continue;
        }
        if (i == voicing) {
            StringArray names;
            for (const auto& model : voicings) names.add(model.name);
            layout.add(std::make_unique<AudioParameterChoice>(ParameterID{d.id, parameterVersion}, d.title, names, 0));
            continue;
        }
        if (i == mode) {
            layout.add(std::make_unique<AudioParameterChoice>(ParameterID{d.id, parameterVersion}, d.title,
                instrumentModes, pitched));
            continue;
        }
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID{d.id, parameterVersion}, d.title, range,
            programs.front().values[i], AudioParameterFloatAttributes().withLabel(d.unit)
            .withStringFromValueFunction([i](float v, int limit) {
                auto text = choiceText(i, v);
                if (text.isEmpty()) text = valueText(v, definitions[i]);
                return limit > 0 ? text.substring(0, limit) : text;
            }).withValueFromStringFunction([i](const String& text) {
                return parseParameter(i, text);
            })));
    }
    return layout;
}
}

class Instrument final : public juce::AudioProcessor, private juce::AsyncUpdater, private juce::Timer {
public:
    explicit Instrument(bool startInGm = false) : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
        state(*this, nullptr, "HarmonicThread", makeLayout()) {
        for (size_t i = 0; i < definitions.size(); ++i)
            engine.bindControl(i, *state.getRawParameterValue(definitions[i].id));
        if (startInGm) state.getParameter(definitions[gmMode].id)->setValueNotifyingHost(1.f);
        startTimerHz(30);
    }

    ~Instrument() override { stopTimer(); cancelPendingUpdate(); }
    const juce::String getName() const override { return "Harmonic Thread"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool hasEditor() const override { return true; }
    double getTailLengthSeconds() const override { return 20; }
    juce::AudioProcessorEditor* createEditor() override;

    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        return layout.getMainInputChannelSet().isDisabled()
            && (layout.getMainOutputChannelSet() == juce::AudioChannelSet::mono()
                || layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo());
    }

    void prepareToPlay(double rate, int) override { engine.prepare(rate); }
    void releaseResources() override { reset(); }
    void reset() override { engine.reset(); }
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override { engine.process(buffer, midi); }

    int getNumPrograms() override { return static_cast<int>(hostProgramCount); }
    int getCurrentProgram() override { return selected.load(); }
    const juce::String getProgramName(int i) override {
        if (!juce::isPositiveAndBelow(i, getNumPrograms())) return {};
        const auto index = static_cast<size_t>(i);
        if (index < programs.size()) return programs[index].name;
        if (index >= legacyProgramCount) return extraPrograms[index - legacyProgramCount].name;
        const auto gmIndex = index - programs.size();
        if (gmIndex < gmPrograms.size())
            return "GM " + juce::String(static_cast<int>(gmIndex + 1)) + " " + gmPrograms[gmIndex].name;
        return juce::String("GM Kit ") + gmKits[gmIndex - gmPrograms.size()].program.name;
    }
    void changeProgramName(int, const juce::String&) override {}
    void setCurrentProgram(int i) override {
        if (!juce::isPositiveAndBelow(i, getNumPrograms())) return;
        if (auto* manager = juce::MessageManager::getInstanceWithoutCreating();
            manager != nullptr && !manager->isThisTheMessageThread()) {
            pending.store(i);
            triggerAsyncUpdate();
        } else {
            pending.store(-1);
            applyProgram(i);
        }
    }

    void getStateInformation(juce::MemoryBlock& result) override {
        auto snapshot = state.copyState();
        const auto current = readSettings();
        for (size_t i = 0; i < definitions.size(); ++i) {
            auto child = snapshot.getChildWithProperty("id", juce::String(definitions[i].id));
            if (child.isValid()) child.setProperty("value", current[i], nullptr);
        }
        snapshot.setProperty("program", getCurrentProgram(), nullptr);
        snapshot.setProperty("portableName", getPortableName(), nullptr);
        snapshot.setProperty("drumKit", juce::JSON::toString(writeKit(copyKit()), true), nullptr);
        juce::StringArray programNumbers;
        for (size_t ch = 0; ch < GmSelection{}.size(); ++ch) programNumbers.add(juce::String(getGmProgram(ch)));
        snapshot.setProperty("rhythmParts", static_cast<int>(engine.rhythmMask()), nullptr);
        snapshot.setProperty("gmPrograms", programNumbers.joinIntoString(","), nullptr);
        if (auto xml = snapshot.createXml()) copyXmlToBinary(*xml, result);
    }
    void setStateInformation(const void* data, int bytes) override {
        if (auto xml = getXmlFromBinary(data, bytes); xml && xml->hasTagName(state.state.getType().toString())) {
            auto next = juce::ValueTree::fromXml(*xml);
            pending.store(-1);
            const auto savedKit = parseKit(juce::JSON::parse(next.getProperty("drumKit").toString()));
            replaceKit(savedKit.value_or(standardKit));
            engine.setRhythmMask(static_cast<unsigned>(static_cast<int>(next.getProperty("rhythmParts", static_cast<int>(Engine::defaultRhythm)))));
            const auto selections = juce::StringArray::fromTokens(next.getProperty("gmPrograms").toString(), ",", "");
            for (size_t ch = 0; ch < GmSelection{}.size(); ++ch)
                setGmProgram(ch, selections[static_cast<int>(ch)].getIntValue());
            const auto addMissingControl = [&next](Control control, float value) {
                const auto id = juce::String(definitions[control].id);
                if (next.getChildWithProperty("id", id).isValid()) return;
                juce::ValueTree legacy("PARAM");
                legacy.setProperty("id", id, nullptr);
                legacy.setProperty("value", value, nullptr);
                next.appendChild(legacy, nullptr);
            };
            addMissingControl(modDestination, static_cast<float>(Destination::legacy));
            addMissingControl(reverbSend, singKeys[reverbSend]);
            addMissingControl(chorusSend, singKeys[chorusSend]);
            addMissingControl(voicing, singKeys[voicing]);
            addMissingControl(voicingAmount, singKeys[voicingAmount]);
            engine.clearMidiEdits();
            state.replaceState(next);
            selected.store(juce::jlimit(0, getNumPrograms() - 1, static_cast<int>(next.getProperty("program", 0))));
            setPortableName(next.getProperty("portableName").toString());
        }
    }

    bool loadPortable(const juce::File& file) {
        constexpr auto maximumPresetBytes = 64 * 1024;
        if (!file.existsAsFile() || file.getSize() > maximumPresetBytes) return false;
        DrumKit kit;
        GmSelection parts;
        const auto settings = parsePortablePreset(file.loadFileAsString(), &kit, &parts);
        if (!settings.has_value()) return false;
        pending.store(-1);
        applySettings(*settings);
        replaceKit(kit);
        for (size_t ch = 0; ch < parts.size(); ++ch) setGmProgram(ch, parts[ch]);
        setPortableName(file.getFileNameWithoutExtension());
        return true;
    }

    juce::String getPortableName() const {
        const juce::ScopedLock lock(nameLock);
        return portableName;
    }

    bool savePortable(const juce::File& file) const {
        const auto kit = copyKit();
        GmSelection parts;
        for (size_t ch = 0; ch < parts.size(); ++ch) parts[ch] = getGmProgram(ch);
        return file.replaceWithText(writePortablePreset(readSettings(), &kit, &parts));
    }

    DrumPad getPad(size_t note) const { return engine.getPad(note); }
    void setPad(size_t note, DrumPad value) { engine.setPad(note, value); }
    void replaceKit(const DrumKit& kit) { engine.replaceKit(kit); }
    bool isRhythm(size_t ch) const noexcept { return engine.isRhythm(ch); }
    int getGmProgram(size_t channel) const { return engine.getGmProgram(channel); }
    void setGmProgram(size_t channel, int program) { engine.setGmProgram(channel, program); }

    juce::AudioProcessorValueTreeState state;

private:
    Engine engine;
    std::atomic<int> selected {0}, pending {-1};
    mutable juce::CriticalSection nameLock;
    juce::String portableName;

    void timerCallback() override {
        engine.flushMidiEdits([this](size_t i, float value) {
            auto* parameter = state.getParameter(definitions[i].id);
            const auto normalized = parameter->convertTo0to1(value);
            if (parameter->getValue() != normalized) parameter->setValueNotifyingHost(normalized);
        });
    }

    DrumKit copyKit() const { return engine.copyKit(); }

    void setPortableName(const juce::String& name) {
        const juce::ScopedLock lock(nameLock);
        portableName = name.substring(0, 100);
    }

    Settings readSettings() const noexcept { return engine.readSettings(); }

    void handleAsyncUpdate() override {
        if (const int i = pending.exchange(-1); i >= 0) applyProgram(i);
    }
    void applyProgram(int i) {
        engine.setRhythmMask(Engine::defaultRhythm);
        const auto index = static_cast<size_t>(i);
        applySettings(hostProgram(index).values);
        replaceKit(hostProgramKit(index));
        selected.store(i);
        setPortableName({});
    }
    void applySettings(const Settings& values) {
        for (size_t n = 0; n < definitions.size(); ++n) {
            engine.discardMidiEdit(n);
            auto* p = state.getParameter(definitions[n].id);
            const float normalized = p->convertTo0to1(values[n]);
            if (p->getValue() == normalized) continue;
            p->beginChangeGesture();
            p->setValueNotifyingHost(normalized);
            p->endChangeGesture();
        }
    }

};

class LayoutPanel final : public juce::Component {
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::ignored);
    }
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor(Instrument& instrument)
        : AudioProcessorEditor(instrument), processor(instrument) {
        setTitle("Harmonic Thread");
        setWantsKeyboardFocus(true);
        setFocusContainerType(FocusContainerType::keyboardFocusContainer);
        addAndMakeVisible(main);
        addChildComponent(helpPanel);
        preset.setName("Preset");
        preset.setTitle(preset.getName());
        preset.setExplicitFocusOrder(1);
        context(preset, "Preset", "Choose a factory starting sound with the arrow keys. Choosing a preset replaces the current settings.");
        preset.addSectionHeading("Factory");
        for (size_t i = 0; i < midiProgramCount; ++i) {
            const auto index = hostFactoryIndex(i);
            preset.addItem(processor.getProgramName(index), index + 1);
        }
        preset.addSectionHeading("General MIDI");
        for (size_t i = programs.size(); i < legacyProgramCount; ++i)
            preset.addItem(processor.getProgramName(static_cast<int>(i)), static_cast<int>(i + 1));
        preset.onChange = [this] { processor.setCurrentProgram(preset.getSelectedItemIndex()); refreshPad(); };
        main.addAndMakeVisible(preset);
        preparePages();
        for (int choice = 0; choice < instrumentModes.size(); ++choice)
            instrumentMode.addItem(instrumentModes[choice], choice + 1);
        main.addAndMakeVisible(instrumentMode);
        modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
            processor.state, definitions[mode].id, instrumentMode);
        for (size_t i = 0; i < voicings.size(); ++i)
            timbre.addItem(voicings[i].name, static_cast<int>(i + 1));
        main.addAndMakeVisible(timbre);
        voicingAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
            processor.state, definitions[voicing].id, timbre);
        for (size_t i = 0; i < definitions.size(); ++i) {
            const auto& d = definitions[i];
            labels[i].setText(d.title, juce::dontSendNotification);
            labels[i].setAccessible(false);
            main.addAndMakeVisible(labels[i]);
            if (i == gmMode) continue;
            if (i == mode || i == voicing) {
                auto& choice = parameterControl(static_cast<Control>(i));
                choice.setExplicitFocusOrder(static_cast<int>(i + 2));
                context(choice, d.title, d.help);
                continue;
            }
            auto& slider = sliders[i];
            slider.setSliderStyle(juce::Slider::LinearHorizontal);
            slider.configureValueField(104);
            slider.setRange(d.minimum, d.maximum, d.step);
            slider.setNumDecimalPlacesToDisplay(d.decimals);
            slider.setWantsKeyboardFocus(true);
            context(slider, d.title, d.help);
            main.addAndMakeVisible(slider);
            attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.state, d.id, slider);
            auto* parameter = processor.state.getParameter(d.id);
            slider.onStepStart = [parameter] { parameter->beginChangeGesture(); };
            slider.onStepEnd = [parameter] { parameter->endChangeGesture(); };
        }
        helpButton.setButtonText("Help");
        context(helpButton, "Help", "Opens the instrument keyboard help. Press F1 on any knob for help about that control.");
        helpButton.setExplicitFocusOrder(44);
        helpButton.onClick = [this] { showHelp(); };
        main.addAndMakeVisible(helpButton);
        setupFileButton(load, "Open preset", "Opens a portable Harmonic Thread preset file.",
            42, false);
        setupFileButton(save, "Save preset", "Saves the current sound as a portable Harmonic Thread preset file.",
            43, true);
        review.setName("Parameter help");
        review.setExplicitFocusOrder(1);
        review.onEscapeKey = [this] { closeHelp(); };
        helpPanel.addAndMakeVisible(review);
        close.setButtonText("Close");
        close.setName("Close help");
        close.setExplicitFocusOrder(2);
        close.onClick = [this] { closeHelp(); };
        helpPanel.addAndMakeVisible(close);
        setSize(920, 455);
        showPage();
        timerCallback();
        startTimerHz(15);
    }

    void paint(juce::Graphics& g) override { g.fillAll(findColour(juce::ResizableWindow::backgroundColourId)); }

    void resized() override {
        auto area = getLocalBounds().reduced(14);
        helpPanel.setBounds(area);
        auto helpArea = helpPanel.getLocalBounds();
        close.setBounds(helpArea.removeFromBottom(34).removeFromRight(108));
        review.setBounds(helpArea.reduced(2));
        main.setBounds(area);
        area = main.getLocalBounds();
        auto top = area.removeFromTop(34);
        preset.setBounds(top.removeFromLeft(345));
        helpButton.setBounds(top.removeFromRight(96));
        top.removeFromRight(8);
        save.setBounds(top.removeFromRight(115));
        top.removeFromRight(8);
        load.setBounds(top.removeFromRight(115));
        area.removeFromTop(10);
        auto navigation = area.removeFromTop(32);
        page.setBounds(navigation.removeFromLeft(210));
        navigation.removeFromLeft(12);
        gmToggle.setBounds(navigation.removeFromLeft(144));
        navigation.removeFromLeft(10);
        part.setBounds(navigation.removeFromLeft(116));
        navigation.removeFromLeft(10);
        gmProgram.setBounds(navigation);
        area.removeFromTop(14);
        if (currentPage < controlPages.size()) {
            const auto& knobs = controlPages[currentPage].knobs;
            for (size_t position = 0; position < knobs.size(); ++position) {
                const auto i = knobs[position];
                if (i == unusedKnob) continue;
                auto row = knobRow(area, position);
                labels[i].setBounds(row.removeFromLeft(157));
                parameterControl(i).setBounds(row);
            }
        } else {
            auto noteRow = knobRow(area, 0);
            auto soundRow = knobRow(area, 1);
            padLabels[0].setBounds(noteRow.removeFromLeft(157));
            padLabels[1].setBounds(soundRow.removeFromLeft(157));
            padNote.setBounds(noteRow);
            padSound.setBounds(soundRow);
            for (size_t i = 0; i < padSliders.size(); ++i) {
                auto row = knobRow(area, i + 2);
                padLabels[i + 2].setBounds(row.removeFromLeft(157));
                padSliders[i].setBounds(row);
            }
            auto actions = area.withTrimmedTop(190).removeFromTop(32);
            emptyKit.setBounds(actions.removeFromLeft(160));
            actions.removeFromLeft(12);
            restoreKit.setBounds(actions.removeFromLeft(180));
        }
    }

    bool keyPressed(const juce::KeyPress& key) override {
        if (key == juce::KeyPress(juce::KeyPress::F1Key)) {
            if (!helpPanel.isVisible()) showHelp();
            return true;
        }
        if (!helpPanel.isVisible() && key.getModifiers().isAltDown()
            && (key.getKeyCode() == juce::KeyPress::pageUpKey || key.getKeyCode() == juce::KeyPress::pageDownKey)) {
            const int next = static_cast<int>(currentPage) + (key.getKeyCode() == juce::KeyPress::pageDownKey ? 1 : -1);
            page.setSelectedItemIndex(juce::jlimit(0, static_cast<int>(controlPages.size()), next), juce::dontSendNotification);
            currentPage = static_cast<size_t>(page.getSelectedItemIndex());
            showPage();
            page.grabKeyboardFocus();
            return true;
        }
        if (helpPanel.isVisible() && key == juce::KeyPress(juce::KeyPress::escapeKey)) {
            closeHelp();
            return true;
        }
        return false;
    }
    void focusGained(FocusChangeType) override {
        if (!helpPanel.isVisible()) preset.grabKeyboardFocus();
    }

private:
    Instrument& processor;
    LayoutPanel main, helpPanel;
    scbridge::KeyboardChoice preset, instrumentMode, timbre, page, part, gmProgram, padNote, padSound;
    juce::ToggleButton gmToggle;
    juce::TextButton emptyKit, restoreKit;
    std::array<scbridge::NumericSlider, padControls.size()> padSliders;
    std::array<juce::Label, padControls.size() + 2> padLabels;
    size_t currentPage = 0;
    bool kitList = false;
    std::array<scbridge::NumericSlider, controlCount> sliders;
    std::array<juce::Label, controlCount> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, controlCount> attachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment, voicingAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> gmAttachment;
    juce::TextButton helpButton, close, load, save;
    std::unique_ptr<juce::FileChooser> chooser;
    scbridge::ReviewTextEditor review;
    juce::Component::SafePointer<juce::Component> restoreFocus;

    static void context(juce::Component& control, const juce::String& title, const juce::String& help) {
        control.setName(title);
        control.setTitle(title);
        control.getProperties().set(scbridge::explicitHelpProperty, help);
    }
    static juce::Rectangle<int> knobRow(juce::Rectangle<int> area, size_t position) {
        const int width = (area.getWidth() - 16) / 2;
        return {area.getX() + (position >= 4 ? width + 16 : 0), area.getY() + static_cast<int>(position % 4) * 40,
            width, 34};
    }
    juce::Component& parameterControl(Control i) {
        if (i == mode) return instrumentMode;
        if (i == voicing) return timbre;
        return sliders[i];
    }
    void setupControl(juce::Component& control, const juce::String& name, const juce::String& help, int order) {
        context(control, name, help);
        control.setExplicitFocusOrder(order);
        main.addAndMakeVisible(control);
    }
    void preparePages() {
        using namespace juce;
        setupControl(page, "Control page", "Select a page of up to eight controls. Option or Alt with Page Up or Page Down changes page. Kit builder edits individual MIDI notes.", 2);
        for (size_t i = 0; i < controlPages.size(); ++i) page.addItem(controlPages[i].name, static_cast<int>(i + 1));
        page.addItem("Kit builder", static_cast<int>(controlPages.size() + 1));
        page.setSelectedId(1, dontSendNotification);
        page.onChange = [this] {
            currentPage = static_cast<size_t>(std::max(0, page.getSelectedItemIndex()));
            showPage();
        };
        gmToggle.setButtonText("General MIDI");
        setupControl(gmToggle, "General MIDI", definitions[gmMode].help, 3);
        gmAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(
            processor.state, definitions[gmMode].id, gmToggle);
        setupControl(part, "MIDI channel", "Select the MIDI channel whose program you want to see or change. Channel 10 plays drums by default. GS or XG messages can assign other drum channels.", 4);
        for (int i = 1; i <= 16; ++i) part.addItem("Channel " + String(i), i);
        part.setSelectedId(1, dontSendNotification);
        part.onChange = [this] { refreshGmProgram(); };
        setupControl(gmProgram, "Channel program", "Selects a General MIDI or Factory sound for the selected channel. In QWS, use bank 8192 to select Factory sounds over MIDI.", 5);
        gmProgram.onChange = [this] {
            if (gmProgram.getSelectedId() > 0)
                processor.setGmProgram(partChannel(), gmProgram.getSelectedId() - 1);
        };
        fillGmList(false);
        setupControl(padNote, "Pad MIDI note", "Choose the MIDI note to edit. It can have any drum source or be silent.", 10);
        setupControl(padSound, "Pad sound", "Choose the percussion model to synthesize on this key. Silent removes the sound.", 11);
        for (int note = 0; note < 128; ++note) {
            auto name = String(note);
            if (note >= firstGmDrum && note < firstGmDrum + static_cast<int>(gmDrums.size()))
                name += " " + String(gmDrums[static_cast<size_t>(note - firstGmDrum)].name);
            padNote.addItem(name, note + 1);
        }
        padNote.setSelectedId(37, dontSendNotification);
        padNote.onChange = [this] { refreshPad(); };
        padSound.addItem("Silent", 1);
        for (size_t i = 0; i < gmDrums.size(); ++i)
            padSound.addItem(gmDrums[i].name, firstGmDrum + static_cast<int>(i) + 2);
        padSound.onChange = [this] {
            auto pad = processor.getPad(padIndex());
            pad.source = padSound.getSelectedId() <= 1 ? -1 : padSound.getSelectedId() - 2;
            processor.setPad(padIndex(), pad);
        };
        for (size_t i = 0; i < padSliders.size(); ++i) {
            const auto& d = padControls[i];
            auto& slider = padSliders[i];
            slider.setSliderStyle(Slider::LinearHorizontal);
            slider.configureValueField(86);
            slider.setRange(d.minimum, d.maximum, 1);
            slider.setTextValueSuffix(String(" ") + d.unit);
            slider.setWantsKeyboardFocus(true);
            setupControl(slider, d.name, d.help, static_cast<int>(12 + i));
            slider.onValueChange = [this, i] {
                auto pad = processor.getPad(padIndex());
                pad.*padControls[i].member = roundToInt(padSliders[i].getValue());
                processor.setPad(padIndex(), pad);
            };
        }
        padLabels[0].setText("Pad MIDI note", dontSendNotification);
        padLabels[1].setText("Pad sound", dontSendNotification);
        for (size_t i = 0; i < padControls.size(); ++i) padLabels[i + 2].setText(padControls[i].name, dontSendNotification);
        for (auto& label : padLabels) { label.setAccessible(false); main.addChildComponent(label); }
        emptyKit.setButtonText("Start empty kit");
        setupControl(emptyKit, "Start empty kit", "Clears pads on this instance and selects Drum kit mode. Save your current preset first if you want to keep it.", 30);
        emptyKit.onClick = [this] { resetKit({}); };
        restoreKit.setButtonText("Restore standard kit");
        setupControl(restoreKit, "Restore standard kit", "Replaces the edited pads with the standard MIDI percussion map.", 31);
        restoreKit.onClick = [this] { resetKit(standardKit); };
        refreshPad();
    }
    void resetKit(const DrumKit& kit) {
        processor.replaceKit(kit);
        gmToggle.setToggleState(false, juce::sendNotificationSync);
        instrumentMode.setSelectedId(2, juce::sendNotificationSync);
        refreshPad();
    }
    size_t padIndex() const { return static_cast<size_t>(std::clamp(padNote.getSelectedId() - 1, 0, 127)); }
    void refreshPad() {
        const auto pad = processor.getPad(padIndex());
        padSound.setSelectedId(pad.source < 0 ? 1 : pad.source + 2, juce::dontSendNotification);
        for (size_t i = 0; i < padControls.size(); ++i)
            padSliders[i].setValue(pad.*padControls[i].member, juce::dontSendNotification);
    }
    size_t partChannel() const { return static_cast<size_t>(std::clamp(part.getSelectedId() - 1, 0, 15)); }
    void fillGmList(bool forDrums) {
        gmProgram.clear(juce::dontSendNotification);
        gmProgram.addSectionHeading("General MIDI");
        if (forDrums) {
            for (const auto& kit : gmKits)
                gmProgram.addItem(juce::String(kit.programNumber + 1) + " " + kit.program.name, kit.programNumber + 1);
        } else {
            for (size_t i = 0; i < gmPrograms.size(); ++i)
                gmProgram.addItem(juce::String(static_cast<int>(i + 1)) + " " + gmPrograms[i].name, static_cast<int>(i + 1));
        }
        gmProgram.addSectionHeading("Factory");
        for (size_t i = 0; i < midiProgramCount; ++i)
            gmProgram.addItem(juce::String(static_cast<int>(i + 1)) + " " + factoryProgram(i).name,
                midiProgramCount + static_cast<int>(i + 1));
        kitList = forDrums;
    }
    void refreshGmProgram() {
        const bool forDrums = processor.isRhythm(partChannel());
        if (forDrums != kitList) fillGmList(forDrums);
        const auto number = processor.getGmProgram(partChannel());
        const auto item = (forDrums && !isFactoryPart(number) ? gmKits[gmKitIndex(number)].programNumber : number) + 1;
        if (gmProgram.getSelectedId() != item) gmProgram.setSelectedId(item, juce::dontSendNotification);
    }
    void showPage() {
        for (size_t i = 0; i < controlCount; ++i) {
            labels[i].setVisible(false);
            parameterControl(static_cast<Control>(i)).setVisible(false);
        }
        const bool kit = currentPage == controlPages.size();
        for (auto* element : std::array<juce::Component*, 4>{&padNote, &padSound, &emptyKit, &restoreKit})
            element->setVisible(kit);
        for (auto& label : padLabels) label.setVisible(kit);
        for (auto& slider : padSliders) slider.setVisible(kit);
        if (!kit) {
            const auto& knobs = controlPages[currentPage].knobs;
            for (size_t position = 0; position < knobs.size(); ++position) {
                const auto i = knobs[position];
                if (i == unusedKnob) continue;
                labels[i].setVisible(true);
                parameterControl(i).setExplicitFocusOrder(static_cast<int>(10 + position));
                parameterControl(i).setVisible(true);
            }
        }
        resized();
    }
    void timerCallback() override {
        part.setEnabled(gmToggle.getToggleState());
        gmProgram.setEnabled(gmToggle.getToggleState());
        refreshGmProgram();
        const auto portable = processor.getPortableName();
        if (portable.isNotEmpty()) {
            if (preset.getText() != portable) preset.setText(portable, juce::dontSendNotification);
            return;
        }
        const int id = processor.getCurrentProgram() + 1;
        if (preset.getSelectedId() != id) {
            preset.setSelectedId(id, juce::dontSendNotification);
            if (currentPage == controlPages.size()) refreshPad();
        }
    }
    void setupFileButton(juce::TextButton& button, const juce::String& title, const juce::String& explanation,
                         int focusOrder, bool saving) {
        button.setButtonText(title);
        context(button, title, explanation);
        button.setExplicitFocusOrder(focusOrder);
        button.onClick = [this, saving] { choosePresetFile(saving); };
        main.addAndMakeVisible(button);
    }
    void choosePresetFile(bool saving) {
        using namespace juce;
        if (chooser != nullptr) return;
        const auto documents = File::getSpecialLocation(File::userDocumentsDirectory);
        chooser = std::make_unique<FileChooser>(saving ? "Save Harmonic Thread preset" : "Open Harmonic Thread preset",
            saving ? documents.getChildFile("Harmonic Thread.htpreset") : documents, "*.htpreset", true);
        const auto flags = saving ? FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles
            | FileBrowserComponent::warnAboutOverwriting : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles;
        const Component::SafePointer<Editor> editor(this);
        chooser->launchAsync(flags, [editor, saving](const FileChooser& result) {
            if (editor == nullptr) return;
            const auto file = result.getResult();
            if (file != File()) {
                const bool ok = saving ? file.hasFileExtension(".htpreset") && editor->processor.savePortable(file)
                    : editor->processor.loadPortable(file);
                if (!ok)
                    AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon, "Harmonic Thread preset",
                        saving ? "The preset could not be saved. Use a file name ending in .htpreset."
                               : "This file is not a readable Harmonic Thread preset.",
                        "OK", editor.getComponent());
                else if (!saving) editor->refreshPad();
            }
            MessageManager::callAsync([editor, saving] {
                if (editor == nullptr) return;
                editor->chooser.reset();
                (saving ? editor->save : editor->load).grabKeyboardFocus();
            });
        });
    }
    void showHelp() {
        juce::String text;
        for (auto* c = getCurrentlyFocusedComponent(); c && c != this; c = c->getParentComponent()) {
            const auto explicitHelp = c->getProperties()[scbridge::explicitHelpProperty].toString();
            if (explicitHelp.isEmpty()) continue;
            restoreFocus = c;
            text = c->getName() + "\n\n" + explicitHelp;
            break;
        }
        if (text.isEmpty()) {
            restoreFocus = &helpButton;
            text = "Harmonic Thread\n\nUse Tab and Shift+Tab to reach controls. F1 opens help for the focused control. Load a preset and play notes from your MIDI keyboard or DAW.";
        }
        text += "\n\nFor a numeric control, use the arrows to step, Page Up or Page Down to step by ten, or Enter to type a value. Escape closes this help.";
        review.setText(text, false);
        review.moveCaretToTop(false);
        helpPanel.setVisible(true);
        review.grabKeyboardFocus();
        main.setVisible(false);
        if (auto* handler = review.getAccessibilityHandler()) handler->grabFocus();
    }
    void closeHelp() {
        main.setVisible(true);
        if (auto* target = restoreFocus.getComponent()) target->grabKeyboardFocus();
        helpPanel.setVisible(false);
        restoreFocus = nullptr;
    }
};

juce::AudioProcessorEditor* Instrument::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new harmonicthread::Instrument; }
juce::AudioProcessor* createGmPluginFilter() { return new harmonicthread::Instrument(true); }
