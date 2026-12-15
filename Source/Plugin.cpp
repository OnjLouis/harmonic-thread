#include <juce_audio_utils/juce_audio_utils.h>
#include "ControlHelp.h"
#include "KeyboardChoice.h"
#include "NumericSlider.h"
#include "ReviewTextEditor.h"
#include "Parameters.h"
#include "Drums.h"
#include "Effects.h"
#include "GmPrograms.h"
#include <limits>

namespace harmonicthread {
namespace {
const juce::StringArray instrumentModes {"Synth", "Drum kit"};
constexpr size_t legacyProgramCount = programs.size() + gmPrograms.size() + gmKits.size();
constexpr int hostFactoryIndex(size_t number) {
    return static_cast<int>(number < programs.size() ? number : legacyProgramCount + number - programs.size());
}
constexpr bool isFactoryPart(int selection) { return selection >= midiProgramCount; }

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
        for (size_t i = 0; i < controls.size(); ++i)
            controls[i] = state.getRawParameterValue(definitions[i].id);
        for (auto& selection : gmSelections) selection.store(0);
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

    void prepareToPlay(double rate, int) override {
        sampleRate = std::max(rate, 1.0);
        effects.prepare(sampleRate);
        reset();
    }
    void releaseResources() override { reset(); }
    void reset() override {
        voices = {};
        drumVoices = {};
        pedal = {};
        bend = {};
        vibratoPhase = {};
        partPan.fill(0);
        partVolume.fill(100);
        partExpression.fill(127);
        partSends.fill({-1.f, -1.f});
        bankMsb.fill(-1);
        bankLsb.fill(-1);
        effects.reset();
        rpnMsb.fill(127);
        rpnLsb.fill(127);
        rpnBend.fill(-1);
        renderedPrograms.fill(-1);
        for (auto& values : gmOverrides) values.fill(std::numeric_limits<float>::quiet_NaN());
        for (auto& edit : midiEdits) edit.applied.store(edit.revision.load());
        nextDrum = 0;
        noiseSeed = 53;
    }

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override {
        juce::ScopedNoDenormals flushDenormals;
        Rates rates(sampleRate, readSettings());
        const bool kit = rates.s[mode] >= .5f;
        const bool gm = rates.s[gmMode] >= .5f;
        if (kit != playingKit || gm != playingGm) {
            voices = {};
            drumVoices = {};
            effects.reset();
            playingKit = kit;
            playingGm = gm;
        }
        if (playingGm)
            for (size_t ch = 0; ch < gmSelections.size(); ++ch) refreshPart(ch, rates);
        else if (playingKit && seenKitRevision != kitRevision.load(std::memory_order_acquire)) {
            const juce::SpinLock::ScopedTryLockType lock(kitLock);
            if (lock.isLocked()) {
                playingPads = editedPads;
                seenKitRevision = kitRevision.load(std::memory_order_relaxed);
            }
        }
        for (auto& voice : voices)
            if (voice.active) tune(voice, rates);
        int offset = 0;
        for (const auto event : midi) {
            const int end = juce::jlimit(offset, buffer.getNumSamples(), event.samplePosition);
            render(buffer, offset, end, rates);
            offset = end;
            handle(event.data, event.numBytes, rates);
        }
        render(buffer, offset, buffer.getNumSamples(), rates);
        midi.clear();
    }

