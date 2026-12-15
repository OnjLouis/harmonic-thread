#pragma once

#include "Tone.h"
#include <cstdint>

namespace harmonicthread {
enum class DrumSound { kick, snare, hat, skin, cymbal, strike, clap, scrape, air };
enum class DrumFamily { kicks, snares, hats, toms, cymbals, percussion };

struct DrumSpec {
    const char* name;
    DrumSound sound;
    DrumFamily family;
    double frequency, seconds, colour, pan;
};

inline constexpr int firstGmDrum = 35;
inline constexpr std::array<DrumSpec, 47> gmDrums {{
    {"Acoustic Bass Drum", DrumSound::kick, DrumFamily::kicks, 45, .24, .74, 0},
    {"Bass Drum 1", DrumSound::kick, DrumFamily::kicks, 51, .18, 1, 0},
    {"Side Stick", DrumSound::strike, DrumFamily::snares, 925, .09, .25, -.34},
    {"Acoustic Snare", DrumSound::snare, DrumFamily::snares, 0, .18, 1, -.32},
    {"Hand Clap", DrumSound::clap, DrumFamily::snares, 0, .28, .46, -.15},
    {"Electric Snare", DrumSound::snare, DrumFamily::snares, 178, .125, .65, -.27},
    {"Low Floor Tom", DrumSound::skin, DrumFamily::toms, 73, .71, .19, .65},
    {"Closed Hi-Hat", DrumSound::hat, DrumFamily::hats, 0, .18, 1, .60},
    {"High Floor Tom", DrumSound::skin, DrumFamily::toms, 86, .62, .23, .48},
    {"Pedal Hi-Hat", DrumSound::hat, DrumFamily::hats, 4050, .10, .62, .58},
    {"Low Tom", DrumSound::skin, DrumFamily::toms, 99, .53, .28, .26},
    {"Open Hi-Hat", DrumSound::hat, DrumFamily::hats, 4680, .86, .84, .57},
    {"Low-Mid Tom", DrumSound::skin, DrumFamily::toms, 113, .49, .33, -.03},
    {"High-Mid Tom", DrumSound::skin, DrumFamily::toms, 133, .43, .36, -.29},
    {"Crash Cymbal 1", DrumSound::cymbal, DrumFamily::cymbals, 1023, 1.68, .82, -.62},
    {"High Tom", DrumSound::skin, DrumFamily::toms, 156, .38, .42, -.53},
    {"Ride Cymbal 1", DrumSound::cymbal, DrumFamily::cymbals, 1260, 1.19, .47, .64},
    {"Chinese Cymbal", DrumSound::cymbal, DrumFamily::cymbals, 789, 1.28, .94, -.75},
    {"Ride Bell", DrumSound::strike, DrumFamily::cymbals, 1980, .88, .95, .66},
    {"Tambourine", DrumSound::cymbal, DrumFamily::percussion, 1730, .32, .73, -.39},
    {"Splash Cymbal", DrumSound::cymbal, DrumFamily::cymbals, 1475, .68, .88, .34},
    {"Cowbell", DrumSound::strike, DrumFamily::percussion, 674, .32, .79, .21},
    {"Crash Cymbal 2", DrumSound::cymbal, DrumFamily::cymbals, 912, 1.94, .68, .63},
    {"Vibraslap", DrumSound::scrape, DrumFamily::percussion, 37, .56, .76, -.46},
    {"Ride Cymbal 2", DrumSound::cymbal, DrumFamily::cymbals, 1383, 1.38, .42, .71},
    {"High Bongo", DrumSound::skin, DrumFamily::percussion, 338, .20, .54, -.38},
    {"Low Bongo", DrumSound::skin, DrumFamily::percussion, 248, .24, .50, .38},
    {"Mute High Conga", DrumSound::skin, DrumFamily::percussion, 232, .14, .82, -.27},
    {"Open High Conga", DrumSound::skin, DrumFamily::percussion, 206, .36, .44, -.31},
    {"Low Conga", DrumSound::skin, DrumFamily::percussion, 156, .44, .30, .33},
    {"High Timbale", DrumSound::skin, DrumFamily::percussion, 402, .30, .81, -.38},
    {"Low Timbale", DrumSound::skin, DrumFamily::percussion, 295, .35, .72, .38},
    {"High Agogo", DrumSound::strike, DrumFamily::percussion, 865, .31, .92, -.24},
    {"Low Agogo", DrumSound::strike, DrumFamily::percussion, 644, .36, .87, .32},
    {"Cabasa", DrumSound::scrape, DrumFamily::percussion, 62, .24, .45, -.28},
    {"Maracas", DrumSound::scrape, DrumFamily::percussion, 84, .19, .22, .34},
    {"Short Whistle", DrumSound::air, DrumFamily::percussion, 2065, .17, .22, -.22},
    {"Long Whistle", DrumSound::air, DrumFamily::percussion, 1855, .48, .26, .31},
    {"Short Guiro", DrumSound::scrape, DrumFamily::percussion, 42, .22, .94, -.42},
    {"Long Guiro", DrumSound::scrape, DrumFamily::percussion, 29, .53, .89, .43},
    {"Claves", DrumSound::strike, DrumFamily::percussion, 1780, .09, .24, -.27},
    {"High Wood Block", DrumSound::strike, DrumFamily::percussion, 1170, .15, .13, -.49},
    {"Low Wood Block", DrumSound::strike, DrumFamily::percussion, 834, .18, .19, .47},
    {"Mute Cuica", DrumSound::air, DrumFamily::percussion, 464, .19, .93, -.34},
    {"Open Cuica", DrumSound::air, DrumFamily::percussion, 555, .37, .81, .35},
    {"Mute Triangle", DrumSound::strike, DrumFamily::percussion, 1940, .18, .98, -.50},
    {"Open Triangle", DrumSound::strike, DrumFamily::percussion, 1940, 1.19, .98, -.50},
}};

struct DrumPad {
    int source = -1;
    int level = 100, tuning = 0, length = 100, tone = 100, pan = 0, choke = 0;
};

using DrumKit = std::array<DrumPad, 128>;

constexpr DrumKit standardDrumKit() {
    DrumKit kit {};
    for (size_t i = 0; i < gmDrums.size(); ++i) {
        const int note = firstGmDrum + static_cast<int>(i);
        kit[static_cast<size_t>(note)].source = note;
        if (note == 42 || note == 44 || note == 46) kit[static_cast<size_t>(note)].choke = 1;
        if (note == 80 || note == 81) kit[static_cast<size_t>(note)].choke = 2;
    }
    return kit;
}

inline constexpr DrumKit standardKit = standardDrumKit();

struct DrumVoice {
    bool active = false, choking = false;
    int channel = 0, note = 0;
    const DrumSpec* spec = &gmDrums.front();
    DrumPad pad;
    double age = 0, strength = 1, kickPhase = 0, chokeLevel = 1;
    std::uint32_t noiseState = 1;
    double previous = 0, current = 0, upcoming = 0;
    int noiseFrame = 0;

