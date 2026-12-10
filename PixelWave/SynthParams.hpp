#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace pw {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 6.28318530717958647692;
constexpr int kCustomWaveSize = 64;

enum class SynthEngineMode : int {
    Chiptune = 0,
    AdLibOPL2 = 1,
    RobotVoice = 2,
    SamTTS = 3,
    GenesisYM2612 = 4,
    C64SID = 5,
    KarplusString = 6,
    WavetableMorph = 7,
    LoFiSampler = 8,
    Count = 9
};

inline const char* synthEngineModeName(SynthEngineMode m) {
    switch (m) {
        case SynthEngineMode::Chiptune: return "Chiptune / SFX";
        case SynthEngineMode::AdLibOPL2: return "AdLib OPL2 (YM3812)";
        case SynthEngineMode::RobotVoice: return "Robot Voice Synth";
        case SynthEngineMode::SamTTS: return "SAM Retro Speech (TTS)";
        case SynthEngineMode::GenesisYM2612: return "Sega Genesis (YM2612)";
        case SynthEngineMode::C64SID: return "Commodore 64 (SID 6581)";
        case SynthEngineMode::KarplusString: return "Karplus-Strong String";
        case SynthEngineMode::WavetableMorph: return "Wavetable Morph Synth";
        case SynthEngineMode::LoFiSampler: return "Lo-Fi DPCM Sampler";
        default: return "Chiptune / SFX";
    }
}

enum class WaveformType : int {
    Square = 0,
    Pulse = 1,
    Triangle = 2,
    Sawtooth = 3,
    ReverseSawtooth = 4,
    WhiteNoise = 5,
    PinkNoise = 6,
    MetallicNoise = 7,
    LfsrNoise = 8,
    Custom = 9,
    Count = 10
};

inline const char* waveformName(WaveformType w) {
    switch (w) {
        case WaveformType::Square: return "Square";
        case WaveformType::Pulse: return "Pulse";
        case WaveformType::Triangle: return "Triangle";
        case WaveformType::Sawtooth: return "Sawtooth";
        case WaveformType::ReverseSawtooth: return "Reverse Sawtooth";
        case WaveformType::WhiteNoise: return "White Noise";
        case WaveformType::PinkNoise: return "Pink Noise";
        case WaveformType::MetallicNoise: return "Metallic Noise";
        case WaveformType::LfsrNoise: return "LFSR Noise";
        case WaveformType::Custom: return "Custom Waveform";
        default: return "Square";
    }
}

enum class NoiseColor : int {
    White = 0,
    Pink = 1,
    Metallic = 2,
    Count = 3
};

inline const char* noiseColorName(NoiseColor c) {
    switch (c) {
        case NoiseColor::White: return "White";
        case NoiseColor::Pink: return "Pink";
        case NoiseColor::Metallic: return "Metallic";
        default: return "White";
    }
}

enum class ExportFormat : int {
    WAV = 0,
    MP3 = 1
};

enum class WavBitDepth : int {
    PCM16 = 16,
    PCM24 = 24,
    Float32 = 32
};

enum class ParamGroup : int {
    Oscillator = 0,
    PitchMod = 1,
    AmpEnvelope = 2,
    FilterTimbre = 3,
    NoiseEffects = 4,
    StereoSpatial = 5,
    DurationDynamics = 6,
    Count = 7
};

inline const char* paramGroupName(ParamGroup g) {
    switch (g) {
        case ParamGroup::Oscillator: return "A. Oscillator (8)";
        case ParamGroup::PitchMod: return "B. Pitch Modulation (6)";
        case ParamGroup::AmpEnvelope: return "C. Amplitude & Envelope (7)";
        case ParamGroup::FilterTimbre: return "D. Filter & Timbre (6)";
        case ParamGroup::NoiseEffects: return "E. Noise & Effects (6)";
        case ParamGroup::StereoSpatial: return "F. Stereo & Spatial (4)";
        case ParamGroup::DurationDynamics: return "G. Duration & Dynamics (3)";
        default: return "";
    }
}

