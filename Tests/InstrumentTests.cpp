#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/Parameters.h"
#include "../Source/Drums.h"
#include "../Source/GmPrograms.h"
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <set>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace {
using namespace harmonicthread;
constexpr int renderRate = 48000;
constexpr int blockSize = 512;

void require(bool condition, const char* message) {
    if (condition) return;
    std::cerr << message << '\n';
    std::exit(1);
}

void referenceTone(int rate, int note, size_t program) {
    constexpr std::array levels {.052, .018, .085};
    constexpr std::array decays {4.7, 2.7, 1.4};
    const Rates rates(rate, programs[program].values);
    Voice voice;
    voice.start(0, note, 1.f);
    voice.tune(rates, 0);
    for (int frame = 0; frame < rate / 4; ++frame) {
        const double time = static_cast<double>(frame) / rate;
        const double p = tau * 440.0 * std::exp2((note - 69.0) / 12.0) * time;
        const double partials = std::sin(p) + .35 * std::sin(2 * p + .7 * std::sin(3 * p) * std::exp(-5 * time))
            + .16 * std::sin(3 * p) + .08 * std::sin(5.003 * p);
        const auto expected = levels[program] * 1.6706394090401866 * partials
            * std::exp(-decays[program] * time) * (1 - std::exp(-150 * time));
        require(std::abs(voice.next(rates) - expected) < .0007, "Reference tone deviates");
    }
}

juce::RangedAudioParameter& parameter(juce::AudioProcessor& instrument, const char* id) {
    for (auto* item : instrument.getParameters()) {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(item); p != nullptr && p->paramID == id)
            return *p;
    }
    std::cerr << "Parameter missing: " << id << '\n';
    std::exit(1);
}

void validateHost(juce::AudioProcessor& instrument) {
    using namespace juce;
    require(instrument.getNumPrograms() == static_cast<int>(midiProgramCount + gmPrograms.size() + gmKits.size()),
        "Wrong factory preset count");
    require(instrument.getParameters().size() == controlCount, "Wrong automation parameter count");
    require(instrument.getProgramName(0) == "Sing Keys", "Unexpected initial program");
    auto factory = instrument.createEditorIfNeeded();
    require(factory != nullptr, "Editor missing");
    delete factory;

    instrument.setCurrentProgram(2);
    auto& detune = parameter(instrument, "fifthDetune");
    detune.setValueNotifyingHost(detune.getValueForText("minus 0.80 cents"));
    MemoryBlock state;
    instrument.getStateInformation(state);
    std::unique_ptr<AudioProcessor> restored(createPluginFilter());
    restored->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    auto& restoredDetune = parameter(*restored, "fifthDetune");
    require(restored->getCurrentProgram() == 2 && std::abs(restoredDetune.convertFrom0to1(restoredDetune.getValue()) + .8f) < .002f,
        "State did not restore preset and signed automation value");
    require(restoredDetune.getText(restoredDetune.getValue(), 0) == "minus 0.80 cents", "Unexpected detune value text");

    instrument.setCurrentProgram(0);
    instrument.prepareToPlay(renderRate, blockSize);
    AudioBuffer<float> buffer(2, blockSize);
    MidiBuffer midi;
    const auto peak = [&] { return buffer.getMagnitude(0, blockSize); };
    midi.addEvent(MidiMessage::noteOn(1, 72, static_cast<uint8>(127)), 64);
    instrument.processBlock(buffer, midi);
    require(buffer.getMagnitude(0, 64) == 0 && peak() > .01f, "Note onset is not sample accurate");
    require(std::equal(buffer.getReadPointer(0), buffer.getReadPointer(0) + blockSize, buffer.getReadPointer(1)),
        "Output channels differ");
    const float fullVelocity = peak();
    instrument.reset();
    midi.addEvent(MidiMessage::noteOn(1, 72, static_cast<uint8>(32)), 64);
    instrument.processBlock(buffer, midi);
    require(peak() > fullVelocity * .4f && peak() < fullVelocity * .6f, "Velocity response is incorrect");
    midi.addEvent(MidiMessage::controllerEvent(1, 64, 127), 0);
    midi.addEvent(MidiMessage::noteOff(1, 72), 20);
    for (int i = 0; i < 6; ++i) instrument.processBlock(buffer, midi);
    require(peak() > .01f, "Sustain failed to hold the note");
    midi.addEvent(MidiMessage::controllerEvent(1, 64, 0), 0);
    for (int i = 0; i < 5; ++i) instrument.processBlock(buffer, midi);
    require(peak() == 0, "Note did not finish releasing");
    instrument.prepareToPlay(16000, blockSize);
    midi.addEvent(MidiMessage::noteOn(1, 127, static_cast<uint8>(127)), 0);
    instrument.processBlock(buffer, midi);
    require(peak() == 0, "Above-Nyquist fundamental leaked");
    instrument.prepareToPlay(renderRate, blockSize);
    midi.addEvent(MidiMessage::noteOn(1, 60, static_cast<uint8>(127)), 0);
    midi.addEvent(MidiMessage::controllerEvent(1, 120, 0), 100);
    instrument.processBlock(buffer, midi);
    require(peak() > 0 && buffer.getMagnitude(100, blockSize - 100) == 0, "All Sound Off failed");
}

