#include <AudioToolbox/AudioToolbox.h>
#include <dlfcn.h>
#include <cmath>
#include <array>
#include <iostream>
#include <string>
#include <vector>

static std::string stringValue(AudioUnit unit, AudioUnitParameterID id, const AudioUnitParameterValue* value) {
    AudioUnitParameterStringFromValue text {id, value, nullptr};
    UInt32 bytes = sizeof(text);
    if (AudioUnitGetProperty(unit, kAudioUnitProperty_ParameterStringFromValue,
            kAudioUnitScope_Global, 0, &text, &bytes) != noErr || text.outString == nullptr)
        return {};
    char output[256] {};
    CFStringGetCString(text.outString, output, sizeof(output), kCFStringEncodingUTF8);
    CFRelease(text.outString);
    return output;
}

static double renderProgram(AudioUnit unit, int channel, int program, int note, int bankMsb = 0) {
    constexpr UInt32 frames = 512;
    if (AudioUnitReset(unit, kAudioUnitScope_Global, 0) != noErr
        || MusicDeviceMIDIEvent(unit, 0xb0 | channel, 0, bankMsb, 0) != noErr
        || MusicDeviceMIDIEvent(unit, 0xb0 | channel, 32, 0, 0) != noErr
        || MusicDeviceMIDIEvent(unit, 0xc0 | channel, program, 0, 0) != noErr
        || MusicDeviceMIDIEvent(unit, 0x90 | channel, note, 112, 0) != noErr)
        return -1;
    std::array<float, frames> left {}, right {};
    struct { UInt32 count; AudioBuffer channels[2]; } list {
        2, {{1, sizeof(left), left.data()}, {1, sizeof(right), right.data()}}
    };
    AudioTimeStamp time {};
    time.mFlags = kAudioTimeStampSampleTimeValid;
    double sum = 0;
    for (int block = 0; block < 5; ++block) {
        left.fill(0);
        right.fill(0);
        AudioUnitRenderActionFlags flags = 0;
        if (AudioUnitRender(unit, &flags, &time, 0, frames, reinterpret_cast<AudioBufferList*>(&list)) != noErr)
            return -2;
        const auto* samples = static_cast<const float*>(list.channels[0].mData);
        for (UInt32 frame = 0; frame < frames; ++frame) sum += std::abs(samples[frame]);
        time.mSampleTime += frames;
    }
    return sum;
}

