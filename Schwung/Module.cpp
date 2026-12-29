#include "../Source/ControlPages.h"
#include "../Source/Engine.h"
#include "plugin_api_v1.h"
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string_view>

namespace {
using namespace harmonicthread;
using juce::String;
using juce::var;
using JsonArray = juce::Array<var>;
constexpr int maxMidiEvents = 256;
constexpr int maxStateBytes = 16 * 1024;
constexpr std::array gmFamilies {"Piano", "Chromatic percussion", "Organ", "Guitar", "Bass", "Strings",
    "Ensemble", "Brass", "Reed", "Pipe", "Synth lead", "Synth pad", "Synth effects", "Ethnic", "Percussive", "Sound effects"};

int integer(std::string_view text, int fallback = -1) {
    int result = 0;
    const auto end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, result);
    return parsed.ec == std::errc{} && parsed.ptr == end ? result : fallback;
}

float number(const char* text) {
    char* end = nullptr;
    const auto result = std::strtof(text, &end);
    return end != text && *end == '\0' ? result : std::numeric_limits<float>::quiet_NaN();
}

int write(char* output, int capacity, const String& value) {
    const auto bytes = value.getNumBytesAsUTF8();
    if (capacity <= 0 || bytes >= static_cast<size_t>(capacity)) return -1;
    std::memcpy(output, value.toRawUTF8(), bytes + 1);
    return static_cast<int>(bytes);
}

String controlText(size_t index, float value) {
    const int option = juce::roundToInt(value);
    if (index == mode) return option ? "Drum kit" : "Synth";
    if (index == gmMode) return option ? "On" : "Off";
    if (index == voicing) return voicings[static_cast<size_t>(option)].name;
    if (index >= modDestination && index <= pressureDestination) return destinationNames[static_cast<size_t>(option)];
    if (index == wheelTarget) {
        constexpr std::array names {"Off", "Vibrato depth", "Vibrato rate"};
        return names[static_cast<size_t>(option)];
    }
    const auto& control = definitions[index];
    const String unit = control.unit;
    return (value < 0 ? "minus " : String()) + String(std::abs(value), control.decimals)
        + " " + (unit == "%" ? "percent" : unit == "/s" ? "per second" : unit);
}

String partText(bool rhythm, int selection) {
    if (isFactoryPart(selection)) return "Factory, " + String(factoryProgram(selection - midiProgramCount).name);
    if (rhythm) return "GM kit, " + String(gmKits[gmKitIndex(selection)].program.name);
    return "GM, " + String(gmPrograms[static_cast<size_t>(selection)].name);
}

String pageJson(size_t page) {
    JsonArray knobs;
    for (const auto index : controlPages[page].knobs) {
        if (index == unusedKnob) continue;
        const auto& control = definitions[index];
        knobs.add(var(JsonArray{control.id, control.title, control.help}));
    }
    return juce::JSON::toString(var(knobs), true);
}

struct Instance {
    Instance() {
        for (size_t i = 0; i < values.size(); ++i) engine.bindControl(i, values[i]);
        midi.ensureSize(8192);
        select(0);
        engine.prepare(MOVE_SAMPLE_RATE);
    }

    void apply(const Settings& settings) {
        for (size_t i = 0; i < values.size(); ++i) values[i].store(settings[i]);
        engine.clearMidiEdits();
    }

    void select(int index) {
        if (!juce::isPositiveAndBelow(index, static_cast<int>(hostProgramCount))) return;
        apply(hostProgram(static_cast<size_t>(index)).values);
        engine.setRhythmMask(Engine::defaultRhythm);
        engine.replaceKit(hostProgramKit(static_cast<size_t>(index)));
        preset = index;
    }

    void restore(const char* text) {
        if (std::strlen(text) >= maxStateBytes) return;
        const auto document = juce::JSON::parse(String::fromUTF8(text));
        DrumKit kit;
        GmSelection parts;
        const auto settings = parsePortablePresetDocument(document, &kit, &parts);
        if (!settings) return;
        apply(*settings);
        engine.replaceKit(kit);
        for (size_t ch = 0; ch < parts.size(); ++ch) engine.setGmProgram(ch, parts[ch]);
        const auto index = document.getProperty("preset", 0);
        preset = index.isInt() && juce::isPositiveAndBelow(static_cast<int>(index), static_cast<int>(hostProgramCount))
            ? static_cast<int>(index) : 0;
        engine.reset();
        const auto mask = document.getProperty("rhythmParts", static_cast<int>(Engine::defaultRhythm));
        engine.setRhythmMask(mask.isInt() ? static_cast<unsigned>(static_cast<int>(mask)) : Engine::defaultRhythm);
    }

    String capture() const {
        const auto kit = engine.copyKit();
        GmSelection parts;
        for (size_t ch = 0; ch < parts.size(); ++ch) parts[ch] = engine.getGmProgram(ch);
        auto document = portablePresetDocument(engine.readSettings(), &kit, &parts);
        document.getDynamicObject()->setProperty("preset", preset);
        document.getDynamicObject()->setProperty("rhythmParts", static_cast<int>(engine.rhythmMask()));
        return juce::JSON::toString(document, true);
    }

