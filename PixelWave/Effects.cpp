#include "Effects.hpp"
#include "SynthParams.hpp"
#include <algorithm>
#include <cmath>

namespace pw {

EffectsChain::EffectsChain() {
    setSampleRate(48000.0);
    reset();
}

void EffectsChain::reset() {
    crushPhase_ = 0.0;
    crushHeldL_ = crushHeldR_ = 0.0f;
    if (delayDirty_) {
        std::fill(delayL_.begin(), delayL_.end(), 0.0f);
        std::fill(delayR_.begin(), delayR_.end(), 0.0f);
        delayDirty_ = false;
    }
    delayWriteIdx_ = 0;
    delayLpL_ = delayLpR_ = 0.0f;
    if (reverbDirty_) {
        for (auto& c : combsL_) c.clear();
        for (auto& c : combsR_) c.clear();
        for (auto& a : allpassL_) a.clear();
        for (auto& a : allpassR_) a.clear();
        reverbDirty_ = false;
    }
    envFollower_ = 0.0f;
    dcInL_ = dcOutL_ = dcInR_ = dcOutR_ = 0.0f;
}

void EffectsChain::setSampleRate(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
    compAtk_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.004 * sampleRate_)));
    compRel_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.080 * sampleRate_)));
    delaySamplesL_ = std::clamp<size_t>(static_cast<size_t>(sampleRate_ * 0.180), 64, kMaxDelaySamples - 2);
    delaySamplesR_ = std::clamp<size_t>(static_cast<size_t>(sampleRate_ * 0.240), 64, kMaxDelaySamples - 2);

    const double scale = sampleRate_ / 44100.0;
    static constexpr std::array<size_t, 4> kCombBase = {1116, 1188, 1277, 1356};
    static constexpr std::array<size_t, 2> kAllpassBase = {556, 441};
    static constexpr size_t kStereoSpread = 23;

    for (size_t i = 0; i < 4; ++i) {
        combsL_[i].size = std::clamp<size_t>(static_cast<size_t>(kCombBase[i] * scale), 32, kMaxCombSize - 1);
        combsR_[i].size = std::clamp<size_t>(static_cast<size_t>((kCombBase[i] + kStereoSpread) * scale), 32, kMaxCombSize - 1);
        combsL_[i].index %= combsL_[i].size;
        combsR_[i].index %= combsR_[i].size;
    }
    for (size_t i = 0; i < 2; ++i) {
        allpassL_[i].size = std::clamp<size_t>(static_cast<size_t>(kAllpassBase[i] * scale), 16, kMaxAllpassSize - 1);
        allpassR_[i].size = std::clamp<size_t>(static_cast<size_t>((kAllpassBase[i] + kStereoSpread) * scale), 16, kMaxAllpassSize - 1);
        allpassL_[i].index %= allpassL_[i].size;
        allpassR_[i].index %= allpassR_[i].size;
    }
}

