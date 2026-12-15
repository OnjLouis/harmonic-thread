#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "Voicing.h"

namespace harmonicthread {
enum Control {
    output, attack, decay, release, velocity, second, third, fifth, fifthDetune,
    phaseDepth, phaseDecay, subLevel, harmonicDecay, spread, vibratoRate, vibratoDepth,
    wheelTarget, wheelAmount, bendRange, mode, kickLevel, snareLevel, hatLevel,
    kickTune, drumDecay, tomLevel, cymbalLevel, percussionLevel, tomTune, openHatDecay, cymbalDecay,
    gmMode, cutoff, resonance, keyTrack, velocityColour, airLevel, modDestination, cc11Destination,
    pressureDestination, reverbSend, chorusSend, voicing, voicingAmount, controlCount
};
using Settings = std::array<float, controlCount>;
inline constexpr double tau = 6.283185307179586476925;
enum Wheel { wheelOff, wheelDepth, wheelRate };
enum Mode { pitched, drums };
enum class Destination { off, vibratoDepth, vibratoRate, sub, second, third, fifth, cutoff, expression, legacy };
inline constexpr std::array destinationNames {
    "Off", "Vibrato depth", "Vibrato rate", "Sub octave", "Second harmonic", "Third harmonic", "Fifth harmonic",
    "Low-pass cutoff", "Expression", "Original wheel assignment"
};

struct Rates {
    Rates() = default;
    Rates(double rate, const Settings& settings) : sampleRate(rate), s(settings),
        attackStep(std::exp(-1000.0 / (rate * s[attack]))),
        decayStep(std::exp(-s[decay] / rate)), modulationStep(std::exp(-s[phaseDecay] / rate)),
        releaseStep(1000.0 / (rate * s[release])), gain(std::pow(10.0, s[output] / 20.0)),
        fifthRatio(5.0 * std::exp2(s[fifthDetune] / 1200.0)),
        harmonicStep(std::exp(-s[harmonicDecay] / rate)) {
        const auto model = static_cast<size_t>(s[voicing]);
        modelAmount = .01 * s[voicingAmount];
        if (model == 0 || model >= voicings.size() || modelAmount == 0) return;
        colour = &voicings[model];
        for (size_t i = 0; i < partialStep.size(); ++i)
            partialStep[i] = std::exp(-colour->partials[i].decay / rate);
        transientStep = std::exp(-colour->transientDecay / rate);
        tremoloStep = tau * colour->tremoloRate / rate;
    }

    double sampleRate = 48000;
    Settings s {};
    double attackStep = 0, decayStep = 0, modulationStep = 0, releaseStep = 0, gain = 0, fifthRatio = 5, harmonicStep = 0;
    const Voicing* colour = nullptr;
    double modelAmount = 0, transientStep = 1, tremoloStep = 0;
    std::array<double, 4> partialStep {};
};

struct Voice {
    int channel = 0, note = 0;
    bool active = false, held = false, releasing = false;
    double phase = 0, highPhase = 0, subPhase = 0, attackLeft = 1, decayGain = 1, modGain = 1, tail = 1, brightness = 1;
    double strength = 0, increment = 0, highIncrement = 0, subIncrement = 0;
    double fundamentalGain = 0, secondGain = 0, thirdGain = 0, fifthGain = 0, subGain = 0, modDepth = 0;
    double pan = 0;
    double filterA = 0, filterB = 0, filterC = 0, integrator1 = 0, integrator2 = 0, airMemory = 0;
    std::uint32_t random = 1;
    struct Partial {
        double phase = 0, step = 0, level = 0, envelope = 1;
    };
    std::array<Partial, 4> partials;
    const Voicing* selectedVoicing = nullptr;
    double transient = 1, tremoloPhase = 0;

    void start(int ch, int key, float strike) noexcept {
        *this = {};
        channel = ch;
        note = key;
        strength = strike;
        pan = (key % 12 - 5.5) / 5.5;
        random = static_cast<std::uint32_t>(key + 1 + 131 * ch);
        active = held = true;
    }