// Exactly 40 modulation controls matching specification Groups A through G
enum class ParamId : int {
    // Group A — Oscillator (8)
    Frequency = 0,
    FineTune = 1,
    WaveformBlend = 2,
    PulseWidth = 3,
    OscillatorPhase = 4,
    SubOscLevel = 5,
    OscillatorDetune = 6,
    OscillatorMix = 7,
    // Group B — Pitch Modulation (6)
    PitchStart = 8,
    PitchEnd = 9,
    PitchSweep = 10,
    PitchSweepTime = 11,
    VibratoDepth = 12,
    VibratoSpeed = 13,
    // Group C — Amplitude & Envelope (7)
    Attack = 14,
    Decay = 15,
    Sustain = 16,
    Release = 17,
    MasterVolume = 18,
    TremoloDepth = 19,
    TremoloSpeed = 20,
    // Group D — Filter & Timbre (6)
    FilterCutoff = 21,
    Resonance = 22,
    FilterEnvAmount = 23,
    FilterSweepTime = 24,
    BitDepth = 25,
    SampleRateReduction = 26,
    // Group E — Noise & Effects (6)
    NoiseLevel = 27,
    NoiseFrequency = 28,
    NoiseColor = 29,
    Distortion = 30,
    BitCrusher = 31,
    RingModulation = 32,
    // Group F — Stereo & Spatial (4)
    StereoWidth = 33,
    Pan = 34,
    DelayMix = 35,
    ReverbMix = 36,
    // Group G — Duration & Dynamics (3)
    SoundDuration = 37,
    OutputGain = 38,
    MasterDynamics = 39,

    Count = 40
};

constexpr int kParamCount = static_cast<int>(ParamId::Count);

struct ParamMeta {
    ParamId id;
    const char* key;
    const char* name;
    ParamGroup group;
    float minVal;
    float maxVal;
    float defaultVal;
    const char* unit;
    bool logarithmic;
    bool integerStep;
    bool showInSimpleMode;
    const char* tooltip;
};

