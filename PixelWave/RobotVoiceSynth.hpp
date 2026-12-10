#pragma once

#include "NoiseGenerator.hpp"
#include <array>

namespace pw {

constexpr int kRobotPresetCount = 16;

const char* robotPresetName(int index);

class RobotVoiceSynth {
public:
    RobotVoiceSynth();

    void setSampleRate(double sampleRate);
    void reset();

    float process(
        int presetType,
        double timeSec,
        double totalDurationSec,
        float baseFreqHz,
        float formantShiftPct,
        float buzzPct,
        float ringModPct
    );

    // Live microphone -> Robot / Dalek vocoder processing
    float processMicSample(
        float micSample,
        int presetType,
        float formantShiftPct,
        float buzzPct,
        float ringModPct
    );

private:
    struct BiquadBandpass {
        double x1 = 0.0, x2 = 0.0;
        double y1 = 0.0, y2 = 0.0;
        double b0 = 0.0, b1 = 0.0, b2 = 0.0;
        double a1 = 0.0, a2 = 0.0;

        void reset() { x1 = x2 = y1 = y2 = 0.0; }

        void setBandpass(double sampleRate, double freqHz, double q);
        double process(double x);
    };

    double sampleRate_ = 48000.0;
    double glottalPhase_ = 0.0;
    double ringPhase_ = 0.0;
    NoiseGenerator breathNoise_;
    std::array<BiquadBandpass, 3> formants_{};
};

} // namespace pw