void validatePerformance(juce::AudioProcessor& instrument) {
    using namespace juce;
    const auto set = [&](Control control, float value) {
        auto& p = parameter(instrument, definitions[control].id);
        p.setValueNotifyingHost(p.convertTo0to1(value));
    };
    instrument.setCurrentProgram(0);
    const auto renderTone = [&](int bendPosition, int wheel) {
        instrument.prepareToPlay(renderRate, renderRate);
        AudioBuffer<float> buffer(2, renderRate);
        MidiBuffer midi;
        midi.addEvent(MidiMessage::controllerEvent(1, 1, wheel), 0);
        midi.addEvent(MidiMessage::pitchWheel(1, bendPosition), 0);
        midi.addEvent(MidiMessage::noteOn(1, 69, static_cast<uint8>(127)), 0);
        instrument.processBlock(buffer, midi);
        return buffer;
    };
    const auto cycles = [](const AudioBuffer<float>& buffer) {
        int count = 0;
        auto* input = buffer.getReadPointer(0);
        for (int i = 1; i < buffer.getNumSamples(); ++i)
            if (input[i - 1] <= 0 && input[i] > 0) ++count;
        return count;
    };
    set(second, 0);
    set(third, 0);
    set(fifth, 0);
    set(decay, 0);
    set(bendRange, 12);
    require(std::abs(cycles(renderTone(8192, 0)) - 440) <= 1, "Centre bend moved the pitch");
    require(std::abs(cycles(renderTone(16383, 0)) - 880) <= 1, "Bend range did not reach one octave up");
    require(std::abs(cycles(renderTone(0, 0)) - 220) <= 1, "Bend range did not reach one octave down");
    set(vibratoDepth, 25);
    set(modDestination, static_cast<float>(Destination::vibratoRate));
    set(wheelAmount, 100);
    const auto down = renderTone(8192, 0);
    const auto up = renderTone(8192, 127);
    require(!std::equal(down.getReadPointer(0), down.getReadPointer(0) + renderRate, up.getReadPointer(0)),
        "Mod wheel did not alter vibrato rate");
    set(modDestination, static_cast<float>(Destination::off));
    const auto undisturbed = renderTone(8192, 0);
    const auto bypass = renderTone(8192, 127);
    require(std::equal(undisturbed.getReadPointer(0), undisturbed.getReadPointer(0) + renderRate, bypass.getReadPointer(0)),
        "Mod wheel Off did not preserve the base vibrato");

    instrument.setCurrentProgram(6);
    for (const int note : {36, 38, 42, 82}) {
        instrument.prepareToPlay(renderRate, renderRate);
        AudioBuffer<float> buffer(2, renderRate);
        MidiBuffer midi;
        midi.addEvent(MidiMessage::noteOn(1, note, static_cast<uint8>(127)), 0);
        midi.addEvent(MidiMessage::noteOff(1, note), 3);
        instrument.processBlock(buffer, midi);
        require(note == 82 ? buffer.getMagnitude(0, renderRate) == 0
            : buffer.getMagnitude(4, renderRate / 10) > .007f, "Drum note mapping or one-shot tail is incorrect");
        require(buffer.getMagnitude(renderRate / 5, renderRate * 4 / 5) == 0, "Drum tail did not finish");
    }
}