inline const std::array<ParamMeta, kParamCount>& getParamMetaTable() {
    static const std::array<ParamMeta, kParamCount> kTable = {{
        // Group A — Oscillator
        {ParamId::Frequency, "frequency", "Frequency", ParamGroup::Oscillator, 20.0f, 20000.0f, 440.0f, "Hz", true, false, true,
         "Base fundamental pitch of Oscillator 1 (20 Hz to 20 kHz)."},
        {ParamId::FineTune, "fine_tune", "Fine Tune", ParamGroup::Oscillator, -100.0f, 100.0f, 0.0f, "ct", false, false, false,
         "Fine pitch offset in cents (-100 to +100 cents, +/- 1 semitone)."},
        {ParamId::WaveformBlend, "waveform_blend", "Waveform Blend", ParamGroup::Oscillator, 0.0f, 100.0f, 0.0f, "%", false, false, true,
         "Morph crossfade between Primary and Secondary waveforms."},
        {ParamId::PulseWidth, "pulse_width", "Pulse Width", ParamGroup::Oscillator, 1.0f, 99.0f, 50.0f, "%", false, false, true,
         "Duty cycle of Pulse waveform (50% = symmetric square, 12.5%/25% = NES pulse)."},
        {ParamId::OscillatorPhase, "oscillator_phase", "Oscillator Phase", ParamGroup::Oscillator, 0.0f, 360.0f, 0.0f, "deg", false, false, false,
         "Initial phase angle offset (0-360 deg) for transient punch and stereo phasing."},
        {ParamId::SubOscLevel, "sub_osc_level", "Sub-Oscillator Level", ParamGroup::Oscillator, 0.0f, 100.0f, 0.0f, "%", false, false, true,
         "Adds a band-limited sub-oscillator tuned one octave below Oscillator 1."},
        {ParamId::OscillatorDetune, "oscillator_detune", "Oscillator Detune", ParamGroup::Oscillator, -1200.0f, 1200.0f, 0.0f, "ct", false, false, false,
         "Pitch detune of Oscillator 2 relative to Oscillator 1 (+/- 1 octave)."},
        {ParamId::OscillatorMix, "oscillator_mix", "Oscillator Mix", ParamGroup::Oscillator, 0.0f, 100.0f, 0.0f, "%", false, false, true,
         "Mix level of detuned Oscillator 2 against Oscillator 1 (0% = Osc1 only, 50% = equal)."},

        // Group B — Pitch Modulation
        {ParamId::PitchStart, "pitch_start", "Pitch Start", ParamGroup::PitchMod, 20.0f, 20000.0f, 440.0f, "Hz", true, false, true,
         "Starting frequency for pitch sweep modulation."},
        {ParamId::PitchEnd, "pitch_end", "Pitch End", ParamGroup::PitchMod, 20.0f, 20000.0f, 440.0f, "Hz", true, false, true,
         "Target ending frequency for pitch sweep modulation."},
        {ParamId::PitchSweep, "pitch_sweep", "Pitch Sweep", ParamGroup::PitchMod, -100.0f, 100.0f, 0.0f, "%", false, false, true,
         "Pitch sweep intensity and direction (+ = Start->End or rise, - = inverted/drop)."},
        {ParamId::PitchSweepTime, "pitch_sweep_time", "Pitch Sweep Time", ParamGroup::PitchMod, 1.0f, 10000.0f, 250.0f, "ms", true, false, true,
         "Duration in milliseconds over which the pitch sweep transitions."},
        {ParamId::VibratoDepth, "vibrato_depth", "Vibrato Depth", ParamGroup::PitchMod, 0.0f, 100.0f, 0.0f, "%", false, false, true,
         "Pitch LFO modulation depth (up to +/- 6 semitones at 100%)."},
        {ParamId::VibratoSpeed, "vibrato_speed", "Vibrato Speed", ParamGroup::PitchMod, 0.1f, 30.0f, 5.5f, "Hz", true, false, false,
         "Pitch vibrato LFO frequency (0.1 to 30 Hz)."},

        // Group C — Amplitude & Envelope
        {ParamId::Attack, "attack", "Attack", ParamGroup::AmpEnvelope, 0.0f, 10000.0f, 5.0f, "ms", true, false, true,
         "Time for amplitude to rise from silence to full level (0-10000 ms)."},
        {ParamId::Decay, "decay", "Decay", ParamGroup::AmpEnvelope, 0.0f, 20000.0f, 120.0f, "ms", true, false, true,
         "Time to fall from peak level down to the Sustain level (0-20000 ms)."},
        {ParamId::Sustain, "sustain", "Sustain", ParamGroup::AmpEnvelope, 0.0f, 100.0f, 70.0f, "%", false, false, true,
         "Steady amplitude percentage held between Decay and Release."},
        {ParamId::Release, "release", "Release", ParamGroup::AmpEnvelope, 0.0f, 20000.0f, 150.0f, "ms", true, false, true,
         "Fade-out time to silence at the end of Sound Duration (0-20000 ms)."},
        {ParamId::MasterVolume, "master_volume", "Master Volume", ParamGroup::AmpEnvelope, 0.0f, 100.0f, 80.0f, "%", false, false, true,
         "Pre-effects master synthesis volume level."},
        {ParamId::TremoloDepth, "tremolo_depth", "Tremolo Depth", ParamGroup::AmpEnvelope, 0.0f, 100.0f, 0.0f, "%", false, false, false,
         "Amplitude modulation (tremolo) LFO depth."},
        {ParamId::TremoloSpeed, "tremolo_speed", "Tremolo Speed", ParamGroup::AmpEnvelope, 0.1f, 30.0f, 6.0f, "Hz", true, false, false,
         "Amplitude modulation (tremolo) LFO speed (0.1 to 30 Hz)."},

        // Group D — Filter & Timbre
        {ParamId::FilterCutoff, "filter_cutoff", "Filter Cutoff", ParamGroup::FilterTimbre, 20.0f, 20000.0f, 12000.0f, "Hz", true, false, true,
         "Zero-delay feedback state-variable lowpass filter cutoff frequency."},
        {ParamId::Resonance, "resonance", "Resonance", ParamGroup::FilterTimbre, 0.0f, 100.0f, 10.0f, "%", false, false, true,
         "Filter resonant peak emphasis at the cutoff frequency."},
        {ParamId::FilterEnvAmount, "filter_env_amount", "Filter Env Amount", ParamGroup::FilterTimbre, -100.0f, 100.0f, 0.0f, "%", false, false, false,
         "Filter cutoff sweep envelope depth (+/- 6 octaves)."},
        {ParamId::FilterSweepTime, "filter_sweep_time", "Filter Sweep Time", ParamGroup::FilterTimbre, 1.0f, 10000.0f, 300.0f, "ms", true, false, false,
         "Duration over which the filter cutoff envelope sweeps."},
        {ParamId::BitDepth, "bit_depth", "Bit Depth", ParamGroup::FilterTimbre, 1.0f, 16.0f, 16.0f, "bit", false, true, true,
         "Quantizes waveform amplitude resolution from 16-bit clean down to 1-bit retro grit."},
        {ParamId::SampleRateReduction, "sample_rate_reduction", "Sample Rate Red.", ParamGroup::FilterTimbre, 100.0f, 48000.0f, 48000.0f, "Hz", true, false, false,
         "Sample-and-hold decimation rate for lo-fi arcade aliasing (48000 Hz = bypassed)."},

        // Group E — Noise & Effects
        {ParamId::NoiseLevel, "noise_level", "Noise Level", ParamGroup::NoiseEffects, 0.0f, 100.0f, 0.0f, "%", false, false, true,
         "Mix level of the dedicated noise generator into the filter stage."},
        {ParamId::NoiseFrequency, "noise_frequency", "Noise Frequency", ParamGroup::NoiseEffects, 1.0f, 20000.0f, 8000.0f, "Hz", true, false, false,
         "Clock/tonal cutoff frequency shaping the noise generator color and pitch."},
        {ParamId::NoiseColor, "noise_color", "Noise Color", ParamGroup::NoiseEffects, 0.0f, 2.0f, 0.0f, "", false, true, true,
         "Noise texture: 0 = White, 1 = Pink, 2 = Metallic (inharmonic 6-oscillator cluster)."},
        {ParamId::Distortion, "distortion", "Distortion", ParamGroup::NoiseEffects, 0.0f, 100.0f, 0.0f, "%", false, false, true,
         "Asymmetric soft-clipping overdrive saturation."},
        {ParamId::BitCrusher, "bit_crusher", "Bit Crusher", ParamGroup::NoiseEffects, 0.0f, 100.0f, 0.0f, "%", false, false, false,
         "Combined retro lo-fi bit-depth & clock-rate crusher wet/dry mix."},
        {ParamId::RingModulation, "ring_modulation", "Ring Modulation", ParamGroup::NoiseEffects, 0.0f, 100.0f, 0.0f, "%", false, false, false,
         "Ring modulation sideband mix for robotic, bell, and sci-fi metallic timbres."},

        // Group F — Stereo & Spatial
        {ParamId::StereoWidth, "stereo_width", "Stereo Width", ParamGroup::StereoSpatial, 0.0f, 200.0f, 100.0f, "%", false, false, false,
         "Mid/Side stereo image width (0% = mono, 100% = normal, 200% = wide)."},
        {ParamId::Pan, "pan", "Pan", ParamGroup::StereoSpatial, -100.0f, 100.0f, 0.0f, "%", false, false, true,
         "Constant-power stereo panning (-100% Left to +100% Right)."},
        {ParamId::DelayMix, "delay_mix", "Delay Mix", ParamGroup::StereoSpatial, 0.0f, 100.0f, 0.0f, "%", false, false, true,
         "Stereo ping-pong feedback delay wet/dry mix."},
        {ParamId::ReverbMix, "reverb_mix", "Reverb Mix", ParamGroup::StereoSpatial, 0.0f, 100.0f, 0.0f, "%", false, false, true,
         "Stereo Schroeder/Freeverb ambient space wet/dry mix."},

        // Group G — Duration & Dynamics
        {ParamId::SoundDuration, "sound_duration", "Sound Duration", ParamGroup::DurationDynamics, 0.01f, 60.0f, 0.50f, "s", true, false, true,
         "Total generated sound length in seconds (0.01 to 60.0 s), respected in playback and export."},
        {ParamId::OutputGain, "output_gain", "Output Gain", ParamGroup::DurationDynamics, -24.0f, 12.0f, 0.0f, "dB", false, false, true,
         "Final output stage gain trim (-24 dB to +12 dB) before safety ceiling."},
        {ParamId::MasterDynamics, "master_dynamics", "Master Dynamics", ParamGroup::DurationDynamics, 0.0f, 100.0f, 25.0f, "%", false, false, false,
         "Master soft-knee compressor & punchy loudness control with brickwall anti-clipping."}
    }};
    return kTable;
}

