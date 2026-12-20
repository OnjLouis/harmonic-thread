#pragma once

#include "Parameters.h"
#include "GmPrograms.h"

namespace harmonicthread {
inline constexpr size_t legacyProgramCount = programs.size() + gmPrograms.size() + gmKits.size();
inline constexpr int hostFactoryIndex(size_t number) {
    return static_cast<int>(number < programs.size() ? number : legacyProgramCount + number - programs.size());
}
inline constexpr bool isFactoryPart(int selection) { return selection >= midiProgramCount; }

inline constexpr size_t hostProgramCount = legacyProgramCount + extraPrograms.size();

inline DrumPad applyGmKit(DrumPad pad, const GmKit& kit, int note) {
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

inline const Program& hostProgram(size_t index) {
    if (index < programs.size()) return programs[index];
    if (index >= legacyProgramCount) return extraPrograms[index - legacyProgramCount];
    const auto gmIndex = index - programs.size();
    if (gmIndex < gmPrograms.size()) return gmPrograms[gmIndex];
    return gmKits[gmIndex - gmPrograms.size()].program;
}

inline DrumKit hostProgramKit(size_t index) {
    auto kit = standardKit;
    if (index >= programs.size() + gmPrograms.size() && index < legacyProgramCount) {
        const auto& model = gmKits[index - programs.size() - gmPrograms.size()];
        for (size_t note = 0; note < kit.size(); ++note)
            kit[note] = applyGmKit(kit[note], model, static_cast<int>(note));
    }
    return kit;
}
}
