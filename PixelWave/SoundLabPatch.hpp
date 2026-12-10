#pragma once

#include "ExtraSynths.hpp"
#include "SynthParams.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace pw {

enum class SoundLabModuleType : int {
    Oscillator = 0,
    Wavetable,
    Noise,
    FmOperator,
    Envelope,
    LFO,
    Filter,
    Distortion,
    Saturation,
    Chorus,
    Flanger,
    Phaser,
    Delay,
    Reverb,
    Compressor,
    Equalizer,
    RingMod,
    Granular,
    WaveShaper,
    PitchShifter,
    StereoWidener,
    Output,
    Count
};

const char* soundLabModuleName(SoundLabModuleType type);
const char* soundLabModuleParamName(SoundLabModuleType type, int paramIdx);
int soundLabModuleParamCount(SoundLabModuleType type);
bool soundLabModuleIsSource(SoundLabModuleType type);

struct SoundLabModule {
    int id = 1;
    SoundLabModuleType type = SoundLabModuleType::Oscillator;
    std::string name;
    float posX = 40.0f;
    float posY = 40.0f;
    bool bypassed = false;
    // Normalized 0..1 parameter slots (mapped per module type)
    std::array<float, 6> params{0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
};

struct SoundLabConn {
    int fromId = 0;
    int toId = 0;
    int modParamIdx = -1; // -1 = Audio bus, 0..5 = modulate target module param
    float depth = 0.5f;   // -1..1 for modulation, 0..1.5 for audio gain
};

enum class SoundLabModSource : int {
    LFO1 = 0,
    LFO2,
    Env1,
    Env2,
    StepSeq,
    RandomSH,
    Velocity,
    KeyTrack,
    Macro1,
    Macro2,
    Macro3,
    Macro4,
    Count
};

const char* soundLabModSourceName(SoundLabModSource src);

struct SoundLabModRoute {
    SoundLabModSource source = SoundLabModSource::LFO1;
    int targetModuleId = 1;
    int targetParamIdx = 0;
    float depth = 0.35f; // -1..1
    int curve = 0;       // 0=Linear, 1=Exp, 2=S-Curve
    bool tempoSync = false;
};

struct SoundLabAdLibPatch {
    bool enabled = false;
    float mix = 0.5f;
    int algorithm = 0;      // 0=FM, 1=Additive
    int feedback = 3;       // 0..7
    int modMult = 2;        // 0..15
    int carMult = 1;        // 0..15
    int modLevel = 42;      // 0..63 (attenuation: lower = louder mod)
    int carLevel = 8;       // 0..63
    int modWave = 0;        // 0..7
    int carWave = 0;        // 0..7
    int modAtk = 14, modDec = 6, modSus = 4, modRel = 6;
    int carAtk = 14, carDec = 5, carSus = 7, carRel = 6;
};

struct SoundLabSampleSettings {
    bool enabled = false;
    bool granularEnabled = false;
    std::string wavPath;
    float pitchShiftSemis = 0.0f; // -24..+24
    float timeStretch = 1.0f;     // 0.25..4.0
    float grainSizeMs = 65.0f;    // 10..300
    float grainDensity = 0.6f;    // 0.1..1.0
    bool reverse = false;
    float loopStart01 = 0.0f;
    float loopEnd01 = 1.0f;
    float slicePos01 = 0.0f;
    float mix = 0.5f;
};

struct SoundLabSamLayer {
    bool enabled = false;
    std::string text = "PIXELWAVE";
    float speed = 1.0f;
    float mouth = 50.0f;
    float throat = 50.0f;
    float mix = 0.75f;
};

struct SoundLabRobotLayer {
    bool enabled = false;
    int preset = 0;
    float formantShift = 0.0f;
    float buzz = 65.0f;
    float ringMod = 30.0f;
    float mix = 0.75f;
};

constexpr int kMaxSoundLabModules = 24;
constexpr int kMaxSoundLabConns = 48;
constexpr int kMaxSoundLabModRoutes = 16;

struct SoundLabPatch {
    int version = 1;
    std::string id;
    std::string name = "Neon Disco Bass";
    std::string category = "Disco";
    bool favorite = false;