    void start(int key, int ch, float strike, std::uint32_t seed, const DrumPad& newPad) noexcept {
        *this = {};
        active = true;
        note = key;
        pad = newPad;
        tuningRatio = std::exp2(pad.tuning / 12.);
        spec = &gmDrums[static_cast<size_t>(pad.source - firstGmDrum)];
        channel = ch;
        strength = strike;
        noiseState = seed == 0 ? 1 : seed;
        if (spec->sound != DrumSound::kick) {
            previous = noise();
            current = noise();
            upcoming = noise();
        }
    }

    float next(const Rates& r) noexcept {
        const double time = age++ / r.sampleRate;
        double duration = spec->seconds * .0001 * r.s[drumDecay] * pad.length;
        if (pad.source == 46) duration *= .01 * r.s[openHatDecay];
        if (spec->family == DrumFamily::cymbals) duration *= .01 * r.s[cymbalDecay];
        if (choking) chokeLevel -= 1.0 / (.006 * r.sampleRate);
        if (time >= duration || chokeLevel <= 0) { active = false; return 0; }
        const double life = time / duration;
        const double smoothEnd = std::min(1., (duration - time) * 300);
        const double sample = signal(r, time, life);
        constexpr double referenceGain = 1.6706394090401866;
        const bool reference = pad.source == 36 || pad.source == 38 || pad.source == 42;
        const double tail = reference ? 1.0 : smoothEnd;
        return static_cast<float>(sample * referenceGain * strength * r.gain * level(r.s) * .01 * pad.level * chokeLevel * tail);
    }

private:
    static double partial(double hz, double t, double rate) noexcept {
        return hz < .48 * rate ? std::sin(tau * hz * t) : 0.;
    }

