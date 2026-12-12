#include "CreativeLab.hpp"
#include "AdLibSynth.hpp"
#include "ProjectManager.hpp"
#include "RobotVoiceSynth.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <unordered_map>

#ifdef _WIN32
#include <windows.h>
#endif

namespace pw {

namespace {

struct ClRng {
    uint32_t s;
    explicit ClRng(uint32_t seed) : s(seed ? seed : 0x51A7BEEFu) {}
    uint32_t u32() {
        uint32_t z = (s += 0x9E3779B9u);
        z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
        z = (z ^ (z >> 13)) * 0xC2B2AE35u;
        return z ^ (z >> 16);
    }
    float f01() { return static_cast<float>(u32() >> 8) / static_cast<float>(0x01000000u); }
    float range(float lo, float hi) { return lo + (hi - lo) * f01(); }
    int rangeInt(int lo, int hi) {
        if (hi <= lo) return lo;
        return lo + static_cast<int>(u32() % static_cast<uint32_t>(hi - lo + 1));
    }
    bool chance(float p) { return f01() < p; }
};

struct ClScale {
    int len;
    int semis[8];
};

static constexpr ClScale kClScales[5] = {
    {7, {0, 2, 3, 5, 7, 8, 10, 12}},  // Minor
    {5, {0, 3, 5, 7, 10, 12, 15, 17}}, // Pentatonic
    {7, {0, 2, 4, 5, 7, 9, 11, 12}},  // Major
    {7, {0, 1, 3, 5, 7, 8, 10, 12}},  // Phrygian
    {6, {0, 2, 4, 6, 8, 10, 12, 14}}  // WholeTone
};

int scaleRowToMidi(int rowFromBottom, int scaleIdx, int baseMidi) {
    const ClScale& sc = kClScales[std::clamp(scaleIdx, 0, 4)];
    const int oct = rowFromBottom / sc.len;
    const int deg = rowFromBottom % sc.len;
    return std::clamp(baseMidi + oct * 12 + sc.semis[deg], 24, 96);
}

inline uint32_t packRgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return static_cast<uint32_t>(r) |
           (static_cast<uint32_t>(g) << 8) |
           (static_cast<uint32_t>(b) << 16) |
           (static_cast<uint32_t>(a) << 24);
}

void writeLe16(std::ostream& os, uint16_t v) {
    const uint8_t b[2] = {static_cast<uint8_t>(v & 0xFFu), static_cast<uint8_t>((v >> 8) & 0xFFu)};
    os.write(reinterpret_cast<const char*>(b), 2);
}

void writeLe32(std::ostream& os, uint32_t v) {
    const uint8_t b[4] = {
        static_cast<uint8_t>(v & 0xFFu),
        static_cast<uint8_t>((v >> 8) & 0xFFu),
        static_cast<uint8_t>((v >> 16) & 0xFFu),
        static_cast<uint8_t>((v >> 24) & 0xFFu)
    };
    os.write(reinterpret_cast<const char*>(b), 4);
}

uint16_t rdU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t rdU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

} // namespace

// ============================================================================
// 1. Pixel-Art -> Sound & Song Synthesizer ("Pixel-to-Wave")
// ============================================================================
PixelArtCanvas::PixelArtCanvas() {
    loadPresetSprite(0);
}

void PixelArtCanvas::clear() {
    pixels.fill(0u);
}

void PixelArtCanvas::loadPresetSprite(int presetIdx) {
    clear();
    static constexpr const char* kInvader[16] = {
        "................",
        "....#......#....",
        ".....#....#.....",
        "....########....",
        "...##.####.##...",
        "..############..",
        "..#.########.#..",
        "..#.#......#.#..",
        ".....##..##.....",
        "...#........#...",
        "..#..######..#..",
        "....#......#....",
        "...#..####..#...",
        ".....#....#.....",
        "....#......#....",
        "................"
    };
    static constexpr const char* kHeart[16] = {
        "................",
        "...###....###...",
        "..#####..#####..",
        ".##############.",
        ".##############.",
        ".##############.",
        "..############..",
        "...##########...",
        "....########....",
        ".....######.....",
        "......####......",
        ".......##.......",
        "................",
        "....########....",
        "................",
        "................"
    };
    static constexpr const char* kSword[16] = {
        ".............##.",
        "............###.",
        "...........###..",
        "..........###...",
        ".........###....",
        "........###.....",
        ".......###......",
        "......###.......",
        "..##.###........",
        "...####.........",
        "....##..........",
        "...#.##.........",
        "..#...##........",
        ".#..............",
        "................",
        "................"
    };
    static constexpr const char* kStar[16] = {
        ".......##.......",
        ".......##.......",
        "......####......",
        "......####......",
        ".##############.",
        "..############..",
        "...##########...",
        "....########....",
        "....########....",
        "...####..####...",
        "...###....###...",
        "..###......###..",
        "..##........##..",
        ".#............#.",
        "................",
        "................"
    };
    static constexpr const char* kGhost[16] = {
        ".....######.....",
        "...##########...",
        "..############..",
        ".##############.",
        ".###..####..###.",
        ".##.##.##.##.##.",
        ".###..####..###.",
        ".##############.",
        ".##############.",
        ".##############.",
        ".##############.",
        ".##############.",
        ".##.###..###.##.",
        ".#..##....##..#.",
        "................",
        "................"
    };

    const int p = std::clamp(presetIdx, 0, 5);
    if (p == 5) {
        // Neon Sine Wave
        for (int x = 0; x < kSize; ++x) {
            const double ang = (static_cast<double>(x) / 15.0) * kTwoPi;
            const int y1 = std::clamp(static_cast<int>(std::lround(7.5 + 5.5 * std::sin(ang))), 0, 15);
            const int y2 = std::clamp(static_cast<int>(std::lround(7.5 + 4.0 * std::cos(ang * 2.0))), 0, 15);
            at(x, y1) = packRgba(255, 50, 180);
            at(x, y2) = packRgba(0, 235, 255);
        }
        return;
    }

    const char* const* grid = (p == 0) ? kInvader : (p == 1) ? kHeart : (p == 2) ? kSword : (p == 3) ? kStar : kGhost;
    const uint32_t colA = (p == 0) ? packRgba(0, 255, 160)
                        : (p == 1) ? packRgba(255, 45, 120)
                        : (p == 2) ? packRgba(80, 210, 255)
                        : (p == 3) ? packRgba(255, 220, 40)
                        : packRgba(175, 90, 255);
    const uint32_t colB = (p == 0) ? packRgba(255, 40, 200)
                        : (p == 1) ? packRgba(255, 140, 80)
                        : (p == 2) ? packRgba(255, 210, 60)
                        : (p == 3) ? packRgba(255, 110, 40)
                        : packRgba(0, 230, 255);

    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            if (grid[y][x] == '#') {
                at(x, y) = ((x + y) % 3 == 0) ? colB : colA;
            }
        }
    }
}

void PixelArtCanvas::randomize(uint32_t seed) {
    clear();
    ClRng rng(seed);
    const uint32_t pal[4] = {
        packRgba(255, 48, 150),
        packRgba(0, 230, 255),
        packRgba(175, 70, 255),
        packRgba(255, 210, 45)
    };
    // Symmetric retro alien/totem generator!
    for (int y = 1; y < kSize - 1; ++y) {
        for (int x = 1; x < kSize / 2; ++x) {
            if (rng.chance(0.32f)) {
                const uint32_t c = pal[rng.rangeInt(0, 3)];
                at(x, y) = c;
                at(kSize - 1 - x, y) = c;
            }
        }
    }
}

bool loadImageToPixelCanvas(const std::string& path, PixelArtCanvas& outCanvas, std::string* errOut) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec) || ec) {
        if (errOut) *errOut = "Selected path is not a readable image file: " + path;
        return false;
    }
    const auto fsz = std::filesystem::file_size(path, ec);
    if (ec || fsz < 20 || fsz > 64u * 1024u * 1024u) {
        if (errOut) *errOut = "Invalid or overly large image file: " + path;
        return false;
    }
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        if (errOut) *errOut = "Cannot open image file: " + path;
        return false;
    }
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    if (data.size() < 20) {
        if (errOut) *errOut = "Image file too small.";
        return false;
    }

    int srcW = 0, srcH = 0;
    std::vector<uint32_t> rgba;

    if (data[0] == 'B' && data[1] == 'M' && data.size() >= 54) {
        const uint32_t pixOff = rdU32LE(data.data() + 10);
        srcW = static_cast<int>(rdU32LE(data.data() + 18));
        int rawH = static_cast<int>(static_cast<int32_t>(rdU32LE(data.data() + 22)));
        const bool topDown = (rawH < 0);
        srcH = std::abs(rawH);
        const uint16_t bpp = rdU16LE(data.data() + 28);
        if (srcW <= 0 || srcH <= 0 || srcW > 4096 || srcH > 4096 || (bpp != 24 && bpp != 32)) {
            if (errOut) *errOut = "Only uncompressed 24-bit or 32-bit BMP images are supported.";
            return false;
        }
        const size_t bytesPerPx = bpp / 8u;
        const size_t stride = ((static_cast<size_t>(srcW) * bytesPerPx + 3u) / 4u) * 4u;
        rgba.assign(static_cast<size_t>(srcW * srcH), 0u);
        for (int y = 0; y < srcH; ++y) {
            const int srcY = topDown ? y : (srcH - 1 - y);
            const size_t rowOff = static_cast<size_t>(pixOff) + static_cast<size_t>(srcY) * stride;
            if (rowOff + static_cast<size_t>(srcW) * bytesPerPx > data.size()) break;
            for (int x = 0; x < srcW; ++x) {
                const uint8_t b = data[rowOff + x * bytesPerPx + 0];
                const uint8_t g = data[rowOff + x * bytesPerPx + 1];
                const uint8_t r = data[rowOff + x * bytesPerPx + 2];
                const uint8_t a = (bytesPerPx == 4) ? data[rowOff + x * bytesPerPx + 3] : 255;
                rgba[static_cast<size_t>(y * srcW + x)] = packRgba(r, g, b, a);
            }
        }
    } else if (data[0] == 'P' && data[1] == '6') {
        // Binary PPM P6 loader
        size_t pos = 2;
        auto nextTok = [&]() -> std::string {
            while (pos < data.size()) {
                if (data[pos] == '#') { while (pos < data.size() && data[pos] != '\n') ++pos; }
                else if (std::isspace(data[pos])) ++pos;
                else break;
            }
            std::string tok;
            while (pos < data.size() && !std::isspace(data[pos])) tok.push_back(static_cast<char>(data[pos++]));
            return tok;
        };
        srcW = std::atoi(nextTok().c_str());
        srcH = std::atoi(nextTok().c_str());
        const int maxV = std::atoi(nextTok().c_str());
        if (pos < data.size() && std::isspace(data[pos])) ++pos;
        if (srcW <= 0 || srcH <= 0 || srcW > 4096 || srcH > 4096 || maxV <= 0) {
            if (errOut) *errOut = "Invalid PPM image header.";
            return false;
        }
        rgba.assign(static_cast<size_t>(srcW * srcH), 0u);
        for (int i = 0; i < srcW * srcH && pos + 2 < data.size(); ++i) {
            rgba[static_cast<size_t>(i)] = packRgba(data[pos], data[pos + 1], data[pos + 2], 255);
            pos += 3;
        }
    } else {
        if (errOut) *errOut = "Supported image formats: 24/32-bit .BMP and binary .PPM.";
        return false;
    }

    // Downsample cleanly to 16x16 canvas
    outCanvas.clear();
    for (int ty = 0; ty < PixelArtCanvas::kSize; ++ty) {
        for (int tx = 0; tx < PixelArtCanvas::kSize; ++tx) {
            const int sx = std::clamp(tx * srcW / PixelArtCanvas::kSize, 0, srcW - 1);
            const int sy = std::clamp(ty * srcH / PixelArtCanvas::kSize, 0, srcH - 1);
            const uint32_t c = rgba[static_cast<size_t>(sy * srcW + sx)];
            const int r = static_cast<int>(c & 0xFFu);
            const int g = static_cast<int>((c >> 8) & 0xFFu);
            const int b = static_cast<int>((c >> 16) & 0xFFu);
            const int a = static_cast<int>((c >> 24) & 0xFFu);
            const int lum = (r * 30 + g * 59 + b * 11) / 100;
            outCanvas.at(tx, ty) = (a > 32 && lum > 24) ? c : 0u;
        }
    }
    return true;
}

