#pragma once

#include "ExtraSynths.hpp"
#include "SoundLabPatch.hpp"
#include "SynthParams.hpp"
#include "TrackerModule.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace pw {

// ============================================================================
// 1. Pixel-Art -> Sound & Song Synthesizer ("Pixel-to-Wave")
// ============================================================================
struct PixelArtCanvas {
    static constexpr int kSize = 16;
    // Packed RGBA (0xAABBGGRR, compatible with ImGui IM_COL32)
    std::array<uint32_t, kSize * kSize> pixels{};
    int scaleIdx = 0;        // 0=Minor, 1=Pentatonic, 2=Major, 3=Phrygian, 4=WholeTone
    int baseMidi = 48;       // C-3 default
    float durationSec = 2.0f;
    bool stereoSpread = true;

    PixelArtCanvas();
    void clear();
    void loadPresetSprite(int presetIdx); // 0=Invader, 1=Heart, 2=Sword, 3=Star, 4=Ghost, 5=NeonWave
    void randomize(uint32_t seed);
    uint32_t& at(int x, int y) { return pixels[static_cast<size_t>(y * kSize + x)]; }
    uint32_t at(int x, int y) const { return pixels[static_cast<size_t>(y * kSize + x)]; }
};

bool loadImageToPixelCanvas(const std::string& path, PixelArtCanvas& outCanvas, std::string* errOut = nullptr);
std::shared_ptr<SamplerBuffer> synthesizePixelArtToSample(const PixelArtCanvas& canvas, int sampleRate, SynthParams& outParams);
TrackerSong pixelArtToTrackerSong(const PixelArtCanvas& canvas, int bpm = 128);

// ============================================================================
// 2. Sound DNA Breeder (Evolutionary Crossbreeding)
// ============================================================================
std::array<SoundLabPatch, 6> breedSoundLabPatches(
    const SoundLabPatch& parentA,
    const SoundLabPatch& parentB,
    float crossoverBias01, // 0=more A, 0.5=50/50, 1=more B
    float mutationRate01,  // 0..1
    uint32_t seed
);

// ============================================================================
// 3. Audio / Mic -> Tracker Notes & 8-Bit Demake Transcriber
// ============================================================================
bool transcribeAudioToTracker(
    const std::vector<float>& monoSamples,
    int sampleRate,
    int targetChipIdx, // 0=NES Chip, 1=C64 SID, 2=AdLib OPL2, 3=Sega YM2612, 4=Karplus, 5=Wavetable
    int bpm,
    bool addAccompaniment,
    TrackerSong& outSong,
    std::string* summaryOut = nullptr
);

// ============================================================================
// 4. One-Click Full Multi-Pattern Retro Song Composer
// ============================================================================
constexpr int kRetroGenreCount = 6;
const char* retroSongGenreName(int idx);
TrackerSong composeFullRetroSong(int genreIdx, uint32_t seed, int bpm = 0);

// ============================================================================
// 5. Conway's Game of Life & Euclidean Polyrhythm Engine
// ============================================================================
struct EuclideanRing {
    int steps = 16;    // 2..32
    int pulses = 5;    // 0..steps
    int rotation = 0;  // 0..steps-1
    int midiNote = 36;
    int adlibPatch = 128; // 128=Kick, 129=Snare, 132=HiHat, 38=Bass, 81=Lead
    bool enabled = true;
    int curStep = 0;

    bool isPulseAt(int stepIdx) const;
};

struct LifeEuclidState {
    static constexpr int kGrid = 16;
    std::array<uint8_t, kGrid * kGrid> cells{};
    std::array<EuclideanRing, 4> rings{};
    int scaleIdx = 0;
    int baseMidi = 48;
    float bpm = 124.0f;
    bool playing = false;
    bool useLife = true;
    bool useEuclid = true;
    bool autoReseed = true;
    int generation = 0;
    int euclidStep = 0;

    LifeEuclidState();
    void loadLifePreset(int idx); // 0=Gliders, 1=Pulsar, 2=Spaceship, 3=R-Pentomino, 4=Random
    void stepLife();
    int liveCount() const;
    // Returns active MIDI notes triggered by the current Life generation (up to 4 polyphonic notes)
    std::vector<int> collectLifeNotes(int maxNotes = 4) const;
};

TrackerSong bakeLifeEuclidToTracker(LifeEuclidState state, int totalRows = 64);

// ============================================================================
// 6. Instant Era Remixer for Any Loaded Tracker / MIDI Song
// ============================================================================
constexpr int kEraRemixCount = 8;
const char* eraRemixName(int idx);
void applyEraRemixToTracker(TrackerSong& song, int remixIdx);

// ============================================================================
// 7. Game-Dev Code & Retro Chip Register Exporters (.h/.py/.cs/.gd/.dro/.vgm)
// ============================================================================
std::string getExeDevExportDir();

// langIdx: 0=C/C++ (.h), 1=Python (.py), 2=C#/Unity (.cs), 3=GDScript/Godot (.gd)
bool exportAudioAsCode(
    const std::string& path,
    const std::vector<float>& monoSamples,
    int sampleRate,
    const std::string& symbolName,
    int langIdx,
    std::string& errOut
);

// Authentic DOSBox Raw OPL2 v2.0 (.dro) chip log
bool exportTrackerAsDosboxDro(const std::string& path, const TrackerSong& song, std::string& errOut);

// Authentic VGM v1.50 (.vgm) Sega Genesis YM2612 chip log
bool exportTrackerAsGenesisVgm(const std::string& path, const TrackerSong& song, std::string& errOut);

} // namespace pw
