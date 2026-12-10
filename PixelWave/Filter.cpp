#include "Filter.hpp"
#include "SynthParams.hpp"
#include <algorithm>
#include <cmath>

namespace pw {

void FilterStage::reset() {
    ic1L_ = ic2L_ = ic1R_ = ic2R_ = 0.0;
    holdAccum_ = 0.0;
    heldL_ = heldR_ = 0.0f;
}

void FilterStage::setSampleRate(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
}

void FilterStage::process(
    float& left,
    float& right,
    float cutoffHz,
    float resonancePct,
    float bitDepth,
    float sampleRateReductionHz
) {
    // 1. Cytomic Zero-Delay Feedback SVF (Lowpass); transparent bypass when wide open (>= 19.5 kHz, 0% res)
    if (cutoffHz < 19500.0f || resonancePct > 0.5f) {
        const double fc = std::clamp(static_cast<double>(cutoffHz), 20.0, sampleRate_ * 0.47);
        const double res = std::clamp(static_cast<double>(resonancePct) * 0.01, 0.0, 1.0);
        const double g = std::tan(kPi * fc / sampleRate_);
        const double k = 2.0 - 1.92 * res; // Q ranges smoothly from 0.5 to 12.5
        const double a1 = 1.0 / (1.0 + g * (g + k));
        const double a2 = g * a1;
        const double a3 = g * a2;

        auto svfStep = [&](float x, double& ic1, double& ic2) -> float {
            const double v3 = static_cast<double>(x) - ic2;
            const double v1 = a1 * ic1 + a2 * v3;
            const double v2 = ic2 + a2 * ic1 + a3 * v3;
            // Soft state limiting guarantees bounded output under rapid modulation at 100% resonance
            ic1 = std::tanh((2.0 * v1 - ic1) * 0.5) * 2.0;
            ic2 = std::tanh((2.0 * v2 - ic2) * 0.5) * 2.0;
            return static_cast<float>(v2);
        };

        left = svfStep(left, ic1L_, ic2L_);
        right = svfStep(right, ic1R_, ic2R_);
    }

    // 2. Sample Rate Reduction (Sample-and-Hold Decimation)
    const double targetRate = std::clamp(static_cast<double>(sampleRateReductionHz), 100.0, sampleRate_);
    if (targetRate < sampleRate_ - 1.0) {
        holdAccum_ += targetRate / sampleRate_;
        if (holdAccum_ >= 1.0) {
            holdAccum_ -= std::floor(holdAccum_);
            heldL_ = left;
            heldR_ = right;
        }
        left = heldL_;
        right = heldR_;
    }

    // 3. Bit Depth Quantization (1 to 16 bits; 16 bits = transparent bypass)
    const float bits = std::clamp(bitDepth, 1.0f, 16.0f);
    if (bits < 15.5f) {
        if (bits <= 1.5f) {
            left = (left >= 0.0f) ? 0.85f : -0.85f;
            right = (right >= 0.0f) ? 0.85f : -0.85f;
        } else {
            const float levels = std::pow(2.0f, bits - 1.0f);
            left = std::round(std::clamp(left, -1.0f, 1.0f) * levels) / levels;
            right = std::round(std::clamp(right, -1.0f, 1.0f) * levels) / levels;
        }
    }
}

} // namespace pw