    int getNumPrograms() override { return static_cast<int>(legacyProgramCount + extraPrograms.size()); }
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
        for (const auto& selection : gmSelections) programNumbers.add(juce::String(selection.load()));
        snapshot.setProperty("gmPrograms", programNumbers.joinIntoString(","), nullptr);
        if (auto xml = snapshot.createXml()) copyXmlToBinary(*xml, result);
    }
    void setStateInformation(const void* data, int bytes) override {
        if (auto xml = getXmlFromBinary(data, bytes); xml && xml->hasTagName(state.state.getType().toString())) {
            auto next = juce::ValueTree::fromXml(*xml);
            pending.store(-1);
            const auto savedKit = parseKit(juce::JSON::parse(next.getProperty("drumKit").toString()));
            replaceKit(savedKit.value_or(standardKit));
            const auto selections = juce::StringArray::fromTokens(next.getProperty("gmPrograms").toString(), ",", "");
            for (size_t ch = 0; ch < gmSelections.size(); ++ch)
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
            for (auto& edit : midiEdits) edit.applied.store(edit.revision.load());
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

    DrumPad getPad(size_t note) const {
        const juce::SpinLock::ScopedLockType lock(kitLock);
        return editedPads[note];
    }

    void setPad(size_t note, DrumPad value) {
        const juce::SpinLock::ScopedLockType lock(kitLock);
        editedPads[note] = value;
        kitRevision.fetch_add(1, std::memory_order_release);
    }

    void replaceKit(const DrumKit& kit) {
        const juce::SpinLock::ScopedLockType lock(kitLock);
        editedPads = kit;
        kitRevision.fetch_add(1, std::memory_order_release);
    }

    int getGmProgram(size_t channel) const { return gmSelections[channel].load(); }
    void setGmProgram(size_t channel, int program) {
        gmSelections[channel].store(std::clamp(program, 0, 2 * midiProgramCount - 1));
    }

    juce::AudioProcessorValueTreeState state;

private:
    static constexpr size_t polyphony = 32;
    std::array<Voice, polyphony> voices;
    std::array<DrumVoice, 24> drumVoices;
    std::array<bool, 16> pedal {};
    std::array<double, 16> bend {}, vibratoPhase {};
    std::array<int, 16> partVolume {}, partExpression {}, partPan {}, renderedPrograms {};
    std::array<int, 16> bankMsb {}, bankLsb {};
    std::array<SendLevels, 16> partSends {};
    Effects effects;
    std::array<int, 16> rpnMsb {}, rpnLsb {}, rpnBend {};
    std::array<Settings, 16> gmOverrides {};
    std::array<std::atomic<int>, 16> gmSelections {};
    std::array<Rates, 16> partRates;
    std::array<std::atomic<float>*, controlCount> controls {};
    std::atomic<int> selected {0}, pending {-1};
    mutable juce::CriticalSection nameLock;
    juce::String portableName;
    double sampleRate = 48000;
    size_t nextDrum = 0;
    std::uint32_t noiseSeed = 53;
    bool playingKit = false, playingGm = false;
    mutable juce::SpinLock kitLock;
    DrumKit editedPads = standardKit, playingPads = standardKit;
    std::atomic<unsigned> kitRevision {0};
    unsigned seenKitRevision = 0;
    struct MidiEdit {
        std::atomic<float> value {0};
        std::atomic<unsigned> revision {0}, applied {0};
    };
    std::array<MidiEdit, controlCount> midiEdits;

    void timerCallback() override {
        for (size_t i = 0; i < midiEdits.size(); ++i) {
            auto& edit = midiEdits[i];
            const auto revision = edit.revision.load(std::memory_order_acquire);
            if (revision == edit.applied.load(std::memory_order_relaxed)) continue;
            auto* p = state.getParameter(definitions[i].id);
            const auto value = p->convertTo0to1(edit.value.load(std::memory_order_relaxed));
            if (p->getValue() != value) p->setValueNotifyingHost(value);
            edit.applied.store(revision, std::memory_order_release);
        }
    }

    DrumKit copyKit() const {
        const juce::SpinLock::ScopedLockType lock(kitLock);
        return editedPads;
    }

    static DrumPad applyGmKit(DrumPad pad, const GmKit& kit, int note) {
        if (pad.source < 0) return pad;
        pad.tuning = static_cast<int>(kit.pitch);
        pad.tone = static_cast<int>(kit.tone);
        pad.length = static_cast<int>(kit.decay);
        if (kit.programNumber == 40 && (note == 38 || note == 40)) {
            pad.source = 69;
            pad.length = 123;
        }
        return pad;
    }

    const Rates& channelRates(size_t ch, const Rates& rates) const noexcept {
        return playingGm ? partRates[ch] : rates;
    }

    void tune(Voice& voice, const Rates& rates) noexcept {
        const auto ch = static_cast<size_t>(voice.channel);
        const auto& part = channelRates(ch, rates);
        const double range = playingGm && rpnBend[ch] >= 0 ? static_cast<double>(rpnBend[ch]) : part.s[bendRange];
        voice.tune(part, range * bend[ch]);
    }

    void refreshPart(size_t ch, const Rates& master) noexcept {
        const int number = getGmProgram(ch);
        if (renderedPrograms[ch] != number) {
            for (auto& voice : voices)
                if (voice.channel == static_cast<int>(ch)) voice.active = false;
            for (auto& voice : drumVoices)
                if (voice.channel == static_cast<int>(ch)) voice.active = false;
            renderedPrograms[ch] = number;
        }
        const bool factory = isFactoryPart(number);
        auto settings = factory ? factoryProgram(static_cast<size_t>(number - midiProgramCount)).values
            : ch == drumChannel ? gmKits[gmKitIndex(number)].program.values : gmPrograms[static_cast<size_t>(number)].values;
        for (size_t i = 0; i < settings.size(); ++i) {
            const auto value = gmOverrides[ch][i];
            if (!std::isfinite(value)) continue;
            // GM wheel depth adds to any motion built into a sound effect.
            settings[i] = !factory && i == vibratoDepth
                ? std::min(definitions[i].maximum, settings[i] + value) : value;
        }
        settings[output] = std::min(0.f, settings[output] + master.s[output] - singKeys[output]);
        partRates[ch] = Rates(sampleRate, settings);
    }

    void setPortableName(const juce::String& name) {
        const juce::ScopedLock lock(nameLock);
        portableName = name.substring(0, 100);
    }

    Settings readSettings() const noexcept {
        Settings settings;
        for (size_t i = 0; i < controls.size(); ++i) {
            const auto& edit = midiEdits[i];
            const bool updating = edit.revision.load(std::memory_order_acquire) != edit.applied.load(std::memory_order_acquire);
            const float value = updating ? edit.value.load(std::memory_order_relaxed) : controls[i]->load(std::memory_order_relaxed);
            const auto& d = definitions[i];
            settings[i] = std::isfinite(value) ? std::clamp(value, d.minimum, d.maximum) : programs.front().values[i];
        }
        return settings;
    }

    void handleAsyncUpdate() override {
        if (const int i = pending.exchange(-1); i >= 0) applyProgram(i);
    }
    void applyProgram(int i) {
        const auto index = static_cast<size_t>(i);
        auto kit = standardKit;
        if (index < programs.size()) applySettings(programs[index].values);
        else if (index >= legacyProgramCount) applySettings(extraPrograms[index - legacyProgramCount].values);
        else if (index < programs.size() + gmPrograms.size()) applySettings(gmPrograms[index - programs.size()].values);
        else {
            const auto& model = gmKits[index - programs.size() - gmPrograms.size()];
            applySettings(model.program.values);
            for (size_t note = 0; note < kit.size(); ++note)
                kit[note] = applyGmKit(kit[note], model, static_cast<int>(note));
        }
        replaceKit(kit);
        selected.store(i);
        setPortableName({});
    }
    void applySettings(const Settings& values) {
        for (size_t n = 0; n < definitions.size(); ++n) {
            midiEdits[n].applied.store(midiEdits[n].revision.load());
            auto* p = state.getParameter(definitions[n].id);
            const float normalized = p->convertTo0to1(values[n]);
            if (p->getValue() == normalized) continue;
            p->beginChangeGesture();
            p->setValueNotifyingHost(normalized);
            p->endChangeGesture();
        }
    }

    void render(juce::AudioBuffer<float>& buffer, int first, int last, const Rates& rates) noexcept {
        const int channels = buffer.getNumChannels();
        if (channels == 0 || first == last) return;
        float* left = buffer.getWritePointer(0);
        float* right = channels > 1 ? buffer.getWritePointer(1) : nullptr;
        std::array<double, 16> depths {}, steps {}, pitchRatios {};
        std::array<float, 16> channelGain {}, channelPan {};
        auto sends = partSends;
        if (!playingGm) sends.fill({.01f * rates.s[reverbSend], .01f * rates.s[chorusSend]});
        pitchRatios.fill(1.0);
        for (size_t ch = 0; ch < channelGain.size(); ++ch) {
            const double expression = partExpression[ch] / 127.;
            const double fader = playingGm ? expression * partVolume[ch] / 127. : expression;
            // GM channel volume and expression multiply before the amplitude curve.
            channelGain[ch] = static_cast<float>(playingGm ? fader * fader : fader);
            channelPan[ch] = playingGm && right != nullptr ? static_cast<float>(partPan[ch] / 64.) : 0.f;
            if (playingGm) {
                const auto& settings = partRates[ch].s;
                if (sends[ch].reverb < 0.f) sends[ch].reverb = .01f * settings[reverbSend];
                if (sends[ch].chorus < 0.f) sends[ch].chorus = .01f * settings[chorusSend];
            }
        }
        if (!playingKit || playingGm) {
            for (const auto& voice : voices) {
                if (!voice.active) continue;
                const auto ch = static_cast<size_t>(voice.channel);
                const auto& part = channelRates(ch, rates);
                depths[ch] = part.s[vibratoDepth] / 1200.0;
                if (depths[ch] > 0) steps[ch] = tau * part.s[vibratoRate] / part.sampleRate;
            }
        }
        const bool vibrating = std::any_of(steps.begin(), steps.end(), [](double step) { return step > 0; });
        for (int start = first; start < last; start += Effects::blockCapacity) {
            const int count = std::min(last - start, Effects::blockCapacity);
            effects.begin(count);
            for (int i = 0; i < count; ++i) {
                float middle = 0, side = 0;
                const auto mixVoice = [&](size_t ch, float value, float pan) {
                    const auto offset = right == nullptr ? 0.f : value * std::clamp(pan, -1.f, 1.f);
                    middle += value;
                    side += offset;
                    effects.send(i, value - offset, value + offset, sends[ch]);
                };
                if (playingKit || playingGm) {
                    for (auto& voice : drumVoices) {
                        if (!voice.active) continue;
                        const auto ch = static_cast<size_t>(voice.channel);
                        const auto& part = channelRates(ch, rates);
                        const auto value = voice.next(part) * channelGain[ch];
                        mixVoice(ch, value, channelPan[ch] + .01f * voice.pad.pan
                            - .01f * part.s[spread] * static_cast<float>(voice.spec->pan));
                    }
                }
                if (!playingKit || playingGm) {
                    if (vibrating) {
                        for (size_t ch = 0; ch < steps.size(); ++ch) {
                            if (steps[ch] == 0) continue;
                            pitchRatios[ch] = std::exp2(depths[ch] * std::sin(vibratoPhase[ch]));
                            vibratoPhase[ch] += steps[ch];
                            if (vibratoPhase[ch] >= tau) vibratoPhase[ch] -= tau;
                        }
                    }
                    for (auto& voice : voices) {
                        if (!voice.active) continue;
                        const auto ch = static_cast<size_t>(voice.channel);
                        const auto& part = channelRates(ch, rates);
                        const auto value = voice.next(part, pitchRatios[ch]) * channelGain[ch];
                        mixVoice(ch, value, channelPan[ch] - .01f * part.s[spread] * static_cast<float>(voice.pan));
                    }
                }
                left[start + i] = middle - side;
                if (right != nullptr) right[start + i] = middle + side;
            }
            effects.mix(left + start, right != nullptr ? right + start : nullptr, count);
        }
    }

    void keyUp(int ch, int note) noexcept {
        for (auto& voice : voices) {
            if (!voice.active || voice.channel != ch || voice.note != note) continue;
            voice.held = false;
            if (!pedal[static_cast<size_t>(ch)]) voice.releasing = true;
        }
    }

    void applyPedal(int ch, bool down) noexcept {
        pedal[static_cast<size_t>(ch)] = down;
        if (!down)
            for (auto& voice : voices)
                if (voice.active && voice.channel == ch && !voice.held) voice.releasing = true;
    }

    void routeController(int channel, Control source, int value, Rates& rates) noexcept {
        const auto ch = static_cast<size_t>(channel);
        const bool factory = playingGm && isFactoryPart(renderedPrograms[ch]);
        const auto& settings = factory ? partRates[ch].s : rates.s;
        auto destination = static_cast<Destination>(static_cast<int>(settings[source]));
        if (destination == Destination::legacy)
            destination = playingGm && !factory ? Destination::vibratoDepth
                : static_cast<Destination>(static_cast<int>(settings[wheelTarget]));
        if (destination == Destination::expression) {
            partExpression[ch] = value;
            return;
        }
        if (source == cc11Destination) partExpression[ch] = 127;
        if (destination == Destination::off) return;
        constexpr std::array targets {vibratoDepth, vibratoRate, subLevel, second, third, fifth, cutoff};
        const auto control = targets[static_cast<size_t>(destination) - 1];
        float fraction = value / 127.f;
        if (source == modDestination) fraction *= .01f * settings[wheelAmount];
        const auto& d = definitions[control];
        float target = d.minimum + fraction * (d.maximum - d.minimum);
        if (control == cutoff) target = 40.f * std::pow(500.f, fraction);
        target = d.minimum + d.step * std::round((target - d.minimum) / d.step);
        target = std::clamp(target, d.minimum, d.maximum);
        if (playingGm) {
            gmOverrides[ch][control] = target;
            refreshPart(ch, rates);
        } else {
            rememberMidiValue(control, target);
            auto settings = rates.s;
            settings[control] = target;
            rates = Rates(sampleRate, settings);
        }
        for (auto& voice : voices)
            if (voice.active && (!playingGm || voice.channel == channel)) tune(voice, rates);
    }

    void rememberMidiValue(Control control, float value) noexcept {
        auto& edit = midiEdits[control];
        edit.value.store(value, std::memory_order_relaxed);
        edit.revision.fetch_add(1, std::memory_order_release);
    }

    void selectMidiProgram(size_t channel, int number, Rates& rates) noexcept {
        auto msb = bankMsb[channel];
        if (msb < 0) msb = isFactoryPart(getGmProgram(channel)) ? factoryBankMsb : 0;
        const auto lsb = std::max(0, bankLsb[channel]);
        const bool factory = msb * midiProgramCount + lsb == factoryBank;
        if (factory && !playingGm) {
            voices = {};
            drumVoices = {};
            effects.reset();
            playingGm = true;
            rates.s[gmMode] = 1.f;
            rememberMidiValue(gmMode, 1.f);
            for (size_t part = 0; part < gmSelections.size(); ++part) refreshPart(part, rates);
        }
        if (!playingGm) return;
        if (factory != isFactoryPart(getGmProgram(channel)))
            gmOverrides[channel].fill(std::numeric_limits<float>::quiet_NaN());
        setGmProgram(channel, factory ? midiProgramCount + number : number);
        refreshPart(channel, rates);
    }

    void handle(const juce::uint8* data, int bytes, Rates& rates) noexcept {
        if (bytes == 6 && data[0] == 0xf0 && data[1] == 0x7e && data[3] == 9
            && data[4] >= 1 && data[4] <= 3 && data[5] == 0xf7) {
            reset();
            const bool enabled = data[4] != 2;
            playingGm = enabled;
            rates.s[gmMode] = enabled ? 1.f : 0.f;
            rememberMidiValue(gmMode, rates.s[gmMode]);
            for (size_t channel = 0; channel < gmSelections.size(); ++channel) {
                setGmProgram(channel, 0);
                refreshPart(channel, rates);
            }
            return;
        }
        if (bytes < 2 || data[0] < 0x80 || data[0] >= 0xf0 || data[1] >= 128) return;
        const int ch = data[0] & 15;
        const auto channel = static_cast<size_t>(ch);
        const int first = data[1];
        if (bytes == 2) {
            if ((data[0] & 0xf0) == 0xc0) {
                selectMidiProgram(channel, first, rates);
            } else if ((data[0] & 0xf0) == 0xd0) {
                routeController(ch, pressureDestination, first, rates);
            }
            return;
        }
        if (bytes != 3 || data[2] >= 128) return;
        const int secondByte = data[2];
        switch (data[0] & 0xf0) {
            case 0x80: keyUp(ch, first); break;
            case 0xa0: routeController(ch, pressureDestination, secondByte, rates); break;
            case 0x90: {
                if (secondByte == 0) { keyUp(ch, first); break; }
                const float strike = static_cast<float>(secondByte) / 127.f;
                if (channelRates(channel, rates).s[mode] >= .5f) {
                    playDrum(ch, first, strike, channelRates(channel, rates));
                    break;
                }
                auto slot = std::find_if(voices.begin(), voices.end(), [](const Voice& v) { return !v.active; });
                if (slot == voices.end())
                    slot = std::min_element(voices.begin(), voices.end(),
                        [](const Voice& a, const Voice& b) { return a.loudness() < b.loudness(); });
                slot->start(ch, first, strike);
                tune(*slot, rates);
                break;
            }
            case 0xb0:
                if (first == 0) bankMsb[channel] = secondByte;
                else if (first == 32) bankLsb[channel] = secondByte;
                else if (first == 1) routeController(ch, modDestination, secondByte, rates);
                else if (first == 11) routeController(ch, cc11Destination, secondByte, rates);
                else if (first == 7) partVolume[channel] = secondByte;
                else if (first == 10) partPan[channel] = secondByte - 64;
                else if (first == 91 || first == 93) {
                    const auto fraction = static_cast<float>(secondByte) / 127.f;
                    const bool room = first == 91;
                    if (playingGm) {
                        auto& send = partSends[channel];
                        (room ? send.reverb : send.chorus) = fraction;
                    } else {
                        const auto control = room ? reverbSend : chorusSend;
                        rates.s[control] = std::round(100.f * fraction);
                        rememberMidiValue(control, rates.s[control]);
                    }
                }
                else if (playingGm && first == 101) rpnMsb[channel] = secondByte;
                else if (playingGm && first == 100) rpnLsb[channel] = secondByte;
                else if (playingGm && first == 6 && rpnMsb[channel] == 0 && rpnLsb[channel] == 0) {
                    rpnBend[channel] = std::min(secondByte, 24);
                    setBend(ch, bend[channel], rates);
                }
                else if (first == 64) applyPedal(ch, secondByte >= 64);
                else if (first == 120 || first == 123) {
                    for (auto& voice : voices) {
                        if (!voice.active || voice.channel != ch) continue;
                        if (first == 120) voice.active = false;
                        else {
                            voice.held = false;
                            if (!pedal[static_cast<size_t>(ch)]) voice.releasing = true;
                        }
                    }
                    if (first == 120)
                        for (auto& voice : drumVoices)
                            if (voice.channel == ch) voice.active = false;
                } else if (first == 121) {
                    applyPedal(ch, false);
                    partExpression[channel] = 127;
                    if (playingGm) {
                        gmOverrides[channel].fill(std::numeric_limits<float>::quiet_NaN());
                        refreshPart(channel, rates);
                    }
                    setBend(ch, 0, rates);
                }
                break;
            case 0xe0: {
                const int position = (secondByte * 128 + first) - 8192;
                setBend(ch, position / (position >= 0 ? 8191.0 : 8192.0), rates);
                break;
            }
            default: break;
        }
    }

    void playDrum(int ch, int note, float strike, const Rates& rates) noexcept {
        const auto index = static_cast<size_t>(note);
        const auto number = renderedPrograms[static_cast<size_t>(ch)];
        const auto pad = !playingGm ? playingPads[index] : isFactoryPart(number) ? standardKit[index]
            : applyGmKit(standardKit[index], gmKits[gmKitIndex(number)], note);
        if (pad.source < 0) return;
        if (pad.choke > 0) {
            for (auto& voice : drumVoices)
                if (voice.active && voice.channel == ch && voice.pad.choke == pad.choke) voice.choking = true;
        }
        const float strength = 1.f - .01f * rates.s[velocity] * (1.f - strike);
        noiseSeed = noiseSeed * 1664525u + 1013904223u;
        const auto available = std::find_if(drumVoices.begin(), drumVoices.end(), [](const DrumVoice& v) { return !v.active; });
        if (available != drumVoices.end()) {
            available->start(note, ch, strength, noiseSeed, pad);
            return;
        }
        drumVoices[nextDrum].start(note, ch, strength, noiseSeed, pad);
        nextDrum = (nextDrum + 1) % drumVoices.size();
    }

    void setBend(int ch, double wheel, const Rates& rates) noexcept {
        bend[static_cast<size_t>(ch)] = wheel;
        for (auto& voice : voices)
            if (voice.active && voice.channel == ch) tune(voice, rates);
    }
};

class LayoutPanel final : public juce::Component {
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::ignored);
    }
};

