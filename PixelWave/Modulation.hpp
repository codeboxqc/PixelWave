#pragma once

#include <cmath>

namespace pw {

class ParameterSmoother {
public:
    void configure(double sampleRate, double timeConstantMs = 8.0);
    void snap(float value);
    float process(float target);
    float current() const { return current_; }

private:
    float coeff_ = 0.05f;
    float current_ = 0.0f;
};

class ModulationEngine {
public:
    void reset();
    void setSampleRate(double sampleRate);

    float computePitchHz(
        double timeSec,
        float baseFreqHz,
        float pitchStartHz,
        float pitchEndHz,
        float pitchSweepPct,
        float sweepTimeMs,
        float vibratoDepthPct,
        float vibratoSpeedHz
    );

    float computeTremoloGain(float tremoloDepthPct, float tremoloSpeedHz);

    float computeFilterCutoffHz(
        double timeSec,
        float baseCutoffHz,
        float filterEnvAmountPct,
        float filterSweepTimeMs
    ) const;

    float nextRingCarrier(float carrierFreqHz);

private:
    double sampleRate_ = 48000.0;
    double vibPhase_ = 0.0;
    double tremPhase_ = 0.0;
    double ringPhase_ = 0.0;
};

} // namespace pw