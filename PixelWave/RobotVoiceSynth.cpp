#include "RobotVoiceSynth.hpp"
#include "SynthParams.hpp"

#include <algorithm>
#include <cmath>

namespace pw {

namespace {

struct FormantTriplet {
    double f1;
    double f2;
    double f3;
};

// Classic Peterson & Barney / Klatt vocal tract formant frequencies (Hz)
constexpr FormantTriplet kVowelAh{730.0, 1090.0, 2440.0};
constexpr FormantTriplet kVowelEe{270.0, 2290.0, 3010.0};
constexpr FormantTriplet kVowelIh{390.0, 1990.0, 2550.0};
constexpr FormantTriplet kVowelOh{570.0,  840.0, 2410.0};
constexpr FormantTriplet kVowelOo{300.0,  870.0, 2240.0};
constexpr FormantTriplet kVowelEh{530.0, 1840.0, 2480.0};
constexpr FormantTriplet kVowelAe{660.0, 1720.0, 2410.0};

inline FormantTriplet lerpFormant(const FormantTriplet& a, const FormantTriplet& b, double t) {
    const double u = std::clamp(t, 0.0, 1.0);
    return {
        a.f1 + (b.f1 - a.f1) * u,
        a.f2 + (b.f2 - a.f2) * u,
        a.f3 + (b.f3 - a.f3) * u
    };
}

constexpr const char* kRobotNames[kRobotPresetCount] = {
    "Ah (Robot)",
    "Ee (Android)",
    "Ih (Cylon)",
    "Oh (Mech)",
    "Oo (Droid)",
    "Eh (Speak & Spell)",
    "Ae (Cyber)",
    "Dalek Exterminate",
    "Vocoder A-E-I",
    "Vocoder O-U-A",
    "Ro-Bot Syllable",
    "Cy-Ber Syllable",
    "Radio Comm Bot",
    "Alien Talk",
    "Sub Bass Mech",
    "Glitch Speech"
};

} // namespace

const char* robotPresetName(int index) {
    return kRobotNames[std::clamp(index, 0, kRobotPresetCount - 1)];
}

void RobotVoiceSynth::BiquadBandpass::setBandpass(double sampleRate, double freqHz, double q) {
    const double sr = std::max(8000.0, sampleRate);
    const double f = std::clamp(freqHz, 60.0, sr * 0.45);
    const double w0 = kTwoPi * f / sr;
    const double cosW0 = std::cos(w0);
    const double sinW0 = std::sin(w0);
    const double alpha = sinW0 / (2.0 * std::max(0.5, q));
    const double a0 = 1.0 + alpha;

    b0 = alpha / a0;
    b1 = 0.0;
    b2 = -alpha / a0;
    a1 = (-2.0 * cosW0) / a0;
    a2 = (1.0 - alpha) / a0;
}

double RobotVoiceSynth::BiquadBandpass::process(double x) {
    const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1;
    x1 = x;
    y2 = y1;
    y1 = y;
    return y;
}

RobotVoiceSynth::RobotVoiceSynth() {
    reset();
}

void RobotVoiceSynth::setSampleRate(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
    breathNoise_.setSampleRate(sampleRate_);
}

void RobotVoiceSynth::reset() {
    glottalPhase_ = 0.0;
    ringPhase_ = 0.0;
    breathNoise_.reset(0x524F424Fu);
    for (auto& f : formants_) f.reset();
}

float RobotVoiceSynth::process(
    int presetType,
    double timeSec,
    double totalDurationSec,
    float baseFreqHz,
    float formantShiftPct,
    float buzzPct,
    float ringModPct
) {
    const int mode = std::clamp(presetType, 0, kRobotPresetCount - 1);
    const double dur = std::max(0.05, totalDurationSec);
    const double u = std::clamp(timeSec / dur, 0.0, 1.0);

    // Determine target formant triplet + pitch contour + consonant noise bursts
    FormantTriplet fmt = kVowelAh;
    double pitchMult = 1.0;
    double consonantNoise = 0.04;
    double ringFreqHz = 42.0;

    switch (mode) {
        case 0: fmt = kVowelAh; break;
        case 1: fmt = kVowelEe; break;
        case 2: fmt = kVowelIh; break;
        case 3: fmt = kVowelOh; break;
        case 4: fmt = kVowelOo; break;
        case 5: fmt = kVowelEh; break;
        case 6: fmt = kVowelAe; break;
        case 7: // Dalek Exterminate
            fmt = lerpFormant(kVowelEh, kVowelAh, u);
            pitchMult = 1.0 + 0.08 * std::sin(kTwoPi * 7.0 * timeSec);
            ringFreqHz = 36.0;
            consonantNoise = (u < 0.08) ? 0.30 : 0.06;
            break;
        case 8: // Vocoder A-E-I
            if (u < 0.5) fmt = lerpFormant(kVowelAh, kVowelEh, u * 2.0);
            else fmt = lerpFormant(kVowelEh, kVowelEe, (u - 0.5) * 2.0);
            pitchMult = 1.0 + 0.04 * std::sin(kTwoPi * 3.0 * timeSec);
            break;
        case 9: // Vocoder O-U-A
            if (u < 0.5) fmt = lerpFormant(kVowelOh, kVowelOo, u * 2.0);
            else fmt = lerpFormant(kVowelOo, kVowelAh, (u - 0.5) * 2.0);
            pitchMult = 1.0 - 0.08 * u;
            break;
        case 10: // Ro-Bot Syllable
            fmt = (u < 0.45) ? lerpFormant(kVowelOo, kVowelOh, u / 0.45)
                             : lerpFormant(kVowelOh, kVowelAh, (u - 0.45) / 0.55);
            pitchMult = (u < 0.45) ? 1.06 : 0.94;
            consonantNoise = (u < 0.07 || (u > 0.44 && u < 0.51)) ? 0.35 : 0.04;
            break;
        case 11: // Cy-Ber Syllable
            fmt = (u < 0.48) ? lerpFormant(kVowelAh, kVowelEe, u / 0.48)
                             : lerpFormant(kVowelEh, kVowelAh, (u - 0.48) / 0.52);
            pitchMult = (u < 0.48) ? 1.08 : 0.92;
            consonantNoise = (u < 0.09) ? 0.45 : ((u > 0.47 && u < 0.53) ? 0.25 : 0.05);
            break;
        case 12: // Radio Comm Bot
            fmt = lerpFormant(kVowelEh, kVowelIh, 0.5 + 0.5 * std::sin(kTwoPi * 4.0 * timeSec));
            consonantNoise = 0.22;
            ringFreqHz = 55.0;
            break;
        case 13: // Alien Talk
            fmt = lerpFormant(kVowelOo, kVowelEe, 0.5 + 0.5 * std::sin(kTwoPi * 9.0 * timeSec));
            pitchMult = 1.0 + 0.35 * std::sin(kTwoPi * 11.0 * timeSec);
            ringFreqHz = 72.0;
            break;
        case 14: // Sub Bass Mech
            fmt = lerpFormant(kVowelOh, kVowelOo, u);
            pitchMult = 0.55;
            ringFreqHz = 28.0;
            break;
        case 15: // Glitch Speech
        {
            const double step = std::floor(u * 6.0) / 6.0;
            fmt = lerpFormant(kVowelAe, kVowelEe, std::fmod(step * 2.7, 1.0));
            pitchMult = 0.85 + 0.4 * std::fmod(step * 1.9, 1.0);
            consonantNoise = 0.20;
            ringFreqHz = 64.0;
            break;
        }
    }

    const double shiftFactor = std::pow(2.0, std::clamp(static_cast<double>(formantShiftPct), -50.0, 50.0) / 50.0 * 0.65);
    fmt.f1 *= shiftFactor;
    fmt.f2 *= shiftFactor;
    fmt.f3 *= shiftFactor;

    const double glottalFreq = std::clamp(static_cast<double>(baseFreqHz) * pitchMult, 30.0, 2000.0);
    const double inc = glottalFreq / sampleRate_;
    glottalPhase_ += inc;
    if (glottalPhase_ >= 1.0) glottalPhase_ -= std::floor(glottalPhase_);

    // Glottal excitation: rich sawtooth + narrow pulse blend controlled by buzzPct
    const double buzz = std::clamp(static_cast<double>(buzzPct) * 0.01, 0.0, 1.0);
    const double saw = 2.0 * glottalPhase_ - 1.0;
    const double pulse = (glottalPhase_ < 0.22) ? 1.0 : -0.35;
    const double noise = static_cast<double>(breathNoise_.nextWhite());
    const double excitation = (saw * (1.0 - 0.5 * buzz) + pulse * (0.65 * buzz)) + noise * consonantNoise;

    // 3 parallel vocal-tract formant resonators
    formants_[0].setBandpass(sampleRate_, fmt.f1, 7.5);
    formants_[1].setBandpass(sampleRate_, fmt.f2, 10.0);
    formants_[2].setBandpass(sampleRate_, fmt.f3, 12.5);

    const double f1Out = formants_[0].process(excitation) * 1.25;
    const double f2Out = formants_[1].process(excitation) * 0.85;
    const double f3Out = formants_[2].process(excitation) * 0.45;
    double voice = (f1Out + f2Out + f3Out) * 1.6;

    // Dalek / metallic ring modulation
    const double ringMix = std::clamp(static_cast<double>(ringModPct) * 0.01, 0.0, 1.0);
    if (ringMix > 0.001) {
        ringPhase_ += ringFreqHz / sampleRate_;
        if (ringPhase_ >= 1.0) ringPhase_ -= std::floor(ringPhase_);
        const double carrier = std::sin(kTwoPi * ringPhase_);
        voice = voice * (1.0 - ringMix) + (voice * carrier * 1.55) * ringMix;
    }

    return static_cast<float>(std::tanh(voice));
}

float RobotVoiceSynth::processMicSample(
    float micSample,
    int presetType,
    float formantShiftPct,
    float buzzPct,
    float ringModPct
) {
    const int mode = std::clamp(presetType, 0, kRobotPresetCount - 1);
    FormantTriplet fmt = kVowelAh;
    switch (mode) {
        case 1: fmt = kVowelEe; break;
        case 2: fmt = kVowelIh; break;
        case 3: fmt = kVowelOh; break;
        case 4: fmt = kVowelOo; break;
        case 5: fmt = kVowelEh; break;
        case 6: fmt = kVowelAe; break;
        default: fmt = kVowelAh; break;
    }
    const double shiftFactor = std::pow(2.0, std::clamp(static_cast<double>(formantShiftPct), -50.0, 50.0) / 50.0 * 0.65);
    fmt.f1 *= shiftFactor;
    fmt.f2 *= shiftFactor;
    fmt.f3 *= shiftFactor;

    const double buzz = std::clamp(static_cast<double>(buzzPct) * 0.01, 0.0, 1.0);
    double x = static_cast<double>(micSample) * (1.5 + buzz * 2.5);
    if (buzz > 0.05) {
        x = std::tanh(x * (1.0 + buzz * 2.0));
    }

    formants_[0].setBandpass(sampleRate_, fmt.f1, 5.5);
    formants_[1].setBandpass(sampleRate_, fmt.f2, 7.5);
    formants_[2].setBandpass(sampleRate_, fmt.f3, 9.5);
    double voice = (formants_[0].process(x) * 1.3 + formants_[1].process(x) * 0.9 + formants_[2].process(x) * 0.5) * 1.4;

    // Blend dry/formant based on buzz
    voice = x * (1.0 - 0.55 * buzz) + voice * (0.55 + 0.45 * buzz);

    // Dalek / metallic ring modulator
    const double ringMix = std::clamp(static_cast<double>(ringModPct) * 0.01, 0.0, 1.0);
    if (ringMix > 0.001) {
        ringPhase_ += 42.0 / sampleRate_;
        if (ringPhase_ >= 1.0) ringPhase_ -= std::floor(ringPhase_);
        const double carrier = std::sin(kTwoPi * ringPhase_);
        voice = voice * (1.0 - ringMix) + (voice * carrier * 1.75) * ringMix;
    }

    return static_cast<float>(std::tanh(voice));
}

} // namespace pw