std::shared_ptr<SamplerBuffer> synthesizePixelArtToSample(const PixelArtCanvas& canvas, int sampleRate, SynthParams& outParams) {
    const int sr = std::max(8000, sampleRate);
    const double dur = std::clamp(static_cast<double>(canvas.durationSec), 0.3, 8.0);
    const size_t totalFrames = static_cast<size_t>(dur * static_cast<double>(sr));

    auto sb = std::make_shared<SamplerBuffer>();
    sb->sampleRate = sr;
    sb->rootMidi = canvas.baseMidi;
    sb->nativeBits = 16;
    sb->fileName = "PixelArt_Synth";
    sb->monoSamples.assign(totalFrames, 0.0f);
    sb->rightSamples.assign(totalFrames, 0.0f);

    // 16 harmonic oscillators corresponding to the 16 pixel rows (bottom = low, top = high)
    std::array<double, PixelArtCanvas::kSize> freqs{};
    std::array<double, PixelArtCanvas::kSize> phases{};
    for (int y = 0; y < PixelArtCanvas::kSize; ++y) {
        const int rowFromBottom = (PixelArtCanvas::kSize - 1) - y;
        const int midi = scaleRowToMidi(rowFromBottom, canvas.scaleIdx, canvas.baseMidi);
        freqs[static_cast<size_t>(y)] = 440.0 * std::pow(2.0, (static_cast<double>(midi) - 69.0) / 12.0);
    }

    const double dt = 1.0 / static_cast<double>(sr);
    float peak = 0.001f;

    for (size_t i = 0; i < totalFrames; ++i) {
        const double progress = static_cast<double>(i) / static_cast<double>(std::max<size_t>(1, totalFrames));
        const double colPos = progress * static_cast<double>(PixelArtCanvas::kSize - 1);
        const int x0 = std::clamp(static_cast<int>(std::floor(colPos)), 0, PixelArtCanvas::kSize - 1);
        const int x1 = std::min(PixelArtCanvas::kSize - 1, x0 + 1);
        const double frac = colPos - static_cast<double>(x0);
        const double env = std::min(1.0, progress / 0.015) * std::min(1.0, (1.0 - progress) / 0.04);

        double accL = 0.0;
        double accR = 0.0;
        for (int y = 0; y < PixelArtCanvas::kSize; ++y) {
            const uint32_t c0 = canvas.at(x0, y);
            const uint32_t c1 = canvas.at(x1, y);
            auto unpackLum = [](uint32_t c, double& r, double& g, double& b) {
                const double a = static_cast<double>((c >> 24) & 0xFFu) / 255.0;
                r = (static_cast<double>(c & 0xFFu) / 255.0) * a;
                g = (static_cast<double>((c >> 8) & 0xFFu) / 255.0) * a;
                b = (static_cast<double>((c >> 16) & 0xFFu) / 255.0) * a;
                return 0.30 * r + 0.59 * g + 0.11 * b;
            };
            double r0 = 0, g0 = 0, b0 = 0, r1 = 0, g1 = 0, b1 = 0;
            const double lum0 = unpackLum(c0, r0, g0, b0);
            const double lum1 = unpackLum(c1, r1, g1, b1);
            const double amp = lum0 * (1.0 - frac) + lum1 * frac;
            const double red = r0 * (1.0 - frac) + r1 * frac;
            const double grn = g0 * (1.0 - frac) + g1 * frac;
            const double blu = b0 * (1.0 - frac) + b1 * frac;

            phases[static_cast<size_t>(y)] += freqs[static_cast<size_t>(y)] * dt;
            if (phases[static_cast<size_t>(y)] >= 1.0) phases[static_cast<size_t>(y)] -= std::floor(phases[static_cast<size_t>(y)]);
            if (amp < 0.01) continue;

            const double ph = phases[static_cast<size_t>(y)];
            // Red adds rich FM overtone bite; Green adds shimmer octave; Blue shifts stereo pan!
            const double fmMod = red * 2.2 * std::sin(kTwoPi * ph * 2.0);
            const double sig = (std::sin(kTwoPi * ph + fmMod) + grn * 0.45 * std::sin(kTwoPi * ph * 3.0)) * amp;
            const double pan = canvas.stereoSpread ? std::clamp(0.5 + (blu - red) * 0.45, 0.05, 0.95) : 0.5;
            accL += sig * (1.0 - pan);
            accR += sig * pan;
        }
        const float l = static_cast<float>(accL * env);
        const float r = static_cast<float>(accR * env);
        sb->monoSamples[i] = l;
        sb->rightSamples[i] = r;
        peak = std::max(peak, std::max(std::abs(l), std::abs(r)));
    }

    const float norm = 0.88f / std::max(0.05f, peak);
    for (size_t i = 0; i < totalFrames; ++i) {
        sb->monoSamples[i] = std::clamp(sb->monoSamples[i] * norm, -0.98f, 0.98f);
        sb->rightSamples[i] = std::clamp(sb->rightSamples[i] * norm, -0.98f, 0.98f);
    }

    outParams.resetDefaults();
    outParams.synthMode = SynthEngineMode::LoFiSampler;
    outParams.samplerRootMidi = canvas.baseMidi;
    outParams.samplerBits = 16.0f;
    const float rootHz = 440.0f * std::pow(2.0f, static_cast<float>(canvas.baseMidi - 69) / 12.0f);
    outParams.set(ParamId::Frequency, rootHz);
    outParams.set(ParamId::PitchStart, rootHz);
    outParams.set(ParamId::PitchEnd, rootHz);
    outParams.set(ParamId::PitchSweep, 0.0f);
    outParams.set(ParamId::FineTune, 0.0f);
    outParams.set(ParamId::Attack, 1.0f);
    outParams.set(ParamId::Decay, 10.0f);
    outParams.set(ParamId::Sustain, 100.0f);
    outParams.set(ParamId::Release, 25.0f);
    outParams.set(ParamId::SoundDuration, static_cast<float>(dur));
    outParams.set(ParamId::FilterCutoff, 20000.0f);
    outParams.set(ParamId::Resonance, 0.0f);
    outParams.set(ParamId::MasterVolume, 100.0f);
    outParams.set(ParamId::MasterDynamics, 0.0f);
    return sb;
}

TrackerSong pixelArtToTrackerSong(const PixelArtCanvas& canvas, int bpm) {
    TrackerSong song;
    song.initDefaultSong();
    song.title = "Pixel-Art Pattern";
    song.sourceFormat = "PIXEL";
    song.numChannels = 6;
    song.initialBpm = std::clamp(bpm, 60, 220);
    song.initialSpeed = 6;
    song.orderList = {0};
    song.patterns.resize(1);
    song.patterns[0].resize(32, 6);

    song.instruments[1].name = "Pixel Lead";
    song.instruments[1].engine = SynthEngineMode::C64SID;
    song.instruments[1].waveform = 1;
    song.instruments[2].name = "Pixel Arp";
    song.instruments[2].engine = SynthEngineMode::AdLibOPL2;
    song.instruments[2].subPatch = 80;
    song.instruments[3].name = "Pixel Bass";
    song.instruments[3].engine = SynthEngineMode::GenesisYM2612;
    song.instruments[3].subPatch = 1;
    song.instruments[4].name = "Pixel Kick";
    song.instruments[4].engine = SynthEngineMode::AdLibOPL2;
    song.instruments[4].subPatch = 128;

    auto& pat = song.patterns[0];
    for (int col = 0; col < PixelArtCanvas::kSize; ++col) {
        const int r = col * 2;
        int ch = 0;
        for (int y = 0; y < PixelArtCanvas::kSize && ch < 4; ++y) {
            const uint32_t c = canvas.at(col, y);
            if (((c >> 24) & 0xFFu) < 32) continue;
            const int rowFromBottom = (PixelArtCanvas::kSize - 1) - y;
            const int midi = scaleRowToMidi(rowFromBottom, canvas.scaleIdx, canvas.baseMidi);
            auto& cell = pat.at(r, ch);
            cell.note = midiToTrackerNote(midi);
            cell.inst = static_cast<uint8_t>((rowFromBottom < 4) ? 3 : ((ch == 0) ? 1 : 2));
            ++ch;
        }
        if (col % 2 == 0) {
            pat.at(r, 4).note = midiToTrackerNote(36);
            pat.at(r, 4).inst = 4;
        }
    }
    return song;
}

