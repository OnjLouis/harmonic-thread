#pragma once

#include "Programs.h"
#include "Effects.h"
#include <atomic>
#include <limits>

namespace harmonicthread {
class Engine {
public:
    void bindControl(size_t index, std::atomic<float>& value) noexcept { controls[index] = &value; }

    void prepare(double rate) {
        sampleRate = std::max(rate, 1.0);
        effects.prepare(sampleRate);
        reset();
    }

    void reset() {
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
        clearMidiEdits();
        nextDrum = 0;
        noiseSeed = 53;
    }

    void process(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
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

    DrumKit copyKit() const {
        const juce::SpinLock::ScopedLockType lock(kitLock);
        return editedPads;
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

    void discardMidiEdit(size_t index) noexcept {
        auto& edit = midiEdits[index];
        edit.applied.store(edit.revision.load());
    }

    void clearMidiEdits() noexcept {
        for (size_t i = 0; i < midiEdits.size(); ++i) discardMidiEdit(i);
    }

    template<typename Writer>
    void flushMidiEdits(Writer&& write) {
        for (size_t i = 0; i < midiEdits.size(); ++i) {
            auto& edit = midiEdits[i];
            const auto revision = edit.revision.load(std::memory_order_acquire);
            if (revision == edit.applied.load(std::memory_order_relaxed)) continue;
            write(i, edit.value.load(std::memory_order_relaxed));
            edit.applied.store(revision, std::memory_order_release);
        }
    }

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
}
