#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace pw {

// Completely preallocated stereo effects chain — ZERO heap allocations in audio callback
class EffectsChain {
public:
    static constexpr size_t kMaxDelaySamples = 65536; // Power of 2; covers >680ms at 96 kHz
    static constexpr size_t kDelayMask = kMaxDelaySamples - 1;
    static constexpr size_t kMaxCombSize = 4096;      // Covers up to 96 kHz Freeverb combs
    static constexpr size_t kMaxAllpassSize = 2048;   // Covers up to 96 kHz Freeverb allpasses

    EffectsChain();

    void reset();
    void setSampleRate(double sampleRate);

    void process(
        float& left,
        float& right,
        float ringCarrier,
        float distortionPct,
        float bitCrusherPct,
        float ringModPct,
        float stereoWidthPct,
        float panPct,
        float delayMixPct,
        float reverbMixPct,
        float outputGainDb,
        float masterDynamicsPct
    );

private:
    struct CombFilter {
        std::vector<float> buffer = std::vector<float>(kMaxCombSize, 0.0f);
        size_t size = 1116;
        size_t index = 0;
        float filterStore = 0.0f;

        void clear() {
            std::fill(buffer.begin(), buffer.end(), 0.0f);
            index = 0;
            filterStore = 0.0f;
        }

        float process(float input, float feedback, float damp) {
            const float output = buffer[index];
            filterStore = output * (1.0f - damp) + filterStore * damp;
            buffer[index] = input + filterStore * feedback;
            if (++index >= size) index = 0;
            return output;
        }
    };

    struct AllpassFilter {
        std::vector<float> buffer = std::vector<float>(kMaxAllpassSize, 0.0f);
        size_t size = 556;
        size_t index = 0;

        void clear() {
            std::fill(buffer.begin(), buffer.end(), 0.0f);
            index = 0;
        }

        float process(float input) {
            const float bufOut = buffer[index];
            const float output = -input + bufOut;
            buffer[index] = input + bufOut * 0.5f;
            if (++index >= size) index = 0;
            return output;
        }
    };

    double sampleRate_ = 48000.0;

    // Bit-crusher effect hold state
    double crushPhase_ = 0.0;
    float crushHeldL_ = 0.0f;
    float crushHeldR_ = 0.0f;

    // Stereo ping-pong feedback delay (lazy dirty-tracked for zero-cost reset on dry notes)
    std::vector<float> delayL_ = std::vector<float>(kMaxDelaySamples, 0.0f);
    std::vector<float> delayR_ = std::vector<float>(kMaxDelaySamples, 0.0f);
    size_t delayWriteIdx_ = 0;
    size_t delaySamplesL_ = 8640;
    size_t delaySamplesR_ = 11520;
    float delayLpL_ = 0.0f;
    float delayLpR_ = 0.0f;
    bool delayDirty_ = false;
    bool reverbDirty_ = false;

    // Stereo Schroeder/Freeverb (4 combs + 2 allpasses per channel)
    std::array<CombFilter, 4> combsL_{};
    std::array<CombFilter, 4> combsR_{};
    std::array<AllpassFilter, 2> allpassL_{};
    std::array<AllpassFilter, 2> allpassR_{};

    // Master dynamics envelope follower (precomputed attack/release coefficients)
    float envFollower_ = 0.0f;
    float compAtk_ = 0.005f;
    float compRel_ = 0.00026f;

    // Stereo DC blockers (prevents any residual DC offset from asymmetric distortion)
    float dcInL_ = 0.0f, dcOutL_ = 0.0f;
    float dcInR_ = 0.0f, dcOutR_ = 0.0f;
};

} // namespace pw