// ============================================================================
// 2. Sound DNA Breeder (Evolutionary Crossbreeding)
// ============================================================================
std::array<SoundLabPatch, 6> breedSoundLabPatches(
    const SoundLabPatch& parentA,
    const SoundLabPatch& parentB,
    float crossoverBias01,
    float mutationRate01,
    uint32_t seed
) {
    std::array<SoundLabPatch, 6> kids{};
    ClRng rng(seed ^ 0xD4A85EEDu);
    const float bias = std::clamp(crossoverBias01, 0.0f, 1.0f);
    const float mut = std::clamp(mutationRate01, 0.0f, 1.0f);

    for (int k = 0; k < 6; ++k) {
        const bool baseFromB = rng.chance(bias);
        SoundLabPatch c = baseFromB ? parentB : parentA;
        const SoundLabPatch& other = baseFromB ? parentA : parentB;

        auto blendF = [&](float a, float b, float lo, float hi) -> float {
            const float w = std::clamp(bias + rng.range(-0.35f, 0.35f), 0.0f, 1.0f);
            float v = a * (1.0f - w) + b * w;
            if (rng.chance(mut)) v += rng.range(-(hi - lo) * 0.25f, (hi - lo) * 0.25f);
            return std::clamp(v, lo, hi);
        };

        c.tempoBpm = blendF(parentA.tempoBpm, parentB.tempoBpm, 60.0f, 200.0f);
        c.lfo1RateHz = blendF(parentA.lfo1RateHz, parentB.lfo1RateHz, 0.1f, 20.0f);
        c.lfo2RateHz = blendF(parentA.lfo2RateHz, parentB.lfo2RateHz, 0.05f, 6.0f);
        c.lfo1Wave = rng.chance(mut * 0.5f) ? rng.rangeInt(0, 6) : (rng.chance(bias) ? parentB.lfo1Wave : parentA.lfo1Wave);
        c.lfo2Wave = rng.chance(mut * 0.5f) ? rng.rangeInt(0, 6) : (rng.chance(bias) ? parentB.lfo2Wave : parentA.lfo2Wave);
        c.baseMidi = std::clamp(static_cast<int>(std::lround(blendF(static_cast<float>(parentA.baseMidi), static_cast<float>(parentB.baseMidi), 26.0f, 76.0f))), 24, 78);
        c.pitchEnvSemis = blendF(parentA.pitchEnvSemis, parentB.pitchEnvSemis, -36.0f, 36.0f);
        c.pitchEnvDecaySec = blendF(parentA.pitchEnvDecaySec, parentB.pitchEnvDecaySec, 0.02f, 2.0f);
        c.lfoPitchSemis = blendF(parentA.lfoPitchSemis, parentB.lfoPitchSemis, -12.0f, 12.0f);
        c.glideMs = blendF(parentA.glideMs, parentB.glideMs, 0.0f, 200.0f);
        c.subStepRate = rng.chance(bias) ? parentB.subStepRate : parentA.subStepRate;

        // Cross-splice 16-step Pitch, Gate & Modulation Sequencers
        for (int s = 0; s < 16; ++s) {
            const size_t idx = static_cast<size_t>(s);
            c.stepSeq[idx] = blendF(parentA.stepSeq[idx], parentB.stepSeq[idx], 0.0f, 1.0f);
            c.pitchSeq[idx] = rng.chance(bias) ? parentB.pitchSeq[idx] : parentA.pitchSeq[idx];
            if (rng.chance(mut * 0.45f)) c.pitchSeq[idx] = std::clamp(c.pitchSeq[idx] + rng.rangeInt(-7, 7), -18, 24);
            c.gateSeq[idx] = rng.chance(bias) ? parentB.gateSeq[idx] : parentA.gateSeq[idx];
            if (rng.chance(mut * 0.30f)) c.gateSeq[idx] = rng.chance(0.7f) ? rng.range(0.55f, 1.0f) : 0.0f;
        }
        c.gateSeq[0] = std::max(0.8f, c.gateSeq[0]);

        // Cross-splice module parameters with matching types in other parent + genetic mutation
        for (size_t mi = 0; mi < c.modules.size(); ++mi) {
            auto& m = c.modules[mi];
            if (m.type == SoundLabModuleType::Output) continue;
            const SoundLabModule* mate = (mi < other.modules.size()) ? &other.modules[mi] : nullptr;
            for (const auto& om : other.modules) {
                if (om.type == m.type) { mate = &om; break; }
            }
            const int cnt = soundLabModuleParamCount(m.type);
            for (int p = 0; p < cnt; ++p) {
                const size_t pi = static_cast<size_t>(p);
                float v = m.params[pi];
                if (mate && mate->type == m.type) {
                    const float w = std::clamp(bias + rng.range(-0.3f, 0.3f), 0.0f, 1.0f);
                    v = v * (1.0f - w) + mate->params[pi] * w;
                }
                if (rng.chance(mut)) {
                    v = std::clamp(v + rng.range(-0.38f, 0.38f), 0.02f, 0.98f);
                }
                m.params[pi] = v;
            }
        }

        // Cross-splice modulation routes
        for (auto& r : c.modRoutes) {
            if (rng.chance(mut * 0.5f)) r.source = static_cast<SoundLabModSource>(rng.rangeInt(0, 6));
            r.depth = std::clamp(r.depth + rng.range(-0.45f * mut, 0.45f * mut), -0.95f, 0.95f);
        }

        // Cross-splice ADLIB / SAM / Robot / Granular traits
        if (parentA.adlib.enabled || parentB.adlib.enabled) {
            c.adlib.enabled = rng.chance(0.75f);
            c.adlib.mix = blendF(parentA.adlib.mix, parentB.adlib.mix, 0.25f, 1.0f);
            c.adlib.feedback = rng.chance(bias) ? parentB.adlib.feedback : parentA.adlib.feedback;
            c.adlib.modMult = rng.chance(bias) ? parentB.adlib.modMult : parentA.adlib.modMult;
            c.adlib.carMult = rng.chance(bias) ? parentB.adlib.carMult : parentA.adlib.carMult;
            if (rng.chance(mut)) c.adlib.modLevel = rng.rangeInt(4, 48);
        }
        if (parentA.robot.enabled || parentB.robot.enabled) {
            c.robot.enabled = rng.chance(0.6f);
            c.robot.formantShift = blendF(parentA.robot.formantShift, parentB.robot.formantShift, -40.0f, 40.0f);
        }
        if (parentA.sam.enabled || parentB.sam.enabled) {
            c.sam.enabled = rng.chance(0.55f);
            c.sam.text = rng.chance(bias) ? parentB.sam.text : parentA.sam.text;
        }

        char nm[96];
        std::snprintf(nm, sizeof(nm), "DNA Child %d #%03X", k + 1, rng.u32() & 0xFFFu);
        c.name = nm;
        char idb[32];
        std::snprintf(idb, sizeof(idb), "dna_%08X", rng.u32());
        c.id = idb;
        c.validate();
        kids[static_cast<size_t>(k)] = std::move(c);
    }
    return kids;
}

