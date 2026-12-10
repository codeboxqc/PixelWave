#pragma once

#include "NoiseGenerator.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace pw {

// ============================================================================
// 1. SAM Retro Text-to-Speech (C64 / Atari 1982 style)
// ============================================================================
class SamSpeechSynth {
public:
    SamSpeechSynth();
    void setSampleRate(double sampleRate);
    void setText(const char* text, float speed = 1.0f);
    void reset();
    double recommendedDurationSec() const { return totalDurationSec_; }

    float process(double timeSec, float baseFreqHz, float mouthPct, float throatPct);

private:
    struct PhonemeFrame {
        float f1 = 500.0f;
        float f2 = 1500.0f;
        float f3 = 2500.0f;
        float durSec = 0.08f;
        float voiced = 1.0f;     // 1.0 = voiced, 0.0 = unvoiced
        float noiseAmp = 0.0f;   // fricative/plosive noise
        float pitchScale = 1.0f;
    };
    struct BiquadBp {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        double b0 = 0, b2 = 0, a1 = 0, a2 = 0;
        void reset() { x1 = x2 = y1 = y2 = 0; }
        void set(double sr, double f, double q);
        double tick(double x);
    };

    double sampleRate_ = 48000.0;
    double phase_ = 0.0;
    double totalDurationSec_ = 0.8;
    std::array<PhonemeFrame, 128> frames_{};
    size_t frameCount_ = 0;
    std::array<BiquadBp, 3> filters_{};
    NoiseGenerator noise_;
};

// ============================================================================
// 2. Sega Genesis / Mega Drive 4-Op FM (YM2612 / OPN2)
// ============================================================================
constexpr int kYm2612PatchCount = 16;
const char* ym2612PatchName(int index);

class Ym2612Synth {
public:
    Ym2612Synth();
    void setSampleRate(double sampleRate);
    void reset(int patchIndex);
    float process(float freqHz, bool keyOn);

private:
    struct OpState {
        double phase = 0.0;
        double env = 0.0;
        int stage = 0; // 0=atk, 1=dec, 2=sus, 3=rel, 4=off
    };
    double sampleRate_ = 48000.0;
    int patchIdx_ = 0;
    std::array<OpState, 4> ops_{};
    double prevOp1_ = 0.0;
};

// ============================================================================
// 3. Commodore 64 SID (6581 / 8580)
// ============================================================================
class Sid6581Synth {
public:
    Sid6581Synth();
    void setSampleRate(double sampleRate);
    void reset();
    float process(float freqHz, float pulseWidth01, int waveform, int filterMode, float cutoffHz, float resPct, bool ringMod);

private:
    double sampleRate_ = 48000.0;
    double phase_ = 0.0;
    double modPhase_ = 0.0;
    uint32_t lfsr_ = 0x7FFFF8u;
    double lfsrHeld_ = 0.0;
    double ic1_ = 0.0, ic2_ = 0.0;
};

// ============================================================================
// 4. Karplus-Strong Plucked String
// ============================================================================
class KarplusSynth {
public:
    KarplusSynth();
    void setSampleRate(double sampleRate);
    void trigger(float freqHz, float brightPct);
    float process(float freqHz, float dampingPct);

private:
    static constexpr size_t kMaxDelay = 4096;
    std::vector<float> buf_;
    size_t writeIdx_ = 0;
    float prevOut_ = 0.0f;
    double sampleRate_ = 48000.0;
    NoiseGenerator noise_;
};

// ============================================================================
// 5. Wavetable Morph Synth
// ============================================================================
constexpr int kWavetableBankCount = 8;
const char* wavetableBankName(int index);

class WavetableSynth {
public:
    WavetableSynth();
    void setSampleRate(double sampleRate);
    void reset();
    float process(float freqHz, int bankIdx, float posPct, float scanSpeedPct);

private:
    double sampleRate_ = 48000.0;
    double phase_ = 0.0;
    double scanPhase_ = 0.0;
};

// ============================================================================
// 6. Lo-Fi DPCM Sampler
// ============================================================================
struct SamplerBuffer {
    std::vector<float> monoSamples;  // Left channel (or mono when rightSamples is empty)
    std::vector<float> rightSamples; // Optional Right channel for true full-fidelity stereo samples (SoundLab / Stereo WAV)
    int sampleRate = 48000;
    int rootMidi = 60;
    int nativeBits = 16;
    std::string fileName = "Built-In Retro Hit";
    bool loopEnabled = false;
    uint32_t loopStart = 0;
    uint32_t loopEnd = 0;
};

bool loadWavForSampler(const std::string& path, SamplerBuffer& outBuf, std::string* errOut = nullptr);
void setGlobalSamplerBuffer(std::shared_ptr<const SamplerBuffer> buf);
std::shared_ptr<const SamplerBuffer> getGlobalSamplerBuffer();

class LoFiSamplerSynth {
public:
    LoFiSamplerSynth();
    void setSampleRate(double sampleRate);
    void setSampleBuffer(std::shared_ptr<const SamplerBuffer> buf);
    void reset();
    float process(float freqHz, int rootMidi, float bitDepth);
    void processStereo(float& outL, float& outR, float freqHz, int rootMidi, float bitDepth);

private:
    double sampleRate_ = 48000.0;
    double playPos_ = 0.0;
    std::shared_ptr<const SamplerBuffer> buf_;
    std::vector<float> builtIn_;
};

} // namespace pw