struct ControlPage {
    const char* name;
    std::array<Control, 8> knobs;
};

constexpr auto unusedKnob = controlCount;
constexpr std::array controlPages {
    ControlPage{"Performance", {output, mode, attack, decay, release, velocity, cutoff, resonance}},
    ControlPage{"Harmonics", {second, third, fifth, subLevel, fifthDetune, phaseDepth, phaseDecay, harmonicDecay}},
    ControlPage{"Motion and colour", {vibratoRate, vibratoDepth, bendRange, spread, keyTrack, velocityColour, airLevel, unusedKnob}},
    ControlPage{"Drum balance", {kickLevel, snareLevel, hatLevel, tomLevel, cymbalLevel, percussionLevel, kickTune, tomTune}},
    ControlPage{"Drum decay", {drumDecay, openHatDecay, cymbalDecay, unusedKnob, unusedKnob, unusedKnob, unusedKnob, unusedKnob}},
    ControlPage{"MIDI routing", {modDestination, wheelAmount, wheelTarget, cc11Destination, pressureDestination,
        unusedKnob, unusedKnob, unusedKnob}},
    ControlPage{"Effects", {reverbSend, chorusSend, unusedKnob, unusedKnob, unusedKnob, unusedKnob, unusedKnob, unusedKnob}},
    ControlPage{"Voicing", {voicing, voicingAmount, unusedKnob, unusedKnob, unusedKnob, unusedKnob, unusedKnob, unusedKnob}},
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
        setupControl(part, "MIDI channel", "Select the MIDI channel whose program you want to see or change. Channel 10 plays drums in the General MIDI bank.", 4);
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
        const bool forDrums = partChannel() == drumChannel;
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