    float durationSec = 5.0f;     // 0.1..60.0 (5, 10, 15, 30, or custom)
    float masterVol = 0.82f;      // 0..1.5
    float pitchSemis = 0.0f;      // -24..+24
    float tempoBpm = 122.0f;
    bool tempoSync = true;
    int baseMidi = 45;            // A2 default audition note

    std::vector<SoundLabModule> modules;
    std::vector<SoundLabConn> connections;
    std::vector<SoundLabModRoute> modRoutes;

    std::array<float, 16> stepSeq{};
    std::array<int, 16> pitchSeq{};        // 16-step semitone offsets (-24..+24) for melodies/basslines/arps
    std::array<float, 16> gateSeq{};       // 16-step rhythmic gate/velocity (0=rest, >0=retrigger/accent)
    std::array<float, 4> macros{0.5f, 0.5f, 0.5f, 0.5f};
    float lfo1RateHz = 2.0f;
    float lfo2RateHz = 0.35f;
    int lfo1Wave = 0;                      // 0=Sine, 1=Tri, 2=SawUp, 3=SawDn, 4=Square, 5=S&H, 6=Chaos
    int lfo2Wave = 1;
    float subStepRate = 4.0f;              // Steps per beat (0=free drone, 1=qtr, 2=8th, 4=16th, 6=trip, 8=32nd)
    float pitchEnvSemis = 0.0f;            // -48..+48 semitones pitch sweep per trigger/step
    float pitchEnvDecaySec = 0.14f;        // 0.01..4.0 s
    float lfoPitchSemis = 0.0f;            // -24..+24 semitones continuous LFO pitch modulation
    float glideMs = 0.0f;                  // 0..400 ms portamento glide between steps
    bool routeLayersThroughFx = true;      // Feed ADLIB/SAM/Robot/Sample layers through modular FX graph

    SoundLabAdLibPatch adlib{};
    SoundLabSampleSettings sample{};
    SoundLabSamLayer sam{};
    SoundLabRobotLayer robot{};
    std::shared_ptr<const SamplerBuffer> sampleBuf;

    SoundLabPatch();
    void initDefaultPatch();
    void validate();
    int nextModuleId() const;
};

constexpr int kSoundLabCategoryCount = 11;
const char* soundLabCategoryName(int idx);

// High-entropy non-repeating seed generator (random_device + high-res clock + counter)
uint32_t nextSoundLabEntropySeed();

// Intelligent Sound Generator (prompt + category + seed -> genuinely distinct modular patches)
SoundLabPatch generateSoundLabPatch(const std::string& prompt, int categoryIdx, uint32_t seed, float durationSec);

// Wild Mutator: takes an existing patch and mutates its modulation, rhythm, pitch & timbre
SoundLabPatch mutateSoundLabPatch(const SoundLabPatch& src, uint32_t seed);

// Preset & Recovery Storage (<exe_dir>/soundlab_presets/*.pwlab.json)
std::string getSoundLabPresetDir();
bool saveSoundLabPreset(const SoundLabPatch& patch, std::string* errOut = nullptr);
bool saveSoundLabPresetToPath(const std::string& path, const SoundLabPatch& patch, std::string* errOut = nullptr);
bool loadSoundLabPresetFromPath(const std::string& path, SoundLabPatch& outPatch, std::string* errOut = nullptr);
std::vector<SoundLabPatch> loadAllSoundLabPresets();
bool deleteSoundLabPresetFile(const std::string& id);
void saveSoundLabAutosave(const SoundLabPatch& patch);
bool loadSoundLabAutosave(SoundLabPatch& outPatch);

// Undo / Redo Stack
class SoundLabUndoStack {
public:
    explicit SoundLabUndoStack(size_t maxDepth = 50) : maxDepth_(maxDepth) {}
    void reset(const SoundLabPatch& p);
    void push(const SoundLabPatch& p);
    bool canUndo() const { return cursor_ > 0; }
    bool canRedo() const { return cursor_ + 1 < history_.size(); }
    bool undo(SoundLabPatch& out);
    bool redo(SoundLabPatch& out);

private:
    size_t maxDepth_ = 50;
    std::vector<SoundLabPatch> history_;
    size_t cursor_ = 0;
};

} // namespace pw
