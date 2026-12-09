#include "Modulation.hpp"
#include "SynthParams.hpp"
#include <algorithm>
#include <cmath>

namespace pw {

void ParameterSmoother::configure(double sampleRate, double timeConstantMs) {
    const double sr = std::max(8000.0, sampleRate);
    const double tau = std::max(0.0005, timeConstantMs * 0.001);
    coeff_ = static_cast<float>(1.0 - std::exp(-1.0 / (tau * sr)));
}

void ParameterSmoother::snap(float value) {
    current_ = value;
}

float ParameterSmoother::process(float target) {
    current_ += coeff_ * (target - current_);
    return current_;
}

void ModulationEngine::reset() {
    vibPhase_ = 0.0;
    tremPhase_ = 0.0;
    ringPhase_ = 0.0;
}

void ModulationEngine::setSampleRate(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
}

float ModulationEngine::computePitchHz(
    double timeSec,
    float baseFreqHz,
    float pitchStartHz,
    float pitchEndHz,
    float pitchSweepPct,
    float sweepTimeMs,
    float vibratoDepthPct,
    float vibratoSpeedHz
) {
    const double base = std::clamp(static_cast<double>(baseFreqHz), 20.0, 20000.0);
    const double sweepDur = std::max(0.001, static_cast<double>(sweepTimeMs) * 0.001);
    const double u = std::clamp(timeSec / sweepDur, 0.0, 1.0);
    const double sweepNorm = std::clamp(static_cast<double>(pitchSweepPct) * 0.01, -1.0, 1.0);

    double freq = base;
    if (std::abs(sweepNorm) > 1e-5) {
        const double fStart = std::clamp(static_cast<double>(pitchStartHz), 20.0, 20000.0);
        const double fEnd = std::clamp(static_cast<double>(pitchEndHz), 20.0, 20000.0);
        if (std::abs(fStart - fEnd) > 0.5) {
            // Log-frequency trajectory between Pitch Start and Pitch End
            const double fromF = (sweepNorm >= 0.0) ? fStart : fEnd;
            const double toF = (sweepNorm >= 0.0) ? fEnd : fStart;
            const double targetF = fromF * std::pow(toF / fromF, u);
            const double alpha = std::abs(sweepNorm);
            freq = base * std::pow(targetF / base, alpha);
        } else {
            // Intuitive +/- 2-octave sweep directly from base frequency when Start == End
            freq = base * std::pow(2.0, sweepNorm * 2.0 * u);
        }
    }

    // Vibrato LFO (+/- 6 semitones at 100%)
    const double vibHz = std::clamp(static_cast<double>(vibratoSpeedHz), 0.1, 30.0);
    vibPhase_ += vibHz / sampleRate_;
    if (vibPhase_ >= 1.0) vibPhase_ -= std::floor(vibPhase_);
    if (vibratoDepthPct > 0.01f) {
        const double semitones = (static_cast<double>(vibratoDepthPct) * 0.01) * 6.0 * std::sin(kTwoPi * vibPhase_);
        freq *= std::pow(2.0, semitones / 12.0);
    }

    return static_cast<float>(std::clamp(freq, 20.0, sampleRate_ * 0.47));
}

float ModulationEngine::computeTremoloGain(float tremoloDepthPct, float tremoloSpeedHz) {
    const double rate = std::clamp(static_cast<double>(tremoloSpeedHz), 0.1, 30.0);
    tremPhase_ += rate / sampleRate_;
    if (tremPhase_ >= 1.0) tremPhase_ -= std::floor(tremPhase_);
    const double depth = std::clamp(static_cast<double>(tremoloDepthPct) * 0.01, 0.0, 1.0);
    if (depth <= 1e-5) return 1.0f;
    const double lfo = 0.5 * (1.0 - std::sin(kTwoPi * tremPhase_)); // 0..1 downward modulation
    return static_cast<float>(1.0 - depth * lfo);
}

float ModulationEngine::computeFilterCutoffHz(
    double timeSec,
    float baseCutoffHz,
    float filterEnvAmountPct,
    float filterSweepTimeMs
) const {
    const double base = std::clamp(static_cast<double>(baseCutoffHz), 20.0, sampleRate_ * 0.47);
    const double amt = std::clamp(static_cast<double>(filterEnvAmountPct) * 0.01, -1.0, 1.0);
    if (std::abs(amt) <= 1e-5) return static_cast<float>(base);

    const double sweepDur = std::max(0.001, static_cast<double>(filterSweepTimeMs) * 0.001);
    const double env = std::max(0.0, 1.0 - (timeSec / sweepDur)); // 1 -> 0 sweep
    const double octaves = amt * 6.0 * env;
    return static_cast<float>(std::clamp(base * std::pow(2.0, octaves), 20.0, sampleRate_ * 0.47));
}

float ModulationEngine::nextRingCarrier(float carrierFreqHz) {
    const double f = std::clamp(static_cast<double>(carrierFreqHz), 1.0, sampleRate_ * 0.47);
    ringPhase_ += f / sampleRate_;
    if (ringPhase_ >= 1.0) ringPhase_ -= std::floor(ringPhase_);
    return static_cast<float>(std::sin(kTwoPi * ringPhase_));
}

} // namespace pw