    void tune(const Rates& r, double bend) noexcept {
        const double frequency = 440.0 * std::exp2((note - 69.0 + bend) / 12.0);
        const double fraction = frequency / r.sampleRate;
        increment = tau * std::fmod(fraction, 1.0);
        highIncrement = tau * std::fmod(fraction * r.fifthRatio, 1.0);
        subIncrement = tau * std::fmod(.5 * fraction, 1.0);
        // Fade each partial before Nyquist. Reduce the phase modulation near
        // the eighth harmonic, where its upper sidebands can otherwise fold.
        const auto band = [](double f) { return std::clamp((.49 - f) / .08, 0.0, 1.0); };
        const double upper = fraction * std::exp2((r.s[vibratoDepth]
            + (r.s[wheelTarget] == wheelDepth ? r.s[wheelAmount] : 0.0)) / 1200.0);
        fundamentalGain = band(upper);
        secondGain = .01 * r.s[second] * band(2 * upper);
        thirdGain = .01 * r.s[third] * band(3 * upper);
        fifthGain = .01 * r.s[fifth] * band(r.fifthRatio * upper);
        subGain = .01 * r.s[subLevel] * band(.5 * upper);
        modDepth = r.s[phaseDepth] * band(8 * upper);
        if (r.colour != selectedVoicing) {
            selectedVoicing = r.colour;
            partials = {};
            transient = 1;
            tremoloPhase = 0;
        }
        if (r.colour != nullptr) {
            for (size_t i = 0; i < partials.size(); ++i) {
                const auto& mode = r.colour->partials[i];
                partials[i].step = tau * fraction * mode.ratio;
                partials[i].level = mode.level * band(mode.ratio * upper);
            }
        }
        filterA = 0;
        if (r.s[cutoff] > 0 && r.s[cutoff] < 20000) {
            const double hz = std::clamp(r.s[cutoff] * std::exp2(.01 * r.s[keyTrack] * (note - 60) / 12.), 30., .43 * r.sampleRate);
            const double g = std::tan(.5 * tau * hz / r.sampleRate);
            const double damping = 1.4142 - .011 * r.s[resonance];
            filterA = 1 / (1 + g * (g + damping));
            filterB = g * filterA;
            filterC = g * filterB;
        } else {
            integrator1 = integrator2 = 0;
        }
    }

    float next(const Rates& r, double pitchRatio = 1.0) noexcept {
        const double p = phase;
        const auto advance = [](double& position, double step) {
            position += step;
            while (position >= tau) position -= tau;
        };
        const double expression = 1.0 - .01 * r.s[velocity] * (1.0 - strength);
        const double colour = 1 - .01 * r.s[velocityColour] * (1 - strength);
        const double fundamental = fundamentalGain * std::sin(p);
        const double sub = subGain != 0 ? subGain * std::sin(subPhase) : 0;
        double signal = fundamental
             + brightness * colour * (secondGain * std::sin(2 * p + modDepth * std::sin(3 * p) * modGain * colour)
                 + thirdGain * std::sin(3 * p) + fifthGain * std::sin(highPhase));
        double airEdge = 0;
        if (r.s[airLevel] != 0 || (r.colour != nullptr && (r.colour->air != 0 || r.colour->transient != 0))) {
            random ^= random << 13;
            random ^= random >> 17;
            random ^= random << 5;
            const double noise = random / 2147483648.0 - 1;
            airMemory += .40 * (noise - airMemory);
            airEdge = noise - airMemory;
            signal += .014 * r.s[airLevel] * airMemory;
        }
        double tremolo = 1;
        if (const auto* model = r.colour) {
            double spectrum = 0;
            for (size_t i = 0; i < partials.size(); ++i) {
                auto& partial = partials[i];
                if (partial.level != 0) {
                    spectrum += partial.level * partial.envelope * std::sin(partial.phase);
                    advance(partial.phase, partial.step * pitchRatio);
                }
                partial.envelope *= r.partialStep[i];
            }
            const double modeled = model->fundamental * fundamental + colour * spectrum
                                 + model->air * airMemory + model->transient * transient * airEdge * strength;
            // Keep some of the original harmonics under the new voicing so their controls still edit the timbre.
            signal += r.modelAmount * (modeled - .82 * signal);
            transient *= r.transientStep;
            if (model->tremolo > 0) {
                tremolo -= .5 * r.modelAmount * model->tremolo * (1.0 - std::cos(tremoloPhase));
                advance(tremoloPhase, r.tremoloStep);
            }
        }
        signal += sub;
        if (filterA != 0) {
            // Trapezoidal state-variable low pass. The bypass keeps the original patches unchanged.
            const double input = signal - integrator2;
            const double band = filterA * integrator1 + filterB * input;
            const double low = integrator2 + filterB * integrator1 + filterC * input;
            integrator1 = 2 * band - integrator1;
            integrator2 = 2 * low - integrator2;
            signal = low;
        }
        const double value = r.gain * expression * (1.0 - attackLeft) * decayGain * tail * signal * tremolo;
        advance(phase, increment * pitchRatio);
        advance(highPhase, highIncrement * pitchRatio);
        advance(subPhase, subIncrement * pitchRatio);
        attackLeft *= r.attackStep;
        decayGain *= r.decayStep;
        modGain *= r.modulationStep;
        brightness *= r.harmonicStep;
        if (releasing) tail -= r.releaseStep;
        if (tail <= 0 || decayGain < 1.e-7) active = false;
        return static_cast<float>(value);
    }

    double loudness() const noexcept { return decayGain * tail * strength; }
};

}