void validateGm(juce::AudioProcessor& instrument) {
    using namespace juce;
    constexpr int frames = 8192;
    instrument.setCurrentProgram(0);
    auto& enabled = parameter(instrument, "gmMode");
    enabled.setValueNotifyingHost(1.f);
    const auto capture = [&](int soundingChannel, int number, int note, int eventChannel = -1) {
        instrument.prepareToPlay(renderRate, frames);
        MidiBuffer midi;
        midi.addEvent(MidiMessage::programChange(2, 0), 0);
        midi.addEvent(MidiMessage::programChange(eventChannel > 0 ? eventChannel : soundingChannel, number), 0);
        midi.addEvent(MidiMessage::noteOn(soundingChannel, note, static_cast<uint8>(110)), 0);
        AudioBuffer<float> result(2, frames);
        instrument.processBlock(result, midi);
        return result;
    };
    std::set<uint64_t> patchHashes;
    const auto hash = [](const AudioBuffer<float>& audio) {
        uint64_t result = 14695981039346656037ull;
        const auto* samples = audio.getReadPointer(0);
        for (int i = 0; i < audio.getNumSamples(); ++i) {
            uint32_t sample = 0;
            std::memcpy(&sample, samples + i, sizeof(sample));
            result = (result ^ sample) * 1099511628211ull;
        }
        return result;
    };
    for (int program = 0; program < static_cast<int>(gmPrograms.size()); ++program) {
        auto audio = capture(1, program, 64);
        require(audio.getMagnitude(0, frames) > .0002f, "A GM program is silent");
        patchHashes.insert(hash(audio));
    }
    require(patchHashes.size() == gmPrograms.size(), "A melodic GM program is duplicated");
    require(hash(capture(2, 72, 60, 1)) == hash(capture(2, 127, 60, 1)), "Program change leaked into another channel");
    std::set<uint64_t> kitHashes;
    for (const auto& kit : gmKits) {
        auto audio = capture(10, kit.programNumber, 36);
        require(audio.getMagnitude(0, frames) > .001f, "A GM rhythm kit is silent");
        kitHashes.insert(hash(audio));
    }
    require(kitHashes.size() == gmKits.size(), "Channel 10 did not select eight distinct kits");
    require(capture(10, 0, 90).getMagnitude(0, frames) == 0, "A channel-10 key outside the map played a pitched note");

    instrument.setCurrentProgram(0);
    instrument.prepareToPlay(renderRate, frames);
    MidiBuffer gmFile;
    const juce::uint8 gmOn[] {0x7e, 0x7f, 0x09, 0x01};
    gmFile.addEvent(MidiMessage::createSysExMessage(gmOn, sizeof(gmOn)), 0);
    gmFile.addEvent(MidiMessage::programChange(10, 16), 0);
    gmFile.addEvent(MidiMessage::noteOn(10, 36, static_cast<uint8>(110)), 0);
    AudioBuffer<float> gmFileAudio(2, frames);
    instrument.processBlock(gmFileAudio, gmFile);
    require(kitHashes.find(hash(gmFileAudio)) != kitHashes.end(), "GM System On did not enable the channel-10 kit");

    const auto renderPart = [&](int channel, int note, std::initializer_list<std::vector<uint8>> setup) {
        instrument.setCurrentProgram(0);
        instrument.prepareToPlay(renderRate, frames);
        MidiBuffer events;
        for (const auto& message : setup)
            events.addEvent(MidiMessage::createSysExMessage(message.data(), static_cast<int>(message.size())), 0);
        events.addEvent(MidiMessage::programChange(channel, 16), 0);
        AudioBuffer<float> result(2, frames);
        instrument.processBlock(result, events);
        events.addEvent(MidiMessage::noteOn(channel, note, static_cast<uint8>(110)), 0);
        instrument.processBlock(result, events);
        return hash(result);
    };
    const std::vector<uint8> gs {0x41, 0x10, 0x42, 0x12, 0x40, 0, 0x7f, 0, 0x41};
    const auto rhythm = [](int part, int map) {
        return std::vector<uint8> {0x41, 0x10, 0x42, 0x12, 0x40, static_cast<uint8>(part), 0x15,
            static_cast<uint8>(map), static_cast<uint8>((128 - 0x40 - part - 0x15 - map) & 127)};
    };
    const auto kit = renderPart(10, 36, {{0x7e, 0x7f, 9, 1}});
    const auto melodic = renderPart(1, 36, {{0x7e, 0x7f, 9, 1}});
    require(kit != melodic, "GM comparison failed");
    for (int ch : {1, 9, 10, 11, 16})
        require(renderPart(ch, 36, {gs, rhythm(0x11, 1), rhythm(0x19, 2), rhythm(0x1a, 1), rhythm(0x1f, 2)}) == kit,
                "GS multiple rhythm parts lost a drum assignment");
    auto bad = rhythm(0x11, 1);
    bad.back() ^= 1;
    require(renderPart(1, 36, {gs, bad}) == melodic, "Bad GS checksum changed a part");
    const auto silent = renderPart(10, 90, {gs});
    require(renderPart(10, 90, {gs, rhythm(0x10, 0)}) != silent, "GS drum off failed");
    require(renderPart(9, 36, {gs, rhythm(0x19, 2), gs}) == renderPart(9, 36, {gs}), "GS reset retained a drum part");
    require(renderPart(9, 36, {{0x43, 0x10, 0x4c, 0, 0, 0x7e, 0}, {0x43, 0x10, 0x4c, 8, 8, 7, 4}}) == kit,
            "XG rhythm assignment failed");

    const auto xgPart = [&](int channel, int bank, int program, bool useSysEx, bool useGS = false) {
        instrument.setCurrentProgram(0);
        instrument.prepareToPlay(renderRate, frames);
        MidiBuffer events;
        const uint8 reset[] {0x43, 0x10, 0x4c, 0, 0, 0x7e, 0};
        if (useGS) events.addEvent(MidiMessage::createSysExMessage(gs.data(), static_cast<int>(gs.size())), 0);
        else events.addEvent(MidiMessage::createSysExMessage(reset, 7), 0);
        if (useSysEx) {
            const uint8 part[] {0x43, 0x10, 0x4c, 8, static_cast<uint8>(channel - 1), 3, static_cast<uint8>(program)};
            events.addEvent(MidiMessage::createSysExMessage(part, 7), 0);
        } else {
            if (bank >= 0) {
                events.addEvent(MidiMessage::controllerEvent(channel, 0, bank), 0);
                events.addEvent(MidiMessage::controllerEvent(channel, 32, 0), 0);
            }
            events.addEvent(MidiMessage::programChange(channel, program), 0);
        }
        AudioBuffer<float> result(2, frames);
        instrument.processBlock(result, events);
        events.clear();
        events.addEvent(MidiMessage::noteOn(channel, 36, static_cast<uint8>(110)), 0);
        instrument.processBlock(result, events);
        return hash(result);
    };
    const auto xgKit = xgPart(10, -1, 25, false);
    require(xgPart(9, 127, 25, false) == xgKit, "XG drum bank did not select percussion on channel 9");
    require(xgPart(9, 126, 25, false) == xgKit, "XG SFX drum bank did not select a kit");
    require(xgPart(9, 127, 25, false, true) == xgPart(9, 0, 25, false, true), "GS bank 127 became drums");
    require(xgPart(9, 0, 25, false) != xgKit, "XG normal bank stayed on drums");
    require(xgPart(2, -1, 33, true) == xgPart(2, 0, 33, false), "XG part program ignored");
    require(xgPart(2, -1, 33, true) != xgPart(2, -1, 0, false), "XG part remained on piano");

    instrument.setCurrentProgram(0);
    auto& target = parameter(instrument, "modDestination");
    target.setValueNotifyingHost(target.convertTo0to1(static_cast<float>(Destination::sub)));
    auto& cc11 = parameter(instrument, "cc11Destination");
    cc11.setValueNotifyingHost(cc11.convertTo0to1(static_cast<float>(Destination::second)));
    auto& pressure = parameter(instrument, "pressureDestination");
    pressure.setValueNotifyingHost(pressure.convertTo0to1(static_cast<float>(Destination::fifth)));
    instrument.prepareToPlay(renderRate, frames);
    MidiBuffer midi;
    for (auto message : {MidiMessage::controllerEvent(1, 1, 127), MidiMessage::controllerEvent(1, 11, 127),
                         MidiMessage::channelPressureChange(1, 127)})
        midi.addEvent(message, 1);
    AudioBuffer<float> result(2, frames);
    instrument.processBlock(result, midi);
    MemoryBlock saved;
    instrument.getStateInformation(saved);
    std::unique_ptr<AudioProcessor> recovered(createPluginFilter());
    recovered->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    for (const auto control : {subLevel, second, fifth})
        require(parameter(*recovered, definitions[control].id).getValue() > .99f,
            "A routed MIDI controller did not write the shared parameter");
}

