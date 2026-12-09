#pragma once

#include "SynthParams.hpp"
#include <array>
#include <cstdint>

namespace pw {

class NoiseGenerator {
public:
    NoiseGenerator();

    void reset(uint32_t seed = 0x12345678u);
    void setSampleRate(double sampleRate);

    float nextWhite();
    float nextPink();
    float nextMetallic(float baseFreqHz);
    float nextLfsr(float clockFreqHz);

    // Generates selected NoiseColor shaped by tonal frequency control
    float processColor(NoiseColor color, float freqHz);

private:
    double sampleRate_ = 48000.0;
    uint32_t rngState_ = 0x12345678u;
    // Paul Kellet 7-stage pink noise filter state
    float b0_ = 0.0f, b1_ = 0.0f, b2_ = 0.0f, b3_ = 0.0f, b4_ = 0.0f, b5_ = 0.0f, b6_ = 0.0f;
    // 15-bit retro NES/GameBoy LFSR state
    uint16_t lfsr_ = 0x7FFFu;
    double lfsrPhase_ = 0.0;
    float lfsrHeld_ = 1.0f;
    // 6-oscillator inharmonic metallic noise cluster (TR-808 style ratios)
    std::array<double, 6> metalPhases_{};
    // 1-pole tonal filter state
    float lpState_ = 0.0f;
};

} // namespace pw