    Engine engine;
    std::array<std::atomic<float>, controlCount> values {};
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buffer {2, MOVE_FRAMES_PER_BLOCK};
    int preset = 0, midiEvents = 0;
    bool panic = false;
};

int controlIndex(std::string_view key) {
    for (size_t i = 0; i < definitions.size(); ++i)
        if (key == definitions[i].id) return static_cast<int>(i);
    return -1;
}

struct PadKey {
    int note = -1, field = -1;
    bool valid() const {
        return juce::isPositiveAndBelow(note, 128) && field >= 0 && field <= static_cast<int>(padControls.size());
    }
};

PadKey parsePad(std::string_view key) {
    const auto separator = key.find(':');
    if (separator == std::string_view::npos) return {};
    return {integer(key.substr(0, separator)), integer(key.substr(separator + 1))};
}

void setParam(void* context, const char* rawKey, const char* text) {
    auto& instance = *static_cast<Instance*>(context);
    std::string_view key(rawKey);
    if (key == "preset") { instance.select(integer(text)); return; }
    if (key == "state") { instance.restore(text); return; }
    if (key == "panic") { instance.panic = true; return; }
    int direction = 0;
    const bool fine = key.substr(0, 5) == "fine:";
    if (fine || key.substr(0, 5) == "step:") {
        direction = std::clamp(integer(text, 0), -64, 64);
        if (direction == 0) return;
        key.remove_prefix(5);
    }
    if (key.substr(0, 5) == "part:") {
        const int channel = integer(key.substr(5));
        if (!juce::isPositiveAndBelow(channel, 16)) return;
        const int selection = direction ? std::clamp(instance.engine.getGmProgram(channel) + direction, 0, 2 * midiProgramCount - 1)
                                        : integer(text);
        if (juce::isPositiveAndBelow(selection, 2 * midiProgramCount)) instance.engine.setGmProgram(channel, selection);
        return;
    }
    if (key.substr(0, 4) == "pad:") {
        const auto address = parsePad(key.substr(4));
        if (!address.valid()) return;
        auto pad = instance.engine.getPad(address.note);
        if (address.field == 0) {
            const int previous = pad.source < 0 ? 0 : pad.source - firstGmDrum + 1;
            const int choice = direction ? previous + direction : integer(text, previous);
            pad.source = std::clamp(choice, 0, static_cast<int>(gmDrums.size())) + firstGmDrum - 1;
            if (pad.source < firstGmDrum) pad.source = -1;
        } else {
            const auto& control = padControls[static_cast<size_t>(address.field - 1)];
            const int previous = pad.*control.member;
            const int value = direction ? previous + direction : integer(text, previous);
            pad.*control.member = std::clamp(value, control.minimum, control.maximum);
        }
        instance.engine.setPad(address.note, pad);
        return;
    }
    const int index = controlIndex(key);
    if (index < 0) return;
    const auto& control = definitions[index];
    float value = number(text);
    if (direction) {
        const float previous = instance.engine.readSettings()[index];
        if (index == cutoff && !fine) value = previous * std::exp2(direction / 18.f);
        else {
            const auto multiplier = fine || control.step >= 1 ? 1.f
                : std::max(1.f, std::round((control.maximum - control.minimum) / (128 * control.step)));
            value = previous + direction * control.step * multiplier;
        }
    }
    if (!std::isfinite(value)) return;
    const juce::NormalisableRange<float> range(control.minimum, control.maximum, control.step);
    instance.values[index].store(range.snapToLegalValue(value));
    instance.engine.discardMidiEdit(index);
}

String presetBank(int bank, int group) {
    JsonArray entries;
    const int limit = bank == 2 ? static_cast<int>(gmKits.size()) : midiProgramCount;
    for (int i = group * 8; i < std::min(limit, (group + 1) * 8); ++i) {
        const auto index = bank == 0 ? hostFactoryIndex(i) : bank == 1 ? programs.size() + i
                                                                       : programs.size() + gmPrograms.size() + i;
        entries.add(var(JsonArray{static_cast<int>(index), hostProgram(index).name}));
    }
    return juce::JSON::toString(var(entries), true);
}