void validateFactoryBank() {
    using namespace juce;
    constexpr int frames = 2 * renderRate;
    std::unique_ptr<AudioProcessor> instrument(createPluginFilter());
    require(instrument->getProgramName(32) == "GM 1 Acoustic Grand Piano"
        && instrument->getProgramName(160) == "GM Kit Standard", "Legacy host program indices changed");

    const auto render = [&](AudioProcessor& target, const MidiBuffer& events) {
        AudioBuffer<float> audio(2, frames);
        auto midi = events;
        target.processBlock(audio, midi);
        return audio;
    };
    const auto addBank = [](MidiBuffer& midi, int channel, int msb, int lsb) {
        midi.addEvent(MidiMessage::controllerEvent(channel, 32, lsb), 0);
        midi.addEvent(MidiMessage::controllerEvent(channel, 0, msb), 0);
    };
    const auto addNote = [](MidiBuffer& midi, int channel, int note) {
        midi.addEvent(MidiMessage::noteOn(channel, note, static_cast<uint8>(104)), 0);
        midi.addEvent(MidiMessage::noteOff(channel, note), renderRate);
    };
    const auto same = [](const AudioBuffer<float>& a, const AudioBuffer<float>& b) {
        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            if (!std::equal(a.getReadPointer(ch), a.getReadPointer(ch) + a.getNumSamples(), b.getReadPointer(ch)))
                return false;
        return true;
    };
    std::set<uint64_t> waveforms;
    std::set<String> names;
    for (int number = 0; number < midiProgramCount; ++number) {
        const auto& preset = factoryProgram(static_cast<size_t>(number));
        instrument->setCurrentProgram(0);
        instrument->prepareToPlay(renderRate, frames);
        MidiBuffer midi;
        const int ch = number % 2 ? 10 : 1;
        addBank(midi, ch, 64, 0);
        midi.addEvent(MidiMessage::programChange(ch, number), 0);
        addNote(midi, ch, preset.values[mode] >= .5f ? 36 : 60);
        const auto audio = render(*instrument, midi);
        const auto peak = audio.getMagnitude(0, frames);
        if (!(peak > .0005f && peak < 1.f)) std::cerr << preset.name << ": " << peak << '\n';
        require(peak > .0005f && peak < 1.f, "Factory bank produced silence or clipping");
        uint64_t hash = 14695981039346656037ull;
        for (int i = 0; i < frames; i += 8) {
            uint32_t value;
            std::memcpy(&value, audio.getReadPointer(0) + i, sizeof(value));
            hash = (hash ^ value) * 1099511628211ull;
        }
        waveforms.insert(hash);
        names.insert(preset.name);
    }
    require(waveforms.size() == midiProgramCount && names.size() == midiProgramCount,
        "A factory name or MIDI sound was duplicated");

    instrument->setCurrentProgram(0);
    instrument->prepareToPlay(renderRate, frames);
    MidiBuffer factory;
    addBank(factory, 1, 64, 0);
    factory.addEvent(MidiMessage::programChange(1, 127), 0);
    addNote(factory, 1, 60);
    const auto last = render(*instrument, factory);
    MemoryBlock state;
    instrument->getStateInformation(state);
    std::unique_ptr<AudioProcessor> restored(createPluginFilter());
    restored->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    restored->prepareToPlay(renderRate, frames);
    MidiBuffer note;
    addBank(note, 1, 0, 0);
    addNote(note, 1, 60);
    require(same(last, render(*restored, note)), "A saved factory part changed before Program Change");

    restored->prepareToPlay(renderRate, frames);
    MidiBuffer gm;
    addBank(gm, 1, 0, 0);
    gm.addEvent(MidiMessage::programChange(1, 0), 0);
    addNote(gm, 1, 60);
    const auto piano = render(*restored, gm);
    require(!same(last, piano), "Bank 0 failed to return the addressed part to GM");
    restored->prepareToPlay(renderRate, frames);
    MidiBuffer unknown;
    addBank(unknown, 1, 64, 1);
    addBank(unknown, 2, 64, 0);
    unknown.addEvent(MidiMessage::programChange(2, 127), 0);
    unknown.addEvent(MidiMessage::programChange(1, 0), 0);
    addNote(unknown, 1, 60);
    require(same(piano, render(*restored, unknown)), "An unknown bank or another MIDI channel changed the GM part");
}