// ============================================================================
// 3. Audio / Mic -> Tracker Notes & 8-Bit Demake Transcriber (Autocorrelation)
// ============================================================================
bool transcribeAudioToTracker(
    const std::vector<float>& monoSamples,
    int sampleRate,
    int targetChipIdx,
    int bpm,
    bool addAccompaniment,
    TrackerSong& outSong,
    std::string* summaryOut
) {
    if (monoSamples.empty() || sampleRate < 8000) return false;

    const int useBpm = std::clamp(bpm, 60, 220);
    const double stepSec = 60.0 / (static_cast<double>(useBpm) * 4.0); // 16th-note rows
    const size_t stepFrames = std::max<size_t>(256, static_cast<size_t>(stepSec * static_cast<double>(sampleRate)));
    const int totalSteps = std::clamp(static_cast<int>(monoSamples.size() / stepFrames), 8, 256);

    // Find global peak to normalize silence threshold
    float peak = 0.0f;
    for (float s : monoSamples) peak = std::max(peak, std::abs(s));
    if (peak < 1e-4f) return false;
    const float rmsThresh = peak * 0.08f;

    outSong = TrackerSong{};
    outSong.initDefaultSong();
    outSong.title = "8-Bit Transcribed Demake";
    outSong.sourceFormat = "DEMAKE";
    outSong.numChannels = addAccompaniment ? 4 : 2;
    outSong.initialBpm = useBpm;
    outSong.initialSpeed = 6;

    // Configure lead instrument for selected retro chip
    auto& lead = outSong.instruments[1];
    switch (std::clamp(targetChipIdx, 0, 5)) {
        case 0: lead.name = "NES Pulse Lead"; lead.engine = SynthEngineMode::Chiptune; lead.waveform = static_cast<int>(WaveformType::Pulse); break;
        case 1: lead.name = "C64 SID Lead"; lead.engine = SynthEngineMode::C64SID; lead.waveform = 5; break;
        case 2: lead.name = "AdLib Synth Lead"; lead.engine = SynthEngineMode::AdLibOPL2; lead.subPatch = 80; break;
        case 3: lead.name = "Genesis FM Lead"; lead.engine = SynthEngineMode::GenesisYM2612; lead.subPatch = 2; break;
        case 4: lead.name = "Karplus Pluck"; lead.engine = SynthEngineMode::KarplusString; break;
        default: lead.name = "Wavetable Lead"; lead.engine = SynthEngineMode::WavetableMorph; lead.subPatch = 1; break;
    }
    outSong.instruments[2].name = "Demake Bass";
    outSong.instruments[2].engine = (targetChipIdx == 3) ? SynthEngineMode::GenesisYM2612 : SynthEngineMode::AdLibOPL2;
    outSong.instruments[2].subPatch = (targetChipIdx == 3) ? 1 : 38;
    outSong.instruments[3].name = "Demake Kick";
    outSong.instruments[3].engine = SynthEngineMode::AdLibOPL2;
    outSong.instruments[3].subPatch = 128;
    outSong.instruments[4].name = "Demake Snare";
    outSong.instruments[4].engine = SynthEngineMode::AdLibOPL2;
    outSong.instruments[4].subPatch = 129;

    const int numPats = std::max(1, (totalSteps + 63) / 64);
    outSong.patterns.resize(static_cast<size_t>(numPats));
    outSong.orderList.clear();
    for (int p = 0; p < numPats; ++p) {
        outSong.patterns[static_cast<size_t>(p)].resize(64, outSong.numChannels);
        outSong.orderList.push_back(p);
    }

    const int minLag = std::max(16, sampleRate / 1200);
    const int maxLag = std::min(static_cast<int>(stepFrames / 2), sampleRate / 70);

    int prevMidi = -1;
    int noteCount = 0;
    for (int st = 0; st < totalSteps; ++st) {
        const size_t start = static_cast<size_t>(st) * stepFrames;
        const size_t win = std::min<size_t>(stepFrames, monoSamples.size() - start);
        if (win < static_cast<size_t>(maxLag * 2)) break;

        double rms = 0.0;
        for (size_t i = 0; i < win; ++i) {
            const double v = monoSamples[start + i];
            rms += v * v;
        }
        rms = std::sqrt(rms / static_cast<double>(win));

        const int pIdx = st / 64;
        const int row = st % 64;
        auto& pat = outSong.patterns[static_cast<size_t>(pIdx)];

        if (rms < rmsThresh) {
            if (prevMidi >= 0) {
                pat.at(row, 0).note = kTrackerNoteOff;
                prevMidi = -1;
            }
            continue;
        }

        // First-strong-peak normalized autocorrelation with parabolic interpolation (avoids octave/subharmonic lock)
        const size_t evalLen = std::min<size_t>(win - static_cast<size_t>(maxLag), 1024u);
        std::vector<double> corrs(static_cast<size_t>(maxLag + 1), -1.0);
        double maxCorr = 0.0;
        for (int lag = minLag; lag <= maxLag; ++lag) {
            double num = 0.0, e1 = 0.0, e2 = 0.0;
            for (size_t i = 0; i < evalLen; i += 2) {
                const double a = monoSamples[start + i];
                const double b = monoSamples[start + i + static_cast<size_t>(lag)];
                num += a * b;
                e1 += a * a;
                e2 += b * b;
            }
            const double denom = std::sqrt(e1 * e2);
            if (denom > 1e-8) {
                const double c = num / denom;
                corrs[static_cast<size_t>(lag)] = c;
                if (c > maxCorr) maxCorr = c;
            }
        }

        double bestLagF = -1.0;
        if (maxCorr >= 0.35) {
            const double peakThresh = std::max(0.35, maxCorr * 0.90);
            // Skip any initial high-correlation slope before the first negative/low dip if minLag is small
            int lag = minLag;
            if (corrs[static_cast<size_t>(lag)] > peakThresh) {
                while (lag < maxLag && corrs[static_cast<size_t>(lag)] > 0.25) ++lag;
            }
            int bestLag = -1;
            for (; lag < maxLag; ++lag) {
                const double c = corrs[static_cast<size_t>(lag)];
                if (c >= peakThresh) {
                    // Climb to the crest of this first strong fundamental peak
                    while (lag + 1 <= maxLag && corrs[static_cast<size_t>(lag + 1)] >= corrs[static_cast<size_t>(lag)]) {
                        ++lag;
                    }
                    bestLag = lag;
                    break;
                }
            }
            if (bestLag > minLag && bestLag < maxLag) {
                const double y0 = corrs[static_cast<size_t>(bestLag - 1)];
                const double y1 = corrs[static_cast<size_t>(bestLag)];
                const double y2 = corrs[static_cast<size_t>(bestLag + 1)];
                const double d = (y0 - 2.0 * y1 + y2);
                const double shift = (std::abs(d) > 1e-12) ? std::clamp(0.5 * (y0 - y2) / d, -0.5, 0.5) : 0.0;
                bestLagF = static_cast<double>(bestLag) + shift;
            } else if (bestLag > 0) {
                bestLagF = static_cast<double>(bestLag);
            }
        }

        if (bestLagF > 0.0) {
            const double hz = static_cast<double>(sampleRate) / bestLagF;
            const int midi = std::clamp(static_cast<int>(std::lround(69.0 + 12.0 * std::log2(hz / 440.0))), 36, 90);
            if (midi != prevMidi) {
                pat.at(row, 0).note = midiToTrackerNote(midi);
                pat.at(row, 0).inst = 1;
                ++noteCount;
                if (addAccompaniment && row % 4 == 0) {
                    pat.at(row, 1).note = midiToTrackerNote(std::max(28, midi - 12));
                    pat.at(row, 1).inst = 2;
                }
                prevMidi = midi;
            }
        }

        if (addAccompaniment) {
            if (row % 4 == 0) {
                pat.at(row, 2).note = midiToTrackerNote(36);
                pat.at(row, 2).inst = 3;
            }
            if (row % 8 == 4) {
                pat.at(row, 3).note = midiToTrackerNote(38);
                pat.at(row, 3).inst = 4;
            }
        }
    }

    if (summaryOut) {
        *summaryOut = "Transcribed " + std::to_string(noteCount) + " notes across " + std::to_string(totalSteps) + " steps (" + lead.name + ").";
    }
    return noteCount > 0;
}

// ============================================================================
// 4. One-Click Full Multi-Pattern Retro Song Composer (4 Patterns, 8 Channels)
// ============================================================================
const char* retroSongGenreName(int idx) {
    static constexpr const char* kNames[kRetroGenreCount] = {
        "8-Bit Boss Fight",
        "Sega 16-Bit Action",
        "Disco Arcade Groove",
        "Cyberpunk Synthwave",
        "Dark Dungeon Quest",
        "Space Ambient Odyssey"
    };
    return kNames[std::clamp(idx, 0, kRetroGenreCount - 1)];
}

