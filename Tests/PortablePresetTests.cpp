#include "../Source/Parameters.h"
#include "../Source/GmPrograms.h"
#include <cstdlib>
#include <iostream>

namespace {
using namespace harmonicthread;

void require(bool condition, const char* message) {
    if (condition) return;
    std::cerr << message << '\n';
    std::exit(1);
}
}
int main() {
    for (size_t number = 0; number < midiProgramCount; ++number) {
        const auto& program = factoryProgram(number);
        const auto restored = parsePortablePreset(writePortablePreset(program.values));
        require(restored.has_value(), "Factory preset cannot round-trip through the shared format");
        for (size_t i = 0; i < definitions.size(); ++i) {
            const bool same = std::abs((*restored)[i] - program.values[i]) < .0001f;
            if (!same) std::cerr << program.name << ": " << definitions[i].id << '\n';
            require(same, "Portable parameter changed value");
        }
    }
    const auto legacy = parsePortablePreset(R"({"format":"Harmonic Thread","version":1,"parameters":{"output":-20}})");
    require(legacy.has_value() && (*legacy)[output] == -20 && (*legacy)[bendRange] == 2, "Omitted default did not restore");
    require((*legacy)[voicing] == 0 && (*legacy)[voicingAmount] == 100, "A legacy preset changed voicing");
    for (const auto& program : gmPrograms) {
        const auto restored = parsePortablePreset(writePortablePreset(program.values));
        require(restored.has_value() && (*restored)[voicing] == program.values[voicing]
            && (*restored)[voicingAmount] == program.values[voicingAmount], "A GM voicing changed during portable preset recall");
    }
    require(!parsePortablePreset(R"({"format":"Harmonic Thread","version":2,"parameters":{"output":-20}})"),
        "Unsupported format version was accepted");
    require(!parsePortablePreset(R"({"format":"Harmonic Thread","version":1,"parameters":{"output":10}})"),
        "Out of range preset was accepted");
    require(!parsePortablePreset(R"({"format":"Harmonic Thread","version":1,"parameters":{"output":"-20"}})"),
        "Non-numeric preset value was accepted");
    DrumKit custom {};
    custom[25] = {49, 74, -4, 149, 93, -48, 6};
    DrumKit restoredKit;
    require(parsePortablePreset(writePortablePreset(singKit, &custom), &restoredKit).has_value()
        && restoredKit[25].source == 49 && restoredKit[25].tuning == -4 && restoredKit[25].choke == 6
        && restoredKit[36].source == -1, "Custom kit did not round-trip");
    require(parsePortablePreset(writePortablePreset(singKit), &restoredKit).has_value()
        && restoredKit[36].source == 36, "Old portable preset did not restore the standard drum map");
    GmSelection parts {}, loadedParts {};
    parts[0] = 48;
    parts[9] = 40;
    parts[15] = midiProgramCount + 127;
    require(parsePortablePreset(writePortablePreset(singKit, &custom, &parts), &restoredKit, &loadedParts).has_value()
        && loadedParts == parts && restoredKit[25].source == 49, "Portable General MIDI setup did not round-trip");
    std::cout << midiProgramCount << " portable factory presets round-tripped\n";
}