void validateGmDynamics(juce::AudioProcessor& instrument) {
    using namespace juce;
    constexpr int frames = renderRate / 2;
    constexpr int noteOffFrame = renderRate / 5;
    const auto tone = [&](int channel, int program, int note, int volume = 100,
                          int expression = 127, int wheel = -1, bool resetControllers = false) {
        instrument.setCurrentProgram(0);
        parameter(instrument, "gmMode").setValueNotifyingHost(1.f);
        instrument.prepareToPlay(renderRate, frames);
        MidiBuffer midi;
        midi.addEvent(MidiMessage::programChange(channel, program - 1), 0);
        midi.addEvent(MidiMessage::controllerEvent(channel, 7, volume), 0);
        midi.addEvent(MidiMessage::controllerEvent(channel, 11, expression), 0);
        if (wheel >= 0) midi.addEvent(MidiMessage::controllerEvent(channel, 1, wheel), 0);
        if (resetControllers) midi.addEvent(MidiMessage::controllerEvent(channel, 121, 0), 0);
        midi.addEvent(MidiMessage::noteOn(channel, note, static_cast<uint8>(105)), 0);
        midi.addEvent(MidiMessage::noteOff(channel, note), noteOffFrame);
        AudioBuffer<float> audio(2, frames);
        instrument.processBlock(audio, midi);
        return audio;
    };
    const auto rms = [](const AudioBuffer<float>& audio) { return audio.getRMSLevel(0, 32, 2048); };
    for (int channel : {1, 10}) {
        const int note = channel == 10 ? 36 : 60;
        const auto maximum = rms(tone(channel, 1, note, 127));
        require(maximum > .001f, "The GM fader reference is silent");
        require(std::abs(rms(tone(channel, 1, note, 64)) / maximum - std::pow(64.f / 127.f, 2.f)) < .0001f,
                "GM CC7 does not follow the squared amplitude curve");
        require(std::abs(rms(tone(channel, 1, note, 64, 64)) / maximum - std::pow(64.f / 127.f, 4.f)) < .0001f,
                "GM CC7 and CC11 do not combine correctly");
        require(rms(tone(channel, 1, note, 0)) == 0.f && rms(tone(channel, 1, note, 127, 0)) == 0.f,
                "GM CC7 or CC11 at zero failed to silence its channel");
    }
    const auto fingerBass = rms(tone(2, 34, 27, 108));
    for (int program : {37, 38})
        require(rms(tone(2, program, 27, 108)) > 1.12f * fingerBass,
                "A low GM slap bass note is weaker than the fingered bass");
    require(std::abs(rms(tone(1, 1, 60, 64, 0, 127, true)) - rms(tone(1, 1, 60, 64))) < .0001f,
            "Reset All Controllers did not preserve volume and restore expression");

    const auto split = [&](bool changeVolume, bool rightNote) {
        instrument.setCurrentProgram(0);
        parameter(instrument, "gmMode").setValueNotifyingHost(1.f);
        instrument.prepareToPlay(renderRate, frames);
        MidiBuffer midi;
        midi.addEvent(MidiMessage::controllerEvent(1, 10, 0), 0);
        midi.addEvent(MidiMessage::controllerEvent(2, 10, 127), 0);
        midi.addEvent(MidiMessage::programChange(1, 16), 0);
        midi.addEvent(MidiMessage::programChange(2, 16), 0);
        midi.addEvent(MidiMessage::noteOn(1, 57, static_cast<uint8>(105)), 0);
        if (rightNote) midi.addEvent(MidiMessage::noteOn(2, 69, static_cast<uint8>(105)), 0);
        if (changeVolume) midi.addEvent(MidiMessage::controllerEvent(1, 7, 0), noteOffFrame);
        AudioBuffer<float> audio(2, frames);
        instrument.processBlock(audio, midi);
        return audio;
    };
    const auto solo = split(false, false);
    const auto muted = split(true, false);
    require(std::equal(solo.getReadPointer(0), solo.getReadPointer(0) + noteOffFrame, muted.getReadPointer(0))
            && muted.getMagnitude(noteOffFrame, frames - noteOffFrame) == 0.f,
            "CC7 did not mute a sounding note at the MIDI event");
    const auto both = split(false, true);
    const auto oneMuted = split(true, true);
    require(oneMuted.getRMSLevel(1, noteOffFrame, frames - noteOffFrame) > .01f
            && std::abs(both.getRMSLevel(1, noteOffFrame, frames - noteOffFrame)
                      - oneMuted.getRMSLevel(1, noteOffFrame, frames - noteOffFrame)) < .0001f,
            "Moving one part fader changed another channel");

    const auto same = [](const AudioBuffer<float>& a, const AudioBuffer<float>& b) {
        return std::equal(a.getReadPointer(0), a.getReadPointer(0) + a.getNumSamples(), b.getReadPointer(0));
    };
    for (int program : {5, 12, 19, 36, 57, 74, 99}) {
        const auto atRest = tone(1, program, 64);
        require(same(atRest, tone(1, program, 64, 100, 127, 0)),
                "A GM musical patch has pitch vibrato at rest");
        require(!same(atRest, tone(1, program, 64, 100, 127, 127)),
                "The GM mod wheel did not add pitch vibrato");
        require(same(atRest, tone(1, program, 64, 100, 127, 127, true)),
                "Reset All Controllers left the GM mod wheel active");
    }
    struct EnvelopeCheck { int program, note, attackMs, releaseMs; };
    constexpr EnvelopeCheck shortNotes[] {
        {5, 64, 9, 130}, {6, 64, 8, 125}, {7, 64, 5, 60}, {9, 72, 7, 170},
        {13, 72, 5, 85}, {14, 72, 4, 65}, {17, 64, 9, 85}, {18, 64, 7, 75},
        {19, 64, 8, 87}, {25, 64, 9, 100}, {26, 64, 7, 110}, {29, 64, 5, 58},
        {33, 45, 15, 85}, {34, 45, 14, 85}, {35, 45, 12, 80}, {37, 45, 10, 75},
        {72, 64, 12, 42}, {74, 76, 15, 60}, {76, 67, 15, 33}, {77, 67, 18, 34},
        {122, 64, 22, 37}
    };
    for (const auto& check : shortNotes) {
        const auto audio = tone(1, check.program, check.note);
        const int onset = renderRate * check.attackMs / 1000;
        const int tail = noteOffFrame + renderRate * check.releaseMs / 1000;
        require(audio.getMagnitude(0, onset) > .45f * audio.getMagnitude(0, noteOffFrame),
                "A struck, plucked or electric organ patch speaks too slowly");
        require(audio.getMagnitude(tail, frames - tail) < .000001f,
                "A struck, plucked or electric organ patch releases too slowly");
    }
    const auto pad = tone(1, 90, 60);
    require(pad.getMagnitude(0, renderRate / 100) < .15f * pad.getMagnitude(0, noteOffFrame),
            "The Warm Pad lost its slow attack");
    require(pad.getMagnitude(noteOffFrame + renderRate / 4, renderRate / 20) > .001f,
            "The Warm Pad lost its release tail");

    constexpr int heldFrames = renderRate * 2;
    instrument.prepareToPlay(renderRate, heldFrames);
    MidiBuffer sustainedFlute;
    sustainedFlute.addEvent(MidiMessage::programChange(1, 73), 0);
    sustainedFlute.addEvent(MidiMessage::noteOn(1, 76, static_cast<uint8>(105)), 0);
    AudioBuffer<float> steady(2, heldFrames);
    instrument.processBlock(steady, sustainedFlute);
    const auto early = steady.getRMSLevel(0, renderRate / 5, renderRate / 5);
    const auto late = steady.getRMSLevel(0, 8 * renderRate / 5, renderRate / 5);
    require(early > .01f && late > .97f * early, "A held GM Flute note fades before note-off");
}

void validateVoicings() {
    const auto classic = Rates(renderRate, singKeys);
    const auto disabled = Rates(renderRate, patch(singKeys,
        {{voicing, static_cast<float>(VoicingKind::metalBar)}, {voicingAmount, 0}}));
    Voice dry, bypass;
    dry.start(0, 60, 1.f);
    bypass.start(0, 60, 1.f);
    dry.tune(classic, 0);
    bypass.tune(disabled, 0);
    for (int i = 0; i < 2048; ++i)
        require(dry.next(classic) == bypass.next(disabled), "Zero voicing amount altered the Classic tone");

    for (const int program : {10, 12, 13, 14, 15, 116}) {
        const Rates rates(renderRate, gmPrograms[static_cast<size_t>(program - 1)].values);
        Voice mallet;
        mallet.start(0, 72, .8f);
        mallet.tune(rates, 0);
        float strike = 0, later = 0;
        for (int i = 0; i < renderRate / 8; ++i) {
            const auto value = std::abs(mallet.next(rates));
            if (i < renderRate / 250) strike = std::max(strike, value);
            else later = std::max(later, value);
        }
        require(strike > .004f && strike > .6f * later, "A struck GM instrument lost its immediate attack");
    }
}