inline const ParamMeta& getParamMeta(ParamId id) {
    return getParamMetaTable()[static_cast<size_t>(id)];
}

struct SynthParams {
    std::array<float, kParamCount> values{};
    SynthEngineMode synthMode = SynthEngineMode::Chiptune;
    int oplPatchIndex = 0;         // 0..132 (128 GM + 5 AdLib percussion)
    int robotPresetType = 0;       // 0..15 (formant / speech / robot mode)
    float robotFormantShift = 0.0f; // -50..+50%
    float robotBuzz = 65.0f;       // 0..100%
    float robotRingMod = 25.0f;    // 0..100%
    int arpMode = 0;               // 0=Off, 1=Major(0,4,7), 2=Minor(0,3,7), 3=Oct(0,12), 4=Fifth(0,7), 5=Sus4(0,5,7)
    float arpRateHz = 60.0f;       // 10..120 Hz (classic NES/C64 50/60 Hz)
    // SAM TTS
    std::array<char, 128> samText{};
    float samSpeed = 1.0f;         // 0.5..2.0
    float samMouth = 50.0f;        // 0..100%
    float samThroat = 50.0f;       // 0..100%
    // Sega Genesis YM2612
    int ymPatchIndex = 0;          // 0..15
    // C64 SID 6581
    int sidWaveform = 4;           // 0=Saw, 1=Pulse, 2=Tri, 3=Noise, 4=Tri+Saw, 5=Pulse+Saw, 6=Tri+Pulse+Saw
    int sidFilterMode = 0;         // 0=LP, 1=BP, 2=HP
    bool sidRingMod = false;
    // Karplus-Strong String
    float karplusDamping = 35.0f;  // 0..100%
    float karplusBright = 75.0f;   // 0..100%
    // Wavetable Morph
    int wtBankIndex = 0;           // 0..7
    float wtPos = 0.0f;            // 0..100%
    float wtScanSpeed = 35.0f;     // 0..100%
    // Lo-Fi Sampler
    float samplerBits = 6.0f;      // 2..16 bits
    int samplerRootMidi = 60;      // Root MIDI note (C4)
    // Dual-Layer / Voice Splitter ("Super Synth")
    bool dualLayerEnabled = false;
    int dualEngine = 5;            // SynthEngineMode index
    int dualSubPatch = 0;          // Patch/Wave/Bank for Layer B
    int dualDetuneSemis = 0;       // -24..+24 semitones
    float dualMixPct = 50.0f;      // 0..100%
    WaveformType primaryWaveform = WaveformType::Square;
    WaveformType secondaryWaveform = WaveformType::Sawtooth;
    bool oscHardSync = false;
    float fmIndex = 0.0f;       // 0..100% Osc2 -> Osc1 frequency modulation
    float harmonicBoost = 0.0f; // 0..100% 2nd & 3rd harmonic enrichment
    std::array<float, kCustomWaveSize> customWave{};