int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) return 1;
    const bool listOnly = argc == 3 && std::string(argv[2]) == "--list";
    const bool gmTest = argc == 3 && std::string(argv[2]) == "--gm";
    auto* library = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (library == nullptr) { std::cerr << dlerror() << '\n'; return 2; }
    auto factory = reinterpret_cast<AudioComponentFactoryFunction>(dlsym(library, "Harmonic_ThreadAUFactory"));
    AudioComponentDescription description {kAudioUnitType_MusicDevice, 'HtFB', 'OnjM', 0, 0};
    auto registration = factory != nullptr
        ? AudioComponentRegister(&description, CFSTR("Harmonic Thread feedback test"), 1, factory) : nullptr;
    AudioUnit unit {};
    if (registration == nullptr || AudioComponentInstanceNew(registration, &unit) != noErr) return 3;
    UInt32 bytes = 0;
    if (AudioUnitGetPropertyInfo(unit, kAudioUnitProperty_ParameterList,
            kAudioUnitScope_Global, 0, &bytes, nullptr) != noErr) return 4;
    std::vector<AudioUnitParameterID> ids(bytes / sizeof(AudioUnitParameterID));
    if (AudioUnitGetProperty(unit, kAudioUnitProperty_ParameterList,
            kAudioUnitScope_Global, 0, ids.data(), &bytes) != noErr) return 5;
    int tested = 0;
    for (const auto id : ids) {
        AudioUnitParameterInfo info {};
        bytes = sizeof(info);
        if (AudioUnitGetProperty(unit, kAudioUnitProperty_ParameterInfo,
                kAudioUnitScope_Global, id, &info, &bytes) != noErr)
            return 6;
        const bool mode = info.cfNameString != nullptr && CFEqual(info.cfNameString, CFSTR("Instrument mode"));
        const bool gm = info.cfNameString != nullptr && CFEqual(info.cfNameString, CFSTR("General MIDI"));
        const bool aftertouch = info.cfNameString != nullptr && CFEqual(info.cfNameString, CFSTR("Aftertouch destination"));
        const bool target = info.cfNameString != nullptr && (mode || gm || aftertouch
            || CFEqual(info.cfNameString, CFSTR("Mod wheel destination")) || CFEqual(info.cfNameString, CFSTR("CC11 destination"))
            || CFEqual(info.cfNameString, CFSTR("Output level")) || CFEqual(info.cfNameString, CFSTR("Fifth harmonic"))
            || CFEqual(info.cfNameString, CFSTR("Phase depth")) || CFEqual(info.cfNameString, CFSTR("Pitch bend range")));
        if (listOnly && info.cfNameString != nullptr) {
            char name[256] {};
            CFStringGetCString(info.cfNameString, name, sizeof(name), kCFStringEncodingUTF8);
            std::cout << id << '\t' << name << '\n';
        }
        if ((info.flags & kAudioUnitParameterFlag_CFNameRelease) && info.cfNameString != nullptr)
            CFRelease(info.cfNameString);
        if (gmTest) {
            if (!gm) continue;
            if (AudioUnitInitialize(unit) != noErr
                || AudioUnitSetParameter(unit, id, kAudioUnitScope_Global, 0, info.maxValue, 0) != noErr)
                return 13;
            const auto piano = renderProgram(unit, 0, 0, 60);
            const auto flute = renderProgram(unit, 0, 73, 60);
            const auto standard = renderProgram(unit, 9, 0, 36);
            const auto power = renderProgram(unit, 9, 16, 36);
            const auto factoryLast = renderProgram(unit, 0, 127, 60, 64);
            const auto factoryOnTen = renderProgram(unit, 9, 127, 60, 64);
            const auto gmAgain = renderProgram(unit, 0, 0, 60);
            AudioComponentInstanceDispose(unit);
            std::cout << "Actual AU program changes, signal sums: " << piano << ", " << flute << ", "
                << standard << ", " << power << ", factory " << factoryLast << ", "
                << factoryOnTen << ", GM again " << gmAgain << '\n';
            return piano > 0 && flute > 0 && standard > 0 && power > 0
                && std::abs(piano - flute) > .05 && std::abs(standard - power) > .05
                && factoryLast > 0 && std::abs(factoryLast - piano) > .05
                && std::abs(factoryLast - factoryOnTen) < .0001 && std::abs(piano - gmAgain) < .0001 ? 0 : 14;
        }
        if (listOnly || !target) continue;
        if (mode || aftertouch) {
            CFArrayRef names = nullptr;
            bytes = sizeof(names);
            if (info.minValue != 0 || info.maxValue != (mode ? 1 : 8) || info.unit != kAudioUnitParameterUnit_Indexed
                || AudioUnitGetProperty(unit, kAudioUnitProperty_ParameterValueStrings,
                    kAudioUnitScope_Global, id, &names, &bytes) != noErr || names == nullptr)
                return 11;
            const int count = mode ? 2 : 9;
            const bool labelsMatch = CFArrayGetCount(names) == count
                && CFEqual(CFArrayGetValueAtIndex(names, 0), mode ? CFSTR("Synth") : CFSTR("Off"))
                && CFEqual(CFArrayGetValueAtIndex(names, count - 1), mode ? CFSTR("Drum kit") : CFSTR("Expression"));
            CFRelease(names);
            if (!labelsMatch) return 12;
        }
        if (AudioUnitSetParameter(unit, id, kAudioUnitScope_Global, 0, info.minValue, 0) != noErr) return 7;
        const auto first = stringValue(unit, id, nullptr);
        const auto requested = info.maxValue;
        if (AudioUnitSetParameter(unit, id, kAudioUnitScope_Global, 0, requested, 0) != noErr) return 7;
        AudioUnitParameterValue current {};
        if (AudioUnitGetParameter(unit, id, kAudioUnitScope_Global, 0, &current) != noErr
                || std::abs(current - requested) > .006f) return 8;
        const auto after = stringValue(unit, id, nullptr);
        if (first.empty() || after.empty() || first == after || after != stringValue(unit, id, &current)) {
            std::cerr << "Audio Unit current-value text did not follow the host edit\n";
            return 9;
        }
        std::cout << first << " -> " << after << '\n';
        ++tested;
    }
    AudioComponentInstanceDispose(unit);
    return !gmTest && (listOnly || tested == 9) ? 0 : 10;
}
