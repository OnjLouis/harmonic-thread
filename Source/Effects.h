#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>

namespace harmonicthread {
struct SendLevels {
    float reverb = 0.f, chorus = 0.f;
};

class Effects {
public:
    static constexpr int blockCapacity = 256;

    void prepare(double sampleRate) {
        juce::Reverb::Parameters room;
        room.roomSize = .47f;
        room.damping = .58f;
        room.wetLevel = .36f;
        room.dryLevel = 0.f;
        room.width = .92f;
        reverb.setParameters(room);
        reverb.setSampleRate(sampleRate);
        for (size_t side = 0; side < chorus.size(); ++side) {
            auto& voice = chorus[side];
            voice.prepare({sampleRate, blockCapacity, 1});
            voice.setRate(side == 0 ? .72f : .91f);
            voice.setDepth(.28f);
            voice.setCentreDelay(side == 0 ? 7.2f : 9.1f);
            voice.setFeedback(.05f);
            voice.setMix(1.f);
            voice.reset();
        }
        roomDecayFrames = static_cast<int>(sampleRate * 5.0);
        chorusDecayFrames = static_cast<int>(sampleRate * .35);
        ready = true;
    }

    void reset() noexcept {
        roomRemaining = chorusRemaining = 0;
        if (!ready) return;
        reverb.reset();
        for (auto& voice : chorus) voice.reset();
    }

    void begin(int frames) noexcept {
        roomHasInput = chorusHasInput = false;
        for (auto& channel : roomBus) std::fill_n(channel.begin(), frames, 0.f);
        for (auto& channel : chorusBus) std::fill_n(channel.begin(), frames, 0.f);
    }

    void send(int sample, float left, float right, SendLevels levels) noexcept {
        if (left == 0.f && right == 0.f) return;
        if (levels.reverb > 0.f) {
            roomHasInput = true;
            roomBus[0][sample] += left * levels.reverb;
            roomBus[1][sample] += right * levels.reverb;
        }
        if (levels.chorus > 0.f) {
            chorusHasInput = true;
            chorusBus[0][sample] += left * levels.chorus;
            chorusBus[1][sample] += right * levels.chorus;
        }
    }

    void mix(float* left, float* right, int frames) noexcept {
        const bool roomActive = ready && (roomHasInput || roomRemaining > 0);
        const bool chorusActive = ready && (chorusHasInput || chorusRemaining > 0);
        if (roomActive) reverb.processStereo(roomBus[0].data(), roomBus[1].data(), frames);
        if (chorusActive) {
            for (size_t side = 0; side < chorus.size(); ++side) {
                auto* samples = chorusBus[side].data();
                juce::dsp::AudioBlock<float> channel(&samples, 1, static_cast<size_t>(frames));
                chorus[side].process(juce::dsp::ProcessContextReplacing<float>(channel));
            }
        }
        // Both processors are wet-only, so the original dry mix is added exactly once.
        constexpr float chorusReturnLevel = .34f;
        for (int i = 0; i < frames; ++i) {
            const float wetLeft = (roomActive ? roomBus[0][i] : 0.f)
                                + (chorusActive ? chorusReturnLevel * chorusBus[0][i] : 0.f);
            const float wetRight = (roomActive ? roomBus[1][i] : 0.f)
                                 + (chorusActive ? chorusReturnLevel * chorusBus[1][i] : 0.f);
            left[i] = juce::jlimit(-1.f, 1.f, left[i] + (right != nullptr ? wetLeft : .5f * (wetLeft + wetRight)));
            if (right != nullptr) right[i] = juce::jlimit(-1.f, 1.f, right[i] + wetRight);
        }
        if (roomActive) {
            roomRemaining = roomHasInput ? roomDecayFrames : std::max(0, roomRemaining - frames);
            if (roomRemaining == 0) reverb.reset();
        }
        if (chorusActive) {
            chorusRemaining = chorusHasInput ? chorusDecayFrames : std::max(0, chorusRemaining - frames);
            if (chorusRemaining == 0)
                for (auto& voice : chorus) voice.reset();
        }
    }

private:
    using StereoBus = std::array<std::array<float, blockCapacity>, 2>;
    StereoBus roomBus {}, chorusBus {};
    juce::Reverb reverb;
    std::array<juce::dsp::Chorus<float>, 2> chorus;
    int roomDecayFrames = 0, chorusDecayFrames = 0, roomRemaining = 0, chorusRemaining = 0;
    bool ready = false, roomHasInput = false, chorusHasInput = false;
};
}