    SynthParams() { resetDefaults(); }

    void resetDefaults() {
        const auto& table = getParamMetaTable();
        for (int i = 0; i < kParamCount; ++i) {
            values[static_cast<size_t>(i)] = table[static_cast<size_t>(i)].defaultVal;
        }
        primaryWaveform = WaveformType::Square;
        secondaryWaveform = WaveformType::Sawtooth;
        synthMode = SynthEngineMode::Chiptune;
        oplPatchIndex = 0;
        robotPresetType = 0;
        robotFormantShift = 0.0f;
        robotBuzz = 65.0f;
        robotRingMod = 25.0f;
        arpMode = 0;
        arpRateHz = 60.0f;
        samText.fill('\0');
        {
            const char* defSam = "GAME OVER";
            for (int i = 0; defSam[i] != '\0' && i < 127; ++i) samText[static_cast<size_t>(i)] = defSam[i];
        }
        samSpeed = 1.0f;
        samMouth = 50.0f;
        samThroat = 50.0f;
        ymPatchIndex = 0;
        sidWaveform = 4;
        sidFilterMode = 0;
        sidRingMod = false;
        karplusDamping = 35.0f;
        karplusBright = 75.0f;
        wtBankIndex = 0;
        wtPos = 0.0f;
        wtScanSpeed = 35.0f;
        samplerBits = 6.0f;
        samplerRootMidi = 60;
        dualLayerEnabled = false;
        dualEngine = 5;
        dualSubPatch = 0;
        dualDetuneSemis = 0;
        dualMixPct = 50.0f;
        oscHardSync = false;
        fmIndex = 0.0f;
        harmonicBoost = 0.0f;
        for (int i = 0; i < kCustomWaveSize; ++i) {
            double p = static_cast<double>(i) / static_cast<double>(kCustomWaveSize);
            // Classic retro stepped wavetable default (fundamental + 3rd harmonic)
            double s = 0.72 * std::sin(kTwoPi * p) + 0.28 * std::sin(3.0 * kTwoPi * p);
            customWave[static_cast<size_t>(i)] = static_cast<float>(std::round(s * 8.0) / 8.0);
        }
    }

