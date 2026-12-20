#pragma once

#include "FactoryPresets.h"
#include "Drums.h"
#include <juce_core/juce_core.h>
#include <optional>

namespace harmonicthread {
struct Definition {
    const char* id;
    const char* title;
    const char* unit;
    float minimum, maximum, step;
    int decimals;
    const char* help;
};

inline constexpr std::array<Definition, controlCount> definitions {{
    {"output", "Output level", "dB", -60, 0, .01f, 2,
        "Sets the instrument's output level. Lower it when playing dense chords or stacking instances."},
    {"attack", "Attack", "ms", .1f, 800, .01f, 2,
        "Sets how quickly each note fades in. This is the time to reach approximately two thirds of full level. The Sing presets use a short fade to soften the opening click."},
    {"decay", "Decay rate", "/s", 0, 20, .1f, 1,
        "Sets how quickly held notes fade. Higher values shorten the sound. Zero keeps the note at its sustained level until release."},
    {"release", "Release", "ms", 1, 2000, .01f, 2,
        "Sets the fade-out time after a note is released. With a sustain pedal down, the fade starts when the pedal is lifted."},
    {"velocity", "Velocity response", "%", 0, 100, 1, 0,
        "Sets how much softer strikes reduce level. At zero, every strike plays at the same level. At 100 percent, level follows MIDI velocity."},
    {"second", "Second harmonic", "%", 0, 100, 1, 0,
        "Adds the octave above the fundamental. Phase modulation shapes this harmonic during the note's attack."},
    {"third", "Third harmonic", "%", 0, 100, 1, 0,
        "Adds a tone at three times the fundamental frequency. Higher settings make the sound more hollow or reedy."},
    {"fifth", "Fifth harmonic", "%", 0, 100, 1, 0,
        "Sets the level of the fifth harmonic. It is slightly detuned in the Sing presets."},
    {"fifthDetune", "Fifth detune", "cents", -30, 30, .01f, 2,
        "Tunes only the fifth harmonic in cents. Use positive or negative values for gentle movement. Zero locks it to exactly five times the fundamental."},
    {"phaseDepth", "Phase depth", "rad", 0, 3, .01f, 2,
        "Sets the initial phase modulation of the second harmonic. Higher values add harmonics to the attack. Set this to zero for ordinary additive synthesis."},
    {"phaseDecay", "Phase decay rate", "/s", 0, 30, .1f, 1,
        "Sets how quickly phase modulation fades after a note starts. At zero the modulation stays on. Higher values concentrate the colour at the start."},
    {"subLevel", "Sub octave", "%", 0, 100, 1, 0,
        "Adds a sine wave one octave below the note. Use it for bass weight or an organ registration."},
    {"harmonicDecay", "Harmonic decay rate", "/s", 0, 20, .1f, 1,
        "Makes the upper harmonics fade sooner than the fundamental. At zero they follow the same envelope as the fundamental."},
    {"spread", "Stereo spread", "%", 0, 100, 1, 0,
        "Places different pitches or drum pieces across the stereo field. The instrument remains playable on a mono track."},
    {"vibratoRate", "Vibrato rate", "Hz", .1f, 18, .05f, 2,
        "Sets the base speed of the pitch oscillation. Increase vibrato depth to hear it."},
    {"vibratoDepth", "Vibrato depth", "cents", 0, 100, 1, 0,
        "Sets the pitch oscillation above and below the note. The modulation wheel can also add depth."},
    {"wheelTarget", "Mod wheel target", "", wheelOff, wheelRate, 1, 0,
        "Select 0 for Off, 1 for Vibrato depth, or 2 for Vibrato rate. The setting responds to MIDI CC1 independently per channel."},
    {"wheelAmount", "Mod wheel amount", "%", 0, 100, 1, 0,
        "Sets the effect at the top of the modulation wheel. At 100 percent the wheel adds up to 100 cents of depth or 12 hertz of rate, depending on its target. For rate, set a nonzero vibrato depth."},
    {"bendRange", "Pitch bend range", "semitones", 0, 24, 1, 0,
        "Sets how far the pitch wheel bends up or down from centre. The default is two semitones, and zero disables bending."},
    {"mode", "Instrument mode", "", pitched, drums, 1, 0,
        "Select Synth to play pitched sounds or Drum kit to play General MIDI notes 35 to 81. Notes 36, 38 and 42 are the original kick, snare and closed hat. Note 46 plays the open hat and 49 plays the first crash."},
    {"kickLevel", "Kick level", "%", 0, 150, 1, 0,
        "Sets the kick balance when Instrument mode is set to Drum kit. The Sing Kit uses 100 percent."},
    {"snareLevel", "Snare level", "%", 0, 150, 1, 0,
        "Sets the level of the noise snare when Instrument mode is set to Drum kit."},
    {"hatLevel", "Hat level", "%", 0, 150, 1, 0,
        "Sets the balance of the closed, pedal and open hi-hats in Drum kit mode."},
    {"kickTune", "Kick tune", "Hz", 28, 105, .1f, 1,
        "Sets the final pitch of the falling kick. Sing Kit settles at 51 hertz."},
    {"drumDecay", "Drum decay", "%", 30, 200, 1, 0,
        "Changes the length of all kit sounds. At 100 percent the original three hits keep their reference lengths. The sounds are one-shots."},
    {"tomLevel", "Tom level", "%", 0, 150, 1, 0,
        "Sets the balance of the six General MIDI toms in Drum kit mode."},
    {"cymbalLevel", "Cymbal level", "%", 0, 150, 1, 0,
        "Sets the balance of crashes, rides, the ride bell, splash and Chinese cymbal. Hat level is separate."},
    {"percussionLevel", "Percussion level", "%", 0, 150, 1, 0,
        "Sets the balance of the auxiliary sounds such as congas, wood blocks, shakers and triangles."},
    {"tomTune", "Tom tuning", "semitones", -12, 12, 1, 0,
        "Transposes all six toms together. Zero keeps their original tuning within the kit."},
    {"openHatDecay", "Open hat decay", "%", 30, 200, 1, 0,
        "Scales the open hi-hat tail in addition to Drum decay. The closed and pedal hats can choke the open hat."},
    {"cymbalDecay", "Cymbal decay", "%", 30, 200, 1, 0,
        "Scales the crash, ride, bell, splash and Chinese cymbal tails in addition to Drum decay."},
    {"gmMode", "General MIDI", "", 0, 1, 1, 0,
        "Turns on 16 MIDI parts. Bank 0 is General MIDI, with drums on channel 10. Bank 8192 selects factory sounds. Program Change commits the bank selection on the addressed channel."},
    {"cutoff", "Low-pass cutoff", "Hz", 40, 20000, 1, 0,
        "Sets how much high-frequency content passes through the low-pass filter. At 20,000 hertz the filter is bypassed."},
    {"resonance", "Filter resonance", "%", 0, 100, 1, 0,
        "Emphasises frequencies near the low-pass cutoff."},
    {"keyTrack", "Filter key tracking", "%", -100, 100, 1, 0,
        "Moves cutoff with MIDI note pitch around middle C. At 100 percent the cutoff rises one octave for each octave played."},
    {"velocityColour", "Velocity colour", "%", 0, 100, 1, 0,
        "Makes softer notes use less phase modulation and fewer overtones. Velocity response controls loudness separately."},
    {"air", "Air and noise", "%", 0, 100, 1, 0,
        "Mixes filtered noise into the voice for breath, bow texture and sound effects."},
    {"modDestination", "Mod wheel destination", "", 0, 9, 1, 0,
        "Select what MIDI CC1 moves. General MIDI defaults to Vibrato depth. Original wheel assignment keeps the setting from older presets."},
    {"cc11Destination", "CC11 destination", "", 0, 8, 1, 0,
        "Routes the expression pedal to a control. Expression uses the standard MIDI CC11 volume multiplier."},
    {"pressureDestination", "Aftertouch destination", "", 0, 8, 1, 0,
        "Routes aftertouch to a control. Channel and polyphonic pressure both move the selected destination for that MIDI channel."},
    {"reverbSend", "Reverb send", "%", 0, 100, 1, 0,
        "Adds a room tail to the current sound. Zero is dry. MIDI CC91 moves this control in single-instrument mode and sets the addressed channel's send in General MIDI mode."},
    {"chorusSend", "Chorus send", "%", 0, 100, 1, 0,
        "Blends in a moving, stereo copy of the current sound. Zero is dry. MIDI CC93 moves this control in single-instrument mode and sets the addressed channel's send in General MIDI mode."},
    {"voicing", "Voicing", "", 0, static_cast<float>(voicings.size() - 1), 1, 0,
        "Selects the way the sound is formed, including strings, reeds, air jets and struck bars. Classic uses the original Harmonic Thread oscillator. In General MIDI mode, each program supplies its own voicing."},
    {"voicingAmount", "Voicing amount", "%", 0, 100, 1, 0,
        "Controls the strength of the selected voicing. At zero the original oscillator plays alone. You can still adjust the harmonic controls while using a voicing."},
}};

struct PadControl {
    int DrumPad::*member;
    const char* name;
    const char* unit;
    int minimum, maximum, initial;
    const char* help;
};

inline constexpr std::array padControls {
    PadControl{&DrumPad::tuning, "Pad tuning", "semitones", -24, 24, 0, "Transposes the source sound on this MIDI note."},
    PadControl{&DrumPad::length, "Pad decay", "%", 20, 250, 100, "Scales just this hit's length before the kit-wide decay controls."},
    PadControl{&DrumPad::tone, "Pad colour", "%", 20, 160, 100, "Changes the noise, pitch sweep or overtone balance, depending on the source."},
    PadControl{&DrumPad::level, "Pad level", "%", 0, 150, 100, "Sets this hit's level before the kit-wide balance controls."},
    PadControl{&DrumPad::pan, "Pad pan", "%", -100, 100, 0, "Offsets this hit from centre. Negative values go left, positive values go right."},
    PadControl{&DrumPad::choke, "Choke group", "", 0, 8, 0, "A hit mutes earlier hits in the same group on the same MIDI channel. Zero disables choking."}
};

inline juce::var writeKit(const DrumKit& kit) {
    juce::Array<juce::var> entries;
    for (size_t note = 0; note < kit.size(); ++note) {
        const auto& pad = kit[note];
        if (pad.source < 0) continue;
        juce::Array<juce::var> entry;
        entry.add(static_cast<int>(note));
        entry.add(pad.source);
        for (const auto& control : padControls) entry.add(pad.*control.member);
        entries.add(juce::var(entry));
    }
    return juce::var(entries);
}

inline std::optional<DrumKit> parseKit(const juce::var& data) {
    const auto* entries = data.getArray();
    if (entries == nullptr || entries->size() > 128) return {};
    DrumKit kit {};
    for (const auto& value : *entries) {
        const auto* row = value.getArray();
        if (row == nullptr || row->size() != 2 + static_cast<int>(padControls.size())) return {};
        for (const auto& number : *row)
            if (!number.isInt()) return {};
        const int note = (*row)[0], source = (*row)[1];
        if (!juce::isPositiveAndBelow(note, 128) || source < firstGmDrum
            || source >= firstGmDrum + static_cast<int>(gmDrums.size()) || kit[static_cast<size_t>(note)].source >= 0)
            return {};
        auto& pad = kit[static_cast<size_t>(note)];
        pad.source = source;
        for (size_t i = 0; i < padControls.size(); ++i) {
            const auto& control = padControls[i];
            const int number = (*row)[static_cast<int>(i + 2)];
            if (number < control.minimum || number > control.maximum) return {};
            pad.*control.member = number;
        }
    }
    return kit;
}

using GmSelection = std::array<int, 16>;

inline std::optional<Settings> parsePortablePresetDocument(const juce::var& document, DrumKit* kit,
                                                           GmSelection* parts) {
    auto* root = document.getDynamicObject();
    if (root == nullptr || root->getProperty("format").toString() != "Harmonic Thread"
        || root->getProperty("version") != juce::var(1)) return {};
    auto* params = root->getProperty("parameters").getDynamicObject();
    if (params == nullptr) return {};
    auto values = singKeys;
    bool supplied = false;
    for (size_t i = 0; i < definitions.size(); ++i) {
        const auto& d = definitions[i];
        if (!params->hasProperty(d.id)) continue;
        const auto& item = params->getProperty(d.id);
        if (!item.isDouble() && !item.isInt() && !item.isInt64()) return {};
        const auto number = static_cast<double>(item);
        if (!std::isfinite(number) || number < static_cast<double>(d.minimum) - .00001
            || number > static_cast<double>(d.maximum) + .00001) return {};
        values[i] = std::clamp(static_cast<float>(number), d.minimum, d.maximum);
        supplied = true;
    }
    if (!supplied) return {};
    if (!params->hasProperty("modDestination") && params->hasProperty("wheelTarget"))
        values[modDestination] = static_cast<float>(Destination::legacy);
    auto loadedKit = std::optional<DrumKit>(standardKit);
    if (kit != nullptr && root->hasProperty("kit")) {
        loadedKit = parseKit(root->getProperty("kit"));
        if (!loadedKit) return {};
    }
    GmSelection numbers {};
    if (parts != nullptr && root->hasProperty("gmPrograms")) {
        const auto* list = root->getProperty("gmPrograms").getArray();
        if (list == nullptr || list->size() != static_cast<int>(numbers.size())) return {};
        for (size_t i = 0; i < numbers.size(); ++i) {
            const auto& value = (*list)[static_cast<int>(i)];
            if (!value.isInt() || !juce::isPositiveAndBelow(static_cast<int>(value), 2 * midiProgramCount)) return {};
            numbers[i] = value;
        }
    }
    if (kit != nullptr) *kit = *loadedKit;
    if (parts != nullptr) *parts = numbers;
    return values;
}

inline std::optional<Settings> parsePortablePreset(const juce::String& data, DrumKit* kit = nullptr,
                                                   GmSelection* parts = nullptr) {
    juce::var document;
    if (juce::JSON::parse(data, document).failed()) return {};
    return parsePortablePresetDocument(document, kit, parts);
}

inline juce::var portablePresetDocument(const Settings& values, const DrumKit* kit, const GmSelection* parts) {
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("format", "Harmonic Thread");
    root->setProperty("version", 1);
    auto params = std::make_unique<juce::DynamicObject>();
    for (size_t i = 0; i < definitions.size(); ++i) {
        const auto scale = std::pow(10., definitions[i].decimals);
        params->setProperty(definitions[i].id, std::round(static_cast<double>(values[i]) * scale) / scale);
    }
    root->setProperty("parameters", juce::var(params.release()));
    if (kit != nullptr) root->setProperty("kit", writeKit(*kit));
    if (parts != nullptr) {
        juce::Array<juce::var> list;
        for (const auto number : *parts) list.add(number);
        root->setProperty("gmPrograms", juce::var(list));
    }
    return juce::var(root.release());
}

inline juce::String writePortablePreset(const Settings& values, const DrumKit* kit = nullptr,
                                         const GmSelection* parts = nullptr) {
    return juce::JSON::toString(portablePresetDocument(values, kit, parts)) + "\n";
}
}