void EffectsChain::process(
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
) {
    // 1. Ring Modulation
    const float ringMix = std::clamp(ringModPct * 0.01f, 0.0f, 1.0f);
    if (ringMix > 1e-4f) {
        const float modL = left * ringCarrier;
        const float modR = right * ringCarrier;
        left = left * (1.0f - ringMix) + modL * ringMix;
        right = right * (1.0f - ringMix) + modR * ringMix;
    }

    // 2. Asymmetric Soft-Clip Overdrive Distortion
    const float dist = std::clamp(distortionPct * 0.01f, 0.0f, 1.0f);
    if (dist > 1e-4f) {
        const float drive = 1.0f + dist * 18.0f;
        const float invNorm = 1.0f / std::tanh(drive);
        const float asym = dist * 0.15f;
        left = std::tanh(left * drive + asym * left * left) * invNorm;
        right = std::tanh(right * drive + asym * right * right) * invNorm;
    }

    // 3. Bit Crusher Effect (combined clock reduction + coarse quantization)
    const float crush = std::clamp(bitCrusherPct * 0.01f, 0.0f, 1.0f);
    if (crush > 1e-4f) {
        const double crushRate = sampleRate_ * std::pow(0.035, static_cast<double>(crush));
        crushPhase_ += std::clamp(crushRate, 400.0, sampleRate_) / sampleRate_;
        if (crushPhase_ >= 1.0) {
            crushPhase_ -= std::floor(crushPhase_);
            const float bits = 12.0f - 9.0f * crush; // 12-bit down to 3-bit
            const float steps = std::pow(2.0f, bits - 1.0f);
            crushHeldL_ = std::round(std::clamp(left, -1.0f, 1.0f) * steps) / steps;
            crushHeldR_ = std::round(std::clamp(right, -1.0f, 1.0f) * steps) / steps;
        }
        left = left * (1.0f - crush) + crushHeldL_ * crush;
        right = right * (1.0f - crush) + crushHeldR_ * crush;
    }

    // 4. Stereo Ping-Pong Feedback Delay (skip buffer writes when completely dry & clean)
    const float delayMix = std::clamp(delayMixPct * 0.01f, 0.0f, 1.0f);
    if (delayMix > 1e-4f || delayDirty_) {
        const size_t readL = (delayWriteIdx_ + kMaxDelaySamples - delaySamplesL_) & kDelayMask;
        const size_t readR = (delayWriteIdx_ + kMaxDelaySamples - delaySamplesR_) & kDelayMask;
        const float tapL = delayL_[readL];
        const float tapR = delayR_[readR];

        delayLpL_ += 0.35f * (tapL - delayLpL_);
        delayLpR_ += 0.35f * (tapR - delayLpR_);
        if (std::abs(delayLpL_) < 1e-18f) delayLpL_ = 0.0f;
        if (std::abs(delayLpR_) < 1e-18f) delayLpR_ = 0.0f;
        const float fb = (delayMix > 1e-4f) ? 0.38f : 0.0f;
        delayL_[delayWriteIdx_] = left + delayLpR_ * fb;
        delayR_[delayWriteIdx_] = right + delayLpL_ * fb;
        delayWriteIdx_ = (delayWriteIdx_ + 1) & kDelayMask;
        delayDirty_ = true;

        if (delayMix > 1e-4f) {
            left = left * (1.0f - 0.5f * delayMix) + tapL * delayMix * 0.75f;
            right = right * (1.0f - 0.5f * delayMix) + tapR * delayMix * 0.75f;
        }
    }

    // 5. Stereo Schroeder/Freeverb Reverb
    const float revMix = std::clamp(reverbMixPct * 0.01f, 0.0f, 1.0f);
    if (revMix > 1e-4f) {
        reverbDirty_ = true;
        const float monoIn = (left + right) * 0.015f;
        float outL = 0.0f;
        float outR = 0.0f;
        constexpr float kCombFeedback = 0.80f;
        constexpr float kCombDamp = 0.25f;
        for (size_t i = 0; i < 4; ++i) {
            outL += combsL_[i].process(monoIn, kCombFeedback, kCombDamp);
            outR += combsR_[i].process(monoIn, kCombFeedback, kCombDamp);
        }
        for (size_t i = 0; i < 2; ++i) {
            outL = allpassL_[i].process(outL);
            outR = allpassR_[i].process(outR);
        }
        left = left * (1.0f - 0.45f * revMix) + outL * revMix * 2.2f;
        right = right * (1.0f - 0.45f * revMix) + outR * revMix * 2.2f;
    }

    // 6. Stereo Width (Mid/Side matrix, 0% = Mono, 100% = Natural, 200% = Wide)
    const float width = std::clamp(stereoWidthPct * 0.01f, 0.0f, 2.0f);
    if (std::abs(width - 1.0f) > 1e-4f) {
        const float mid = 0.5f * (left + right);
        const float side = 0.5f * (left - right) * width;
        left = mid + side;
        right = mid - side;
    }

    // 7. Constant-Power Stereo Pan (-100% Left to +100% Right)
    if (std::abs(panPct) > 1e-3f) {
        const double panNorm = std::clamp(static_cast<double>(panPct) * 0.01, -1.0, 1.0);
        const double angle = (panNorm + 1.0) * 0.25 * kPi; // 0 .. pi/2
        const float panGainL = static_cast<float>(std::cos(angle) * 1.41421356);
        const float panGainR = static_cast<float>(std::sin(angle) * 1.41421356);
        left *= panGainL;
        right *= panGainR;
    }

    // 8. Master Dynamics (Soft-knee compressor + makeup gain)
    const float dyn = std::clamp(masterDynamicsPct * 0.01f, 0.0f, 1.0f);
    if (dyn > 1e-4f) {
        const float peakIn = std::max(std::abs(left), std::abs(right));
        envFollower_ += (peakIn > envFollower_ ? compAtk_ : compRel_) * (peakIn - envFollower_);
        if (envFollower_ < 1e-18f) envFollower_ = 0.0f;

        const float threshold = 0.80f - 0.55f * dyn; // 0.80 down to 0.25
        const float ratio = 1.0f + 5.0f * dyn;       // 1:1 up to 6:1
        float compGain = 1.0f;
        if (envFollower_ > threshold && envFollower_ > 1e-6f) {
            const float overDb = 20.0f * std::log10(envFollower_ / threshold);
            const float reducedDb = overDb * (1.0f - 1.0f / ratio);
            compGain = std::pow(10.0f, -reducedDb / 20.0f);
        }
        const float makeup = 1.0f + 0.65f * dyn;
        left *= compGain * makeup;
        right *= compGain * makeup;
    }

    // 9. Output Gain (-24 dB to +12 dB)
    if (std::abs(outputGainDb) > 1e-3f) {
        const float gainLin = std::pow(10.0f, std::clamp(outputGainDb, -24.0f, 12.0f) / 20.0f);
        left *= gainLin;
        right *= gainLin;
    }

    // 10. Sub-sonic Stereo DC Blocker (~6 Hz corner; transparent across full 20Hz..20kHz band)
    constexpr float kDcR = 0.9992f;
    const float outDcL = left - dcInL_ + kDcR * dcOutL_;
    dcInL_ = left;
    dcOutL_ = outDcL;
    left = outDcL;

    const float outDcR = right - dcInR_ + kDcR * dcOutR_;
    dcInR_ = right;
    dcOutR_ = outDcR;
    right = outDcR;

    // 11. Anti-Clipping Safety Brickwall Limiter + NaN/Inf Guard
    auto softCeiling = [](float x) -> float {
        if (!std::isfinite(x)) return 0.0f;
        const float ax = std::abs(x);
        if (ax <= 0.88f) return x;
        const float sign = (x >= 0.0f) ? 1.0f : -1.0f;
        // Smooth asymptotic knee approaching 0.988 (-0.1 dBFS), never clipping +/- 1.0
        const float excess = ax - 0.88f;
        const float limited = 0.88f + 0.108f * std::tanh(excess / 0.108f);
        return sign * std::min(limited, 0.988f);
    };
    left = softCeiling(left);
    right = softCeiling(right);
}

} // namespace pw