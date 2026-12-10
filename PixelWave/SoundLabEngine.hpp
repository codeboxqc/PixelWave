#pragma once

#include "AdLibSynth.hpp"
#include "RobotVoiceSynth.hpp"
#include "SoundLabPatch.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace pw {

class SoundLabEngine {
public:
    SoundLabEngine();

    void prepare(double sampleRate);
    void setPatch(const SoundLabPatch& patch);
    void trigger(int midiNote = -1, float velocity01 = 0.85f);
    void stop();
    void setPaused(bool paused);
    void setLoop(bool loop);

    bool isPlaying() const { return playing_; }
    bool isPaused() const { return paused_; }
    bool isLooping() const { return loop_; }
    double positionSec() const { return timeSec_; }

    // Real-time safe stereo render (zero allocations, zero locks)
    void renderStereo(float* outInterleaved, size_t frames);

    // Offline render for waveform/spectrum/spectrogram visualization, Tracker export, & WAV/MP3
    static void renderOffline(const SoundLabPatch& patch, int sampleRate, std::vector<float>& outInterleaved);

private:
    struct ModuleRuntime {
        double phase1 = 0.0;
        double phase2 = 0.0;
        double phase3 = 0.0;
        double lfoPhase = 0.0;
        double envVal = 0.0;
        int envStage = 0;
        // SVF Filter state (L/R)
        double ic1L = 0.0, ic2L = 0.0, ic1R = 0.0, ic2R = 0.0;
        // 3-band EQ biquad state (L/R)
        double eqL1 = 0.0, eqL2 = 0.0, eqR1 = 0.0, eqR2 = 0.0;
        // Compressor envelope
        double compEnv = 0.0;
        // Feedback / audio-rate previous output
        float prevL = 0.0f;
        float prevR = 0.0f;
        float outL = 0.0f;
        float outR = 0.0f;
        // Delay / Chorus / Flanger / PitchShifter ring buffer index
        size_t delayWrite = 0;
        std::vector<float> delayL;
        std::vector<float> delayR;
        // Granular / Noise S&H state
        double grainPos = 0.0;
        double grainPhase = 0.0;
        double noisePhase = 0.0;
        float noiseHeld = 0.0f;
        // Phaser allpass state
        std::array<double, 4> apL{};
        std::array<double, 4> apR{};

        void resetDsp();
    };

    struct CompiledConn {
        int srcIdx = -1;
        int modParamIdx = -1;
        float depth = 1.0f;
    };
    struct CompiledModRoute {
        SoundLabModSource source = SoundLabModSource::LFO1;
        int paramIdx = 0;
        float depth = 0.0f;
        int curve = 0;
    };

    void rebuildEvalOrder();
    float evalLfoWave(double ph, int wave, float shVal) const;
    float evalModSource(SoundLabModSource src, double dt) const;
    float evalCurve(float v, int curve) const;
    void triggerAdLibLayer(double midiOverride = -1.0);

    double sampleRate_ = 48000.0;
    SoundLabPatch patch_{};
    std::array<ModuleRuntime, kMaxSoundLabModules> rt_{};
    std::vector<int> evalOrder_; // Indices into patch_.modules
    std::array<std::vector<CompiledConn>, kMaxSoundLabModules> compiledConns_{};
    std::array<std::vector<CompiledModRoute>, kMaxSoundLabModules> compiledModRoutes_{};
    int fxInjectionIdx_ = -1; // First non-source FX module index to receive ADLIB/SAM/Robot/Sample layers

    // Global modulation & rhythmic sequencer state
    double lfo1Phase_ = 0.0;
    double lfo2Phase_ = 0.0;
    double stepPhase_ = 0.0;
    int lastStepIdx_ = -1;
    double stepTimeSec_ = 0.0;
    float stepVel_ = 1.0f;
    bool stepActive_ = true;
    double currentMidi_ = 45.0;
    double targetMidi_ = 45.0;
    double shPhase_ = 0.0;
    float shValue_ = 0.0f;
    float shSmooth_ = 0.0f;
    uint32_t rng_ = 0x534C4142u;
    double env1Val_ = 0.0, env2Val_ = 0.0;
    float lfo1Val_ = 0.0f, lfo2Val_ = 0.0f;

    // Reverb Schroeder comb/allpass buffers
    static constexpr int kNumCombs = 4;
    std::array<std::vector<float>, kNumCombs> revCombL_{};
    std::array<std::vector<float>, kNumCombs> revCombR_{};
    std::array<size_t, kNumCombs> revIdx_{};
    std::array<float, kNumCombs> revLpL_{};
    std::array<float, kNumCombs> revLpR_{};

    // ADLIB / OPL, SAM & Robot Voice layers
    AdLibSynth adlib_;
    bool adlibTriggered_ = false;
    SamSpeechSynth sam_;
    RobotVoiceSynth robot_;

    // Built-in fallback buffer & direct granular state for Sample/Granular layer
    std::vector<float> fallbackGrainBuf_;
    double directGrainPos_ = 0.0;
    double directGrainPhase_ = 0.0;

    bool playing_ = false;
    bool paused_ = false;
    bool loop_ = false;
    double timeSec_ = 0.0;
    int activeMidi_ = 45;
    float velocity_ = 0.85f;
};

} // namespace pw