int getParam(void* context, const char* rawKey, char* output, int length) {
    const auto& instance = *static_cast<Instance*>(context);
    std::string_view key(rawKey);
    if (key == "state") return write(output, length, instance.capture());
    if (key == "preset") return write(output, length, String(instance.preset));
    if (key == "preset_count") return write(output, length, String(static_cast<int>(hostProgramCount)));
    if (key == "preset_name") return write(output, length, hostProgram(instance.preset).name);
    if (key.substr(0, 12) == "preset_name:") {
        const int index = integer(key.substr(12));
        return juce::isPositiveAndBelow(index, static_cast<int>(hostProgramCount)) ? write(output, length, hostProgram(index).name) : -1;
    }
    if (key == "page_names") {
        JsonArray names;
        for (const auto& page : controlPages) names.add(page.name);
        return write(output, length, juce::JSON::toString(var(names), true));
    }
    if (key.substr(0, 5) == "page:") {
        const int page = integer(key.substr(5));
        return juce::isPositiveAndBelow(page, static_cast<int>(controlPages.size())) ? write(output, length, pageJson(page)) : -1;
    }
    if (key == "gm_families") {
        JsonArray names;
        for (const auto* name : gmFamilies) names.add(name);
        return write(output, length, juce::JSON::toString(var(names), true));
    }
    if (key.substr(0, 5) == "bank:") {
        const auto address = key.substr(5);
        const auto separator = address.find(':');
        if (separator == std::string_view::npos) return -1;
        const int bank = integer(address.substr(0, separator)), group = integer(address.substr(separator + 1));
        return juce::isPositiveAndBelow(bank, 3) && juce::isPositiveAndBelow(group, 16)
            ? write(output, length, presetBank(bank, group)) : -1;
    }
    if (key == "pad_names") {
        JsonArray names;
        for (const auto& drum : gmDrums) names.add(drum.name);
        return write(output, length, juce::JSON::toString(var(names), true));
    }
    const bool formatted = key.substr(0, 2) == "t:";
    if (formatted) key.remove_prefix(2);
    if (key.substr(0, 5) == "part:") {
        const auto channel = integer(key.substr(5));
        if (!juce::isPositiveAndBelow(channel, 16)) return -1;
        const int selection = instance.engine.getGmProgram(channel);
        return write(output, length, formatted ? partText(instance.engine.isRhythm(channel), selection) : String(selection));
    }
    if (key.substr(0, 4) == "pad:") {
        const auto address = parsePad(key.substr(4));
        if (!address.valid()) return -1;
        const auto pad = instance.engine.getPad(address.note);
        if (address.field == 0) {
            const int choice = pad.source < 0 ? 0 : pad.source - firstGmDrum + 1;
            return write(output, length, formatted ? (choice ? gmDrums[choice - 1].name : "Off") : String(choice));
        }
        const auto& control = padControls[address.field - 1];
        const auto value = pad.*control.member;
        if (!formatted) return write(output, length, String(value));
        const auto unit = String(control.unit) == "%" ? "percent" : control.unit;
        return write(output, length, (value < 0 ? "minus " : String()) + String(std::abs(value)) + " " + unit);
    }
    const int index = controlIndex(key);
    if (index < 0) return -1;
    const auto value = instance.engine.readSettings()[index];
    return write(output, length, formatted ? controlText(index, value) : String(value, definitions[index].decimals));
}

void receiveMidi(void* context, const uint8_t* bytes, int length, int source) {
    if (bytes == nullptr || length < 2) return;
    // Only complete, bounded system messages fit the preallocated event buffer.
    if (bytes[0] == 0xf0) {
        if (length > 16 || bytes[length - 1] != 0xf7) return;
    } else if (length > 3) return;
    // Internal capacitive messages share note numbers 0–7 with real notes on external MIDI.
    const int status = bytes[0] & 0xf0;
    if (source == MOVE_MIDI_SOURCE_INTERNAL && (status == 0x80 || status == 0x90) && bytes[1] < 8) return;
    auto& instance = *static_cast<Instance*>(context);
    if (instance.midiEvents == maxMidiEvents) { instance.panic = true; return; }
    instance.midi.addEvent(bytes, length, 0);
    ++instance.midiEvents;
}

void render(void* context, int16_t* out, int frames) {
    auto& instance = *static_cast<Instance*>(context);
    if (frames <= 0) return;
    if (instance.panic) {
        instance.engine.reset();
        instance.midi.clear();
        instance.panic = false;
    }
    instance.midiEvents = 0;
    const auto* left = instance.buffer.getReadPointer(0);
    const auto* right = instance.buffer.getReadPointer(1);
    const auto pcm = [](float sample) { return static_cast<int16_t>(std::lround(std::clamp(sample, -1.f, 1.f) * 32767.f)); };
    for (int offset = 0; offset < frames; offset += MOVE_FRAMES_PER_BLOCK) {
        const auto count = std::min(frames - offset, MOVE_FRAMES_PER_BLOCK);
        float* channels[]{instance.buffer.getWritePointer(0), instance.buffer.getWritePointer(1)};
        juce::AudioBuffer<float> block(channels, 2, count);
        instance.engine.process(block, instance.midi);
        instance.engine.flushMidiEdits([&](size_t index, float value) { instance.values[index].store(value); });
        for (int i = 0; i < count; ++i) {
            out[(offset + i) * 2] = pcm(left[i]);
            out[(offset + i) * 2 + 1] = pcm(right[i]);
        }
    }
}

plugin_api_v2_t api {
    MOVE_PLUGIN_API_VERSION_2,
    [](const char*, const char*) -> void* { try { return new Instance; } catch (...) { return nullptr; } },
    [](void* instance) { delete static_cast<Instance*>(instance); },
    receiveMidi, setParam, getParam,
    [](void*, char* output, int length) { return write(output, length, {}); },
    render
};
}

extern "C" __attribute__((visibility("default"))) plugin_api_v2_t* move_plugin_init_v2(const host_api_v1_t*) {
    return &api;
}
