#include "SoundLabPatch.hpp"
#include "AdLibSynth.hpp"
#include "ProjectManager.hpp"
#include "RobotVoiceSynth.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <random>
#ifdef _WIN32
#include <windows.h>
#endif

namespace pw {

using json = nlohmann::json;

const char* soundLabModuleName(SoundLabModuleType type) {
    switch (type) {
        case SoundLabModuleType::Oscillator:    return "Oscillator";
        case SoundLabModuleType::Wavetable:     return "Wavetable";
        case SoundLabModuleType::Noise:         return "Noise Gen";
        case SoundLabModuleType::FmOperator:    return "FM Operator";
        case SoundLabModuleType::Envelope:      return "Envelope";
        case SoundLabModuleType::LFO:           return "LFO";
        case SoundLabModuleType::Filter:        return "Filter";
        case SoundLabModuleType::Distortion:    return "Distortion";
        case SoundLabModuleType::Saturation:    return "Saturation";
        case SoundLabModuleType::Chorus:        return "Chorus";
        case SoundLabModuleType::Flanger:       return "Flanger";
        case SoundLabModuleType::Phaser:        return "Phaser";
        case SoundLabModuleType::Delay:         return "Delay";
        case SoundLabModuleType::Reverb:        return "Reverb";
        case SoundLabModuleType::Compressor:    return "Compressor";
        case SoundLabModuleType::Equalizer:     return "Equalizer";
        case SoundLabModuleType::RingMod:       return "Ring Mod";
        case SoundLabModuleType::Granular:      return "Granular";
        case SoundLabModuleType::WaveShaper:    return "Wave Shaper";
        case SoundLabModuleType::PitchShifter:  return "Pitch Shifter";
        case SoundLabModuleType::StereoWidener: return "Stereo Widener";
        case SoundLabModuleType::Output:        return "Output";
        default:                                return "Unknown";
    }
}

int soundLabModuleParamCount(SoundLabModuleType type) {
    switch (type) {
        case SoundLabModuleType::Oscillator:    return 6; // Wave, PulseWidth, Detune, SubLvl, PitchSemi, Level
        case SoundLabModuleType::Wavetable:     return 4; // Bank, MorphPos, UnisonDetune, Level
        case SoundLabModuleType::Noise:         return 3; // Color, CrushRate, Level
        case SoundLabModuleType::FmOperator:    return 5; // Ratio, ModIndex, Feedback, Wave, Level
        case SoundLabModuleType::Envelope:      return 4; // Attack, Decay, Sustain, Release
        case SoundLabModuleType::LFO:           return 3; // Wave, Rate, Amount
        case SoundLabModuleType::Filter:        return 4; // Mode(LP/BP/HP/Notch), Cutoff, Resonance, Drive
        case SoundLabModuleType::Distortion:    return 3; // Drive, Tone, Mix
        case SoundLabModuleType::Saturation:    return 2; // Warmth, Mix
        case SoundLabModuleType::Chorus:        return 3; // Rate, Depth, Mix
        case SoundLabModuleType::Flanger:       return 3; // Rate, Feedback, Mix
        case SoundLabModuleType::Phaser:        return 3; // Rate, Depth, Feedback
        case SoundLabModuleType::Delay:         return 4; // Time, Feedback, PingPong, Mix
        case SoundLabModuleType::Reverb:        return 3; // Size, Damping, Mix
        case SoundLabModuleType::Compressor:    return 3; // Threshold, Ratio, Makeup
        case SoundLabModuleType::Equalizer:     return 3; // LowGain, MidGain, HighGain
        case SoundLabModuleType::RingMod:       return 3; // Freq, Shape, Mix
        case SoundLabModuleType::Granular:      return 4; // GrainSize, Density, Pitch, Mix
        case SoundLabModuleType::WaveShaper:    return 3; // Fold, Bias, Mix
        case SoundLabModuleType::PitchShifter:  return 3; // Semitones, Fine, Mix
        case SoundLabModuleType::StereoWidener: return 2; // Width, Pan
        case SoundLabModuleType::Output:        return 2; // Gain, Limiter
        default:                                return 2;
    }
}

const char* soundLabModuleParamName(SoundLabModuleType type, int paramIdx) {
    switch (type) {
        case SoundLabModuleType::Oscillator: {
            static const char* n[6] = {"Wave", "PulseWidth", "Detune", "SubLevel", "Pitch", "Level"};
            return n[std::clamp(paramIdx, 0, 5)];
        }
        case SoundLabModuleType::Wavetable: {
            static const char* n[4] = {"Bank", "MorphPos", "Unison", "Level"};
            return n[std::clamp(paramIdx, 0, 3)];
        }
        case SoundLabModuleType::Noise: {
            static const char* n[3] = {"Color", "CrushRate", "Level"};
            return n[std::clamp(paramIdx, 0, 2)];
        }
        case SoundLabModuleType::FmOperator: {
            static const char* n[5] = {"Ratio", "ModIndex", "Feedback", "Wave", "Level"};
            return n[std::clamp(paramIdx, 0, 4)];
        }
        case SoundLabModuleType::Envelope: {
            static const char* n[4] = {"Attack", "Decay", "Sustain", "Release"};
            return n[std::clamp(paramIdx, 0, 3)];
        }
        case SoundLabModuleType::LFO: {
            static const char* n[3] = {"Wave", "Rate", "Amount"};
            return n[std::clamp(paramIdx, 0, 2)];
        }
        case SoundLabModuleType::Filter: {
            static const char* n[4] = {"Mode", "Cutoff", "Resonance", "Drive"};
            return n[std::clamp(paramIdx, 0, 3)];
        }
        case SoundLabModuleType::Distortion: {
            static const char* n[3] = {"Drive", "Tone", "Mix"};
            return n[std::clamp(paramIdx, 0, 2)];
        }
        case SoundLabModuleType::Saturation: {
            static const char* n[2] = {"Warmth", "Mix"};
            return n[std::clamp(paramIdx, 0, 1)];
        }
        case SoundLabModuleType::Chorus: {
            static const char* n[3] = {"Rate", "Depth", "Mix"};
            return n[std::clamp(paramIdx, 0, 2)];
        }
        case SoundLabModuleType::Flanger: {
            static const char* n[3] = {"Rate", "Feedback", "Mix"};
            return n[std::clamp(paramIdx, 0, 2)];
        }
        case SoundLabModuleType::Phaser: {
            static const char* n[3] = {"Rate", "Depth", "Feedback"};
            return n[std::clamp(paramIdx, 0, 2)];
        }
        case SoundLabModuleType::Delay: {
            static const char* n[4] = {"Time", "Feedback", "Stereo", "Mix"};
            return n[std::clamp(paramIdx, 0, 3)];
        }
        case SoundLabModuleType::Reverb: {
            static const char* n[3] = {"RoomSize", "Damping", "Mix"};
            return n[std::clamp(paramIdx, 0, 2)];
        }
        case SoundLabModuleType::Compressor: {
            static const char* n[3] = {"Threshold", "Ratio", "Makeup"};
            return n[std::clamp(paramIdx, 0, 2)];
        }
        case SoundLabModuleType::Equalizer: {
            static const char* n[3] = {"Low", "Mid", "High"};
            return n[std::clamp(paramIdx, 0, 2)];
        }
        case SoundLabModuleType::RingMod: {
            static const char* n[3] = {"ModFreq", "Shape", "Mix"};
            return n[std::clamp(paramIdx, 0, 2)];
        }
        case SoundLabModuleType::Granular: {
            static const char* n[4] = {"GrainSize", "Density", "Pitch", "Mix"};
            return n[std::clamp(paramIdx, 0, 3)];
        }
        case SoundLabModuleType::WaveShaper: {
            static const char* n[3] = {"Wavefold", "Bias", "Mix"};
            return n[std::clamp(paramIdx, 0, 2)];
        }
        case SoundLabModuleType::PitchShifter: {
            static const char* n[3] = {"Semitones", "Fine", "Mix"};
            return n[std::clamp(paramIdx, 0, 2)];
        }
        case SoundLabModuleType::StereoWidener: {
            static const char* n[2] = {"Width", "Pan"};
            return n[std::clamp(paramIdx, 0, 1)];
        }
        case SoundLabModuleType::Output: {
            static const char* n[2] = {"Gain", "Limiter"};
            return n[std::clamp(paramIdx, 0, 1)];
        }
        default: return "Param";
    }
}

bool soundLabModuleIsSource(SoundLabModuleType type) {
    return type == SoundLabModuleType::Oscillator ||
           type == SoundLabModuleType::Wavetable ||
           type == SoundLabModuleType::Noise ||
           type == SoundLabModuleType::FmOperator ||
           type == SoundLabModuleType::Granular;
}

const char* soundLabModSourceName(SoundLabModSource src) {
    static const char* kNames[static_cast<int>(SoundLabModSource::Count)] = {
        "LFO 1", "LFO 2", "Env 1", "Env 2", "Step Seq", "Random S&H",
        "Velocity", "Key Track", "Macro 1", "Macro 2", "Macro 3", "Macro 4"
    };
    return kNames[std::clamp(static_cast<int>(src), 0, static_cast<int>(SoundLabModSource::Count) - 1)];
}

const char* soundLabCategoryName(int idx) {
    static const char* kCats[kSoundLabCategoryCount] = {
        "Disco", "Funk", "Bass", "Guitar", "Drums", "Synth",
        "Ambient", "Experimental", "Cinematic", "ADLIB", "Custom"
    };
    return kCats[std::clamp(idx, 0, kSoundLabCategoryCount - 1)];
}

uint32_t nextSoundLabEntropySeed() {
    static std::atomic<uint32_t> sCounter{1};
    static const uint32_t sHwSeed = []() {
        try {
            std::random_device rd;
            return rd() ^ (rd() << 16);
        } catch (...) {
            return 0x9E3779B9u;
        }
    }();
    const uint64_t t = static_cast<uint64_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    const uint32_t c = sCounter.fetch_add(0x9E3779B9u, std::memory_order_relaxed);
    uint32_t x = static_cast<uint32_t>(t ^ (t >> 32)) ^ sHwSeed ^ c;
    // Murmur3 / SplitMix32 avalanche
    x ^= x >> 16;
    x *= 0x85EBCA6Bu;
    x ^= x >> 13;
    x *= 0xC2B2AE35u;
    x ^= x >> 16;
    return (x == 0u) ? 0xA5A55A5Au : x;
}

SoundLabPatch::SoundLabPatch() {
    initDefaultPatch();
}

void SoundLabPatch::initDefaultPatch() {
    version = 2;
    id = "sl_default";
    name = "Neon Disco Bass";
    category = "Disco";
    favorite = false;
    durationSec = 5.0f;
    masterVol = 0.85f;
    pitchSemis = 0.0f;
    tempoBpm = 122.0f;
    tempoSync = true;
    baseMidi = 40;
    lfo1RateHz = 2.0f;
    lfo2RateHz = 0.4f;
    lfo1Wave = 0;
    lfo2Wave = 1;
    subStepRate = 4.0f;
    pitchEnvSemis = 0.0f;
    pitchEnvDecaySec = 0.12f;
    lfoPitchSemis = 0.0f;
    glideMs = 15.0f;
    routeLayersThroughFx = true;
    macros = {0.55f, 0.45f, 0.30f, 0.65f};
    stepSeq = {0.6f, 0.3f, 0.95f, 0.4f, 0.6f, 0.3f, 0.9f, 0.7f, 0.6f, 0.3f, 0.95f, 0.5f, 0.4f, 0.75f, 1.0f, 0.45f};
    pitchSeq = {0, 0, 12, 0, 0, 12, 10, 12, 3, 3, 15, 3, 5, 5, 7, 10};
    gateSeq  = {1.0f, 0.0f, 0.9f, 0.5f, 1.0f, 0.8f, 0.9f, 0.0f, 1.0f, 0.0f, 0.95f, 0.6f, 0.9f, 0.0f, 1.0f, 0.7f};

    modules.clear();
    connections.clear();
    modRoutes.clear();

    SoundLabModule osc{1, SoundLabModuleType::Oscillator, "Bass Osc", 40, 50, false, {0.52f, 0.35f, 0.20f, 0.55f, 0.5f, 0.9f}};
    SoundLabModule flt{2, SoundLabModuleType::Filter, "Reso LP", 230, 50, false, {0.0f, 0.36f, 0.62f, 0.30f, 0.5f, 0.5f}};
    SoundLabModule sat{3, SoundLabModuleType::Saturation, "Tape Warmth", 420, 50, false, {0.45f, 0.70f, 0.5f, 0.5f, 0.5f, 0.5f}};
    SoundLabModule chr{4, SoundLabModuleType::Chorus, "Wide Chorus", 610, 50, false, {0.32f, 0.45f, 0.35f, 0.5f, 0.5f, 0.5f}};
    SoundLabModule out{5, SoundLabModuleType::Output, "Output", 800, 50, false, {0.85f, 0.90f, 0.5f, 0.5f, 0.5f, 0.5f}};
    modules = {osc, flt, sat, chr, out};

    connections = {
        {1, 2, -1, 1.0f},
        {2, 3, -1, 1.0f},
        {3, 4, -1, 1.0f},
        {4, 5, -1, 1.0f}
    };

    modRoutes = {
        {SoundLabModSource::StepSeq, 2, 1, 0.40f, 0, true},
        {SoundLabModSource::Env1, 2, 1, 0.42f, 1, false},
        {SoundLabModSource::LFO1, 1, 1, 0.25f, 2, true}
    };
}

int SoundLabPatch::nextModuleId() const {
    int mx = 0;
    for (const auto& m : modules) mx = std::max(mx, m.id);
    return mx + 1;
}

void SoundLabPatch::validate() {
    version = 2;
    durationSec = std::clamp(std::isfinite(durationSec) ? durationSec : 5.0f, 0.1f, 60.0f);
    masterVol = std::clamp(std::isfinite(masterVol) ? masterVol : 0.85f, 0.0f, 1.5f);
    pitchSemis = std::clamp(std::isfinite(pitchSemis) ? pitchSemis : 0.0f, -24.0f, 24.0f);
    tempoBpm = std::clamp(std::isfinite(tempoBpm) ? tempoBpm : 122.0f, 40.0f, 240.0f);
    baseMidi = std::clamp(baseMidi, 12, 108);
    lfo1RateHz = std::clamp(std::isfinite(lfo1RateHz) ? lfo1RateHz : 2.0f, 0.05f, 40.0f);
    lfo2RateHz = std::clamp(std::isfinite(lfo2RateHz) ? lfo2RateHz : 0.4f, 0.05f, 40.0f);
    lfo1Wave = std::clamp(lfo1Wave, 0, 6);
    lfo2Wave = std::clamp(lfo2Wave, 0, 6);
    subStepRate = std::clamp(std::isfinite(subStepRate) ? subStepRate : 4.0f, 0.0f, 16.0f);
    pitchEnvSemis = std::clamp(std::isfinite(pitchEnvSemis) ? pitchEnvSemis : 0.0f, -48.0f, 48.0f);
    pitchEnvDecaySec = std::clamp(std::isfinite(pitchEnvDecaySec) ? pitchEnvDecaySec : 0.14f, 0.01f, 4.0f);
    lfoPitchSemis = std::clamp(std::isfinite(lfoPitchSemis) ? lfoPitchSemis : 0.0f, -24.0f, 24.0f);
    glideMs = std::clamp(std::isfinite(glideMs) ? glideMs : 0.0f, 0.0f, 400.0f);

    if (modules.size() > kMaxSoundLabModules) modules.resize(kMaxSoundLabModules);
    if (connections.size() > kMaxSoundLabConns) connections.resize(kMaxSoundLabConns);
    if (modRoutes.size() > kMaxSoundLabModRoutes) modRoutes.resize(kMaxSoundLabModRoutes);

    bool hasOut = false;
    for (auto& m : modules) {
        int t = static_cast<int>(m.type);
        if (t < 0 || t >= static_cast<int>(SoundLabModuleType::Count)) m.type = SoundLabModuleType::Oscillator;
        if (m.type == SoundLabModuleType::Output) hasOut = true;
        for (float& p : m.params) {
            if (!std::isfinite(p)) p = 0.5f;
            p = std::clamp(p, 0.0f, 1.0f);
        }
    }
    if (!hasOut) {
        SoundLabModule out;
        out.id = nextModuleId();
        out.type = SoundLabModuleType::Output;
        out.name = "Output";
        out.posX = 760.0f;
        out.posY = 80.0f;
        out.params = {0.85f, 0.90f, 0.5f, 0.5f, 0.5f, 0.5f};
        modules.push_back(out);
    }
    for (auto& c : connections) {
        if (!std::isfinite(c.depth)) c.depth = 0.5f;
        c.depth = std::clamp(c.depth, -1.5f, 1.5f);
    }
    for (auto& r : modRoutes) {
        if (!std::isfinite(r.depth)) r.depth = 0.0f;
        r.depth = std::clamp(r.depth, -1.0f, 1.0f);
        r.curve = std::clamp(r.curve, 0, 2);
    }
    for (float& s : stepSeq) {
        if (!std::isfinite(s)) s = 0.5f;
        s = std::clamp(s, 0.0f, 1.0f);
    }
    for (int& ps : pitchSeq) {
        ps = std::clamp(ps, -24, 24);
    }
    for (float& g : gateSeq) {
        if (!std::isfinite(g)) g = 1.0f;
        g = std::clamp(g, 0.0f, 1.0f);
    }
    for (float& m : macros) {
        if (!std::isfinite(m)) m = 0.5f;
        m = std::clamp(m, 0.0f, 1.0f);
    }
}

// ============================================================================
// Deep Multi-Archetype Procedural Sound Generator (NEVER THE SAME MODULATION!)
// ============================================================================
namespace {
struct SplitMixRng {
    uint32_t state;
    explicit SplitMixRng(uint32_t seed) : state(seed ? seed : 0xA5A55A5Au) {}
    uint32_t nextU32() {
        uint32_t z = (state += 0x9E3779B9u);
        z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
        z = (z ^ (z >> 13)) * 0xC2B2AE35u;
        return z ^ (z >> 16);
    }
    float f01() { return static_cast<float>(nextU32() >> 8) / static_cast<float>(0x01000000u); }
    float range(float lo, float hi) { return lo + (hi - lo) * f01(); }
    int rangeInt(int lo, int hi) {
        if (hi <= lo) return lo;
        return lo + static_cast<int>(nextU32() % static_cast<uint32_t>(hi - lo + 1));
    }
    bool chance(float prob) { return f01() < prob; }
};

bool hasWord(const std::string& hay, const char* word) {
    return hay.find(word) != std::string::npos;
}

struct ScaleDef {
    const char* name;
    int len;
    int notes[8];
};

static constexpr ScaleDef kScales[9] = {
    {"Minor",      7, {0, 2, 3, 5, 7, 8, 10, 12}},
    {"Dorian",     7, {0, 2, 3, 5, 7, 9, 10, 12}},
    {"Phrygian",   7, {0, 1, 3, 5, 7, 8, 10, 12}},
    {"Pentatonic", 5, {0, 3, 5, 7, 10, 12, 15, 17}},
    {"Major",      7, {0, 2, 4, 5, 7, 9, 11, 12}},
    {"Lydian",     7, {0, 2, 4, 6, 7, 9, 11, 12}},
    {"Hirajoshi",  5, {0, 2, 3, 7, 8, 12, 14, 15}},
    {"WholeTone",  6, {0, 2, 4, 6, 8, 10, 12, 14}},
    {"CyberHarm",  7, {0, 1, 4, 5, 7, 8, 11, 12}}
};

void fillMusicalSequence(SoundLabPatch& p, SplitMixRng& rng, const ScaleDef& sc, int style) {
    // style: 0=disco/funk octave bass, 1=acid 303 riff, 2=melodic arp, 3=fast chip chord arp, 4=syncopated groove, 5=chaos/glitch, 6=evolving drone/pad, 7=drum/perc rhythm
    if (style == 6) {
        p.subStepRate = 0.0f;
        p.pitchSeq.fill(0);
        p.gateSeq.fill(1.0f);
        for (int i = 0; i < 16; ++i) p.stepSeq[static_cast<size_t>(i)] = rng.range(0.15f, 0.95f);
        return;
    }
    if (style == 7) {
        static constexpr float kRates[3] = {2.0f, 4.0f, 6.0f};
        p.subStepRate = kRates[rng.rangeInt(0, 2)];
        const int groove = rng.rangeInt(0, 3);
        for (int i = 0; i < 16; ++i) {
            bool hit = false;
            if (groove == 0) hit = (i % 4 == 0) || (i == 14) || (i == 6 && rng.chance(0.5f));
            else if (groove == 1) hit = (i == 0 || i == 3 || i == 6 || i == 8 || i == 10 || i == 14);
            else if (groove == 2) hit = (i % 2 == 0) || rng.chance(0.35f);
            else hit = (i == 0 || i == 4 || i == 7 || i == 11 || i == 12 || i == 15);
            p.gateSeq[static_cast<size_t>(i)] = hit ? rng.range(0.65f, 1.0f) : 0.0f;
            p.pitchSeq[static_cast<size_t>(i)] = hit ? rng.rangeInt(-3, 5) : 0;
            p.stepSeq[static_cast<size_t>(i)] = hit ? rng.range(0.6f, 1.0f) : rng.range(0.05f, 0.35f);
        }
        return;
    }

    if (style == 3) {
        p.subStepRate = rng.chance(0.5f) ? 8.0f : 6.0f; // Fast 32nd/triplet chiptune arp!
        const int chord[4] = {0, sc.notes[2 % sc.len], sc.notes[4 % sc.len], 12};
        const int dir = rng.rangeInt(0, 2);
        for (int i = 0; i < 16; ++i) {
            int idx = (dir == 0) ? (i % 4) : ((dir == 1) ? (3 - (i % 4)) : rng.rangeInt(0, 3));
            p.pitchSeq[static_cast<size_t>(i)] = chord[idx] + ((i >= 8 && rng.chance(0.4f)) ? sc.notes[rng.rangeInt(1, 3) % sc.len] : 0);
            p.gateSeq[static_cast<size_t>(i)] = rng.chance(0.88f) ? rng.range(0.75f, 1.0f) : 0.0f;
            p.stepSeq[static_cast<size_t>(i)] = rng.range(0.25f, 1.0f);
        }
        return;
    }

    static constexpr float kRates[3] = {2.0f, 4.0f, 6.0f};
    p.subStepRate = (style == 0 || style == 1) ? 4.0f : kRates[rng.rangeInt(0, 2)];

    for (int i = 0; i < 16; ++i) {
        if (style == 0) {
            // Disco/Funk octave bassline
            const bool offbeat = (i % 2 == 1);
            const int deg = (i < 8) ? (rng.chance(0.65f) ? 0 : rng.rangeInt(0, 3)) : rng.rangeInt(0, sc.len - 1);
            const int oct = (offbeat && rng.chance(0.72f)) ? 12 : 0;
            p.pitchSeq[static_cast<size_t>(i)] = sc.notes[deg % sc.len] + oct;
            p.gateSeq[static_cast<size_t>(i)] = (i % 4 == 0 || rng.chance(0.72f)) ? rng.range(0.6f, 1.0f) : 0.0f;
            p.stepSeq[static_cast<size_t>(i)] = offbeat ? rng.range(0.65f, 1.0f) : rng.range(0.25f, 0.70f);
        } else if (style == 1) {
            // Acid 303 squelch riff
            const int deg = rng.rangeInt(0, sc.len - 1);
            const int oct = rng.chance(0.28f) ? 12 : (rng.chance(0.15f) ? -12 : 0);
            p.pitchSeq[static_cast<size_t>(i)] = sc.notes[deg] + oct;
            p.gateSeq[static_cast<size_t>(i)] = (i == 0 || rng.chance(0.78f)) ? rng.range(0.55f, 1.0f) : 0.0f;
            p.stepSeq[static_cast<size_t>(i)] = rng.chance(0.35f) ? rng.range(0.85f, 1.0f) : rng.range(0.15f, 0.55f);
        } else if (style == 2) {
            // Melodic arpeggio / synth lead riff
            const int deg = (i % 2 == 0) ? rng.rangeInt(0, sc.len - 1) : ((i + rng.rangeInt(1, 3)) % sc.len);
            const int oct = rng.chance(0.30f) ? 12 : 0;
            p.pitchSeq[static_cast<size_t>(i)] = sc.notes[deg] + oct;
            p.gateSeq[static_cast<size_t>(i)] = (i % 4 == 0 || rng.chance(0.68f)) ? rng.range(0.65f, 1.0f) : 0.0f;
            p.stepSeq[static_cast<size_t>(i)] = rng.range(0.2f, 0.95f);
        } else if (style == 4) {
            // Syncopated rhythmic stabs / guitar / brass
            const bool active = (i == 0 || i == 3 || i == 6 || i == 10 || i == 12 || rng.chance(0.30f));
            const int deg = rng.rangeInt(0, sc.len - 1);
            p.pitchSeq[static_cast<size_t>(i)] = sc.notes[deg];
            p.gateSeq[static_cast<size_t>(i)] = active ? rng.range(0.7f, 1.0f) : 0.0f;
            p.stepSeq[static_cast<size_t>(i)] = active ? rng.range(0.55f, 1.0f) : rng.range(0.1f, 0.35f);
        } else {
            // Chaos / Glitch / Alien micro-jumps
            p.pitchSeq[static_cast<size_t>(i)] = rng.rangeInt(-15, 19);
            p.gateSeq[static_cast<size_t>(i)] = rng.chance(0.65f) ? rng.range(0.45f, 1.0f) : 0.0f;
            p.stepSeq[static_cast<size_t>(i)] = rng.f01();
        }
    }
    p.gateSeq[0] = std::max(0.85f, p.gateSeq[0]); // Always trigger on step 0!
}

void applyRandomOplPatch(SoundLabPatch& p, SplitMixRng& rng, int forcedIdx = -1) {
    const int apIdx = (forcedIdx >= 0) ? (forcedIdx % kAdLibPatchCount) : rng.rangeInt(0, kAdLibPatchCount - 1);
    const auto& op = getAdLibPatch(apIdx);
    p.adlib.enabled = true;
    p.adlib.mix = rng.range(0.45f, 0.95f);
    p.adlib.algorithm = op.feedConn & 0x01;
    p.adlib.feedback = (op.feedConn >> 1) & 0x07;
    p.adlib.modMult = op.modChar & 0x0F;
    p.adlib.carMult = op.carChar & 0x0F;
    p.adlib.modLevel = op.modScale & 0x3F;
    p.adlib.carLevel = op.carScale & 0x3F;
    p.adlib.modAtk = (op.modAttack >> 4) & 0x0F;
    p.adlib.modDec = op.modAttack & 0x0F;
    p.adlib.modSus = (op.modSustain >> 4) & 0x0F;
    p.adlib.modRel = op.modSustain & 0x0F;
    p.adlib.carAtk = (op.carAttack >> 4) & 0x0F;
    p.adlib.carDec = op.carAttack & 0x0F;
    p.adlib.carSus = (op.carSustain >> 4) & 0x0F;
    p.adlib.carRel = op.carSustain & 0x0F;
    p.adlib.modWave = op.modWave & 0x07;
    p.adlib.carWave = op.carWave & 0x07;
}
} // namespace

SoundLabPatch generateSoundLabPatch(const std::string& prompt, int categoryIdx, uint32_t seed, float durationSec) {
    SplitMixRng rng(seed ^ 0x51A7BEEFu);

    std::string low;
    for (unsigned char c : prompt) low.push_back(static_cast<char>(std::tolower(c)));

    int cat = std::clamp(categoryIdx, 0, kSoundLabCategoryCount - 1);
    if (hasWord(low, "disco")) cat = 0;
    else if (hasWord(low, "funk")) cat = 1;
    else if (hasWord(low, "bass") || hasWord(low, "acid") || hasWord(low, "303")) cat = 2;
    else if (hasWord(low, "guitar") || hasWord(low, "pluck") || hasWord(low, "harp")) cat = 3;
    else if (hasWord(low, "drum") || hasWord(low, "kick") || hasWord(low, "snare") || hasWord(low, "hat") || hasWord(low, "perc")) cat = 4;
    else if (hasWord(low, "ambient") || hasWord(low, "mysterious") || hasWord(low, "pad") || hasWord(low, "evolv") || hasWord(low, "space")) cat = 6;
    else if (hasWord(low, "glitch") || hasWord(low, "random") || hasWord(low, "expect") || hasWord(low, "modular") || hasWord(low, "exper") || hasWord(low, "robot") || hasWord(low, "alien") || hasWord(low, "wild")) cat = 7;
    else if (hasWord(low, "cinema") || hasWord(low, "futur") || hasWord(low, "laser") || hasWord(low, "riser") || hasWord(low, "sci")) cat = 8;
    else if (hasWord(low, "adlib") || hasWord(low, "opl") || hasWord(low, "fm")) cat = 9;
    else if (hasWord(low, "synth") || hasWord(low, "1980") || hasWord(low, "lead") || hasWord(low, "arp") || hasWord(low, "chip")) cat = 5;

    const ScaleDef& sc = kScales[rng.rangeInt(0, 8)];

    SoundLabPatch p;
    p.modules.clear();
    p.connections.clear();
    p.modRoutes.clear();
    p.adlib = SoundLabAdLibPatch{};
    p.sample = SoundLabSampleSettings{};
    p.sam = SoundLabSamLayer{};
    p.robot = SoundLabRobotLayer{};
    p.category = soundLabCategoryName(cat);
    p.durationSec = std::clamp(durationSec, 0.2f, 60.0f);
    p.tempoBpm = (cat == 0 || cat == 1) ? rng.range(112.0f, 130.0f) : rng.range(85.0f, 160.0f);
    p.tempoSync = rng.chance(0.75f);
    p.lfo1RateHz = rng.range(0.25f, 11.0f);
    p.lfo2RateHz = rng.range(0.08f, 3.2f);
    p.lfo1Wave = rng.rangeInt(0, 6);
    p.lfo2Wave = rng.rangeInt(0, 6);
    p.pitchEnvSemis = 0.0f;
    p.pitchEnvDecaySec = rng.range(0.05f, 0.55f);
    p.lfoPitchSemis = 0.0f;
    p.glideMs = 0.0f;
    p.routeLayersThroughFx = true;
    p.macros = {rng.range(0.2f, 0.9f), rng.range(0.2f, 0.9f), rng.range(0.2f, 0.9f), rng.range(0.2f, 0.9f)};

    // Pick a distinct synthesis archetype (0..13) — even within the SAME category, vary across multiple radically different architectures!
    int arch = 0;
    if (cat == 0 || cat == 1 || cat == 2) {
        // Bass / Disco / Funk: rotate between Acid 303, FM Slap Bass, Wavetable Growl, Disco Octave Supersaw, OPL Hybrid Bass
        static constexpr int kBassArchs[5] = {0, 1, 2, 3, 10};
        arch = hasWord(low, "acid") || hasWord(low, "303") ? 1 : kBassArchs[rng.rangeInt(0, 4)];
    } else if (cat == 3) {
        arch = rng.chance(0.55f) ? 4 : 5; // Plucked String Riff vs Sci-Fi Flanged FM Guitar
    } else if (cat == 4) {
        arch = 6; // Dynamic Drum Groove / Kick / Snare / Metallic Perc
    } else if (cat == 5) {
        static constexpr int kSynthArchs[4] = {7, 8, 9, 1};
        arch = kSynthArchs[rng.rangeInt(0, 3)]; // 80s Supersaw Arp, FM DX Bell Arp, Fast Chiptune SID Arp, Acid Lead
    } else if (cat == 6) {
        arch = rng.chance(0.5f) ? 11 : 12; // Evolving Cosmic Pad vs Shimmering Granular Soundscape
    } else if (cat == 8) {
        arch = rng.chance(0.55f) ? 13 : 11; // Cinematic Sci-Fi Riser/Drop/Laser vs Horizon Pad
    } else if (cat == 9) {
        arch = 10; // ADLIB OPL2/OPL3 Hybrid routed through FX!
    } else {
        // Experimental / Custom: ANY of the 15 wild archetypes including Glitch, Vocal Robot, SAM Cyber, Chaos FM, Acid, Granular, OPL!
        arch = rng.rangeInt(0, 14);
    }

    int id = 1;
    auto addMod = [&](SoundLabModuleType t, const char* nm, float x, float y, std::array<float, 6> prms) -> int {
        SoundLabModule m;
        m.id = id++;
        m.type = t;
        m.name = nm;
        m.posX = x;
        m.posY = y;
        m.params = prms;
        p.modules.push_back(m);
        return m.id;
    };

    // Helper: add 2 varied FX modules between `prevId` and `outId`
    auto addRandomFxChain = [&](int srcId, int outId, float startX, int modeHint) {
        static constexpr SoundLabModuleType kFxA[5] = {
            SoundLabModuleType::Distortion, SoundLabModuleType::Saturation, SoundLabModuleType::WaveShaper,
            SoundLabModuleType::Phaser, SoundLabModuleType::RingMod
        };
        static constexpr SoundLabModuleType kFxB[5] = {
            SoundLabModuleType::Chorus, SoundLabModuleType::Flanger, SoundLabModuleType::Delay,
            SoundLabModuleType::Reverb, SoundLabModuleType::PitchShifter
        };
        const SoundLabModuleType tA = kFxA[(modeHint >= 0) ? (modeHint % 5) : rng.rangeInt(0, 4)];
        const SoundLabModuleType tB = kFxB[rng.rangeInt(0, 4)];
        const int fxA = addMod(tA, soundLabModuleName(tA), startX, 80,
            {rng.range(0.25f, 0.85f), rng.range(0.25f, 0.80f), rng.range(0.40f, 0.85f), rng.range(0.3f, 0.7f), 0.5f, 0.5f});
        const int fxB = addMod(tB, soundLabModuleName(tB), startX + 185.0f, 80,
            {rng.range(0.22f, 0.82f), rng.range(0.30f, 0.78f), rng.range(0.35f, 0.80f), rng.range(0.30f, 0.65f), 0.5f, 0.5f});
        p.connections.push_back({srcId, fxA, -1, 1.0f});
        p.connections.push_back({fxA, fxB, -1, 1.0f});
        p.connections.push_back({fxB, outId, -1, 1.0f});
        // Add live modulation to one FX parameter!
        p.modRoutes.push_back({
            static_cast<SoundLabModSource>(rng.rangeInt(0, 5)),
            fxA, 0, rng.range(-0.55f, 0.65f), rng.rangeInt(0, 2), true
        });
        return fxA;
    };

    const char* titleBase = "Modular Sound";
    switch (arch) {
        case 0: { // Disco Octave / Funk Slap Bassline
            p.baseMidi = rng.rangeInt(31, 43);
            p.glideMs = rng.range(0.0f, 35.0f);
            p.pitchEnvSemis = rng.chance(0.4f) ? rng.range(5.0f, 12.0f) : 0.0f;
            p.pitchEnvDecaySec = rng.range(0.02f, 0.07f);
            fillMusicalSequence(p, rng, sc, 0);
            titleBase = (cat == 1) ? "Funk Slap Groove" : "Disco Octave Bass";
            const int osc1 = addMod(SoundLabModuleType::Oscillator, "Bass Osc", 40, 30,
                {rng.range(0.42f, 0.95f), rng.range(0.15f, 0.65f), rng.range(0.12f, 0.50f), rng.range(0.45f, 0.90f), 0.5f, 0.92f});
            const int fm1 = addMod(SoundLabModuleType::FmOperator, "Slap FM", 40, 165,
                {rng.range(0.08f, 0.35f), rng.range(0.3f, 0.85f), rng.range(0.15f, 0.65f), rng.f01(), 0.60f, 0.5f});
            const int flt = addMod(SoundLabModuleType::Filter, "Funk Filter", 230, 80,
                {rng.chance(0.75f) ? 0.0f : 0.35f, rng.range(0.18f, 0.45f), rng.range(0.50f, 0.86f), rng.range(0.25f, 0.70f), 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 80, {0.88f, 0.92f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{osc1, flt, -1, 0.85f}, {fm1, flt, -1, 0.55f}};
            addRandomFxChain(flt, out, 415.0f, rng.rangeInt(0, 3));
            p.modRoutes.push_back({SoundLabModSource::Env1, flt, 1, rng.range(0.35f, 0.68f), 1, false});
            p.modRoutes.push_back({SoundLabModSource::StepSeq, flt, 1, rng.range(0.25f, 0.55f), 0, true});
            p.modRoutes.push_back({SoundLabModSource::LFO1, osc1, 1, rng.range(-0.4f, 0.4f), 2, true});
            if (rng.chance(0.4f)) applyRandomOplPatch(p, rng);
            break;
        }
        case 1: { // Acid 303 Squelch Sequence
            p.baseMidi = rng.rangeInt(33, 48);
            p.glideMs = rng.range(28.0f, 95.0f);
            p.pitchEnvSemis = rng.chance(0.35f) ? rng.range(-12.0f, 12.0f) : 0.0f;
            p.pitchEnvDecaySec = rng.range(0.03f, 0.12f);
            fillMusicalSequence(p, rng, sc, 1);
            titleBase = "Acid 303 Squelch";
            const int osc1 = addMod(SoundLabModuleType::Oscillator, "303 Saw/Sqr", 40, 60,
                {rng.chance(0.5f) ? 0.50f : 0.72f, rng.range(0.20f, 0.55f), rng.range(0.05f, 0.25f), rng.range(0.2f, 0.6f), 0.5f, 0.95f});
            const int flt = addMod(SoundLabModuleType::Filter, "Acid Reso", 230, 60,
                {rng.chance(0.7f) ? 0.0f : 0.35f, rng.range(0.14f, 0.35f), rng.range(0.72f, 0.95f), rng.range(0.45f, 0.85f), 0.5f, 0.5f});
            const int ws = addMod(SoundLabModuleType::WaveShaper, "Acid Fold", 420, 60,
                {rng.range(0.25f, 0.75f), rng.range(0.35f, 0.65f), rng.range(0.45f, 0.85f), 0.5f, 0.5f, 0.5f});
            const int del = addMod(SoundLabModuleType::Delay, "Acid Echo", 605, 60,
                {rng.range(0.2f, 0.65f), rng.range(0.35f, 0.72f), 0.85f, rng.range(0.25f, 0.55f), 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 60, {0.88f, 0.94f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{osc1, flt, -1, 1.0f}, {flt, ws, -1, 1.0f}, {ws, del, -1, 1.0f}, {del, out, -1, 1.0f}};
            p.modRoutes = {
                {SoundLabModSource::Env1, flt, 1, rng.range(0.45f, 0.80f), 1, false},
                {SoundLabModSource::StepSeq, flt, 1, rng.range(0.25f, 0.55f), 0, true},
                {SoundLabModSource::LFO2, flt, 2, rng.range(0.15f, 0.35f), 2, false},
                {SoundLabModSource::LFO1, ws, 0, rng.range(0.20f, 0.55f), 0, true}
            };
            break;
        }
        case 2: { // Wavetable Wobble / Dubstep Growl Bass
            p.baseMidi = rng.rangeInt(28, 40);
            p.lfo1RateHz = rng.range(1.5f, 8.5f);
            p.lfoPitchSemis = rng.chance(0.45f) ? rng.range(-3.0f, 3.0f) : 0.0f;
            fillMusicalSequence(p, rng, sc, rng.chance(0.6f) ? 4 : 0);
            titleBase = "Wavetable Wobble Growl";
            const int wt = addMod(SoundLabModuleType::Wavetable, "Growl Wave", 40, 40,
                {rng.range(0.20f, 0.99f), rng.range(0.15f, 0.85f), rng.range(0.25f, 0.80f), 0.95f, 0.5f, 0.5f});
            const int flt = addMod(SoundLabModuleType::Filter, "Wobble Filter", 230, 40,
                {rng.chance(0.5f) ? 0.0f : 0.35f, rng.range(0.20f, 0.50f), rng.range(0.55f, 0.90f), 0.65f, 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 80, {0.88f, 0.94f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{wt, flt, -1, 1.0f}};
            addRandomFxChain(flt, out, 415.0f, 0);
            p.modRoutes.push_back({SoundLabModSource::LFO1, wt, 1, rng.range(0.45f, 0.85f), 2, true});
            p.modRoutes.push_back({SoundLabModSource::LFO1, flt, 1, rng.range(0.38f, 0.72f), 2, true});
            p.modRoutes.push_back({SoundLabModSource::StepSeq, wt, 0, rng.range(-0.35f, 0.35f), 0, true});
            break;
        }
        case 3: { // Chained 2-Op Audio-Rate FM Bass / Reese
            p.baseMidi = rng.rangeInt(32, 46);
            p.glideMs = rng.range(15.0f, 80.0f);
            fillMusicalSequence(p, rng, sc, rng.rangeInt(0, 2));
            titleBase = "Deep FM Reese";
            const int fmMod = addMod(SoundLabModuleType::FmOperator, "FM Modulator", 40, 40,
                {rng.range(0.05f, 0.65f), rng.range(0.2f, 0.7f), rng.range(0.3f, 0.85f), rng.f01(), 0.95f, 0.5f});
            const int fmCar = addMod(SoundLabModuleType::FmOperator, "FM Carrier", 220, 40,
                {rng.range(0.04f, 0.25f), rng.range(0.45f, 0.95f), rng.range(0.1f, 0.55f), rng.f01(), 0.90f, 0.5f});
            const int flt = addMod(SoundLabModuleType::Filter, "FM Filter", 400, 40,
                {0.0f, rng.range(0.30f, 0.68f), rng.range(0.35f, 0.75f), 0.35f, 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 80, {0.88f, 0.92f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{fmMod, fmCar, -1, 1.0f}, {fmCar, flt, -1, 1.0f}};
            addRandomFxChain(flt, out, 560.0f, 1);
            p.modRoutes.push_back({SoundLabModSource::Env1, fmCar, 1, rng.range(0.35f, 0.75f), 1, false});
            p.modRoutes.push_back({SoundLabModSource::LFO2, fmMod, 2, rng.range(0.25f, 0.60f), 2, false});
            break;
        }
        case 4:
        case 5: { // Original Plucked / Electric / Sci-Fi Guitar Riff
            const bool sciFi = (arch == 5) || hasWord(low, "futur");
            p.baseMidi = rng.rangeInt(46, 62);
            p.pitchEnvSemis = sciFi ? rng.range(-5.0f, 7.0f) : rng.range(0.0f, 2.0f);
            p.pitchEnvDecaySec = rng.range(0.02f, 0.09f);
            fillMusicalSequence(p, rng, sc, rng.chance(0.5f) ? 4 : 2);
            titleBase = sciFi ? "Cyber Flanged Guitar" : "Plucked Harmonic Guitar";
            const int wt = addMod(SoundLabModuleType::Wavetable, "String Harmonics", 40, 30,
                {rng.range(0.0f, 0.75f), rng.range(0.2f, 0.85f), rng.range(0.15f, 0.55f), 0.92f, 0.5f, 0.5f});
            const int ns = addMod(SoundLabModuleType::Noise, "Pick Attack", 40, 165,
                {rng.range(0.35f, 0.85f), rng.range(0.1f, 0.6f), 0.55f, 0.5f, 0.5f, 0.5f});
            const int env = addMod(SoundLabModuleType::Envelope, "Pluck Env", 210, 80,
                {0.01f, rng.range(0.12f, 0.40f), rng.range(0.05f, 0.35f), rng.range(0.10f, 0.35f), 0.5f, 0.5f});
            const int flt = addMod(SoundLabModuleType::Filter, "Body Reso", 380, 80,
                {sciFi ? 0.35f : 0.0f, rng.range(0.38f, 0.72f), rng.range(0.40f, 0.78f), sciFi ? 0.65f : 0.30f, 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 80, {0.86f, 0.90f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{wt, env, -1, 0.92f}, {ns, env, -1, 0.40f}, {env, flt, -1, 1.0f}};
            addRandomFxChain(flt, out, 550.0f, sciFi ? 3 : 1);
            p.modRoutes.push_back({SoundLabModSource::Env1, flt, 1, rng.range(0.40f, 0.70f), 1, false});
            p.modRoutes.push_back({SoundLabModSource::Env1, ns, 2, 0.80f, 1, false});
            p.modRoutes.push_back({SoundLabModSource::LFO1, wt, 1, rng.range(0.25f, 0.60f), 2, true});
            break;
        }
        case 6: { // Punchy Electronic / Industrial Drums & Percussion Groove
            const int drumType = hasWord(low, "kick") ? 0 : (hasWord(low, "snare") ? 1 : (hasWord(low, "hat") ? 2 : rng.rangeInt(0, 3)));
            p.baseMidi = (drumType == 0) ? rng.rangeInt(30, 38) : ((drumType == 1) ? rng.rangeInt(44, 54) : rng.rangeInt(56, 72));
            p.pitchEnvSemis = (drumType == 0) ? rng.range(24.0f, 44.0f) : ((drumType == 1) ? rng.range(10.0f, 24.0f) : rng.range(-12.0f, 18.0f));
            p.pitchEnvDecaySec = (drumType == 0) ? rng.range(0.035f, 0.095f) : rng.range(0.015f, 0.06f);
            fillMusicalSequence(p, rng, sc, 7);
            static constexpr const char* kDrumTitles[4] = {"Sub Punch Kick", "Crushed Electro Snare", "Metallic FM HiHat", "Industrial Perc Loop"};
            titleBase = kDrumTitles[drumType];
            const int body = addMod(drumType >= 2 ? SoundLabModuleType::FmOperator : SoundLabModuleType::Oscillator, "Drum Body", 40, 30,
                {drumType == 0 ? 0.05f : rng.range(0.15f, 0.90f), rng.range(0.4f, 0.9f), rng.range(0.2f, 0.8f), rng.f01(), 0.50f, 0.95f});
            const int ns = addMod(SoundLabModuleType::Noise, "Drum Snap", 40, 165,
                {drumType == 0 ? 0.15f : rng.range(0.55f, 0.98f), rng.range(0.1f, 0.75f), drumType == 0 ? 0.30f : 0.92f, 0.5f, 0.5f, 0.5f});
            const int env = addMod(SoundLabModuleType::Envelope, "Drum Snap Env", 220, 80,
                {0.002f, drumType == 2 ? 0.06f : rng.range(0.08f, 0.28f), 0.02f, 0.05f, 0.5f, 0.5f});
            const int drv = addMod(SoundLabModuleType::Distortion, "Drum Crunch", 400, 80,
                {rng.range(0.30f, 0.85f), rng.range(0.45f, 0.90f), rng.range(0.50f, 0.85f), 0.5f, 0.5f, 0.5f});
            const int eq = addMod(SoundLabModuleType::Equalizer, "Punch EQ", 585, 80,
                {drumType == 0 ? 0.88f : 0.35f, 0.55f, drumType >= 1 ? 0.85f : 0.45f, 0.5f, 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 80, {0.92f, 0.96f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{body, env, -1, 0.95f}, {ns, env, -1, drumType == 0 ? 0.30f : 0.85f}, {env, drv, -1, 1.0f}, {drv, eq, -1, 1.0f}, {eq, out, -1, 1.0f}};
            p.modRoutes.push_back({SoundLabModSource::StepSeq, drv, 0, rng.range(0.20f, 0.50f), 0, true});
            p.modRoutes.push_back({SoundLabModSource::Env1, ns, 1, rng.range(-0.5f, 0.5f), 1, false});
            break;
        }
        case 7: { // 1980s Supersaw Synthwave Arp / Lead
            p.baseMidi = rng.rangeInt(50, 67);
            p.glideMs = rng.range(0.0f, 25.0f);
            p.lfoPitchSemis = rng.range(0.15f, 0.65f);
            fillMusicalSequence(p, rng, sc, 2);
            titleBase = "Neon 80s Supersaw Arp";
            const int osc1 = addMod(SoundLabModuleType::Oscillator, "Supersaw 1", 40, 30,
                {rng.chance(0.5f) ? 0.55f : 0.92f, rng.range(0.2f, 0.8f), rng.range(0.45f, 0.95f), 0.35f, 0.50f, 0.85f});
            const int osc2 = addMod(SoundLabModuleType::Oscillator, "Fifth/Oct Osc", 40, 165,
                {rng.range(0.45f, 0.82f), rng.range(0.25f, 0.75f), rng.range(0.30f, 0.80f), 0.15f, rng.chance(0.5f) ? 0.75f : 0.645f, 0.55f});
            const int flt = addMod(SoundLabModuleType::Filter, "Juno Filter", 230, 80,
                {0.0f, rng.range(0.30f, 0.65f), rng.range(0.35f, 0.72f), 0.30f, 0.5f, 0.5f});
            const int chr = addMod(SoundLabModuleType::Chorus, "Juno Chorus", 415, 80,
                {rng.range(0.25f, 0.55f), rng.range(0.50f, 0.85f), 0.65f, 0.5f, 0.5f, 0.5f});
            const int del = addMod(SoundLabModuleType::Delay, "Ping-Pong", 600, 80,
                {rng.range(0.25f, 0.70f), rng.range(0.40f, 0.68f), 0.90f, 0.45f, 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 80, {0.86f, 0.92f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{osc1, flt, -1, 0.80f}, {osc2, flt, -1, 0.55f}, {flt, chr, -1, 1.0f}, {chr, del, -1, 1.0f}, {del, out, -1, 1.0f}};
            p.modRoutes = {
                {SoundLabModSource::Env1, flt, 1, rng.range(0.35f, 0.65f), 1, false},
                {SoundLabModSource::LFO1, osc1, 1, 0.40f, 2, true},
                {SoundLabModSource::LFO2, flt, 1, rng.range(0.20f, 0.45f), 2, false}
            };
            break;
        }
        case 8: { // Crystal FM Bell / DX Kalimbaphone Arp
            p.baseMidi = rng.rangeInt(55, 74);
            fillMusicalSequence(p, rng, sc, 2);
            titleBase = "Crystal FM Bell Arp";
            const int fm1 = addMod(SoundLabModuleType::FmOperator, "Bell Mod", 40, 30,
                {rng.range(0.55f, 0.98f), rng.range(0.3f, 0.8f), rng.range(0.1f, 0.5f), rng.f01(), 0.95f, 0.5f});
            const int fm2 = addMod(SoundLabModuleType::FmOperator, "Bell Carrier", 220, 30,
                {rng.range(0.06f, 0.20f), rng.range(0.50f, 0.95f), rng.range(0.05f, 0.35f), rng.range(0.0f, 0.5f), 0.90f, 0.5f});
            const int env = addMod(SoundLabModuleType::Envelope, "Bell Decay", 400, 30,
                {0.003f, rng.range(0.18f, 0.55f), 0.08f, rng.range(0.25f, 0.60f), 0.5f, 0.5f});
            const int rev = addMod(SoundLabModuleType::Reverb, "Glass Hall", 585, 30,
                {rng.range(0.65f, 0.92f), rng.range(0.25f, 0.55f), 0.62f, 0.5f, 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 80, {0.86f, 0.92f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{fm1, fm2, -1, 1.0f}, {fm2, env, -1, 1.0f}, {env, rev, -1, 1.0f}, {rev, out, -1, 1.0f}};
            p.modRoutes = {
                {SoundLabModSource::Env1, fm2, 1, rng.range(0.45f, 0.85f), 1, false},
                {SoundLabModSource::RandomSH, fm1, 0, rng.range(0.10f, 0.35f), 0, true}
            };
            break;
        }
        case 9: { // Fast 32nd-Note Chiptune / SID Arcade Arp
            p.baseMidi = rng.rangeInt(48, 66);
            fillMusicalSequence(p, rng, sc, 3);
            titleBase = "Hyper SID Chip Arp";
            const int osc1 = addMod(SoundLabModuleType::Oscillator, "SID Pulse", 40, 30,
                {0.72f, rng.range(0.12f, 0.50f), rng.range(0.05f, 0.25f), 0.40f, 0.50f, 0.92f});
            const int ns = addMod(SoundLabModuleType::Noise, "8-Bit Crush", 40, 165,
                {rng.range(0.4f, 0.9f), rng.range(0.55f, 0.95f), 0.28f, 0.5f, 0.5f, 0.5f});
            const int flt = addMod(SoundLabModuleType::Filter, "SID Resonator", 230, 80,
                {rng.range(0.0f, 0.65f), rng.range(0.35f, 0.72f), rng.range(0.55f, 0.88f), 0.40f, 0.5f, 0.5f});
            const int del = addMod(SoundLabModuleType::Delay, "Arcade Echo", 450, 80,
                {rng.range(0.18f, 0.45f), 0.55f, 0.92f, 0.42f, 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 80, {0.88f, 0.92f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{osc1, flt, -1, 0.90f}, {ns, flt, -1, 0.30f}, {flt, del, -1, 1.0f}, {del, out, -1, 1.0f}};
            p.modRoutes = {
                {SoundLabModSource::LFO1, osc1, 1, rng.range(0.35f, 0.65f), 0, true},
                {SoundLabModSource::StepSeq, flt, 1, rng.range(0.30f, 0.60f), 0, true}
            };
            break;
        }
        case 10: { // Vintage ADLIB OPL2/3 Patch Routed THROUGH Modular FX & Sequencer!
            const int apIdx = rng.rangeInt(0, kAdLibPatchCount - 1);
            const auto& op = getAdLibPatch(apIdx);
            applyRandomOplPatch(p, rng, apIdx);
            p.adlib.mix = 1.0f;
            p.baseMidi = rng.rangeInt(40, 66);
            fillMusicalSequence(p, rng, sc, rng.rangeInt(0, 4));
            titleBase = op.name;
            const int flt = addMod(SoundLabModuleType::Filter, "OPL Mod Filter", 200, 80,
                {rng.chance(0.75f) ? 0.0f : 0.35f, rng.range(0.45f, 0.85f), rng.range(0.25f, 0.70f), 0.25f, 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 80, {0.90f, 0.94f, 0.5f, 0.5f, 0.5f, 0.5f});
            addRandomFxChain(flt, out, 400.0f, -1);
            p.modRoutes.push_back({SoundLabModSource::LFO1, flt, 1, rng.range(0.20f, 0.55f), 2, true});
            p.modRoutes.push_back({SoundLabModSource::StepSeq, flt, 2, rng.range(0.15f, 0.45f), 0, true});
            break;
        }
        case 11: { // Mysterious Evolving Cosmic Pad
            p.baseMidi = rng.rangeInt(45, 62);
            p.lfo1RateHz = rng.range(0.12f, 1.4f);
            p.lfo2RateHz = rng.range(0.07f, 0.55f);
            p.lfoPitchSemis = rng.range(0.15f, 1.2f);
            fillMusicalSequence(p, rng, sc, 6); // Free evolving drone!
            titleBase = "Cosmic Evolving Pad";
            const int wt = addMod(SoundLabModuleType::Wavetable, "Nebula Wave", 40, 30,
                {rng.range(0.15f, 0.99f), rng.range(0.1f, 0.7f), rng.range(0.5f, 0.95f), 0.85f, 0.5f, 0.5f});
            const int osc = addMod(SoundLabModuleType::Oscillator, "Fifth Shimmer", 40, 165,
                {rng.range(0.0f, 0.6f), 0.5f, rng.range(0.4f, 0.9f), 0.45f, 0.645f, 0.45f});
            const int ph = addMod(SoundLabModuleType::Phaser, "Orbit Phaser", 230, 80,
                {rng.range(0.08f, 0.40f), 0.85f, 0.70f, 0.5f, 0.5f, 0.5f});
            const int flt = addMod(SoundLabModuleType::Filter, "Liquid Filter", 415, 80,
                {rng.chance(0.65f) ? 0.0f : 0.35f, rng.range(0.25f, 0.60f), rng.range(0.45f, 0.78f), 0.20f, 0.5f, 0.5f});
            const int rev = addMod(SoundLabModuleType::Reverb, "Infinite Hall", 600, 80,
                {rng.range(0.78f, 0.98f), rng.range(0.20f, 0.50f), 0.72f, 0.5f, 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 80, {0.84f, 0.90f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{wt, ph, -1, 0.85f}, {osc, ph, -1, 0.50f}, {ph, flt, -1, 1.0f}, {flt, rev, -1, 1.0f}, {rev, out, -1, 1.0f}};
            p.modRoutes = {
                {SoundLabModSource::LFO2, wt, 1, rng.range(0.55f, 0.90f), 2, false},
                {SoundLabModSource::LFO1, flt, 1, rng.range(0.35f, 0.65f), 2, false},
                {SoundLabModSource::Env2, rev, 2, 0.35f, 2, false},
                {SoundLabModSource::RandomSH, flt, 2, 0.25f, 0, true}
            };
            break;
        }
        case 12: { // Shimmering Granular Cloud & Pitch-Shifted Texture
            p.baseMidi = rng.rangeInt(48, 68);
            p.lfo1RateHz = rng.range(0.2f, 2.2f);
            fillMusicalSequence(p, rng, sc, rng.chance(0.5f) ? 6 : 2);
            titleBase = "Granular Shimmer Cloud";
            p.sample.granularEnabled = true;
            p.sample.grainSizeMs = rng.range(22.0f, 190.0f);
            p.sample.grainDensity = rng.range(0.25f, 0.95f);
            p.sample.pitchShiftSemis = rng.range(-12.0f, 12.0f);
            p.sample.reverse = rng.chance(0.45f);
            p.sample.mix = 0.80f;
            const int gr = addMod(SoundLabModuleType::Granular, "Grain Swarm", 40, 50,
                {rng.range(0.1f, 0.85f), rng.range(0.2f, 0.95f), rng.range(0.25f, 0.80f), 0.90f, 0.5f, 0.5f});
            const int ps = addMod(SoundLabModuleType::PitchShifter, "Octave Shimmer", 230, 50,
                {rng.chance(0.5f) ? 0.75f : 0.25f, 0.5f, rng.range(0.45f, 0.80f), 0.5f, 0.5f, 0.5f});
            const int flt = addMod(SoundLabModuleType::Filter, "Cloud Filter", 415, 50,
                {rng.range(0.0f, 0.6f), rng.range(0.35f, 0.75f), rng.range(0.35f, 0.72f), 0.20f, 0.5f, 0.5f});
            const int rev = addMod(SoundLabModuleType::Reverb, "Deep Space", 600, 50, {0.90f, 0.35f, 0.75f, 0.5f, 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 50, {0.86f, 0.92f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{gr, ps, -1, 1.0f}, {ps, flt, -1, 1.0f}, {flt, rev, -1, 1.0f}, {rev, out, -1, 1.0f}};
            p.modRoutes = {
                {SoundLabModSource::LFO1, gr, 0, rng.range(0.30f, 0.65f), 2, false},
                {SoundLabModSource::LFO2, gr, 2, rng.range(-0.45f, 0.45f), 2, false},
                {SoundLabModSource::RandomSH, flt, 1, rng.range(0.25f, 0.55f), 0, true}
            };
            break;
        }
        case 13: { // Sci-Fi Cinematic Riser / Sub Drop / Alien Laser
            const int fxKind = rng.rangeInt(0, 2); // 0=Riser, 1=Sub Drop, 2=Alien Laser/Siren
            p.baseMidi = (fxKind == 1) ? rng.rangeInt(28, 38) : rng.rangeInt(46, 66);
            p.pitchEnvSemis = (fxKind == 0) ? rng.range(-36.0f, -18.0f) : ((fxKind == 1) ? rng.range(24.0f, 44.0f) : rng.range(18.0f, 42.0f));
            p.pitchEnvDecaySec = (fxKind == 2) ? rng.range(0.08f, 0.35f) : rng.range(0.8f, std::min(3.5f, p.durationSec * 0.8f));
            p.lfoPitchSemis = (fxKind == 2) ? rng.range(4.0f, 16.0f) : rng.range(0.5f, 4.0f);
            p.lfo1RateHz = (fxKind == 2) ? rng.range(5.0f, 18.0f) : rng.range(0.5f, 5.0f);
            fillMusicalSequence(p, rng, sc, (fxKind == 2) ? 4 : 6);
            static constexpr const char* kSciTitles[3] = {"Hyper Warp Riser", "Cinematic Sub Impact", "Alien Laser Mod"};
            titleBase = kSciTitles[fxKind];
            const int osc = addMod(SoundLabModuleType::Oscillator, "Beam Osc", 40, 30,
                {rng.range(0.2f, 0.95f), rng.range(0.15f, 0.85f), rng.range(0.35f, 0.95f), 0.65f, 0.5f, 0.90f});
            const int rm = addMod(SoundLabModuleType::RingMod, "Plasma Ring", 230, 30,
                {rng.range(0.15f, 0.85f), rng.f01(), rng.range(0.45f, 0.90f), 0.5f, 0.5f, 0.5f});
            const int ph = addMod(SoundLabModuleType::Phaser, "Warp Phaser", 415, 30,
                {rng.range(0.25f, 0.85f), 0.88f, 0.78f, 0.5f, 0.5f, 0.5f});
            const int rev = addMod(SoundLabModuleType::Reverb, "Starship Hall", 600, 30, {0.88f, 0.30f, 0.62f, 0.5f, 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 30, {0.88f, 0.95f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{osc, rm, -1, 1.0f}, {rm, ph, -1, 1.0f}, {ph, rev, -1, 1.0f}, {rev, out, -1, 1.0f}};
            p.modRoutes = {
                {SoundLabModSource::Env2, rm, 0, rng.range(-0.75f, 0.75f), 1, false},
                {SoundLabModSource::LFO1, ph, 0, rng.range(0.35f, 0.75f), 2, false},
                {SoundLabModSource::RandomSH, osc, 1, 0.50f, 0, true}
            };
            break;
        }
        default: { // Case 14: Glitch / Cyber Robot / SAM Vocal / Chaos Modular Lab
            p.baseMidi = rng.rangeInt(36, 68);
            p.lfo1RateHz = rng.range(2.5f, 16.0f);
            p.lfoPitchSemis = rng.chance(0.5f) ? rng.range(1.5f, 9.0f) : 0.0f;
            p.pitchEnvSemis = rng.range(-18.0f, 24.0f);
            p.pitchEnvDecaySec = rng.range(0.03f, 0.25f);
            fillMusicalSequence(p, rng, sc, rng.chance(0.55f) ? 5 : 4);

            const int wildFlavor = rng.rangeInt(0, 2); // 0=Chaos Wavefold/Ring, 1=Robot Vocoder Groove, 2=SAM Cyber Speech FX
            if (wildFlavor == 1) {
                p.robot.enabled = true;
                p.robot.preset = rng.rangeInt(0, kRobotPresetCount - 1);
                p.robot.formantShift = rng.range(-40.0f, 40.0f);
                p.robot.buzz = rng.range(45.0f, 100.0f);
                p.robot.ringMod = rng.range(25.0f, 95.0f);
                p.robot.mix = 0.95f;
                titleBase = robotPresetName(p.robot.preset);
            } else if (wildFlavor == 2) {
                static constexpr const char* kWords[8] = {"PIXELWAVE", "EXTERMINATE", "SYSTEM ONLINE", "CYBER FUNK", "FUTURE BASS", "HYPER DRIVE", "SIGNAL LOST", "END WORLD"};
                p.sam.enabled = true;
                p.sam.text = kWords[rng.rangeInt(0, 7)];
                p.sam.speed = rng.range(0.65f, 1.50f);
                p.sam.mouth = rng.range(20.0f, 90.0f);
                p.sam.throat = rng.range(20.0f, 90.0f);
                p.sam.mix = 0.95f;
                titleBase = "Cyber SAM Vocoder";
            } else {
                titleBase = "Modular Chaos Glitch";
            }

            const int fm = addMod(SoundLabModuleType::FmOperator, "Chaos FM", 40, 30,
                {rng.f01(), rng.range(0.5f, 0.98f), rng.range(0.4f, 0.90f), rng.f01(), (wildFlavor == 0) ? 0.85f : 0.35f, 0.5f});
            const int ws = addMod(SoundLabModuleType::WaveShaper, "Alien Fold", 230, 30,
                {rng.range(0.35f, 0.95f), rng.range(0.2f, 0.8f), 0.78f, 0.5f, 0.5f, 0.5f});
            const int rm = addMod(SoundLabModuleType::RingMod, "Glitch Ring", 415, 30,
                {rng.range(0.15f, 0.90f), rng.f01(), rng.range(0.35f, 0.85f), 0.5f, 0.5f, 0.5f});
            const int del = addMod(SoundLabModuleType::Delay, "Stutter Delay", 600, 30,
                {rng.range(0.08f, 0.55f), 0.70f, 0.95f, 0.52f, 0.5f, 0.5f});
            const int out = addMod(SoundLabModuleType::Output, "Output", 790, 30, {0.86f, 0.94f, 0.5f, 0.5f, 0.5f, 0.5f});
            p.connections = {{fm, ws, -1, 1.0f}, {ws, rm, -1, 0.90f}, {rm, del, -1, 1.0f}, {del, out, -1, 1.0f}};
            p.modRoutes = {
                {SoundLabModSource::RandomSH, fm, 0, rng.range(0.45f, 0.85f), 0, true},
                {SoundLabModSource::StepSeq, ws, 0, rng.range(0.35f, 0.75f), 0, true},
                {SoundLabModSource::LFO1, rm, 0, rng.range(0.40f, 0.80f), rng.rangeInt(0, 2), true},
                {SoundLabModSource::Env1, del, 0, rng.range(-0.35f, 0.35f), 1, false}
            };
            break;
        }
    }

    char tagBuf[16];
    std::snprintf(tagBuf, sizeof(tagBuf), " #%03X", rng.nextU32() & 0xFFFu);
    p.name = std::string(sc.name) + " " + titleBase + tagBuf;

    char idBuf[32];
    std::snprintf(idBuf, sizeof(idBuf), "sl_%08X", rng.nextU32());
    p.id = idBuf;
    p.validate();
    return p;
}

SoundLabPatch mutateSoundLabPatch(const SoundLabPatch& src, uint32_t seed) {
    SplitMixRng rng(seed ^ 0xCAFEBABEu);
    SoundLabPatch p = src;
    const ScaleDef& sc = kScales[rng.rangeInt(0, 8)];

    // Mutate tempo, LFOs, pitch envelope, glide, and rhythmic sequence
    p.baseMidi = std::clamp(p.baseMidi + rng.rangeInt(-7, 7), 24, 78);
    p.lfo1RateHz = rng.range(0.25f, 14.0f);
    p.lfo2RateHz = rng.range(0.08f, 4.0f);
    p.lfo1Wave = rng.rangeInt(0, 6);
    p.lfo2Wave = rng.rangeInt(0, 6);
    p.pitchEnvSemis = rng.chance(0.55f) ? rng.range(-24.0f, 30.0f) : 0.0f;
    p.pitchEnvDecaySec = rng.range(0.03f, 0.65f);
    p.lfoPitchSemis = rng.chance(0.45f) ? rng.range(-6.0f, 6.0f) : 0.0f;
    p.glideMs = rng.chance(0.5f) ? rng.range(10.0f, 120.0f) : 0.0f;
    fillMusicalSequence(p, rng, sc, rng.rangeInt(0, 6));

    // Mutate module parameters cleanly without breaking audio routing
    for (auto& m : p.modules) {
        if (m.type == SoundLabModuleType::Output) continue;
        const int cnt = soundLabModuleParamCount(m.type);
        for (int k = 0; k < cnt; ++k) {
            if (m.type == SoundLabModuleType::Oscillator && k == 5) continue; // Keep level audible
            if (m.type == SoundLabModuleType::Wavetable && k == 3) continue;
            if (m.type == SoundLabModuleType::FmOperator && k == 4) continue;
            if (rng.chance(0.70f)) {
                m.params[static_cast<size_t>(k)] = std::clamp(m.params[static_cast<size_t>(k)] + rng.range(-0.42f, 0.42f), 0.02f, 0.98f);
            }
        }
    }

    // Mutate modulation matrix sources, depths & curves
    for (auto& r : p.modRoutes) {
        if (rng.chance(0.55f)) r.source = static_cast<SoundLabModSource>(rng.rangeInt(0, 6));
        r.depth = std::clamp(rng.range(-0.85f, 0.85f), -0.95f, 0.95f);
        r.curve = rng.rangeInt(0, 2);
    }

    // Optionally flip/mutate OPL2 or Granular accent layer
    if (p.adlib.enabled) {
        applyRandomOplPatch(p, rng);
    } else if (rng.chance(0.25f)) {
        applyRandomOplPatch(p, rng);
        p.adlib.mix = rng.range(0.30f, 0.65f);
    }

    char tagBuf[24];
    std::snprintf(tagBuf, sizeof(tagBuf), " [Mut %03X]", rng.nextU32() & 0xFFFu);
    const size_t cut = p.name.find(" [Mut ");
    if (cut != std::string::npos) p.name.resize(cut);
    p.name += tagBuf;

    char idBuf[32];
    std::snprintf(idBuf, sizeof(idBuf), "sl_%08X", rng.nextU32());
    p.id = idBuf;
    p.validate();
    return p;
}

// ============================================================================
// Versioned JSON Preset & Autosave Storage
// ============================================================================
std::string getSoundLabPresetDir() {
    return ProjectManager::getWritableAppSubdir("soundlab_presets");
}

namespace {
json patchToJson(const SoundLabPatch& p) {
    json j;
    j["application"] = "PixelWave SoundLab";
    j["version"] = p.version;
    j["id"] = p.id;
    j["name"] = p.name;
    j["category"] = p.category;
    j["favorite"] = p.favorite;
    j["durationSec"] = p.durationSec;
    j["masterVol"] = p.masterVol;
    j["pitchSemis"] = p.pitchSemis;
    j["tempoBpm"] = p.tempoBpm;
    j["tempoSync"] = p.tempoSync;
    j["baseMidi"] = p.baseMidi;
    j["lfo1RateHz"] = p.lfo1RateHz;
    j["lfo2RateHz"] = p.lfo2RateHz;
    j["lfo1Wave"] = p.lfo1Wave;
    j["lfo2Wave"] = p.lfo2Wave;
    j["subStepRate"] = p.subStepRate;
    j["pitchEnvSemis"] = p.pitchEnvSemis;
    j["pitchEnvDecaySec"] = p.pitchEnvDecaySec;
    j["lfoPitchSemis"] = p.lfoPitchSemis;
    j["glideMs"] = p.glideMs;
    j["routeLayersThroughFx"] = p.routeLayersThroughFx;
    j["stepSeq"] = p.stepSeq;
    j["pitchSeq"] = p.pitchSeq;
    j["gateSeq"] = p.gateSeq;
    j["macros"] = p.macros;

    json mods = json::array();
    for (const auto& m : p.modules) {
        mods.push_back({{"id", m.id}, {"type", static_cast<int>(m.type)}, {"name", m.name},
                        {"x", m.posX}, {"y", m.posY}, {"byp", m.bypassed}, {"p", m.params}});
    }
    j["modules"] = std::move(mods);

    json conns = json::array();
    for (const auto& c : p.connections) {
        conns.push_back({{"from", c.fromId}, {"to", c.toId}, {"mod", c.modParamIdx}, {"depth", c.depth}});
    }
    j["connections"] = std::move(conns);

    json routes = json::array();
    for (const auto& r : p.modRoutes) {
        routes.push_back({{"src", static_cast<int>(r.source)}, {"tgt", r.targetModuleId},
                          {"prm", r.targetParamIdx}, {"depth", r.depth}, {"curve", r.curve}, {"sync", r.tempoSync}});
    }
    j["modRoutes"] = std::move(routes);

    j["adlib"] = {
        {"enabled", p.adlib.enabled}, {"mix", p.adlib.mix}, {"alg", p.adlib.algorithm},
        {"fb", p.adlib.feedback}, {"mMult", p.adlib.modMult}, {"cMult", p.adlib.carMult},
        {"mLvl", p.adlib.modLevel}, {"cLvl", p.adlib.carLevel}, {"mWave", p.adlib.modWave}, {"cWave", p.adlib.carWave},
        {"mAtk", p.adlib.modAtk}, {"mDec", p.adlib.modDec}, {"mSus", p.adlib.modSus}, {"mRel", p.adlib.modRel},
        {"cAtk", p.adlib.carAtk}, {"cDec", p.adlib.carDec}, {"cSus", p.adlib.carSus}, {"cRel", p.adlib.carRel}
    };
    j["sample"] = {
        {"enabled", p.sample.enabled}, {"gran", p.sample.granularEnabled}, {"wavPath", p.sample.wavPath}, {"pitch", p.sample.pitchShiftSemis},
        {"stretch", p.sample.timeStretch}, {"gSize", p.sample.grainSizeMs}, {"gDens", p.sample.grainDensity},
        {"rev", p.sample.reverse}, {"l0", p.sample.loopStart01}, {"l1", p.sample.loopEnd01},
        {"slice", p.sample.slicePos01}, {"mix", p.sample.mix}
    };
    j["sam"] = {
        {"enabled", p.sam.enabled}, {"text", p.sam.text}, {"speed", p.sam.speed},
        {"mouth", p.sam.mouth}, {"throat", p.sam.throat}, {"mix", p.sam.mix}
    };
    j["robot"] = {
        {"enabled", p.robot.enabled}, {"preset", p.robot.preset}, {"formant", p.robot.formantShift},
        {"buzz", p.robot.buzz}, {"ring", p.robot.ringMod}, {"mix", p.robot.mix}
    };
    return j;
}

bool jsonToPatch(const json& j, SoundLabPatch& out) {
    if (!j.is_object()) return false;
    SoundLabPatch p;
    p.version = j.value("version", 1);
    p.id = j.value("id", "");
    p.name = j.value("name", "Loaded Sound");
    p.category = j.value("category", "Custom");
    p.favorite = j.value("favorite", false);
    p.durationSec = j.value("durationSec", 5.0f);
    p.masterVol = j.value("masterVol", 0.85f);
    p.pitchSemis = j.value("pitchSemis", 0.0f);
    p.tempoBpm = j.value("tempoBpm", 122.0f);
    p.tempoSync = j.value("tempoSync", true);
    p.baseMidi = j.value("baseMidi", 45);
    p.lfo1RateHz = j.value("lfo1RateHz", 2.0f);
    p.lfo2RateHz = j.value("lfo2RateHz", 0.4f);
    p.lfo1Wave = j.value("lfo1Wave", 0);
    p.lfo2Wave = j.value("lfo2Wave", 1);
    p.subStepRate = j.value("subStepRate", 0.0f); // v1 backward-compat: 0 if absent
    p.pitchEnvSemis = j.value("pitchEnvSemis", 0.0f);
    p.pitchEnvDecaySec = j.value("pitchEnvDecaySec", 0.14f);
    p.lfoPitchSemis = j.value("lfoPitchSemis", 0.0f);
    p.glideMs = j.value("glideMs", 0.0f);
    p.routeLayersThroughFx = j.value("routeLayersThroughFx", true);
    p.pitchSeq.fill(0);
    p.gateSeq.fill(1.0f);

    if (j.contains("stepSeq") && j["stepSeq"].is_array() && j["stepSeq"].size() == 16) {
        p.stepSeq = j["stepSeq"].get<std::array<float, 16>>();
    }
    if (j.contains("pitchSeq") && j["pitchSeq"].is_array() && j["pitchSeq"].size() == 16) {
        p.pitchSeq = j["pitchSeq"].get<std::array<int, 16>>();
    }
    if (j.contains("gateSeq") && j["gateSeq"].is_array() && j["gateSeq"].size() == 16) {
        p.gateSeq = j["gateSeq"].get<std::array<float, 16>>();
    }
    if (j.contains("macros") && j["macros"].is_array() && j["macros"].size() == 4) {
        p.macros = j["macros"].get<std::array<float, 4>>();
    }
    if (j.contains("modules") && j["modules"].is_array()) {
        p.modules.clear();
        for (const auto& mj : j["modules"]) {
            SoundLabModule m;
            m.id = mj.value("id", 1);
            m.type = static_cast<SoundLabModuleType>(mj.value("type", 0));
            m.name = mj.value("name", soundLabModuleName(m.type));
            m.posX = mj.value("x", 40.0f);
            m.posY = mj.value("y", 40.0f);
            m.bypassed = mj.value("byp", false);
            if (mj.contains("p") && mj["p"].is_array() && mj["p"].size() == 6) {
                m.params = mj["p"].get<std::array<float, 6>>();
            }
            p.modules.push_back(std::move(m));
        }
    }
    if (j.contains("connections") && j["connections"].is_array()) {
        p.connections.clear();
        for (const auto& cj : j["connections"]) {
            p.connections.push_back({cj.value("from", 0), cj.value("to", 0), cj.value("mod", -1), cj.value("depth", 1.0f)});
        }
    }
    if (j.contains("modRoutes") && j["modRoutes"].is_array()) {
        p.modRoutes.clear();
        for (const auto& rj : j["modRoutes"]) {
            p.modRoutes.push_back({
                static_cast<SoundLabModSource>(std::clamp(rj.value("src", 0), 0, static_cast<int>(SoundLabModSource::Count) - 1)),
                rj.value("tgt", 1), rj.value("prm", 0), rj.value("depth", 0.3f), rj.value("curve", 0), rj.value("sync", false)
            });
        }
    }
    if (j.contains("adlib") && j["adlib"].is_object()) {
        const auto& a = j["adlib"];
        p.adlib.enabled = a.value("enabled", false);
        p.adlib.mix = a.value("mix", 0.5f);
        p.adlib.algorithm = a.value("alg", 0);
        p.adlib.feedback = a.value("fb", 3);
        p.adlib.modMult = a.value("mMult", 2);
        p.adlib.carMult = a.value("cMult", 1);
        p.adlib.modLevel = a.value("mLvl", 42);
        p.adlib.carLevel = a.value("cLvl", 8);
        p.adlib.modWave = a.value("mWave", 0);
        p.adlib.carWave = a.value("cWave", 0);
        p.adlib.modAtk = a.value("mAtk", 14); p.adlib.modDec = a.value("mDec", 6); p.adlib.modSus = a.value("mSus", 4); p.adlib.modRel = a.value("mRel", 6);
        p.adlib.carAtk = a.value("cAtk", 14); p.adlib.carDec = a.value("cDec", 5); p.adlib.carSus = a.value("cSus", 7); p.adlib.carRel = a.value("cRel", 6);
    }
    if (j.contains("sample") && j["sample"].is_object()) {
        const auto& s = j["sample"];
        p.sample.enabled = s.value("enabled", false);
        p.sample.granularEnabled = s.value("gran", false);
        p.sample.wavPath = s.value("wavPath", "");
        p.sample.pitchShiftSemis = s.value("pitch", 0.0f);
        p.sample.timeStretch = s.value("stretch", 1.0f);
        p.sample.grainSizeMs = s.value("gSize", 65.0f);
        p.sample.grainDensity = s.value("gDens", 0.6f);
        p.sample.reverse = s.value("rev", false);
        p.sample.loopStart01 = s.value("l0", 0.0f);
        p.sample.loopEnd01 = s.value("l1", 1.0f);
        p.sample.slicePos01 = s.value("slice", 0.0f);
        p.sample.mix = s.value("mix", 0.5f);
        std::error_code wavEc;
        if (!p.sample.wavPath.empty() && std::filesystem::is_regular_file(p.sample.wavPath, wavEc) && !wavEc) {
            auto sb = std::make_shared<SamplerBuffer>();
            if (loadWavForSampler(p.sample.wavPath, *sb, nullptr)) p.sampleBuf = sb;
        }
    }
    if (j.contains("sam") && j["sam"].is_object()) {
        const auto& s = j["sam"];
        p.sam.enabled = s.value("enabled", false);
        p.sam.text = s.value("text", std::string("PIXELWAVE"));
        p.sam.speed = s.value("speed", 1.0f);
        p.sam.mouth = s.value("mouth", 50.0f);
        p.sam.throat = s.value("throat", 50.0f);
        p.sam.mix = s.value("mix", 0.75f);
    }
    if (j.contains("robot") && j["robot"].is_object()) {
        const auto& r = j["robot"];
        p.robot.enabled = r.value("enabled", false);
        p.robot.preset = r.value("preset", 0);
        p.robot.formantShift = r.value("formant", 0.0f);
        p.robot.buzz = r.value("buzz", 65.0f);
        p.robot.ringMod = r.value("ring", 30.0f);
        p.robot.mix = r.value("mix", 0.75f);
    }
    p.validate();
    out = std::move(p);
    return true;
}
} // namespace

bool saveSoundLabPresetToPath(const std::string& path, const SoundLabPatch& patch, std::string* errOut) {
    try {
        const std::filesystem::path fp(path);
        if (fp.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(fp.parent_path(), ec);
        }
        std::ofstream ofs(fp);
        if (!ofs) {
            if (errOut) *errOut = "Cannot write Sound Lab preset: " + path;
            return false;
        }
        ofs << patchToJson(patch).dump(2);
        return ofs.good();
    } catch (const std::exception& e) {
        if (errOut) *errOut = e.what();
        return false;
    }
}

bool saveSoundLabPreset(const SoundLabPatch& patch, std::string* errOut) {
    std::string slug;
    for (unsigned char c : patch.name) {
        if (std::isalnum(c) || c == '_' || c == '-') slug.push_back(static_cast<char>(c));
        else if (c == ' ') slug.push_back('_');
    }
    if (slug.empty()) slug = "soundlab_preset";
    const std::filesystem::path fp = std::filesystem::path(getSoundLabPresetDir()) / (slug + ".pwlab.json");
    return saveSoundLabPresetToPath(fp.string(), patch, errOut);
}

bool loadSoundLabPresetFromPath(const std::string& path, SoundLabPatch& outPatch, std::string* errOut) {
    try {
        std::error_code ec;
        if (std::filesystem::is_directory(path, ec)) {
            if (errOut) *errOut = "Path is a folder, not a preset file: " + path;
            return false;
        }
        std::ifstream ifs(path);
        if (!ifs) {
            if (errOut) *errOut = "Cannot open preset: " + path;
            return false;
        }
        json j = json::parse(ifs);
        if (!jsonToPatch(j, outPatch)) {
            if (errOut) *errOut = "Invalid Sound Lab preset format.";
            return false;
        }
        return true;
    } catch (const std::exception& e) {
        if (errOut) *errOut = e.what();
        return false;
    }
}

std::vector<SoundLabPatch> loadAllSoundLabPresets() {
    std::vector<SoundLabPatch> out;
    try {
        std::error_code ec;
        const std::filesystem::path dir(getSoundLabPresetDir());
        if (!std::filesystem::exists(dir, ec) || ec || !std::filesystem::is_directory(dir, ec)) return out;
        std::vector<std::filesystem::path> files;
        std::filesystem::directory_iterator it(dir, std::filesystem::directory_options::skip_permission_denied, ec);
        std::filesystem::directory_iterator end;
        for (; !ec && it != end; it.increment(ec)) {
            std::error_code entryEc;
            if (!it->is_regular_file(entryEc) || entryEc) continue;
            const std::string fn = it->path().filename().string();
            if (fn == "autosave.pwlab.json") continue;
            if (fn.size() > 11 && fn.compare(fn.size() - 11, 11, ".pwlab.json") == 0) {
                files.push_back(it->path());
            }
        }
        std::sort(files.begin(), files.end());
        for (const auto& f : files) {
            SoundLabPatch p;
            if (loadSoundLabPresetFromPath(f.string(), p, nullptr)) {
                p.id = f.string();
                out.push_back(std::move(p));
            }
        }
    } catch (...) {
    }
    return out;
}

bool deleteSoundLabPresetFile(const std::string& id) {
    std::error_code ec;
    return std::filesystem::remove(id, ec);
}

void saveSoundLabAutosave(const SoundLabPatch& patch) {
    const std::filesystem::path fp = std::filesystem::path(getSoundLabPresetDir()) / "autosave.pwlab.json";
    saveSoundLabPresetToPath(fp.string(), patch, nullptr);
}

bool loadSoundLabAutosave(SoundLabPatch& outPatch) {
    std::error_code ec;
    const std::filesystem::path fp = std::filesystem::path(getSoundLabPresetDir()) / "autosave.pwlab.json";
    if (!std::filesystem::is_regular_file(fp, ec) || ec) return false;
    return loadSoundLabPresetFromPath(fp.string(), outPatch, nullptr);
}

void SoundLabUndoStack::reset(const SoundLabPatch& p) {
    history_.clear();
    history_.push_back(p);
    cursor_ = 0;
}

void SoundLabUndoStack::push(const SoundLabPatch& p) {
    if (cursor_ + 1 < history_.size()) {
        history_.erase(history_.begin() + static_cast<ptrdiff_t>(cursor_ + 1), history_.end());
    }
    history_.push_back(p);
    if (history_.size() > maxDepth_) {
        history_.erase(history_.begin());
    }
    cursor_ = history_.size() - 1;
}

bool SoundLabUndoStack::undo(SoundLabPatch& out) {
    if (!canUndo()) return false;
    --cursor_;
    out = history_[cursor_];
    return true;
}

bool SoundLabUndoStack::redo(SoundLabPatch& out) {
    if (!canRedo()) return false;
    ++cursor_;
    out = history_[cursor_];
    return true;
}

} // namespace pw
