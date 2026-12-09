#pragma once

#include "NoiseGenerator.hpp"
#include "SynthParams.hpp"
#include "WaveformGenerator.hpp"

namespace pw {

struct OscOutput {
    float left = 0.0f;
    float right = 0.0f;
    float ringFreqHz = 440.0f;
};

class OscillatorBank {
public:
    OscillatorBank();

    void reset(uint32_t seed = 0x9E3779B9u);
    void setSampleRate(double sampleRate);
    void setInitialPhase(float phaseDegrees);

    OscOutput process(
        const SynthParams& params,
        float baseFreqHz,
        float fineTuneCents,
        float waveformBlend01,
        float pulseWidth01,
        float phaseDegrees,
        float subOscLevel01,
        float detuneCents,
        float oscMix01
    );

private:
    double sampleRate_ = 48000.0;
    double phase1_ = 0.0;
    double phase2_ = 0.0;
    double phaseSub_ = 0.0;
    double lastPhaseOffset_ = 0.0;
    NoiseGenerator osc1Noise_;
    NoiseGenerator osc2Noise_;
};

} // namespace pw