void validateEffects(juce::AudioProcessor& instrument) {
    using namespace juce;
    constexpr int frames = renderRate / 2;
    const auto capture = [&](int controller, int value, int targetChannel, bool drums,
                             bool generalMidi = true, bool acrossBlocks = false) {
        instrument.setCurrentProgram(0);
        parameter(instrument, "gmMode").setValueNotifyingHost(generalMidi ? 1.f : 0.f);
        instrument.prepareToPlay(renderRate, blockSize);
        const int noteChannel = drums ? 10 : 1;
        const auto fillMidi = [&](MidiBuffer& midi) {
            if (drums) midi.addEvent(MidiMessage::programChange(noteChannel, 0), 0);
            midi.addEvent(MidiMessage::controllerEvent(targetChannel, controller, value), 0);
            midi.addEvent(MidiMessage::noteOn(noteChannel, drums ? 38 : 64, static_cast<uint8>(108)), 0);
            midi.addEvent(MidiMessage::noteOff(noteChannel, drums ? 38 : 64), renderRate / 16);
        };
        AudioBuffer<float> audio(2, frames);
        MidiBuffer score;
        fillMidi(score);
        if (!acrossBlocks) {
            instrument.processBlock(audio, score);
        } else {
            for (int offset = 0; offset < frames; offset += blockSize) {
                const auto count = std::min(blockSize, frames - offset);
                AudioBuffer<float> block(audio.getArrayOfWritePointers(), 2, offset, count);
                MidiBuffer midi;
                midi.addEvents(score, offset, count, -offset);
                instrument.processBlock(block, midi);
            }
        }
        return audio;
    };
    const auto difference = [](const AudioBuffer<float>& wet, const AudioBuffer<float>& dry) {
        float peak = 0;
        for (int channel = 0; channel < wet.getNumChannels(); ++channel) {
            const auto* w = wet.getReadPointer(channel);
            const auto* d = dry.getReadPointer(channel);
            for (int n = 0; n < wet.getNumSamples(); ++n)
                peak = std::max(peak, std::abs(w[n] - d[n]));
        }
        return peak;
    };
    const auto dry = capture(91, 0, 1, false);
    const auto room = capture(91, 127, 1, false);
    const auto widened = capture(93, 127, 1, false);
    require(difference(room, dry) > .002f, "MIDI CC91 did not add audible reverb");
    require(difference(widened, dry) > .002f, "MIDI CC93 did not add audible chorus");
    require(room.getRMSLevel(0, renderRate / 5, renderRate / 10) > .0005f
            && dry.getRMSLevel(0, renderRate / 5, renderRate / 10) == 0.f,
            "Reverb stopped when the dry note ended");
    require(difference(room, capture(91, 32, 1, false)) > .001f
            && difference(widened, capture(93, 32, 1, false)) > .001f,
            "MIDI effect sends did not change level");
    require(difference(dry, capture(91, 127, 2, false)) == 0.f
            && difference(dry, capture(93, 127, 2, false)) == 0.f,
            "A MIDI effect send changed a different channel");
    require(difference(capture(91, 127, 10, true), capture(91, 0, 10, true)) > .002f,
            "Channel 10 did not send percussion to the reverb");
    require(difference(room, capture(91, 127, 1, false, true, true)) < .00002f
            && difference(widened, capture(93, 127, 1, false, true, true)) < .00002f,
            "The send or its tail moved with host block boundaries");

    const auto drySingle = capture(91, 0, 1, false, false);
    const auto wetSingle = capture(91, 75, 1, false, false);
    require(difference(wetSingle, drySingle) > .002f, "Single-instrument CC91 did not reach the reverb");
    MemoryBlock saved;
    instrument.getStateInformation(saved);
    std::unique_ptr<AudioProcessor> recovered(createPluginFilter());
    recovered->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    require(std::abs(parameter(*recovered, "reverbSend").getValue() - .59f) < .001f,
            "The single-instrument reverb send did not recall");
}

void validateKitRecall(juce::AudioProcessor& instrument) {
    using namespace juce;
    instrument.setCurrentProgram(6);
    MemoryBlock saved;
    instrument.getStateInformation(saved);
    auto xml = AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    require(xml != nullptr, "Cannot inspect the kit state");
    DrumKit custom {};
    custom[25] = {49, 83, -4, 70, 113, -40, 2};
    xml->setAttribute("drumKit", JSON::toString(writeKit(custom), true));
    AudioProcessor::copyXmlToBinary(*xml, saved);
    instrument.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    instrument.prepareToPlay(renderRate, 4096);
    AudioBuffer<float> audio(2, 4096);
    MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1, 36, static_cast<uint8>(127)), 0);
    instrument.processBlock(audio, midi);
    require(audio.getMagnitude(0, 4096) == 0, "An empty pad retained its factory drum");
    midi.addEvent(MidiMessage::noteOn(1, 25, static_cast<uint8>(127)), 0);
    instrument.processBlock(audio, midi);
    require(audio.getMagnitude(0, 4096) > .003f, "A custom pad on a non-GM note was silent");
    require(audio.getMagnitude(0, 0, 4096) > audio.getMagnitude(1, 0, 4096), "Saved pad pan did not take effect");

    xml->removeAttribute("drumKit");
    xml->removeAttribute("gmPrograms");
    for (size_t i = gmMode; i < definitions.size(); ++i) {
        for (auto* child = xml->getFirstChildElement(); child != nullptr; child = child->getNextElement()) {
            if (child->getStringAttribute("id") != definitions[i].id) continue;
            xml->removeChildElement(child, true);
            break;
        }
    }
    parameter(instrument, "gmMode").setValueNotifyingHost(1.f);
    AudioProcessor::copyXmlToBinary(*xml, saved);
    instrument.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    require(parameter(instrument, "gmMode").getValue() == 0, "An older project recalled into GM mode");
    instrument.prepareToPlay(renderRate, 4096);
    midi.addEvent(MidiMessage::noteOn(1, 36, static_cast<uint8>(127)), 0);
    instrument.processBlock(audio, midi);
    require(audio.getMagnitude(0, 4096) > .003f, "An older project did not restore the original drum map");
}