TrackerSong composeFullRetroSong(int genreIdx, uint32_t seed, int bpmOverride) {
    const int g = std::clamp(genreIdx, 0, kRetroGenreCount - 1);
    ClRng rng(seed ^ 0xC04905E1u);

    TrackerSong song;
    song.initDefaultSong();
    char titleBuf[80];
    std::snprintf(titleBuf, sizeof(titleBuf), "%s #%03X", retroSongGenreName(g), rng.u32() & 0xFFFu);
    song.title = titleBuf;
    song.sourceFormat = "PROSONG";
    song.numChannels = 8;
    song.initialSpeed = 6;

    static constexpr int kDefaultBpms[kRetroGenreCount] = {152, 138, 122, 116, 108, 92};
    song.initialBpm = (bpmOverride >= 60 && bpmOverride <= 220) ? bpmOverride : (kDefaultBpms[g] + rng.rangeInt(-6, 8));

    // Pick root key & musical scale per genre
    const int rootMidi = rng.rangeInt(45, 57); // A2..A3
    const int scaleId = (g == 0 || g == 4) ? 3 : ((g == 2) ? 1 : ((g == 5) ? 4 : 0)); // Phrygian/Pent/Whole/Minor
    const ClScale& sc = kClScales[scaleId];

    // Configure 8 genre-authentic instruments
    auto setInst = [&](int slot, const char* nm, SynthEngineMode eng, int sub, int wave, float rev = 0.0f, float del = 0.0f, float chr = 0.0f) {
        auto& ti = song.instruments[static_cast<size_t>(slot)];
        ti.name = nm;
        ti.engine = eng;
        ti.subPatch = sub;
        ti.waveform = wave;
        ti.fxReverb = rev;
        ti.fxDelay = del;
        ti.fxChorus = chr;
        ti.defaultVolume = 0.90f;
    };

    if (g == 0) { // 8-Bit Boss Fight
        setInst(1, "Boss Pulse Lead", SynthEngineMode::Chiptune, 0, static_cast<int>(WaveformType::Pulse), 10, 20, 0);
        setInst(2, "Boss Harmony",    SynthEngineMode::C64SID, 0, 5, 10, 15, 0);
        setInst(3, "Boss Fast Arp",   SynthEngineMode::Chiptune, 0, static_cast<int>(WaveformType::Square), 0, 25, 0);
        setInst(4, "Boss Bass",       SynthEngineMode::C64SID, 0, 0, 0, 0, 0);
        setInst(5, "Boss Brass Stab", SynthEngineMode::AdLibOPL2, 62, 0, 20, 10, 15);
    } else if (g == 1) { // Sega 16-Bit Action
        setInst(1, "Genesis Lead",    SynthEngineMode::GenesisYM2612, 2, 0, 15, 25, 20);
        setInst(2, "Genesis Brass",   SynthEngineMode::GenesisYM2612, 3, 0, 15, 10, 25);
        setInst(3, "Genesis Bell Arp",SynthEngineMode::GenesisYM2612, 6, 0, 25, 35, 15);
        setInst(4, "Genesis SlapBass",SynthEngineMode::GenesisYM2612, 1, 0, 0, 0, 0);
        setInst(5, "Genesis E-Piano", SynthEngineMode::GenesisYM2612, 0, 0, 25, 20, 30);
    } else if (g == 2) { // Disco Arcade Groove
        setInst(1, "Disco Synth Lead",SynthEngineMode::AdLibOPL2, 81, 0, 20, 25, 35);
        setInst(2, "Disco Strings",   SynthEngineMode::AdLibOPL2, 48, 0, 35, 15, 40);
        setInst(3, "Disco Funk Clav", SynthEngineMode::AdLibOPL2, 7, 0, 10, 20, 15);
        setInst(4, "Disco OctaveBass",SynthEngineMode::GenesisYM2612, 1, 0, 0, 0, 10);
        setInst(5, "Disco Brass Hit", SynthEngineMode::AdLibOPL2, 61, 0, 25, 15, 20);
    } else if (g == 3) { // Cyberpunk Synthwave
        setInst(1, "Cyber Saw Lead",  SynthEngineMode::WavetableMorph, 2, 0, 35, 45, 40);
        setInst(2, "Cyber Pad",       SynthEngineMode::WavetableMorph, 6, 0, 55, 35, 50);
        setInst(3, "Cyber SID Arp",   SynthEngineMode::C64SID, 0, 4, 20, 40, 25);
        setInst(4, "Cyber ReeseBass", SynthEngineMode::GenesisYM2612, 4, 0, 10, 0, 25);
        setInst(5, "Cyber FM Bell",   SynthEngineMode::AdLibOPL2, 10, 0, 40, 35, 20);
    } else if (g == 4) { // Dark Dungeon Quest
        setInst(1, "Dungeon Harp",    SynthEngineMode::KarplusString, 0, 0, 45, 35, 20);
        setInst(2, "Dungeon Organ",   SynthEngineMode::AdLibOPL2, 19, 0, 50, 20, 30);
        setInst(3, "Dungeon Strings", SynthEngineMode::AdLibOPL2, 49, 0, 55, 25, 35);
        setInst(4, "Dungeon Bass",    SynthEngineMode::AdLibOPL2, 33, 0, 20, 0, 0);
        setInst(5, "Dungeon Bell",    SynthEngineMode::AdLibOPL2, 14, 0, 60, 40, 25);
    } else { // Space Ambient Odyssey
        setInst(1, "Nebula Lead",     SynthEngineMode::WavetableMorph, 5, 0, 65, 55, 50);
        setInst(2, "Cosmic Choir",    SynthEngineMode::AdLibOPL2, 52, 0, 75, 45, 55);
        setInst(3, "Crystal Pluck",   SynthEngineMode::KarplusString, 0, 0, 55, 60, 35);
        setInst(4, "Deep Sub Drone",  SynthEngineMode::AdLibOPL2, 39, 0, 45, 20, 30);
        setInst(5, "Alien Pulse",     SynthEngineMode::C64SID, 0, 2, 50, 55, 45);
    }
    setInst(6, "Kick Drum",  SynthEngineMode::AdLibOPL2, 128, 0);
    setInst(7, "Snare Drum", SynthEngineMode::AdLibOPL2, 129, 0);
    setInst(8, "Hi-Hat",     SynthEngineMode::AdLibOPL2, 132, 0);

    // Chord progression (4 chords, 16 rows each per 64-row pattern)
    static constexpr int kProgs[5][4] = {
        {0, 5, 3, 4}, // i - VI - iv - v (Epic Boss / Action)
        {0, 2, 3, 4}, // i - III - iv - v (Disco / Synthwave)
        {0, 6, 5, 4}, // Andalusian cadence (Dungeon / Boss)
        {0, 3, 5, 6}, // Heroic retro
        {0, 4, 2, 5}  // Space Ambient
    };
    const int* prog = kProgs[rng.rangeInt(0, 4)];

    // Generate a catchy 16-row motif (A) and answering motif (B)
    std::array<int, 16> motifA{};
    std::array<int, 16> motifB{};
    for (int i = 0; i < 16; ++i) {
        motifA[static_cast<size_t>(i)] = (i % 2 == 0 || rng.chance(0.45f)) ? rng.rangeInt(0, sc.len - 1) : -1;
        motifB[static_cast<size_t>(i)] = (i % 2 == 0 || rng.chance(0.50f)) ? rng.rangeInt(0, sc.len - 1) : -1;
    }
    motifA[0] = 0;
    motifB[0] = 2 % sc.len;

    // 4 Patterns: 0=Intro, 1=Verse, 2=Chorus, 3=Breakdown
    song.patterns.resize(4);
    song.orderList = {0, 1, 2, 1, 3, 2};

    for (int p = 0; p < 4; ++p) {
        auto& pat = song.patterns[static_cast<size_t>(p)];
        pat.resize(64, 8);
        const bool isIntro = (p == 0);
        const bool isChorus = (p == 2);
        const bool isBreak = (p == 3);

        for (int r = 0; r < 64; ++r) {
            const int bar = r / 16;
            const int step = r % 16;
            const int degRoot = prog[bar] % sc.len;
            const int chordRoot = rootMidi + sc.semis[degRoot];
            const int chord3rd  = rootMidi + sc.semis[(degRoot + 2) % sc.len] + ((degRoot + 2 >= sc.len) ? 12 : 0);
            const int chord5th  = rootMidi + sc.semis[(degRoot + 4) % sc.len] + ((degRoot + 4 >= sc.len) ? 12 : 0);

            // Ch 3: Driving Bassline
            if (!isBreak || step % 4 == 0) {
                const bool bassHit = (g == 5) ? (step == 0 || step == 8) : (step % 2 == 0);
                if (bassHit) {
                    const int octUp = (g == 2 && step % 4 == 2) ? 12 : ((g == 0 && step % 4 == 2) ? 12 : 0);
                    pat.at(r, 3).note = midiToTrackerNote(std::max(28, chordRoot - 12 + octUp));
                    pat.at(r, 3).inst = 4;
                }
            }

            // Ch 2: Fast Chord Arpeggio
            if (!isIntro || bar >= 2) {
                if (step % 2 == 0) {
                    const int arpNotes[3] = {chordRoot + 12, chord3rd + 12, chord5th + 12};
                    pat.at(r, 2).note = midiToTrackerNote(arpNotes[(step / 2) % 3]);
                    pat.at(r, 2).inst = 3;
                    pat.at(r, 2).vol = 44;
                }
            }

            // Ch 4: Pad / Brass Chords on bar starts
            if (step == 0 || (isChorus && step == 10)) {
                pat.at(r, 4).note = midiToTrackerNote(chord3rd);
                pat.at(r, 4).inst = 5;
                pat.at(r, 4).vol = 48;
            }

            // Ch 0: Main Lead Melody (Verse & Chorus) + Ch 1: Harmony (Chorus)
            if (!isIntro && !isBreak) {
                const int mDeg = ((bar % 2 == 0) ? motifA : motifB)[static_cast<size_t>(step)];
                if (mDeg >= 0) {
                    const int leadDeg = (degRoot + mDeg) % sc.len;
                    const int leadMidi = rootMidi + 12 + sc.semis[leadDeg] + (isChorus && rng.chance(0.25f) ? 12 : 0);
                    pat.at(r, 0).note = midiToTrackerNote(leadMidi);
                    pat.at(r, 0).inst = 1;
                    if (isChorus && step % 4 == 0) {
                        const int harmMidi = rootMidi + 12 + sc.semis[(leadDeg + 2) % sc.len];
                        pat.at(r, 1).note = midiToTrackerNote(harmMidi);
                        pat.at(r, 1).inst = 2;
                        pat.at(r, 1).vol = 46;
                    }
                }
            } else if (isBreak && step % 4 == 0) {
                pat.at(r, 1).note = midiToTrackerNote(chord5th + 12);
                pat.at(r, 1).inst = 2;
            }

            // Ch 5, 6, 7: Drums (skip heavy drums on Space Ambient)
            if (g != 5) {
                const bool kickHit = (g == 2) ? (step % 4 == 0) : (step == 0 || step == 6 || step == 8 || (step == 14 && isChorus));
                const bool snareHit = (step == 4 || step == 12 || (bar == 3 && step >= 14));
                const bool hatHit = (!isBreak) && (step % 2 == 0 || (isChorus && step % 2 == 1));
                if (kickHit) { pat.at(r, 5).note = midiToTrackerNote(36); pat.at(r, 5).inst = 6; }
                if (snareHit && !isIntro) { pat.at(r, 6).note = midiToTrackerNote(38); pat.at(r, 6).inst = 7; }
                if (hatHit) { pat.at(r, 7).note = midiToTrackerNote(42); pat.at(r, 7).inst = 8; pat.at(r, 7).vol = (step % 4 == 2) ? 52 : 34; }
            }
        }
    }
    return song;
}

// ============================================================================
// 5. Conway's Game of Life & Euclidean Polyrhythm Engine
// ============================================================================
bool EuclideanRing::isPulseAt(int stepIdx) const {
    if (!enabled || steps <= 0 || pulses <= 0) return false;
    const int k = std::clamp(pulses, 0, steps);
    const int s = ((stepIdx - rotation) % steps + steps) % steps;
    // Standard Bjorklund / Bresenham Euclidean pulse distribution
    return ((s * k) % steps) < k;
}

LifeEuclidState::LifeEuclidState() {
    loadLifePreset(0);
    rings[0] = {16, 5, 0, 36, 128, true, 0};  // Kick E(5,16)
    rings[1] = {16, 4, 4, 38, 129, true, 0};  // Snare E(4,16)
    rings[2] = {12, 7, 1, 42, 132, true, 0};  // Polyrhythmic Hi-Hat E(7,12)
    rings[3] = {11, 5, 0, 48, 38,  true, 0};  // Polyrhythmic Acid Bass E(5,11)
}

void LifeEuclidState::loadLifePreset(int idx) {
    cells.fill(0);
    generation = 0;
    auto set = [&](int x, int y) {
        if (x >= 0 && x < kGrid && y >= 0 && y < kGrid) cells[static_cast<size_t>(y * kGrid + x)] = 1;
    };
    const int p = std::clamp(idx, 0, 4);
    if (p == 0) { // Twin Gliders
        set(2, 1); set(3, 2); set(1, 3); set(2, 3); set(3, 3);
        set(10, 8); set(11, 9); set(9, 10); set(10, 10); set(11, 10);
    } else if (p == 1) { // Pulsar / Oscillator
        for (int i = 2; i <= 4; ++i) { set(i, 6); set(i, 9); set(15 - i, 6); set(15 - i, 9); }
        for (int i = 2; i <= 4; ++i) { set(6, i); set(9, i); set(6, 15 - i); set(9, 15 - i); }
    } else if (p == 2) { // Lightweight Spaceship
        set(4, 6); set(7, 6); set(8, 7); set(4, 8); set(8, 8); set(5, 9); set(6, 9); set(7, 9); set(8, 9);
    } else if (p == 3) { // R-Pentomino (Long chaotic evolution!)
        set(7, 6); set(8, 6); set(6, 7); set(7, 7); set(7, 8);
    } else {
        ClRng rng(nextSoundLabEntropySeed());
        for (uint8_t& c : cells) c = rng.chance(0.28f) ? 1 : 0;
    }
}

