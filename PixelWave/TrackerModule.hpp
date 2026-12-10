#pragma once

#include "ExtraSynths.hpp"
#include "MidiPlayer.hpp"
#include "SynthParams.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace pw {

// Tracker cell note values:
//   0      = empty (---)
//   1..96  = C-0 .. B-7 (MIDI = note + 11, so C-4 = 49 -> MIDI 60)
//   255    = note off (===)
constexpr uint8_t kTrackerNoteNone = 0;
constexpr uint8_t kTrackerNoteOff  = 255;

inline int trackerNoteToMidi(uint8_t note) {
    if (note >= 1 && note <= 96) return static_cast<int>(note) + 11;
    return -1;
}

inline uint8_t midiToTrackerNote(int midi) {
    const int n = midi - 11;
    if (n >= 1 && n <= 96) return static_cast<uint8_t>(n);
    return kTrackerNoteNone;
}

void formatTrackerNote(uint8_t note, char out[4]);
void formatTrackerFx(uint8_t cmd, uint8_t param, char out[4]);

struct TrackerCell {
    uint8_t note = kTrackerNoteNone;
    uint8_t inst = 0;       // 0 = none, 1..32 = instrument slot
    uint8_t vol = 255;      // 255 = empty, 0..64 = volume
    uint8_t fxCmd = 0;      // 0..35 ('0'..'9', 'A'..'Z' -> 10..35; 0 with param 0 = none)
    uint8_t fxParam = 0;
};

struct TrackerInstrument {
    std::string name = "Chip Lead";
    SynthEngineMode engine = SynthEngineMode::Chiptune;
    int subPatch = 0;       // AdLib patch (0..132), YM2612 patch (0..15), Wavetable bank (0..7), Robot preset
    int waveform = 0;       // Chiptune WaveformType or SID waveform
    std::string samText = "HELLO";
    int sampleRootMidi = 60; // C-4
    int sampleBits = 8;
    float fineTuneSemis = 0.0f;
    float defaultVolume = 1.0f; // 0..1
    bool loopSample = false;
    uint32_t loopStart = 0;
    uint32_t loopEnd = 0;
    float attackSec = 0.005f;
    float decaySec = 0.15f;
    float sustainLvl = 0.7f;
    float releaseSec = 0.12f;
    // Per-Instrument FX Pedals
    float fxChorus = 0.0f;  // 0..100%
    float fxDelay = 0.0f;   // 0..100%
    float fxReverb = 0.0f;  // 0..100%
    float fxCrush = 0.0f;   // 0..100%
    std::shared_ptr<const SamplerBuffer> sampleBuf;
};

struct TrackerPattern {
    int rows = 64;
    int channels = 8;
    std::vector<TrackerCell> cells;

    TrackerPattern() { resize(64, 8); }

    void resize(int newRows, int newChannels) {
        rows = std::max(1, std::min(256, newRows));
        channels = std::max(1, std::min(16, newChannels));
        cells.assign(static_cast<size_t>(rows * channels), TrackerCell{});
    }

    TrackerCell& at(int r, int c) {
        static TrackerCell dummy{};
        if (r < 0 || r >= rows || c < 0 || c >= channels) return dummy;
        const size_t idx = static_cast<size_t>(r * channels + c);
        if (idx >= cells.size()) return dummy;
        return cells[idx];
    }
    const TrackerCell& at(int r, int c) const {
        static const TrackerCell kEmpty{};
        if (r < 0 || r >= rows || c < 0 || c >= channels) return kEmpty;
        const size_t idx = static_cast<size_t>(r * channels + c);
        if (idx >= cells.size()) return kEmpty;
        return cells[idx];
    }
};

constexpr int kMaxTrackerChannels = 16;
constexpr int kMaxTrackerInstruments = 32; // 1-based slots 1..32 (slot 0 unused)

struct TrackerSong {
    std::string title = "PixelWave Tracker Song";
    std::string sourceFormat = "PWTRK";
    int numChannels = 8;
    int initialSpeed = 6;   // ticks per row
    int initialBpm = 125;
    std::vector<int> orderList{0};
    std::vector<TrackerPattern> patterns;
    std::array<TrackerInstrument, kMaxTrackerInstruments + 1> instruments{};
    std::array<bool, kMaxTrackerChannels> channelMuted{};
    std::array<bool, kMaxTrackerChannels> channelSolo{};

    TrackerSong();
    void initDefaultSong();
};

// Loads .mod, .s3m, .xm, .it, .pwtrk (auto-detects by magic bytes + extension)
bool loadTrackerFile(const std::string& path, TrackerSong& outSong, std::string& errOut);

// Saves full lossless PixelWave Tracker song (.pwtrk JSON)
bool saveTrackerPwtrk(const std::string& path, const TrackerSong& song, std::string& errOut);

// Exports standard ProTracker .MOD (4ch or 8ch)
bool exportTrackerMod(const std::string& path, const TrackerSong& song, std::string& errOut);

// Bidirectional MIDI <-> Tracker converters & .MID export
bool convertMidiToTracker(const MidiSong& midi, TrackerSong& outSong);
bool convertTrackerToMidi(const TrackerSong& song, MidiSong& outMidi);
bool exportTrackerMid(const std::string& path, const TrackerSong& song, std::string& errOut);

} // namespace pw
