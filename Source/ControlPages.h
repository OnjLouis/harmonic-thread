#pragma once

#include "Tone.h"

namespace harmonicthread {
struct ControlPage {
    const char* name;
    std::array<Control, 8> knobs;
};

inline constexpr auto unusedKnob = controlCount;
inline constexpr std::array controlPages {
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
}