    double signal(const Rates& r, double t, double life) noexcept {
        const double f = spec->frequency * tuningRatio;
        const double colour = std::clamp(spec->colour * .01 * pad.tone, 0., 1.);
        if (spec->sound == DrumSound::kick) {
            const auto wave = std::sin(kickPhase - tau * 1.7 * colour * std::exp(-39 * t));
            kickPhase += tau * r.s[kickTune] * (f / 51) / r.sampleRate;
            return .10 * wave * std::exp(-3.24 * life);
        }
        const auto frame = t * 24000.0;
        while (noiseFrame < static_cast<int>(frame)) {
            previous = current;
            current = upcoming;
            upcoming = noise();
            ++noiseFrame;
        }
        const double fraction = frame - noiseFrame;
        const double white = current + fraction * (upcoming - current);
        const double bright = (current - previous) * (1 - fraction) + (upcoming - current) * fraction;
        const auto osc = [&](double hz) { return partial(hz, t, r.sampleRate); };
        const double strike = std::exp(-35 * life);
        switch (spec->sound) {
            case DrumSound::snare:
                return .026 * (.01 * pad.tone) * white * std::exp(-4.5 * life) + .021 * osc(f) * std::exp(-9 * life);
            case DrumSound::hat:
                return .012 * (bright * colour + .54 * osc(f) * (pad.source == 46 ? .65 : .26)) * std::exp(-7.92 * life);
            case DrumSound::skin: {
                const double pitch = spec->family == DrumFamily::toms ? f * std::exp2(r.s[tomTune] / 12.) : f;
                const double tBend = t + colour * .005 * (1 - std::exp(-110 * t));
                return .086 * partial(pitch, tBend, r.sampleRate) * std::exp(-6 * life)
                    + .036 * partial(1.63 * pitch, tBend, r.sampleRate) * std::exp(-12 * life)
                    + colour * (.025 * osc(f * 3.17) + .023 * white) * strike;
            }
            case DrumSound::cymbal: {
                const double ring = .46 * osc(f * 2.345) + .32 * osc(f * 3.817) + .22 * osc(f * 5.018);
                return .038 * (colour * .9 * bright * std::exp(-8 * life)
                    + (1.06 - colour) * ring * std::exp(-5 * life)) + .016 * white * strike;
            }
            case DrumSound::strike:
                return .071 * ((1 - .44 * colour) * osc(f) + .46 * osc(f * (1.43 + .15 * colour))
                    + .21 * colour * osc(f * 2.76)) * std::exp(-6.3 * life) + .019 * white * strike;
            case DrumSound::clap: {
                const auto burst = [t](double offset) { return t >= offset ? std::exp(-265 * (t - offset)) : 0.; };
                return .056 * (.7 * white + .3 * bright) * (burst(0) + .79 * burst(.012) + .58 * burst(.025)
                    + .36 * std::exp(-6 * life));
            }
            case DrumSound::scrape: {
                const double tick = .5 + .5 * osc(f * (1.13 - .23 * life));
                return .056 * (.65 * bright + .35 * white) * ((1 - colour) * .62 + colour * tick * tick) * std::exp(-5.5 * life);
            }
            case DrumSound::air: {
                const double phaseTime = t + colour * .0028 * (1 - std::exp(-40 * t))
                    + .00028 * std::sin(tau * (6 + 5 * colour) * t);
                const double body = .09 * partial(f, phaseTime, r.sampleRate) + .034 * colour * partial(2.08 * f, phaseTime, r.sampleRate);
                return (body + .015 * white) * std::min(1., t * 105) * std::exp(-4.7 * life);
            }
            case DrumSound::kick: break;
        }
        return 0.;
    }

    double level(const Settings& s) const noexcept {
        constexpr std::array knobs {kickLevel, snareLevel, hatLevel, tomLevel, cymbalLevel, percussionLevel};
        return .01 * s[knobs[static_cast<size_t>(spec->family)]];
    }

    double uniform() noexcept {
        noiseState ^= noiseState << 13;
        noiseState ^= noiseState >> 17;
        noiseState ^= noiseState << 5;
        return (noiseState + 1.0) / 4294967297.0;
    }
    double noise() noexcept {
        const double radius = std::sqrt(-2.0 * std::log(uniform()));
        return radius * std::cos(tau * uniform());
    }
    double tuningRatio = 1;
};
}