void LifeEuclidState::stepLife() {
    std::array<uint8_t, kGrid * kGrid> next{};
    for (int y = 0; y < kGrid; ++y) {
        for (int x = 0; x < kGrid; ++x) {
            int nb = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if (dx == 0 && dy == 0) continue;
                    const int nx = (x + dx + kGrid) % kGrid;
                    const int ny = (y + dy + kGrid) % kGrid;
                    nb += cells[static_cast<size_t>(ny * kGrid + nx)] ? 1 : 0;
                }
            }
            const bool alive = cells[static_cast<size_t>(y * kGrid + x)] != 0;
            next[static_cast<size_t>(y * kGrid + x)] = (alive ? (nb == 2 || nb == 3) : (nb == 3)) ? 1 : 0;
        }
    }
    cells = next;
    ++generation;
    if (autoReseed && liveCount() == 0) {
        loadLifePreset(4);
    }
}

int LifeEuclidState::liveCount() const {
    int cnt = 0;
    for (uint8_t c : cells) cnt += (c != 0);
    return cnt;
}

std::vector<int> LifeEuclidState::collectLifeNotes(int maxNotes) const {
    std::vector<int> out;
    const int col = generation % kGrid;
    for (int y = 0; y < kGrid && static_cast<int>(out.size()) < maxNotes; ++y) {
        if (cells[static_cast<size_t>(y * kGrid + col)]) {
            out.push_back(scaleRowToMidi((kGrid - 1) - y, scaleIdx, baseMidi));
        }
    }
    return out;
}

TrackerSong bakeLifeEuclidToTracker(LifeEuclidState state, int totalRows) {
    TrackerSong song;
    song.initDefaultSong();
    song.title = "Life & Euclidean Groove";
    song.sourceFormat = "LIFE";
    song.numChannels = 8;
    song.initialBpm = std::clamp(static_cast<int>(std::lround(state.bpm)), 60, 220);
    song.initialSpeed = 6;
    song.orderList = {0};
    song.patterns.resize(1);
    const int rows = std::clamp(totalRows, 16, 128);
    song.patterns[0].resize(rows, 8);

    // Instruments 1..4 = Euclidean rings, 5..6 = Game of Life synth voices
    for (int r = 0; r < 4; ++r) {
        song.instruments[static_cast<size_t>(r + 1)].name = "Euclid Ring " + std::to_string(r + 1);
        song.instruments[static_cast<size_t>(r + 1)].engine = SynthEngineMode::AdLibOPL2;
        song.instruments[static_cast<size_t>(r + 1)].subPatch = std::clamp(state.rings[static_cast<size_t>(r)].adlibPatch, 0, kAdLibPatchCount - 1);
    }
    song.instruments[5].name = "Life Lead";
    song.instruments[5].engine = SynthEngineMode::WavetableMorph;
    song.instruments[5].subPatch = 2;
    song.instruments[5].fxDelay = 30.0f;
    song.instruments[5].fxReverb = 30.0f;
    song.instruments[6].name = "Life Arp";
    song.instruments[6].engine = SynthEngineMode::C64SID;
    song.instruments[6].waveform = 5;

    auto& pat = song.patterns[0];
    for (int row = 0; row < rows; ++row) {
        if (state.useEuclid) {
            for (int i = 0; i < 4; ++i) {
                const auto& ring = state.rings[static_cast<size_t>(i)];
                if (ring.isPulseAt(row)) {
                    pat.at(row, i).note = midiToTrackerNote(ring.midiNote);
                    pat.at(row, i).inst = static_cast<uint8_t>(i + 1);
                }
            }
        }
        if (state.useLife) {
            const auto notes = state.collectLifeNotes(4);
            for (size_t n = 0; n < notes.size() && n < 4; ++n) {
                pat.at(row, static_cast<int>(4 + n)).note = midiToTrackerNote(notes[n]);
                pat.at(row, static_cast<int>(4 + n)).inst = (n % 2 == 0) ? 5 : 6;
            }
            if (row % 2 == 1) state.stepLife();
        }
    }
    return song;
}

// ============================================================================
// 6. Instant Era Remixer for Any Loaded Tracker / MIDI Song
// ============================================================================
const char* eraRemixName(int idx) {
    static constexpr const char* kNames[kEraRemixCount] = {
        "Game Boy 8-Bit Demake",
        "Sega Genesis 16-Bit FM",
        "1989 AdLib DOS OPL2",
        "Robot & SAM Choir",
        "Melody Mirror (Upside-Down)",
        "Nightcore (+25% Speed, +3 st)",
        "Vaporwave (-25% Speed, -4 st)",
        "Microtonal Alien Scale"
    };
    return kNames[std::clamp(idx, 0, kEraRemixCount - 1)];
}

void applyEraRemixToTracker(TrackerSong& song, int remixIdx) {
    const int mode = std::clamp(remixIdx, 0, kEraRemixCount - 1);
    if (mode == 0) { // Game Boy 8-Bit Demake
        static constexpr WaveformType kGbWaves[4] = {WaveformType::Pulse, WaveformType::Square, WaveformType::Triangle, WaveformType::LfsrNoise};
        for (int i = 1; i <= kMaxTrackerInstruments; ++i) {
            auto& ti = song.instruments[static_cast<size_t>(i)];
            ti.engine = SynthEngineMode::Chiptune;
            ti.waveform = static_cast<int>(kGbWaves[(i - 1) % 4]);
            ti.fxCrush = 38.0f;
            ti.fxReverb = 0.0f;
            ti.fxChorus = 0.0f;
        }
        song.title += " [GameBoy]";
    } else if (mode == 1) { // Sega Genesis 16-Bit FM
        for (int i = 1; i <= kMaxTrackerInstruments; ++i) {
            auto& ti = song.instruments[static_cast<size_t>(i)];
            if (ti.engine == SynthEngineMode::AdLibOPL2 && ti.subPatch >= 128) continue; // Keep drums punchy
            ti.engine = SynthEngineMode::GenesisYM2612;
            ti.subPatch = (i * 3) % kYm2612PatchCount;
            ti.fxChorus = 20.0f;
        }
        song.title += " [Genesis]";
    } else if (mode == 2) { // 1989 AdLib DOS OPL2
        static constexpr int kDosPatches[8] = {80, 38, 62, 16, 48, 4, 81, 30};
        for (int i = 1; i <= kMaxTrackerInstruments; ++i) {
            auto& ti = song.instruments[static_cast<size_t>(i)];
            if (ti.engine == SynthEngineMode::AdLibOPL2 && ti.subPatch >= 128) continue;
            ti.engine = SynthEngineMode::AdLibOPL2;
            ti.subPatch = kDosPatches[(i - 1) % 8];
            ti.fxCrush = 0.0f;
        }
        song.title += " [AdLib89]";
    } else if (mode == 3) { // Robot & SAM Choir
        static constexpr const char* kChoirWords[4] = {"AHH", "OOH", "CYBER", "WAVE"};
        for (int i = 1; i <= kMaxTrackerInstruments; ++i) {
            auto& ti = song.instruments[static_cast<size_t>(i)];
            if (ti.engine == SynthEngineMode::AdLibOPL2 && ti.subPatch >= 128) continue;
            if (i % 3 == 0) {
                ti.engine = SynthEngineMode::SamTTS;
                ti.samText = kChoirWords[i % 4];
            } else {
                ti.engine = SynthEngineMode::RobotVoice;
                ti.subPatch = (i * 2) % kRobotPresetCount;
            }
            ti.fxReverb = 35.0f;
        }
        song.title += " [RobotChoir]";
    } else if (mode == 4) { // Melody Mirror (Upside-Down Song around median pitch!)
        std::vector<int> allMidis;
        for (const auto& pat : song.patterns) {
            for (const auto& cell : pat.cells) {
                if (cell.note >= 1 && cell.note <= 96) allMidis.push_back(trackerNoteToMidi(cell.note));
            }
        }
        if (!allMidis.empty()) {
            std::sort(allMidis.begin(), allMidis.end());
            const int pivot = allMidis[allMidis.size() / 2u];
            for (auto& pat : song.patterns) {
                for (auto& cell : pat.cells) {
                    if (cell.note >= 1 && cell.note <= 96) {
                        const int m = trackerNoteToMidi(cell.note);
                        const int inv = std::clamp(2 * pivot - m, 24, 96);
                        cell.note = midiToTrackerNote(inv);
                    }
                }
            }
        }
        song.title += " [Mirror]";
    } else if (mode == 5) { // Nightcore (+25% BPM, +3 semitones)
        song.initialBpm = std::clamp(static_cast<int>(std::lround(song.initialBpm * 1.25)), 60, 240);
        for (auto& pat : song.patterns) {
            for (auto& cell : pat.cells) {
                if (cell.note >= 1 && cell.note <= 96) {
                    cell.note = midiToTrackerNote(std::clamp(trackerNoteToMidi(cell.note) + 3, 24, 96));
                }
            }
        }
        song.title += " [Nightcore]";
    } else if (mode == 6) { // Vaporwave (-25% BPM, -4 semitones, lush Chorus + Reverb + Delay)
        song.initialBpm = std::clamp(static_cast<int>(std::lround(song.initialBpm * 0.75)), 48, 200);
        for (auto& pat : song.patterns) {
            for (auto& cell : pat.cells) {
                if (cell.note >= 1 && cell.note <= 96) {
                    cell.note = midiToTrackerNote(std::clamp(trackerNoteToMidi(cell.note) - 4, 24, 96));
                }
            }
        }
        for (int i = 1; i <= kMaxTrackerInstruments; ++i) {
            song.instruments[static_cast<size_t>(i)].fxReverb = 55.0f;
            song.instruments[static_cast<size_t>(i)].fxChorus = 45.0f;
            song.instruments[static_cast<size_t>(i)].fxDelay = 30.0f;
        }
        song.title += " [Vaporwave]";
    } else { // Microtonal Alien Scale (19-EDO / Bohlen-Pierce inspired fine-tuning + Space FX)
        static constexpr float kAlienDetunes[8] = {0.0f, 0.37f, -0.42f, 0.63f, -0.28f, 0.51f, -0.61f, 0.24f};
        for (int i = 1; i <= kMaxTrackerInstruments; ++i) {
            auto& ti = song.instruments[static_cast<size_t>(i)];
            ti.fineTuneSemis = kAlienDetunes[(i - 1) % 8];
            ti.fxChorus = 40.0f;
            ti.fxReverb = 45.0f;
        }
        song.title += " [Microtonal]";
    }
}