void validateDrumMap(juce::AudioProcessor& instrument) {
    using namespace juce;
    constexpr int frames = renderRate / 5;
    for (int kit = 6; kit <= 9; ++kit) {
        instrument.setCurrentProgram(kit);
        std::set<uint64_t> waveforms;
        for (int note = firstGmDrum; note < firstGmDrum + static_cast<int>(gmDrums.size()); ++note) {
            instrument.prepareToPlay(renderRate, frames);
            AudioBuffer<float> buffer(2, frames);
            MidiBuffer midi;
            midi.addEvent(MidiMessage::noteOn(10, note, static_cast<uint8>(120)), 0);
            instrument.processBlock(buffer, midi);
            if (buffer.getMagnitude(0, frames) <= .002f) {
                std::cerr << "Silent kit " << kit << " note " << note << '\n';
                std::exit(1);
            }
            uint64_t fingerprint = 14695981039346656037ull;
            const auto* samples = buffer.getReadPointer(0);
            for (int i = 0; i < frames; ++i) {
                uint32_t sample = 0;
                std::memcpy(&sample, samples + i, sizeof(sample));
                fingerprint = (fingerprint ^ sample) * 1099511628211ull;
            }
            waveforms.insert(fingerprint);
        }
        require(waveforms.size() == gmDrums.size(), "A GM kit has duplicate sounds");
    }
    instrument.setCurrentProgram(6);
    const auto hatTail = [&](int chokeNote) {
        instrument.prepareToPlay(renderRate, renderRate);
        AudioBuffer<float> buffer(2, renderRate);
        MidiBuffer midi;
        midi.addEvent(MidiMessage::noteOn(10, 46, static_cast<uint8>(127)), 0);
        if (chokeNote != 0) midi.addEvent(MidiMessage::noteOn(10, chokeNote, static_cast<uint8>(127)), renderRate / 10);
        instrument.processBlock(buffer, midi);
        return buffer.getMagnitude(renderRate / 3, renderRate / 2);
    };
    require(hatTail(0) > .0005f && hatTail(42) == 0 && hatTail(44) == 0, "Open hat choke did not follow the kit");
}

void measure(juce::AudioProcessor& instrument) {
    using namespace juce;
    using Clock = std::chrono::steady_clock;
    instrument.setCurrentProgram(5);
    auto& sustained = parameter(instrument, "decay");
    sustained.setValueNotifyingHost(sustained.convertTo0to1(0));
    instrument.prepareToPlay(renderRate, blockSize);
    MidiBuffer midi;
    AudioBuffer<float> buffer(2, blockSize);
    for (int note = 36; note < 68; ++note)
        midi.addEvent(MidiMessage::noteOn(1, note, static_cast<uint8>(100)), 0);
    constexpr int blocks = 480;
    const auto start = Clock::now();
    double slowest = 0;
    for (int i = 0; i < blocks; ++i) {
        const auto before = Clock::now();
        instrument.processBlock(buffer, midi);
        slowest = std::max(slowest, std::chrono::duration<double>(Clock::now() - before).count());
    }
    require(buffer.getMagnitude(0, blockSize) > .01f, "Polyphony benchmark lost the sustained notes");
    const double elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    constexpr double audioSeconds = static_cast<double>(blocks * blockSize) / renderRate;
    std::cout << "32 sustained voices, 48 kHz stereo, 512 frames: " << elapsed
        << " s for " << audioSeconds << " s audio (" << 100 * elapsed / audioSeconds
        << "% of real-time budget), max block " << 1000 * slowest << " ms\n";
}

void renderScore(const juce::File& destination) {
    constexpr double beatSeconds = 60.0 / 96.0;
    constexpr double lead = .45;
    constexpr int totalFrames = static_cast<int>((lead + beatSeconds * 16 + .38) * renderRate);
    constexpr std::array<std::array<int, 5>, 4> chords {{
        {{36, 60, 64, 67, 72}}, {{43, 59, 62, 67, 71}}, {{41, 57, 60, 65, 69}}, {{36, 55, 60, 64, 67}}
    }};
    constexpr std::array arpeggio {1, 3, 2, 4, 3, 2, 1, 3};
    std::vector<float> mix(totalFrames);
    const auto add = [&](size_t role, double beat, int note, double length) {
        const int first = static_cast<int>((lead + beatSeconds * beat) * renderRate);
        const int frames = static_cast<int>(length * renderRate);
        const Rates rates(renderRate, programs[role].values);
        const int gate = frames - static_cast<int>(std::ceil(1.0 / rates.releaseStep));
        Voice voice;
        voice.start(0, note, 1.f);
        voice.tune(rates, 0);
        for (int i = 0; i < frames && first + i < totalFrames; ++i) {
            voice.releasing = i >= gate;
            mix[static_cast<size_t>(first + i)] += voice.next(rates);
        }
    };
    for (size_t bar = 0; bar < chords.size(); ++bar) {
        const double firstBeat = 4.0 * static_cast<double>(bar);
        for (size_t i = 0; i < arpeggio.size(); ++i)
            add(0, firstBeat + .5 * static_cast<double>(i), chords[bar][arpeggio[i]] + 12, .87);
        for (double beat : {0., 2.}) add(2, firstBeat + beat, chords[bar][0], 1.14);
        for (double beat : {0., 1.5, 3.})
            for (size_t note = 1; note < chords[bar].size(); ++note)
                add(1, firstBeat + beat, chords[bar][note], .9);
    }
    require(!destination.exists(), "Pick a new listening-render destination");
    juce::FileOutputStream wav(destination);
    require(wav.openedOk(), "Cannot write listening render");
    constexpr int dataBytes = totalFrames * 2 * 2;
    wav.write("RIFF", 4);
    wav.writeInt(36 + dataBytes);
    wav.write("WAVEfmt ", 8);
    wav.writeInt(16);
    wav.writeShort(1);
    wav.writeShort(2);
    wav.writeInt(renderRate);
    wav.writeInt(renderRate * 4);
    wav.writeShort(4);
    wav.writeShort(16);
    wav.write("data", 4);
    wav.writeInt(dataBytes);
    for (int i = 0; i < totalFrames; ++i) {
        const double fade = std::min(1.0, (totalFrames - 1 - i) / (.48 * renderRate));
        const auto sample = static_cast<short>(std::lround(32767 * std::clamp(fade * mix[static_cast<size_t>(i)], -1., 1.)));
        wav.writeShort(sample);
        wav.writeShort(sample);
    }
    wav.flush();
    require(wav.getStatus().wasOk(), "Listening render write failed");
}

