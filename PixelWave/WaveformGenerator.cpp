#include "WaveformGenerator.hpp"
#include <algorithm>
#include <cmath>

namespace pw {

double WaveformGenerator::polyBlep(double t, double dt) {
    if (dt <= 0.0 || dt >= 0.5) return 0.0;
    if (t < dt) {
        const double x = t / dt;
        return x + x - x * x - 1.0;
    }
    if (t > 1.0 - dt) {
        const double x = (t - 1.0) / dt;
        return x * x + x + x + 1.0;
    }
    return 0.0;
}

float WaveformGenerator::sampleWave(
    WaveformType type,
    double phase,
    double phaseInc,
    float pulseWidth01,
    const std::array<float, kCustomWaveSize>& customWave,
    NoiseGenerator& noise,
    float freqHz
) {
    phase -= std::floor(phase);
    const double dt = std::clamp(phaseInc, 0.0, 0.49);

    switch (type) {
        case WaveformType::Square: {
            double v = (phase < 0.5) ? 1.0 : -1.0;
            v += polyBlep(phase, dt);
            double p2 = phase + 0.5;
            if (p2 >= 1.0) p2 -= 1.0;
            v -= polyBlep(p2, dt);
            return static_cast<float>(v);
        }

        case WaveformType::Pulse: {
            const double pw = std::clamp(static_cast<double>(pulseWidth01), 0.01, 0.99);
            double v = (phase < pw) ? 1.0 : -1.0;
            v += polyBlep(phase, dt);
            double p2 = phase - pw;
            if (p2 < 0.0) p2 += 1.0;
            v -= polyBlep(p2, dt);
            // DC offset compensation & peak normalization across full 1%-99% duty range
            const double dc = 2.0 * pw - 1.0;
            const double norm = 2.0 * std::max(pw, 1.0 - pw);
            return static_cast<float>((v - dc) / norm);
        }

        case WaveformType::Triangle: {
            const double v = (phase < 0.5) ? (4.0 * phase - 1.0) : (3.0 - 4.0 * phase);
            return static_cast<float>(v);
        }

        case WaveformType::Sawtooth: {
            double v = 2.0 * phase - 1.0;
            v -= polyBlep(phase, dt);
            return static_cast<float>(v);
        }

        case WaveformType::ReverseSawtooth: {
            double v = 1.0 - 2.0 * phase;
            v += polyBlep(phase, dt);
            return static_cast<float>(v);
        }

        case WaveformType::WhiteNoise:
            return noise.nextWhite();

        case WaveformType::PinkNoise:
            return noise.nextPink();

        case WaveformType::MetallicNoise:
            return noise.nextMetallic(freqHz);

        case WaveformType::LfsrNoise:
            return noise.nextLfsr(std::clamp(freqHz * 8.0f, 40.0f, 48000.0f));

        case WaveformType::Custom: {
            const double pos = phase * static_cast<double>(kCustomWaveSize);
            const int i0 = static_cast<int>(pos) % kCustomWaveSize;
            const int i1 = (i0 + 1) % kCustomWaveSize;
            const double frac = pos - std::floor(pos);
            // Compute table mean to eliminate DC offset on arbitrary drawn waveforms
            float mean = 0.0f;
            for (float s : customWave) mean += s;
            mean *= (1.0f / static_cast<float>(kCustomWaveSize));
            const double s0 = static_cast<double>(customWave[static_cast<size_t>(i0)] - mean);
            const double s1 = static_cast<double>(customWave[static_cast<size_t>(i1)] - mean);
            return static_cast<float>(std::clamp(s0 + (s1 - s0) * frac, -1.0, 1.0));
        }

        default:
            return 0.0f;
    }
}

} // namespace pw