// ============================================================================
// 7. Game-Dev Code & Retro Chip Register Exporters (.h/.py/.cs/.gd/.dro/.vgm)
// ============================================================================
std::string getExeDevExportDir() {
    return ProjectManager::getWritableAppSubdir("export_dev");
}

bool exportAudioAsCode(
    const std::string& path,
    const std::vector<float>& monoSamples,
    int sampleRate,
    const std::string& symbolName,
    int langIdx,
    std::string& errOut
) {
    if (monoSamples.empty()) {
        errOut = "Audio buffer is empty.";
        return false;
    }
    try {
        const std::filesystem::path fp(path);
        if (fp.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(fp.parent_path(), ec);
        }
        std::ofstream ofs(fp);
        if (!ofs) {
            errOut = "Cannot open output file: " + path;
            return false;
        }

        std::string sym;
        for (unsigned char c : symbolName) {
            if (std::isalnum(c) || c == '_') sym.push_back(static_cast<char>(c));
            else if (c == ' ' || c == '-') sym.push_back('_');
        }
        if (sym.empty() || std::isdigit(static_cast<unsigned char>(sym[0]))) sym = "pw_sfx_" + sym;

        // Downsample politely if huge so header files stay compact & fast to compile in game engines (cap ~22050Hz, 4s)
        const int step = (sampleRate > 24000) ? 2 : 1;
        const int outSr = std::max(8000, sampleRate / step);
        const size_t maxOut = std::min<size_t>(monoSamples.size() / static_cast<size_t>(step), static_cast<size_t>(outSr) * 4u);

        if (langIdx == 0) { // C/C++ Header (.h)
            ofs << "#pragma once\n// Exported by PixelWave Studio (" << outSr << " Hz, 16-bit signed mono PCM)\n";
            ofs << "#include <cstdint>\n#include <cstddef>\n\n";
            ofs << "static constexpr int " << sym << "_sample_rate = " << outSr << ";\n";
            ofs << "static constexpr size_t " << sym << "_length = " << maxOut << ";\n";
            ofs << "static const int16_t " << sym << "_pcm[" << maxOut << "] = {\n";
            for (size_t i = 0; i < maxOut; ++i) {
                const float s = std::clamp(monoSamples[i * static_cast<size_t>(step)], -1.0f, 1.0f);
                const int16_t v = static_cast<int16_t>(std::lround(s * 32767.0f));
                ofs << v << ((i + 1 < maxOut) ? "," : "") << (((i + 1) % 16 == 0) ? "\n" : " ");
            }
            ofs << "\n};\n";
        } else if (langIdx == 1) { // Python (.py)
            ofs << "# Exported by PixelWave Studio (" << outSr << " Hz, float32 mono)\n";
            ofs << sym << "_sample_rate = " << outSr << "\n";
            ofs << sym << "_samples = [\n";
            for (size_t i = 0; i < maxOut; ++i) {
                char fb[24];
                std::snprintf(fb, sizeof(fb), "%.4f", std::clamp(monoSamples[i * static_cast<size_t>(step)], -1.0f, 1.0f));
                ofs << fb << ((i + 1 < maxOut) ? "," : "") << (((i + 1) % 12 == 0) ? "\n" : " ");
            }
            ofs << "\n]\n";
        } else if (langIdx == 2) { // C# / Unity (.cs)
            ofs << "// Exported by PixelWave Studio for Unity AudioClip (" << outSr << " Hz)\n";
            ofs << "public static class " << sym << "_Clip {\n";
            ofs << "    public const int SampleRate = " << outSr << ";\n";
            ofs << "    public static readonly float[] Samples = new float[] {\n";
            for (size_t i = 0; i < maxOut; ++i) {
                char fb[24];
                std::snprintf(fb, sizeof(fb), "%.4ff", std::clamp(monoSamples[i * static_cast<size_t>(step)], -1.0f, 1.0f));
                ofs << fb << ((i + 1 < maxOut) ? "," : "") << (((i + 1) % 12 == 0) ? "\n" : " ");
            }
            ofs << "\n    };\n}\n";
        } else { // GDScript / Godot (.gd)
            ofs << "# Exported by PixelWave Studio for Godot AudioStreamGenerator (" << outSr << " Hz)\n";
            ofs << "const SAMPLE_RATE := " << outSr << "\n";
            ofs << "const SAMPLES := PackedFloat32Array([\n";
            for (size_t i = 0; i < maxOut; ++i) {
                char fb[24];
                std::snprintf(fb, sizeof(fb), "%.4f", std::clamp(monoSamples[i * static_cast<size_t>(step)], -1.0f, 1.0f));
                ofs << fb << ((i + 1 < maxOut) ? "," : "") << (((i + 1) % 12 == 0) ? "\n" : " ");
            }
            ofs << "\n])\n";
        }
        return ofs.good();
    } catch (const std::exception& e) {
        errOut = e.what();
        return false;
    }
}

bool exportTrackerAsDosboxDro(const std::string& path, const TrackerSong& song, std::string& errOut) {
    if (song.orderList.empty() || song.patterns.empty()) {
        errOut = "Tracker song is empty.";
        return false;
    }
    try {
        const std::filesystem::path fp(path);
        if (fp.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(fp.parent_path(), ec);
        }

        // Build OPL2 register stream (up to 9 OPL2 hardware channels)
        std::vector<uint8_t> regCodemap;
        std::unordered_map<uint8_t, uint8_t> regToCode;
        auto getCode = [&](uint8_t reg) -> uint8_t {
            auto it = regToCode.find(reg);
            if (it != regToCode.end()) return it->second;
            const uint8_t idx = static_cast<uint8_t>(regCodemap.size());
            regCodemap.push_back(reg);
            regToCode[reg] = idx;
            return idx;
        };

        std::vector<uint8_t> body;
        auto emitReg = [&](uint8_t reg, uint8_t val) {
            body.push_back(getCode(reg));
            body.push_back(val);
        };

        // Reserve short-delay (0xFE) & long-delay (0xFF) codes safely; codemap stays < 120 regs
        const uint8_t kShortDelay = 0x7Eu;
        const uint8_t kLongDelay = 0x7Fu;
        uint32_t totalMs = 0;
        auto emitDelayMs = [&](uint32_t ms) {
            totalMs += ms;
            while (ms > 0) {
                if (ms <= 256) {
                    body.push_back(kShortDelay);
                    body.push_back(static_cast<uint8_t>(ms - 1));
                    ms = 0;
                } else {
                    const uint32_t blocks = std::min<uint32_t>(256, ms / 256);
                    body.push_back(kLongDelay);
                    body.push_back(static_cast<uint8_t>(blocks - 1));
                    ms -= blocks * 256;
                }
            }
        };

        // Enable OPL2 waveform select (reg 0x01 bit 5)
        emitReg(0x01, 0x20);

        static constexpr uint8_t kModOff[9] = {0x00, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x10, 0x11, 0x12};
        static constexpr uint8_t kCarOff[9] = {0x03, 0x04, 0x05, 0x0B, 0x0C, 0x0D, 0x13, 0x14, 0x15};
        std::array<int, 9> chInst{}; chInst.fill(1);
        std::array<int, 9> chPatchLoaded{}; chPatchLoaded.fill(-1);

        int speed = std::max(1, song.initialSpeed);
        int bpm = std::clamp(song.initialBpm, 32, 255);

        for (int ord : song.orderList) {
            if (ord < 0 || ord >= static_cast<int>(song.patterns.size())) continue;
            const auto& pat = song.patterns[static_cast<size_t>(ord)];
            const int chCount = std::min(9, pat.channels);
            for (int r = 0; r < pat.rows; ++r) {
                for (int c = 0; c < chCount; ++c) {
                    const auto& cell = pat.at(r, c);
                    if (cell.inst >= 1 && cell.inst <= kMaxTrackerInstruments) chInst[static_cast<size_t>(c)] = cell.inst;
                    if (cell.fxCmd == 0x0F && cell.fxParam > 0) {
                        if (cell.fxParam < 32) speed = cell.fxParam;
                        else bpm = cell.fxParam;
                    }
                    if (cell.note == kTrackerNoteOff) {
                        emitReg(static_cast<uint8_t>(0xB0 + c), 0x00);
                    } else if (cell.note >= 1 && cell.note <= 96) {
                        const auto& ti = song.instruments[static_cast<size_t>(chInst[static_cast<size_t>(c)])];
                        const int patchIdx = (ti.engine == SynthEngineMode::AdLibOPL2) ? std::clamp(ti.subPatch, 0, kAdLibPatchCount - 1) : ((chInst[static_cast<size_t>(c)] * 7) % 128);
                        if (chPatchLoaded[static_cast<size_t>(c)] != patchIdx) {
                            const auto& op = getAdLibPatch(patchIdx);
                            const uint8_t mo = kModOff[c], co = kCarOff[c];
                            emitReg(static_cast<uint8_t>(0x20 + mo), op.modChar);
                            emitReg(static_cast<uint8_t>(0x20 + co), op.carChar);
                            emitReg(static_cast<uint8_t>(0x40 + mo), op.modScale);
                            emitReg(static_cast<uint8_t>(0x40 + co), op.carScale);
                            emitReg(static_cast<uint8_t>(0x60 + mo), op.modAttack);
                            emitReg(static_cast<uint8_t>(0x60 + co), op.carAttack);
                            emitReg(static_cast<uint8_t>(0x80 + mo), op.modSustain);
                            emitReg(static_cast<uint8_t>(0x80 + co), op.carSustain);
                            emitReg(static_cast<uint8_t>(0xE0 + mo), op.modWave);
                            emitReg(static_cast<uint8_t>(0xE0 + co), op.carWave);
                            emitReg(static_cast<uint8_t>(0xC0 + c), op.feedConn);
                            chPatchLoaded[static_cast<size_t>(c)] = patchIdx;
                        }
                        const int midi = trackerNoteToMidi(cell.note);
                        const double hz = 440.0 * std::pow(2.0, (static_cast<double>(midi) - 69.0) / 12.0);
                        int block = 4;
                        double fnum = hz * static_cast<double>(1 << (20 - block)) / 49716.0;
                        while (fnum >= 1024.0 && block < 7) { fnum *= 0.5; ++block; }
                        while (fnum < 128.0 && block > 0) { fnum *= 2.0; --block; }
                        const uint16_t fn = static_cast<uint16_t>(std::clamp(static_cast<int>(std::lround(fnum)), 1, 1023));
                        emitReg(static_cast<uint8_t>(0xB0 + c), 0x00); // Key off briefly for clean retrigger
                        emitReg(static_cast<uint8_t>(0xA0 + c), static_cast<uint8_t>(fn & 0xFFu));
                        emitReg(static_cast<uint8_t>(0xB0 + c), static_cast<uint8_t>(0x20u | ((block & 7) << 2) | ((fn >> 8) & 3)));
                    }
                }
                const uint32_t rowMs = static_cast<uint32_t>(std::max(10.0, std::round((2500.0 / static_cast<double>(bpm)) * static_cast<double>(speed))));
                emitDelayMs(rowMs);
            }
        }
        // Key off all 9 channels at end
        for (int c = 0; c < 9; ++c) emitReg(static_cast<uint8_t>(0xB0 + c), 0x00);

        std::ofstream ofs(fp, std::ios::binary);
        if (!ofs) { errOut = "Cannot write DRO file: " + path; return false; }
        ofs.write("DBRAWOPL", 8);
        writeLe16(ofs, 2); // Major version 2
        writeLe16(ofs, 0); // Minor version 0
        writeLe32(ofs, static_cast<uint32_t>(body.size() / 2u)); // Length in pairs
        writeLe32(ofs, totalMs);
        const uint8_t hwType = 0; // OPL2
        const uint8_t format = 0; // Interleaved
        const uint8_t comp = 0;   // Uncompressed
        const uint8_t mapLen = static_cast<uint8_t>(regCodemap.size());
        ofs.write(reinterpret_cast<const char*>(&hwType), 1);
        ofs.write(reinterpret_cast<const char*>(&format), 1);
        ofs.write(reinterpret_cast<const char*>(&comp), 1);
        ofs.write(reinterpret_cast<const char*>(&kShortDelay), 1);
        ofs.write(reinterpret_cast<const char*>(&kLongDelay), 1);
        ofs.write(reinterpret_cast<const char*>(&mapLen), 1);
        if (!regCodemap.empty()) ofs.write(reinterpret_cast<const char*>(regCodemap.data()), static_cast<std::streamsize>(regCodemap.size()));
        if (!body.empty()) ofs.write(reinterpret_cast<const char*>(body.data()), static_cast<std::streamsize>(body.size()));
        return ofs.good();
    } catch (const std::exception& e) {
        errOut = e.what();
        return false;
    }
}

