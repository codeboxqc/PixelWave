#include "ExtraSynths.hpp"
#include "SynthParams.hpp"
#include "miniaudio.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <mutex>

namespace pw {

// ============================================================================
// 1. SAM Retro Text-to-Speech
// ============================================================================
void SamSpeechSynth::BiquadBp::set(double sr, double f, double q) {
    const double fc = std::clamp(f, 80.0, sr * 0.44);
    const double w0 = kTwoPi * fc / sr;
    const double alpha = std::sin(w0) / (2.0 * std::max(0.5, q));
    const double a0 = 1.0 + alpha;
    b0 = alpha / a0;
    b2 = -alpha / a0;
    a1 = (-2.0 * std::cos(w0)) / a0;
    a2 = (1.0 - alpha) / a0;
}

double SamSpeechSynth::BiquadBp::tick(double x) {
    const double y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1; x1 = x;
    y2 = y1; y1 = y;
    return y;
}

SamSpeechSynth::SamSpeechSynth() {
    setSampleRate(48000.0);
    setText("GAME OVER", 1.0f);
}

void SamSpeechSynth::setSampleRate(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
    noise_.setSampleRate(sampleRate_);
}

void SamSpeechSynth::reset() {
    phase_ = 0.0;
    noise_.reset(0x53414D31u);
    for (auto& f : filters_) f.reset();
}

void SamSpeechSynth::setText(const char* text, float speed) {
    frameCount_ = 0;
    totalDurationSec_ = 0.0;
    if (!text) return;

    const float spd = std::clamp(speed, 0.4f, 2.5f);
    auto push = [&](float f1, float f2, float f3, float dur, float voiced, float nAmp, float pScale = 1.0f) {
        if (frameCount_ >= frames_.size()) return;
        PhonemeFrame pf{f1, f2, f3, dur / spd, voiced, nAmp, pScale};
        frames_[frameCount_++] = pf;
        totalDurationSec_ += static_cast<double>(pf.durSec);
    };

    std::string up;
    for (int i = 0; text[i] != '\0' && i < 120; ++i) {
        const char ch = static_cast<char>(std::toupper(static_cast<unsigned char>(text[i])));
        switch (ch) {
            case '0': up += " ZERO "; break;
            case '1': up += " ONE "; break;
            case '2': up += " TWO "; break;
            case '3': up += " THREE "; break;
            case '4': up += " FOUR "; break;
            case '5': up += " FIVE "; break;
            case '6': up += " SIX "; break;
            case '7': up += " SEVEN "; break;
            case '8': up += " EIGHT "; break;
            case '9': up += " NINE "; break;
            default: up.push_back(ch); break;
        }
    }

    auto isVowel = [](char ch) {
        return ch == 'A' || ch == 'E' || ch == 'I' || ch == 'O' || ch == 'U' || ch == 'Y';
    };

    for (size_t i = 0; i < up.size() && frameCount_ < frames_.size(); ++i) {
        const char c = up[i];
        const char n = (i + 1 < up.size()) ? up[i + 1] : '\0';
        const char n2 = (i + 2 < up.size()) ? up[i + 2] : '\0';
        const char n3 = (i + 3 < up.size()) ? up[i + 3] : '\0';
        const char p = (i > 0) ? up[i - 1] : '\0';

        if (c == ' ' || c == ',' || c == '.' || c == '!' || c == '?') {
            push(400, 1200, 2400, (c == ' ') ? 0.065f : 0.14f, 0.0f, 0.0f);
            continue;
        }
        // Silent trailing E in CVCe words (e.g. GAME, TIME, CODE)
        if (c == 'E' && (n == '\0' || n == ' ' || n == '.' || n == '!' || n == '?') && i >= 2 && !isVowel(p)) {
            continue;
        }
        // Multi-letter patterns
        if ((c == 'T' || c == 'S') && n == 'I' && n2 == 'O' && n3 == 'N') {
            push(400, 2200, 3200, 0.085f, (c == 'S') ? 0.35f : 0.0f, 0.85f);
            push(490, 1350, 2100, 0.085f, 1.0f, 0.02f);
            push(280, 1050, 2200, 0.08f, 1.0f, 0.02f, 0.95f);
            i += 3;
            continue;
        }
        // Digraphs
        if (c == 'S' && n == 'H') { push(400, 2200, 3200, 0.09f, 0.0f, 0.85f); ++i; continue; }
        if (c == 'C' && n == 'H') { push(350, 2100, 3000, 0.08f, 0.0f, 0.90f); ++i; continue; }
        if (c == 'T' && n == 'H') { push(350, 1600, 2700, 0.075f, 0.35f, 0.55f); ++i; continue; }
        if (c == 'P' && n == 'H') { push(350, 1300, 2400, 0.08f, 0.0f, 0.72f); ++i; continue; }
        if (c == 'W' && n == 'H') { push(300, 720, 2200, 0.085f, 0.85f, 0.15f); ++i; continue; }
        if (c == 'N' && n == 'G') { push(280, 1150, 2250, 0.095f, 1.0f, 0.02f, 0.95f); ++i; continue; }
        if (c == 'Q' && n == 'U') { push(280, 1950, 2300, 0.055f, 0.0f, 0.60f); push(300, 720, 2200, 0.08f, 1.0f, 0.02f); ++i; continue; }
        if (c == 'C' && n == 'K') { push(280, 1950, 2300, 0.06f, 0.0f, 0.65f); ++i; continue; }
        if (c == 'O' && n == 'O') { push(300, 870, 2240, 0.14f, 1.0f, 0.02f); ++i; continue; }
        if ((c == 'E' && n == 'E') || (c == 'E' && n == 'A')) { push(270, 2290, 3010, 0.14f, 1.0f, 0.02f); ++i; continue; }
        if ((c == 'A' && n == 'I') || (c == 'A' && n == 'Y')) { push(520, 1850, 2500, 0.09f, 1.0f, 0.02f); push(310, 2180, 2850, 0.08f, 1.0f, 0.02f); ++i; continue; }
        if ((c == 'O' && n == 'I') || (c == 'O' && n == 'Y')) { push(540, 860, 2400, 0.09f, 1.0f, 0.02f); push(310, 2180, 2850, 0.08f, 1.0f, 0.02f); ++i; continue; }
        if (c == 'A' && n == 'R') { push(730, 1090, 2440, 0.13f, 1.0f, 0.02f); push(490, 1350, 1690, 0.09f, 1.0f, 0.02f); ++i; continue; }
        if ((c == 'E' || c == 'I' || c == 'U') && n == 'R') { push(490, 1350, 1690, 0.13f, 1.0f, 0.02f); ++i; continue; }
        if (c == 'O' && n == 'R') { push(570, 840, 2410, 0.12f, 1.0f, 0.02f); push(490, 1350, 1690, 0.08f, 1.0f, 0.02f); ++i; continue; }
        if ((c == 'O' && n == 'U') || (c == 'O' && n == 'W')) { push(730, 1090, 2440, 0.08f, 1.0f, 0.02f); push(300, 870, 2240, 0.09f, 1.0f, 0.02f); ++i; continue; }

        switch (c) {
            case 'A': push(680, 1580, 2420, 0.13f, 1.0f, 0.02f, 1.02f); break;
            case 'E': push(480, 1920, 2520, 0.12f, 1.0f, 0.02f, 1.00f); break;
            case 'I': push(340, 2120, 2780, 0.11f, 1.0f, 0.02f, 1.03f); break;
            case 'O': push(540, 860, 2400, 0.13f, 1.0f, 0.02f, 0.98f); break;
            case 'U': push(320, 920, 2260, 0.12f, 1.0f, 0.02f, 0.97f); break;
            case 'Y': push(300, 2200, 2900, 0.09f, 1.0f, 0.03f); break;
            case 'B': case 'P': push(220, 750, 2100, 0.055f, (c == 'B') ? 0.6f : 0.0f, 0.55f); break;
            case 'D': case 'T': push(320, 1750, 2600, 0.055f, (c == 'D') ? 0.6f : 0.0f, 0.60f); break;
            case 'G': case 'K': case 'C': push(280, 1950, 2300, 0.06f, (c == 'G') ? 0.6f : 0.0f, 0.60f); break;
            case 'F': case 'V': push(350, 1300, 2400, 0.075f, (c == 'V') ? 0.5f : 0.0f, 0.70f); break;
            case 'S': case 'Z': push(450, 2400, 3500, 0.085f, (c == 'Z') ? 0.5f : 0.0f, 0.85f); break;
            case 'M': case 'N': push(280, 1050, 2200, 0.085f, 1.0f, 0.02f, 0.95f); break;
            case 'L': push(360, 1150, 2650, 0.085f, 1.0f, 0.02f); break;
            case 'R': push(490, 1350, 1690, 0.085f, 1.0f, 0.03f); break;
            case 'W': push(300, 720, 2200, 0.08f, 1.0f, 0.02f); break;
            case 'H': push(500, 1500, 2500, 0.06f, 0.0f, 0.50f); break;
            case 'J': push(320, 2100, 2850, 0.08f, 0.7f, 0.55f); break;
            case 'X': push(300, 1900, 2500, 0.05f, 0.0f, 0.60f); push(450, 2400, 3500, 0.07f, 0.0f, 0.80f); break;
            default: break;
        }
    }
    if (frameCount_ == 0) push(500, 1500, 2500, 0.2f, 1.0f, 0.0f);
    totalDurationSec_ = std::max(0.15, totalDurationSec_);
}

float SamSpeechSynth::process(double timeSec, float baseFreqHz, float mouthPct, float throatPct) {
    if (frameCount_ == 0) return 0.0f;
    if (timeSec < 0.0 || timeSec >= totalDurationSec_) return 0.0f;
    const double t = timeSec;

    double acc = 0.0;
    size_t idx = 0;
    double localU = 0.0;
    for (size_t i = 0; i < frameCount_; ++i) {
        const double d = frames_[i].durSec;
        if (t <= acc + d || i + 1 == frameCount_) {
            idx = i;
            localU = std::clamp((t - acc) / std::max(0.001, d), 0.0, 1.0);
            break;
        }
        acc += d;
    }

    const auto& cur = frames_[idx];
    const auto& nxt = frames_[std::min(idx + 1, frameCount_ - 1)];
    const double blend = std::max(0.0, (localU - 0.65) / 0.35);

    const double mouthShift = std::pow(2.0, (std::clamp(static_cast<double>(mouthPct), 0.0, 100.0) - 50.0) / 50.0 * 0.45);
    const double f1 = (cur.f1 + (nxt.f1 - cur.f1) * blend) * mouthShift;
    const double f2 = (cur.f2 + (nxt.f2 - cur.f2) * blend) * mouthShift;
    const double f3 = (cur.f3 + (nxt.f3 - cur.f3) * blend) * mouthShift;

    const double throat = std::clamp(static_cast<double>(throatPct) * 0.01, 0.0, 1.0);
    const double f0 = std::clamp(static_cast<double>(baseFreqHz) * cur.pitchScale * (0.85 + 0.3 * (1.0 - throat)), 40.0, 1200.0);

    phase_ += f0 / sampleRate_;
    if (phase_ >= 1.0) phase_ -= std::floor(phase_);

    // Classic 8-bit SAM glottal pulse + stepped saw
    const double rawGlottal = (phase_ < 0.25) ? 1.0 : -0.45;
    const double steppedGlottal = std::round(rawGlottal * 7.0) / 7.0;
    const double nSample = static_cast<double>(noise_.nextWhite());
    const double excit = steppedGlottal * cur.voiced + nSample * cur.noiseAmp;

    filters_[0].set(sampleRate_, f1, 6.5);
    filters_[1].set(sampleRate_, f2, 9.0);
    filters_[2].set(sampleRate_, f3, 11.0);
    const double y = (filters_[0].tick(excit) * 1.3 + filters_[1].tick(excit) * 0.9 + filters_[2].tick(excit) * 0.5) * 1.5;

    // 8-bit SAM DAC crunch
    const double q = std::round(std::tanh(y) * 16.0) / 16.0;
    return static_cast<float>(q);
}

// ============================================================================
// 2. Sega Genesis YM2612 4-Op FM
// ============================================================================
namespace {
struct YmOpDef {
    float mult;
    float detuneCents;
    float level;   // 0..1
    float atkRate; // sec
    float decRate; // sec
    float susLvl;  // 0..1
    float relRate; // sec
};
struct YmPatchDef {
    const char* name;
    int alg;       // 0..7
    float fb;      // 0..1.5
    YmOpDef ops[4];
};

const std::array<YmPatchDef, kYm2612PatchCount> kYmPatches = {{
    {"00 Sonic Slap Bass",     4, 0.7f,  {{2.0f, 0, 0.85f, 0.002f, 0.14f, 0.15f, 0.12f}, {1.0f, 0, 1.0f, 0.002f, 0.35f, 0.45f, 0.15f}, {0.5f, 0, 0.70f, 0.002f, 0.22f, 0.20f, 0.12f}, {1.0f, 4, 0.95f, 0.002f, 0.45f, 0.55f, 0.18f}}},
    {"01 Streets Brass",       2, 0.9f,  {{1.0f, 0, 0.75f, 0.04f,  0.25f, 0.55f, 0.20f}, {2.0f, 3, 0.60f, 0.02f,  0.20f, 0.40f, 0.20f}, {1.0f,-3, 0.50f, 0.03f,  0.22f, 0.50f, 0.20f}, {1.0f, 0, 1.0f,  0.03f,  0.35f, 0.80f, 0.22f}}},
    {"02 Genesis E-Piano",     5, 0.4f,  {{1.0f, 0, 0.70f, 0.002f, 0.40f, 0.20f, 0.25f}, {1.0f, 3, 0.90f, 0.002f, 0.65f, 0.35f, 0.30f}, {2.0f,-3, 0.75f, 0.002f, 0.45f, 0.25f, 0.28f}, {14.0f,0, 0.45f, 0.002f, 0.12f, 0.05f, 0.15f}}},
    {"03 Metallic FM Lead",    0, 1.1f,  {{1.0f, 0, 0.80f, 0.004f, 0.20f, 0.50f, 0.18f}, {2.0f, 5, 0.70f, 0.005f, 0.25f, 0.45f, 0.18f}, {3.0f, 0, 0.55f, 0.005f, 0.30f, 0.55f, 0.20f}, {1.0f, 0, 1.0f,  0.004f, 0.45f, 0.78f, 0.22f}}},
    {"04 Crystal FM Bell",     6, 0.2f,  {{3.5f, 0, 0.75f, 0.001f, 0.55f, 0.10f, 0.35f}, {1.0f, 0, 0.95f, 0.001f, 0.85f, 0.18f, 0.45f}, {7.0f, 2, 0.50f, 0.001f, 0.40f, 0.08f, 0.30f}, {2.0f,-2, 0.65f, 0.001f, 0.60f, 0.12f, 0.35f}}},
    {"05 Genesis Organ",       7, 0.3f,  {{0.5f, 0, 0.65f, 0.005f, 0.10f, 0.85f, 0.12f}, {1.0f, 0, 0.90f, 0.005f, 0.10f, 0.90f, 0.12f}, {2.0f, 2, 0.70f, 0.005f, 0.10f, 0.80f, 0.12f}, {4.0f,-2, 0.45f, 0.005f, 0.10f, 0.70f, 0.12f}}},
    {"06 Overdrive Guitar",    1, 1.3f,  {{1.0f, 0, 0.95f, 0.002f, 0.30f, 0.65f, 0.18f}, {2.0f, 4, 0.85f, 0.002f, 0.25f, 0.50f, 0.18f}, {1.0f,-4, 0.75f, 0.002f, 0.35f, 0.60f, 0.18f}, {1.0f, 0, 1.0f,  0.002f, 0.50f, 0.78f, 0.22f}}},
    {"07 Space Synth Pad",     5, 0.5f,  {{1.0f, 0, 0.65f, 0.18f,  0.40f, 0.60f, 0.50f}, {1.0f, 6, 0.85f, 0.22f,  0.50f, 0.75f, 0.55f}, {2.0f,-6, 0.70f, 0.25f,  0.45f, 0.65f, 0.55f}, {0.5f, 0, 0.80f, 0.20f,  0.50f, 0.75f, 0.55f}}},
    {"08 Euro Synth Bass",     4, 1.0f,  {{1.0f, 0, 0.90f, 0.002f, 0.16f, 0.25f, 0.12f}, {1.0f, 0, 1.0f,  0.002f, 0.32f, 0.55f, 0.14f}, {2.0f, 5, 0.65f, 0.002f, 0.18f, 0.20f, 0.12f}, {1.0f,-5, 0.90f, 0.002f, 0.35f, 0.55f, 0.14f}}},
    {"09 Steel Harpsichord",   4, 0.8f,  {{3.0f, 0, 0.80f, 0.001f, 0.22f, 0.15f, 0.15f}, {1.0f, 0, 0.95f, 0.001f, 0.38f, 0.25f, 0.18f}, {4.0f, 0, 0.60f, 0.001f, 0.18f, 0.10f, 0.14f}, {2.0f, 2, 0.75f, 0.001f, 0.32f, 0.20f, 0.16f}}},
    {"10 Sega Strings",        6, 0.6f,  {{1.0f, 0, 0.65f, 0.12f,  0.30f, 0.75f, 0.35f}, {1.0f, 5, 0.90f, 0.14f,  0.35f, 0.82f, 0.38f}, {1.0f,-5, 0.85f, 0.16f,  0.35f, 0.80f, 0.38f}, {2.0f, 3, 0.55f, 0.15f,  0.30f, 0.70f, 0.35f}}},
    {"11 Tubular Gong",        3, 1.1f,  {{1.41f,0, 0.90f, 0.002f, 0.80f, 0.12f, 0.60f}, {0.5f, 0, 0.75f, 0.002f, 0.90f, 0.15f, 0.65f}, {2.82f,0, 0.65f, 0.002f, 0.65f, 0.08f, 0.55f}, {1.0f, 0, 1.0f,  0.002f, 1.10f, 0.15f, 0.70f}}},
    {"12 FM Marimba",          4, 0.3f,  {{4.0f, 0, 0.70f, 0.001f, 0.09f, 0.02f, 0.10f}, {1.0f, 0, 1.0f,  0.001f, 0.28f, 0.05f, 0.18f}, {2.0f, 0, 0.45f, 0.001f, 0.12f, 0.02f, 0.12f}, {1.0f, 0, 0.60f, 0.001f, 0.25f, 0.04f, 0.16f}}},
    {"13 Cyber Choir",         5, 0.5f,  {{1.0f, 0, 0.60f, 0.10f,  0.35f, 0.70f, 0.35f}, {2.0f, 4, 0.85f, 0.12f,  0.40f, 0.75f, 0.40f}, {3.0f,-4, 0.65f, 0.14f,  0.40f, 0.70f, 0.40f}, {1.0f, 2, 0.85f, 0.12f,  0.40f, 0.80f, 0.40f}}},
    {"14 Retro FM Tom",        0, 1.2f,  {{0.5f, 0, 0.90f, 0.001f, 0.12f, 0.05f, 0.12f}, {1.5f, 0, 0.80f, 0.001f, 0.15f, 0.08f, 0.12f}, {1.0f, 0, 0.70f, 0.001f, 0.18f, 0.08f, 0.12f}, {1.0f, 0, 1.0f,  0.001f, 0.25f, 0.10f, 0.15f}}},
    {"15 Techno FM Snare",     7, 1.4f,  {{5.5f, 0, 0.85f, 0.001f, 0.10f, 0.02f, 0.08f}, {1.0f, 0, 0.90f, 0.001f, 0.14f, 0.04f, 0.10f}, {7.3f, 0, 0.75f, 0.001f, 0.12f, 0.02f, 0.08f}, {11.1f,0, 0.65f, 0.001f, 0.10f, 0.02f, 0.08f}}},
}};
} // namespace

const char* ym2612PatchName(int index) {
    return kYmPatches[static_cast<size_t>(std::clamp(index, 0, kYm2612PatchCount - 1))].name;
}

Ym2612Synth::Ym2612Synth() { reset(0); }
void Ym2612Synth::setSampleRate(double sampleRate) { sampleRate_ = std::max(8000.0, sampleRate); }

void Ym2612Synth::reset(int patchIndex) {
    patchIdx_ = std::clamp(patchIndex, 0, kYm2612PatchCount - 1);
    for (auto& o : ops_) o = OpState{};
    prevOp1_ = 0.0;
}

float Ym2612Synth::process(float freqHz, bool keyOn) {
    const auto& p = kYmPatches[static_cast<size_t>(patchIdx_)];
    const double baseF = std::clamp(static_cast<double>(freqHz), 20.0, sampleRate_ * 0.42);
    double out[4]{};

    for (int i = 0; i < 4; ++i) {
        auto& os = ops_[static_cast<size_t>(i)];
        const auto& od = p.ops[i];

        if (!keyOn && os.stage < 3) os.stage = 3;
        const double dt = 1.0 / sampleRate_;
        if (os.stage == 0) {
            os.env += dt / std::max(0.001, static_cast<double>(od.atkRate));
            if (os.env >= 1.0) { os.env = 1.0; os.stage = 1; }
        } else if (os.stage == 1) {
            os.env -= (1.0 - od.susLvl) * dt / std::max(0.005, static_cast<double>(od.decRate));
            if (os.env <= od.susLvl) { os.env = od.susLvl; os.stage = 2; }
        } else if (os.stage == 3) {
            os.env -= od.susLvl * dt / std::max(0.005, static_cast<double>(od.relRate));
            if (os.env <= 0.0) { os.env = 0.0; os.stage = 4; }
        }

        const double f = baseF * od.mult * std::pow(2.0, od.detuneCents / 1200.0);
        os.phase += f / sampleRate_;
        if (os.phase >= 1.0) os.phase -= std::floor(os.phase);
    }

    auto eval = [&](int i, double mod) {
        return std::sin(kTwoPi * ops_[static_cast<size_t>(i)].phase + mod) * ops_[static_cast<size_t>(i)].env * p.ops[i].level;
    };

    out[0] = eval(0, prevOp1_ * p.fb);
    prevOp1_ = 0.5 * (prevOp1_ + out[0]);

    double mix = 0.0;
    switch (p.alg) {
        case 0: out[1] = eval(1, out[0] * 2.5); out[2] = eval(2, out[1] * 2.5); mix = eval(3, out[2] * 2.5); break;
        case 1: out[1] = eval(1, 0.0); out[2] = eval(2, (out[0] + out[1]) * 2.0); mix = eval(3, out[2] * 2.5); break;
        case 2: out[1] = eval(1, 0.0); out[2] = eval(2, out[1] * 2.5); mix = eval(3, (out[0] + out[2]) * 2.0); break;
        case 3: out[1] = eval(1, out[0] * 2.5); out[2] = eval(2, 0.0); mix = eval(3, (out[1] + out[2]) * 2.0); break;
        case 4: out[1] = eval(1, out[0] * 2.5); out[2] = eval(2, 0.0); out[3] = eval(3, out[2] * 2.5); mix = 0.5 * (out[1] + out[3]); break;
        case 5: mix = (eval(1, out[0] * 2.5) + eval(2, out[0] * 2.5) + eval(3, out[0] * 2.5)) * 0.42; break;
        case 6: mix = (eval(1, out[0] * 2.5) + eval(2, 0.0) + eval(3, 0.0)) * 0.42; break;
        case 7: default: mix = (out[0] + eval(1, 0.0) + eval(2, 0.0) + eval(3, 0.0)) * 0.35; break;
    }

    // Authentic 9-bit YM2612 DAC ladder quantization
    const double dac = std::round(std::clamp(mix, -1.0, 1.0) * 128.0) / 128.0;
    return static_cast<float>(dac);
}

// ============================================================================
// 3. Commodore 64 SID 6581
// ============================================================================
Sid6581Synth::Sid6581Synth() { reset(); }
void Sid6581Synth::setSampleRate(double sampleRate) { sampleRate_ = std::max(8000.0, sampleRate); }
void Sid6581Synth::reset() {
    phase_ = 0.0; modPhase_ = 0.0; lfsr_ = 0x7FFFF8u; lfsrHeld_ = 0.0; ic1_ = ic2_ = 0.0;
}

float Sid6581Synth::process(float freqHz, float pulseWidth01, int waveform, int filterMode, float cutoffHz, float resPct, bool ringMod) {
    const double f = std::clamp(static_cast<double>(freqHz), 20.0, sampleRate_ * 0.42);
    const double prevPhase = phase_;
    phase_ += f / sampleRate_;
    if (phase_ >= 1.0) {
        phase_ -= std::floor(phase_);
        const uint32_t b0 = ((lfsr_ >> 22) ^ (lfsr_ >> 17)) & 1u;
        lfsr_ = ((lfsr_ << 1) | b0) & 0x7FFFFFu;
        lfsrHeld_ = ((lfsr_ & 1u) != 0) ? 1.0 : -1.0;
    }
    modPhase_ += (f * 1.503) / sampleRate_;
    if (modPhase_ >= 1.0) modPhase_ -= std::floor(modPhase_);
    (void)prevPhase;

    const double saw = 2.0 * phase_ - 1.0;
    const double pulse = (phase_ < std::clamp(static_cast<double>(pulseWidth01), 0.05, 0.95)) ? 1.0 : -1.0;
    double tri = 1.0 - 4.0 * std::abs(phase_ - 0.5);
    if (ringMod) {
        const double ringSign = (modPhase_ < 0.5) ? 1.0 : -1.0;
        tri *= ringSign;
    }

    // 12-bit SID DAC combined waveform emulation (bitwise-like product)
    double osc = saw;
    switch (waveform) {
        case 0: osc = saw; break;
        case 1: osc = pulse; break;
        case 2: osc = tri; break;
        case 3: osc = lfsrHeld_; break;
        case 4: osc = ((tri + 1.0) * 0.5) * ((saw + 1.0) * 0.5) * 2.0 - 1.0; break;   // Tri+Saw
        case 5: osc = ((pulse + 1.0) * 0.5) * ((saw + 1.0) * 0.5) * 2.0 - 1.0; break; // Pulse+Saw
        case 6: default: osc = ((tri + 1.0) * 0.5) * ((pulse + 1.0) * 0.5) * ((saw + 1.0) * 0.5) * 2.2 - 0.9; break;
    }

    // Gritty 6581 SVF Multimode Filter (LP / BP / HP)
    const double fc = std::clamp(static_cast<double>(cutoffHz), 40.0, sampleRate_ * 0.42);
    const double g = std::tan(kPi * fc / sampleRate_);
    const double k = 2.0 - 1.92 * std::clamp(static_cast<double>(resPct) * 0.01, 0.0, 1.0);
    const double a1 = 1.0 / (1.0 + g * (g + k));
    const double a2 = g * a1;
    const double a3 = g * a2;
    const double v3 = osc - ic2_;
    const double v1 = a1 * ic1_ + a2 * v3;
    const double v2 = ic2_ + a2 * ic1_ + a3 * v3;
    ic1_ = std::tanh((2.0 * v1 - ic1_) * 1.15);
    ic2_ = std::tanh((2.0 * v2 - ic2_) * 1.15);

    double y = v2;
    if (filterMode == 1) y = v1; // Band-Pass
    else if (filterMode == 2) y = osc - k * v1 - v2; // High-Pass
    return static_cast<float>(std::tanh(y * 1.1));
}

// ============================================================================
// 4. Karplus-Strong Plucked String
// ============================================================================
KarplusSynth::KarplusSynth() : buf_(kMaxDelay, 0.0f) {}
void KarplusSynth::setSampleRate(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
    noise_.setSampleRate(sampleRate_);
}

void KarplusSynth::trigger(float freqHz, float brightPct) {
    std::fill(buf_.begin(), buf_.end(), 0.0f);
    writeIdx_ = 0;
    prevOut_ = 0.0f;
    noise_.reset(0x4B535452u);

    const double f = std::clamp(static_cast<double>(freqHz), 30.0, sampleRate_ * 0.4);
    const size_t period = std::clamp<size_t>(static_cast<size_t>(std::llround(sampleRate_ / f)), 8, kMaxDelay - 2);
    const float bright = std::clamp(brightPct * 0.01f, 0.05f, 1.0f);
    float lp = 0.0f;
    for (size_t i = 0; i < period; ++i) {
        const float n = noise_.nextWhite();
        lp = lp + bright * (n - lp);
        buf_[i] = lp;
    }
    writeIdx_ = period % kMaxDelay;
}

float KarplusSynth::process(float freqHz, float dampingPct) {
    const double f = std::clamp(static_cast<double>(freqHz), 30.0, sampleRate_ * 0.4);
    const double delayF = std::clamp(sampleRate_ / f, 4.0, static_cast<double>(kMaxDelay - 4));
    const size_t dInt = static_cast<size_t>(delayF);
    const float frac = static_cast<float>(delayF - static_cast<double>(dInt));

    const size_t r0 = (writeIdx_ + kMaxDelay - dInt) % kMaxDelay;
    const size_t r1 = (writeIdx_ + kMaxDelay - dInt - 1) % kMaxDelay;
    const float s = buf_[r0] * (1.0f - frac) + buf_[r1] * frac;

    const float damp = 0.5f - 0.35f * std::clamp(dampingPct * 0.01f, 0.0f, 1.0f);
    const float decay = 0.996f - 0.012f * std::clamp(dampingPct * 0.01f, 0.0f, 1.0f);
    const float filtered = (s * (1.0f - damp) + prevOut_ * damp) * decay;
    prevOut_ = filtered;

    buf_[writeIdx_] = filtered;
    writeIdx_ = (writeIdx_ + 1) % kMaxDelay;
    return std::clamp(s * 1.4f, -1.0f, 1.0f);
}

// ============================================================================
// 5. Wavetable Morph Synth
// ============================================================================
const char* wavetableBankName(int index) {
    static constexpr const char* kNames[kWavetableBankCount] = {
        "00 Analog Morph", "01 PPG Vocal", "02 Digital Bell", "03 Acid Sweep",
        "04 Organ Harmonics", "05 FM Metal", "06 Sub Choir", "07 Sci-Fi Growl"
    };
    return kNames[std::clamp(index, 0, kWavetableBankCount - 1)];
}

WavetableSynth::WavetableSynth() { reset(); }
void WavetableSynth::setSampleRate(double sampleRate) { sampleRate_ = std::max(8000.0, sampleRate); }
void WavetableSynth::reset() { phase_ = 0.0; scanPhase_ = 0.0; }

float WavetableSynth::process(float freqHz, int bankIdx, float posPct, float scanSpeedPct) {
    const double f = std::clamp(static_cast<double>(freqHz), 20.0, sampleRate_ * 0.42);
    phase_ += f / sampleRate_;
    if (phase_ >= 1.0) phase_ -= std::floor(phase_);

    const double lfoHz = 0.1 + 4.5 * std::clamp(static_cast<double>(scanSpeedPct) * 0.01, 0.0, 1.0);
    scanPhase_ += lfoHz / sampleRate_;
    if (scanPhase_ >= 1.0) scanPhase_ -= std::floor(scanPhase_);

    const double basePos = std::clamp(static_cast<double>(posPct) * 0.01, 0.0, 1.0);
    const double lfoMod = (scanSpeedPct > 0.5f) ? (0.5 * (1.0 - std::cos(kTwoPi * scanPhase_)) * 0.65) : 0.0;
    const double morph = std::clamp(basePos + lfoMod, 0.0, 1.0);

    const double p = phase_;
    const int bank = std::clamp(bankIdx, 0, kWavetableBankCount - 1);
    double sA = 0.0, sB = 0.0;

    switch (bank) {
        case 0: // Analog Morph (Sine -> Tri -> Saw -> Pulse)
            sA = std::sin(kTwoPi * p);
            sB = (2.0 * p - 1.0) * 0.7 + ((p < 0.25) ? 0.3 : -0.3);
            break;
        case 1: // PPG Vocal (Formant harmonic sweep)
            sA = std::sin(kTwoPi * p) + 0.5 * std::sin(3.0 * kTwoPi * p);
            sB = 0.6 * std::sin(2.0 * kTwoPi * p) + 0.7 * std::sin(5.0 * kTwoPi * p) + 0.4 * std::sin(7.0 * kTwoPi * p);
            break;
        case 2: // Digital Bell
            sA = std::sin(kTwoPi * p) + 0.4 * std::sin(4.0 * kTwoPi * p);
            sB = 0.5 * std::sin(kTwoPi * p) + 0.6 * std::sin(7.0 * kTwoPi * p) + 0.5 * std::sin(11.0 * kTwoPi * p);
            break;
        case 3: // Acid Sweep
            sA = 2.0 * p - 1.0;
            sB = std::tanh(3.5 * std::sin(kTwoPi * p + 1.5 * std::sin(3.0 * kTwoPi * p)));
            break;
        case 4: // Organ Harmonics
            sA = 0.7 * std::sin(kTwoPi * p) + 0.5 * std::sin(2.0 * kTwoPi * p);
            sB = 0.5 * std::sin(kTwoPi * p) + 0.5 * std::sin(3.0 * kTwoPi * p) + 0.4 * std::sin(4.0 * kTwoPi * p) + 0.4 * std::sin(6.0 * kTwoPi * p);
            break;
        case 5: // FM Metal
            sA = std::sin(kTwoPi * p + 1.2 * std::sin(2.0 * kTwoPi * p));
            sB = std::sin(kTwoPi * p + 3.8 * std::sin(3.5 * kTwoPi * p));
            break;
        case 6: // Sub Choir
            sA = 0.8 * std::sin(kTwoPi * p) + 0.3 * std::sin(0.5 * kTwoPi * p);
            sB = 0.5 * std::sin(kTwoPi * p) + 0.5 * std::sin(2.0 * kTwoPi * p) + 0.4 * std::sin(4.0 * kTwoPi * p);
            break;
        case 7: default: // Sci-Fi Growl
            sA = std::sin(kTwoPi * p + 2.0 * std::sin(kTwoPi * p));
            sB = std::tanh(4.0 * std::sin(kTwoPi * p + 4.5 * std::sin(2.0 * kTwoPi * p)));
            break;
    }

    return static_cast<float>(std::clamp(sA * (1.0 - morph) + sB * morph, -1.0, 1.0));
}

// ============================================================================
// 6. Lo-Fi DPCM Sampler
// ============================================================================
bool loadWavForSampler(const std::string& path, SamplerBuffer& outBuf, std::string* errOut) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec) || ec) {
        if (errOut) *errOut = "Selected path is not a readable audio file: " + path;
        return false;
    }
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 2, 48000);
    ma_decoder dec{};
    if (ma_decoder_init_file(path.c_str(), &cfg, &dec) != MA_SUCCESS) {
        if (errOut) *errOut = "Failed to decode WAV file: " + path;
        return false;
    }

    ma_uint64 totalFrames = 0;
    ma_decoder_get_length_in_pcm_frames(&dec, &totalFrames);
    const size_t maxFrames = 48000u * 30u; // Cap at 30s
    const size_t toRead = (totalFrames > 0) ? std::min<size_t>(static_cast<size_t>(totalFrames), maxFrames) : maxFrames;

    std::vector<float> tmp(toRead * 2u, 0.0f);
    ma_uint64 readFrames = 0;
    ma_decoder_read_pcm_frames(&dec, tmp.data(), toRead, &readFrames);
    ma_decoder_uninit(&dec);

    if (readFrames == 0) {
        if (errOut) *errOut = "Audio file contained 0 frames.";
        return false;
    }
    const size_t frames = static_cast<size_t>(readFrames);
    outBuf.monoSamples.resize(frames);
    outBuf.rightSamples.resize(frames);
    bool isStereo = false;
    for (size_t i = 0; i < frames; ++i) {
        const float l = tmp[i * 2u];
        const float r = tmp[i * 2u + 1u];
        outBuf.monoSamples[i] = l;
        outBuf.rightSamples[i] = r;
        if (std::abs(l - r) > 1e-5f) isStereo = true;
    }
    if (!isStereo) outBuf.rightSamples.clear();
    outBuf.sampleRate = 48000;
    const size_t slash = path.find_last_of("\\/");
    outBuf.fileName = (slash == std::string::npos) ? path : path.substr(slash + 1);
    return true;
}