    float get(ParamId id) const {
        return values[static_cast<size_t>(id)];
    }

    void set(ParamId id, float v) {
        const auto& m = getParamMeta(id);
        if (!std::isfinite(v)) v = m.defaultVal;
        v = std::clamp(v, m.minVal, m.maxVal);
        if (m.integerStep) v = std::round(v);
        values[static_cast<size_t>(id)] = v;
    }

    void clampAll() {
        for (int i = 0; i < kParamCount; ++i) {
            set(static_cast<ParamId>(i), values[static_cast<size_t>(i)]);
        }
        int sm = static_cast<int>(synthMode);
        if (sm < 0 || sm >= static_cast<int>(SynthEngineMode::Count)) synthMode = SynthEngineMode::Chiptune;
        oplPatchIndex = std::clamp(oplPatchIndex, 0, 132);
        robotPresetType = std::clamp(robotPresetType, 0, 15);
        robotFormantShift = std::clamp(std::isfinite(robotFormantShift) ? robotFormantShift : 0.0f, -50.0f, 50.0f);
        robotBuzz = std::clamp(std::isfinite(robotBuzz) ? robotBuzz : 65.0f, 0.0f, 100.0f);
        robotRingMod = std::clamp(std::isfinite(robotRingMod) ? robotRingMod : 25.0f, 0.0f, 100.0f);
        arpMode = std::clamp(arpMode, 0, 5);
        arpRateHz = std::clamp(std::isfinite(arpRateHz) ? arpRateHz : 60.0f, 5.0f, 120.0f);
        samText[127] = '\0';
        samSpeed = std::clamp(std::isfinite(samSpeed) ? samSpeed : 1.0f, 0.4f, 2.5f);
        samMouth = std::clamp(std::isfinite(samMouth) ? samMouth : 50.0f, 0.0f, 100.0f);
        samThroat = std::clamp(std::isfinite(samThroat) ? samThroat : 50.0f, 0.0f, 100.0f);
        ymPatchIndex = std::clamp(ymPatchIndex, 0, 15);
        sidWaveform = std::clamp(sidWaveform, 0, 6);
        sidFilterMode = std::clamp(sidFilterMode, 0, 2);
        karplusDamping = std::clamp(std::isfinite(karplusDamping) ? karplusDamping : 35.0f, 0.0f, 100.0f);
        karplusBright = std::clamp(std::isfinite(karplusBright) ? karplusBright : 75.0f, 0.0f, 100.0f);
        wtBankIndex = std::clamp(wtBankIndex, 0, 7);
        wtPos = std::clamp(std::isfinite(wtPos) ? wtPos : 0.0f, 0.0f, 100.0f);
        wtScanSpeed = std::clamp(std::isfinite(wtScanSpeed) ? wtScanSpeed : 35.0f, 0.0f, 100.0f);
        samplerBits = std::clamp(std::isfinite(samplerBits) ? samplerBits : 6.0f, 2.0f, 16.0f);
        samplerRootMidi = std::clamp(samplerRootMidi, 12, 108);
        dualEngine = std::clamp(dualEngine, 0, static_cast<int>(SynthEngineMode::Count) - 1);
        dualSubPatch = std::clamp(dualSubPatch, 0, 132);
        dualDetuneSemis = std::clamp(dualDetuneSemis, -24, 24);
        dualMixPct = std::clamp(std::isfinite(dualMixPct) ? dualMixPct : 50.0f, 0.0f, 100.0f);
        int pw = static_cast<int>(primaryWaveform);
        if (pw < 0 || pw >= static_cast<int>(WaveformType::Count)) primaryWaveform = WaveformType::Square;
        int sw = static_cast<int>(secondaryWaveform);
        if (sw < 0 || sw >= static_cast<int>(WaveformType::Count)) secondaryWaveform = WaveformType::Sawtooth;
        fmIndex = std::clamp(std::isfinite(fmIndex) ? fmIndex : 0.0f, 0.0f, 100.0f);
        harmonicBoost = std::clamp(std::isfinite(harmonicBoost) ? harmonicBoost : 0.0f, 0.0f, 100.0f);
        for (float& s : customWave) {
            if (!std::isfinite(s)) s = 0.0f;
            s = std::clamp(s, -1.0f, 1.0f);
        }
    }

    bool operator==(const SynthParams& other) const = default;
};

struct ExportSettings {
    std::string outputDir = ".";
    std::string filename = "pixelwave_sfx";
    ExportFormat format = ExportFormat::WAV;
    int sampleRate = 48000;
    WavBitDepth bitDepth = WavBitDepth::PCM16;
    int mp3Bitrate = 192;
    int channels = 2;
};

struct Preset {
    std::string id;
    std::string name;
    std::string category;
    bool builtIn = false;
    bool favorite = false;
    SynthParams params;
    std::string customSamplePath;
    bool customSampleLoop = false;
    uint32_t customSampleLoopStart = 0;
    uint32_t customSampleLoopEnd = 0;
    int customSampleOrigRate = 48000;
};

struct ProjectData {
    std::string name = "Untitled Project";
    std::string filePath;
    SynthParams params;
    ExportSettings exportSettings;
    std::string activePresetName;
};

} // namespace pw