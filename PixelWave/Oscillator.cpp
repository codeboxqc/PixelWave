#include "Oscillator.hpp"

#include <algorithm>
#include <cmath>

namespace pw {

OscillatorBank::OscillatorBank() {
    reset();
}

void OscillatorBank::reset(uint32_t seed) {
    phase1_ = 0.0;
    phase2_ = 0.0;
    phaseSub_ = 0.0;
    lastPhaseOffset_ = 0.0;
    osc1Noise_.reset(seed);
    osc2Noise_.reset(seed ^ 0xA5A55A5Au);
}

void OscillatorBank::setSampleRate(double sampleRate) {
    sampleRate_ = std::max(1000.0, sampleRate);
    osc1Noise_.setSampleRate(sampleRate_);
    osc2Noise_.setSampleRate(sampleRate_);
}

void OscillatorBank::setInitialPhase(float phaseDegrees) {
    double p = std::fmod(std::max(0.0, static_cast<double>(phaseDegrees)) / 360.0, 1.0);
    if (p < 0.0) p += 1.0;
    phase1_ = p;
    phase2_ = p;
    phaseSub_ = p;
    lastPhaseOffset_ = p;
}

OscOutput OscillatorBank::process(
    const SynthParams& params,
    float baseFreqHz,
    float fineTuneCents,
    float waveformBlend01,
    float pulseWidth01,
    float phaseDegrees,
    float subOscLevel01,
    float detuneCents,
    float oscMix01
) {
    const double phaseOffset = std::fmod(std::max(0.0, static_cast<double>(phaseDegrees)) / 360.0, 1.0);
    if (std::abs(phaseOffset - lastPhaseOffset_) > 1e-6) {
        const double delta = phaseOffset - lastPhaseOffset_;
        phase1_ = std::fmod(phase1_ + delta + 1.0, 1.0);
        phase2_ = std::fmod(phase2_ + delta + 1.0, 1.0);
        phaseSub_ = std::fmod(phaseSub_ + delta + 1.0, 1.0);
        lastPhaseOffset_ = phaseOffset;
    }

    const double maxFreq = sampleRate_ * 0.45;
    const double freq1 = std::clamp(
        static_cast<double>(baseFreqHz) * std::pow(2.0, static_cast<double>(fineTuneCents) / 1200.0),
        1.0,
        maxFreq
    );
    const double freq2 = std::clamp(
        freq1 * std::pow(2.0, static_cast<double>(detuneCents) / 1200.0),
        1.0,
        maxFreq
    );
    const double freqSub = std::clamp(freq1 * 0.5, 1.0, maxFreq);

    const double inc1 = freq1 / sampleRate_;
    const double inc2 = freq2 / sampleRate_;
    const double incSub = freqSub / sampleRate_;

    const float blend = std::clamp(waveformBlend01, 0.0f, 1.0f);
    const float pw = std::clamp(pulseWidth01, 0.01f, 0.99f);
    const float mix = std::clamp(oscMix01, 0.0f, 1.0f);
    const float subLvl = std::clamp(subOscLevel01, 0.0f, 1.0f);

    double fmMod = 0.0;
    if (params.fmIndex > 0.0f) {
        const double fmDepth = static_cast<double>(params.fmIndex) * 0.01 * 0.5;
        fmMod = fmDepth * std::sin(kTwoPi * phase2_);
    }
    double p1 = std::fmod(phase1_ + fmMod, 1.0);
    if (p1 < 0.0) p1 += 1.0;

    const float s1Primary = WaveformGenerator::sampleWave(
        params.primaryWaveform, p1, inc1, pw, params.customWave, osc1Noise_, static_cast<float>(freq1)
    );
    const float s1Secondary = WaveformGenerator::sampleWave(
        params.secondaryWaveform, p1, inc1, pw, params.customWave, osc1Noise_, static_cast<float>(freq1)
    );
    float s1 = s1Primary * (1.0f - blend) + s1Secondary * blend;

    if (params.harmonicBoost > 0.0f) {
        const float hb = std::clamp(params.harmonicBoost * 0.01f, 0.0f, 1.0f);
        const float drive = 1.0f + hb * 1.8f;
        s1 = std::tanh(s1 * drive) / std::tanh(drive);
    }

    float s2 = 0.0f;
    if (mix > 0.0f || params.fmIndex > 0.0f) {
        const float s2Primary = WaveformGenerator::sampleWave(
            params.primaryWaveform, phase2_, inc2, pw, params.customWave, osc2Noise_, static_cast<float>(freq2)
        );
        const float s2Secondary = WaveformGenerator::sampleWave(
            params.secondaryWaveform, phase2_, inc2, pw, params.customWave, osc2Noise_, static_cast<float>(freq2)
        );
        s2 = s2Primary * (1.0f - blend) + s2Secondary * blend;
    }

    float sub = 0.0f;
    if (subLvl > 0.0f) {
        sub = WaveformGenerator::sampleWave(
            WaveformType::Square, phaseSub_, incSub, 0.5f, params.customWave, osc1Noise_, static_cast<float>(freqSub)
        );
    }

    const float oscSum = s1 * (1.0f - 0.5f * mix) + s2 * (0.5f * mix) + sub * (subLvl * 0.5f);

    phase1_ += inc1;
    if (phase1_ >= 1.0) {
        phase1_ -= std::floor(phase1_);
        if (params.oscHardSync) {
            phase2_ = 0.0;
        }
    }
    phase2_ += inc2;
    if (phase2_ >= 1.0) {
        phase2_ -= std::floor(phase2_);
    }
    phaseSub_ += incSub;
    if (phaseSub_ >= 1.0) {
        phaseSub_ -= std::floor(phaseSub_);
    }

    OscOutput out;
    out.left = oscSum;
    out.right = oscSum;
    out.ringFreqHz = static_cast<float>(freq1);
    return out;
}

} // namespace pw