namespace {
std::mutex g_samplerMutex;
std::shared_ptr<const SamplerBuffer> g_samplerBuf;
} // namespace

void setGlobalSamplerBuffer(std::shared_ptr<const SamplerBuffer> buf) {
    std::lock_guard<std::mutex> lock(g_samplerMutex);
    g_samplerBuf = std::move(buf);
}

std::shared_ptr<const SamplerBuffer> getGlobalSamplerBuffer() {
    std::lock_guard<std::mutex> lock(g_samplerMutex);
    return g_samplerBuf;
}

LoFiSamplerSynth::LoFiSamplerSynth() {
    // Built-in fallback retro punchy synth-perc slice (0.35s @ 48kHz)
    const size_t len = 16800;
    builtIn_.resize(len);
    for (size_t i = 0; i < len; ++i) {
        const double t = static_cast<double>(i) / 48000.0;
        const double env = std::exp(-t * 9.0);
        const double f = 140.0 + 380.0 * std::exp(-t * 28.0);
        builtIn_[i] = static_cast<float>(std::sin(kTwoPi * f * t) * env);
    }
}

void LoFiSamplerSynth::setSampleRate(double sampleRate) { sampleRate_ = std::max(8000.0, sampleRate); }
void LoFiSamplerSynth::setSampleBuffer(std::shared_ptr<const SamplerBuffer> buf) { buf_ = std::move(buf); }
void LoFiSamplerSynth::reset() { playPos_ = 0.0; }

