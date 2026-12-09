#pragma once

#include "NoiseGenerator.hpp"
#include "SynthParams.hpp"
#include <array>

namespace pw {

class WaveformGenerator {
public:
    static double polyBlep(double t, double dt);

    static float sampleWave(
        WaveformType type,
        double phase,
        double phaseInc,
        float pulseWidth01,
        const std::array<float, kCustomWaveSize>& customWave,
        NoiseGenerator& noise,
        float freqHz
    );
};

} // namespace pw