void renderDrums(juce::AudioProcessor& instrument, const juce::File& destination) {
    using namespace juce;
    constexpr double beatSeconds = 60.0 / 96.0;
    constexpr double lead = .45;
    constexpr int totalFrames = static_cast<int>((lead + beatSeconds * 16 + .38) * renderRate);
    instrument.setCurrentProgram(6);
    instrument.prepareToPlay(renderRate, totalFrames);
    MidiBuffer midi;
    const auto hit = [&](int note, int eighth) {
        const int frame = static_cast<int>((lead + beatSeconds * eighth / 2.0) * renderRate);
        midi.addEvent(MidiMessage::noteOn(1, note, static_cast<uint8>(127)), frame);
    };
    for (int eighth = 0; eighth < 32; ++eighth) {
        hit(42, eighth);
        if (eighth % 4 == 0) hit(36, eighth);
        if (eighth % 4 == 2) hit(38, eighth);
    }
    AudioBuffer<float> buffer(2, totalFrames);
    instrument.processBlock(buffer, midi);
    require(!destination.exists(), "Pick a new drum-render destination");
    std::unique_ptr<OutputStream> stream = destination.createOutputStream();
    WavAudioFormat format;
    auto writer = format.createWriterFor(stream, AudioFormatWriterOptions().withSampleRate(renderRate)
        .withNumChannels(2).withBitsPerSample(16));
    require(writer != nullptr && writer->writeFromAudioSampleBuffer(buffer, 0, totalFrames), "Drum render failed");
}

void renderKitAudition(juce::AudioProcessor& instrument, const juce::File& destination) {
    using namespace juce;
    constexpr double beat = 60.0 / 106.0;
    constexpr double kitSeconds = beat * 8 + 1.35;
    constexpr int kitFrames = static_cast<int>(kitSeconds * renderRate);
    AudioBuffer<float> listening(2, kitFrames * 4);
    for (int kit = 0; kit < 4; ++kit) {
        instrument.setCurrentProgram(6 + kit);
        instrument.prepareToPlay(renderRate, kitFrames);
        AudioBuffer<float> buffer(2, kitFrames);
        MidiBuffer midi;
        const auto hit = [&](int note, double when, uint8 velocity) {
            midi.addEvent(MidiMessage::noteOn(10, note, velocity), static_cast<int>((.20 + when * beat) * renderRate));
        };
        hit(49, 0, 99);
        for (double time : {0., 1.5, 2.5, 4., 5.5, 6.25}) hit(36, time, 111);
        for (double time : {1., 3., 5.}) hit(38, time, 102);
        for (int eighth = 0; eighth < 12; ++eighth)
            hit(eighth == 3 || eighth == 7 ? 46 : 42, .5 * eighth, eighth % 2 ? 70 : 89);
        hit(44, 5.75, 80);
        hit(56, 2.75, 76);
        hit(69, 3.75, 85);
        constexpr std::array fill {50, 48, 47, 45, 43, 41};
        for (size_t i = 0; i < fill.size(); ++i) hit(fill[i], 6. + .25 * i, 106);
        hit(36, 7.5, 120);
        hit(57, 7.5, 105);
        hit(81, 7.75, 83);
        instrument.processBlock(buffer, midi);
        for (int channel = 0; channel < 2; ++channel) {
            buffer.applyGainRamp(channel, kitFrames - renderRate / 3, renderRate / 3, .7f, 0.f);
            buffer.applyGain(channel, 0, kitFrames - renderRate / 3, .7f);
            listening.copyFrom(channel, kitFrames * kit, buffer, channel, 0, kitFrames);
        }
    }
    require(!destination.exists(), "Pick a new kit-audition destination");
    std::unique_ptr<OutputStream> stream = destination.createOutputStream();
    WavAudioFormat format;
    auto writer = format.createWriterFor(stream, AudioFormatWriterOptions().withSampleRate(renderRate)
        .withNumChannels(2).withBitsPerSample(16));
    require(writer != nullptr && writer->writeFromAudioSampleBuffer(listening, 0, listening.getNumSamples()),
        "Kit audition failed");
}
}

int main(int argc, char** argv) {
    for (int sampleRate : {24000, 48000}) {
        referenceTone(sampleRate, 79, 0);
        referenceTone(sampleRate, 64, 1);
        referenceTone(sampleRate, 36, 2);
    }
    juce::ScopedJuceInitialiser_GUI initialise;
    std::unique_ptr<juce::AudioProcessor> instrument(createPluginFilter());
    validateHost(*instrument);
    validatePerformance(*instrument);
    validateDrumMap(*instrument);
    validateGm(*instrument);
    validateFactoryBank();
    validateGmDynamics(*instrument);
    validateVoicings();
    validateEffects(*instrument);
    validateKitRecall(*instrument);
    measure(*instrument);
    if (argc >= 2) renderScore(juce::File(juce::String::fromUTF8(argv[1])));
    if (argc >= 3) renderDrums(*instrument, juce::File(juce::String::fromUTF8(argv[2])));
    if (argc >= 4) renderKitAudition(*instrument, juce::File(juce::String::fromUTF8(argv[3])));
    std::cout << "Reference tones, state recall, custom pads, all GM programs and kits, and MIDI routing passed\n";
}