void LoFiSamplerSynth::processStereo(float& outL, float& outR, float freqHz, int rootMidi, float bitDepth) {
    const bool hasBuf = (buf_ && !buf_->monoSamples.empty());
    const std::vector<float>& srcL = hasBuf ? buf_->monoSamples : builtIn_;
    const bool hasStereo = hasBuf && (buf_->rightSamples.size() == srcL.size());
    const int srcSr = hasBuf ? buf_->sampleRate : 48000;
    if (srcL.empty()) {
        outL = outR = 0.0f;
        return;
    }

    const double rootHz = 440.0 * std::pow(2.0, static_cast<double>(std::clamp(rootMidi, 12, 108) - 69) / 12.0);
    const double rawRatio = static_cast<double>(freqHz) / rootHz;
    // Snap near-unity ratios to exact 1.0 for bit-accurate 1:1 speed fidelity
    const double pitchRatio = (std::abs(rawRatio - 1.0) < 1e-4) ? 1.0 : std::clamp(rawRatio, 0.125, 8.0);
    const double inc = pitchRatio * (static_cast<double>(srcSr) / sampleRate_);

    const size_t i0 = static_cast<size_t>(playPos_);
    if (i0 >= srcL.size()) {
        outL = outR = 0.0f;
        return;
    }
    const size_t i1 = std::min(i0 + 1, srcL.size() - 1);
    const float frac = static_cast<float>(playPos_ - static_cast<double>(i0));
    float rawL = (frac < 1e-6f) ? srcL[i0] : (srcL[i0] * (1.0f - frac) + srcL[i1] * frac);
    float rawR = hasStereo
        ? ((frac < 1e-6f) ? buf_->rightSamples[i0] : (buf_->rightSamples[i0] * (1.0f - frac) + buf_->rightSamples[i1] * frac))
        : rawL;

    playPos_ += inc;
    if (hasBuf && buf_->loopEnabled && buf_->loopEnd > buf_->loopStart && buf_->loopEnd <= srcL.size()) {
        if (playPos_ >= static_cast<double>(buf_->loopEnd)) {
            const double loopLen = static_cast<double>(buf_->loopEnd - buf_->loopStart);
            playPos_ = static_cast<double>(buf_->loopStart) + std::fmod(playPos_ - static_cast<double>(buf_->loopStart), loopLen);
        }
    }

    // Full 32-bit float fidelity when bitDepth >= 15.5 (SoundLab / 16-bit studio samples); authentic retro crunch below 15.5 bits
    if (bitDepth >= 15.5f) {
        outL = std::clamp(rawL, -1.0f, 1.0f);
        outR = std::clamp(rawR, -1.0f, 1.0f);
        return;
    }
    const float levels = std::pow(2.0f, std::clamp(bitDepth, 2.0f, 15.0f) - 1.0f);
    outL = std::round(std::clamp(rawL, -1.0f, 1.0f) * levels) / levels;
    outR = std::round(std::clamp(rawR, -1.0f, 1.0f) * levels) / levels;
}

float LoFiSamplerSynth::process(float freqHz, int rootMidi, float bitDepth) {
    float l = 0.0f, r = 0.0f;
    processStereo(l, r, freqHz, rootMidi, bitDepth);
    return 0.5f * (l + r);
}

} // namespace pw
