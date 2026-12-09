#include "NoiseGenerator.hpp"
#include <algorithm>
#include <cmath>

namespace pw {

NoiseGenerator::NoiseGenerator() {
    reset();
}

void NoiseGenerator::reset(uint32_t seed) {
    rngState_ = (seed == 0u) ? 0x12345678u : seed;
    b0_ = b1_ = b2_ = b3_ = b4_ = b5_ = b6_ = 0.0f;
    lfsr_ = 0x7FFFu;
    lfsrPhase_ = 0.0;
    lfsrHeld_ = 1.0f;
    metalPhases_.fill(0.0);
    lpState_ = 0.0f;
}

void NoiseGenerator::setSampleRate(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
}

float NoiseGenerator::nextWhite() {
    uint32_t x = rngState_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState_ = x;
    return static_cast<float>(static_cast<double>(x) * (1.0 / 2147483648.0) - 1.0);
}

float NoiseGenerator::nextPink() {
    const float w = nextWhite();
    b0_ = 0.99886f * b0_ + w * 0.0555179f;
    b1_ = 0.99332f * b1_ + w * 0.0750759f;
    b2_ = 0.96900f * b2_ + w * 0.1538520f;
    b3_ = 0.86650f * b3_ + w * 0.3104856f;
    b4_ = 0.55000f * b4_ + w * 0.5329522f;
    b5_ = -0.7616f * b5_ - w * 0.0168980f;
    const float pink = (b0_ + b1_ + b2_ + b3_ + b4_ + b5_ + b6_ + w * 0.5362f) * 0.11f;
    b6_ = w * 0.115926f;
    return std::clamp(pink, -1.0f, 1.0f);
}

float NoiseGenerator::nextMetallic(float baseFreqHz) {
    static constexpr std::array<double, 6> kRatios = {
        1.0000, 1.4471, 1.6170, 1.9265, 2.5028, 2.6637
    };
    const double base = std::clamp(static_cast<double>(baseFreqHz), 30.0, sampleRate_ * 0.16);
    float sum = 0.0f;
    for (size_t i = 0; i < 6; ++i) {
        metalPhases_[i] += (base * kRatios[i]) / sampleRate_;
        if (metalPhases_[i] >= 1.0) metalPhases_[i] -= std::floor(metalPhases_[i]);
        sum += (metalPhases_[i] < 0.5) ? 1.0f : -1.0f;
    }
    return sum * (1.0f / 6.0f);
}

float NoiseGenerator::nextLfsr(float clockFreqHz) {
    const double clockHz = std::clamp(static_cast<double>(clockFreqHz), 1.0, sampleRate_);
    lfsrPhase_ += clockHz / sampleRate_;
    while (lfsrPhase_ >= 1.0) {
        lfsrPhase_ -= 1.0;
        const uint16_t feedback = static_cast<uint16_t>((lfsr_ ^ (lfsr_ >> 1)) & 1u);
        lfsr_ = static_cast<uint16_t>((lfsr_ >> 1) | (feedback << 14));
        if (lfsr_ == 0u) lfsr_ = 0x7FFFu;
        lfsrHeld_ = (lfsr_ & 1u) ? 1.0f : -1.0f;
    }
    return lfsrHeld_;
}

float NoiseGenerator::processColor(NoiseColor color, float freqHz) {
    float raw = 0.0f;
    switch (color) {
        case NoiseColor::White:
            raw = nextWhite();
            break;
        case NoiseColor::Pink:
            raw = nextPink();
            break;
        case NoiseColor::Metallic:
            raw = nextMetallic(std::clamp(freqHz * 0.25f, 60.0f, 3500.0f));
            break;
        default:
            raw = nextWhite();
            break;
    }

    // 1-pole tonal shaping lowpass controlled by Noise Frequency
    const double fc = std::clamp(static_cast<double>(freqHz), 1.0, sampleRate_ * 0.48);
    if (fc >= sampleRate_ * 0.45) {
        lpState_ = raw;
        return raw;
    }
    const float alpha = static_cast<float>(1.0 - std::exp(-kTwoPi * fc / sampleRate_));
    lpState_ += alpha * (raw - lpState_);
    return lpState_;
}

} // namespace pw