bool exportTrackerAsGenesisVgm(const std::string& path, const TrackerSong& song, std::string& errOut) {
    if (song.orderList.empty() || song.patterns.empty()) {
        errOut = "Tracker song is empty.";
        return false;
    }
    try {
        const std::filesystem::path fp(path);
        if (fp.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(fp.parent_path(), ec);
        }

        std::vector<uint8_t> stream;
        auto writeYm = [&](uint8_t port, uint8_t reg, uint8_t val) {
            stream.push_back((port == 0) ? 0x52u : 0x53u);
            stream.push_back(reg);
            stream.push_back(val);
        };
        uint32_t totalSamples = 0;
        auto waitSamples = [&](uint32_t n) {
            totalSamples += n;
            while (n > 0) {
                const uint16_t chunk = static_cast<uint16_t>(std::min<uint32_t>(65535u, n));
                stream.push_back(0x61u);
                stream.push_back(static_cast<uint8_t>(chunk & 0xFFu));
                stream.push_back(static_cast<uint8_t>((chunk >> 8) & 0xFFu));
                n -= chunk;
            }
        };

        // Init 6 YM2612 FM channels with punchy 4-op FM patch (Algorithm 4, stereo L+R)
        for (int ch = 0; ch < 6; ++ch) {
            const uint8_t port = (ch < 3) ? 0 : 1;
            const uint8_t c = static_cast<uint8_t>(ch % 3);
            writeYm(port, static_cast<uint8_t>(0xB0 + c), 0x34); // FB=6, Alg=4
            writeYm(port, static_cast<uint8_t>(0xB4 + c), 0xC0); // L+R enabled
            for (int op = 0; op < 4; ++op) {
                const uint8_t off = static_cast<uint8_t>(c + op * 4);
                writeYm(port, static_cast<uint8_t>(0x30 + off), (op == 0) ? 0x02 : 0x01); // MULT
                writeYm(port, static_cast<uint8_t>(0x40 + off), (op == 1 || op == 3) ? 0x08 : 0x22); // TL
                writeYm(port, static_cast<uint8_t>(0x50 + off), 0x1F); // AR
                writeYm(port, static_cast<uint8_t>(0x60 + off), 0x08); // D1R
                writeYm(port, static_cast<uint8_t>(0x70 + off), 0x04); // D2R
                writeYm(port, static_cast<uint8_t>(0x80 + off), 0x47); // D1L/RR
            }
        }

        int speed = std::max(1, song.initialSpeed);
        int bpm = std::clamp(song.initialBpm, 32, 255);

        for (int ord : song.orderList) {
            if (ord < 0 || ord >= static_cast<int>(song.patterns.size())) continue;
            const auto& pat = song.patterns[static_cast<size_t>(ord)];
            const int chCount = std::min(6, pat.channels);
            for (int r = 0; r < pat.rows; ++r) {
                for (int ch = 0; ch < chCount; ++ch) {
                    const auto& cell = pat.at(r, ch);
                    if (cell.fxCmd == 0x0F && cell.fxParam > 0) {
                        if (cell.fxParam < 32) speed = cell.fxParam;
                        else bpm = cell.fxParam;
                    }
                    const uint8_t keyCh = static_cast<uint8_t>((ch < 3) ? ch : (ch + 1)); // YM2612 key-on skips 3
                    if (cell.note == kTrackerNoteOff) {
                        writeYm(0, 0x28, keyCh);
                    } else if (cell.note >= 1 && cell.note <= 96) {
                        const uint8_t port = (ch < 3) ? 0 : 1;
                        const uint8_t c = static_cast<uint8_t>(ch % 3);
                        const int midi = trackerNoteToMidi(cell.note);
                        const double hz = 440.0 * std::pow(2.0, (static_cast<double>(midi) - 69.0) / 12.0);
                        int block = 4;
                        double fnum = (144.0 * hz * static_cast<double>(1 << (20 - block))) / 7670454.0;
                        while (fnum >= 2048.0 && block < 7) { fnum *= 0.5; ++block; }
                        while (fnum < 256.0 && block > 0) { fnum *= 2.0; --block; }
                        const uint16_t fn = static_cast<uint16_t>(std::clamp(static_cast<int>(std::lround(fnum)), 1, 2047));
                        writeYm(0, 0x28, keyCh); // Key off
                        writeYm(port, static_cast<uint8_t>(0xA4 + c), static_cast<uint8_t>(((block & 7) << 3) | ((fn >> 8) & 7)));
                        writeYm(port, static_cast<uint8_t>(0xA0 + c), static_cast<uint8_t>(fn & 0xFFu));
                        writeYm(0, 0x28, static_cast<uint8_t>(0xF0u | keyCh)); // Key on all 4 ops
                    }
                }
                const uint32_t rowSmp = static_cast<uint32_t>(std::max(441.0, std::round((44100.0 * 2.5 / static_cast<double>(bpm)) * static_cast<double>(speed))));
                waitSamples(rowSmp);
            }
        }
        stream.push_back(0x66u); // End of sound data

        // Build VGM v1.50 64-byte header
        std::array<uint8_t, 64> hdr{};
        std::memcpy(hdr.data(), "Vgm ", 4);
        const uint32_t eofOff = static_cast<uint32_t>(64u + stream.size() - 4u);
        auto put32 = [&](size_t off, uint32_t v) {
            hdr[off + 0] = static_cast<uint8_t>(v & 0xFFu);
            hdr[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
            hdr[off + 2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
            hdr[off + 3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
        };
        put32(0x04, eofOff);
        put32(0x08, 0x00000150u); // VGM v1.50
        put32(0x18, totalSamples);
        put32(0x2C, 7670454u);    // NTSC Sega Genesis YM2612 clock (7.67 MHz)
        put32(0x34, 0x0000000Cu); // Data offset relative to 0x34 -> starts at 0x40 (64)

        std::ofstream ofs(fp, std::ios::binary);
        if (!ofs) { errOut = "Cannot write VGM file: " + path; return false; }
        ofs.write(reinterpret_cast<const char*>(hdr.data()), static_cast<std::streamsize>(hdr.size()));
        ofs.write(reinterpret_cast<const char*>(stream.data()), static_cast<std::streamsize>(stream.size()));
        return ofs.good();
    } catch (const std::exception& e) {
        errOut = e.what();
        return false;
    }
}

} // namespace pw
