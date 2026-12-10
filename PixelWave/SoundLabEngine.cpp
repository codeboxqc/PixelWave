#include "SoundLabEngine.hpp"

#include <algorithm>
#include <cmath>

namespace pw {

namespace {
constexpr size_t kDelayBufSize = 48000; // Up to 1.0s @ 48kHz (lazily allocated only for delay-based modules)

inline float flushDenorm(double x) {
    return (std::abs(x) < 1e-18) ? 0.0f : static_cast<float>(x);
}
inline double flushDenormD(double x) {
    return (std::abs(x) < 1e-18) ? 0.0 : x;
}
inline bool needsDelayBuffer(SoundLabModuleType t) {
    return t == SoundLabModuleType::Chorus ||
           t == SoundLabModuleType::Flanger ||
           t == SoundLabModuleType::Delay ||
           t == SoundLabModuleType::PitchShifter;
}
} // namespace

void SoundLabEngine::ModuleRuntime::resetDsp() {
    phase1 = phase2 = phase3 = lfoPhase = 0.0;
    envVal = 0.0;
    envStage = 0;
    ic1L = ic2L = ic1R = ic2R = 0.0;
    eqL1 = eqL2 = eqR1 = eqR2 = 0.0;
    compEnv = 0.0;
    prevL = prevR = outL = outR = 0.0f;
    delayWrite = 0;
    if (!delayL.empty()) std::fill(delayL.begin(), delayL.end(), 0.0f);
    if (!delayR.empty()) std::fill(delayR.begin(), delayR.end(), 0.0f);
    grainPos = grainPhase = 0.0;
    noisePhase = 0.0;
    noiseHeld = 0.0f;
    apL.fill(0.0);
    apR.fill(0.0);
}

SoundLabEngine::SoundLabEngine() {
    evalOrder_.reserve(kMaxSoundLabModules);
    for (auto& v : compiledConns_) v.reserve(8);
    for (auto& v : compiledModRoutes_) v.reserve(8);
    prepare(48000.0);
}

void SoundLabEngine::prepare(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
    for (auto& m : rt_) {
        m.resetDsp();
    }
    static constexpr size_t kCombLens[kNumCombs] = {1557, 1617, 1491, 1422};
    for (int i = 0; i < kNumCombs; ++i) {
        revCombL_[i].assign(kCombLens[i], 0.0f);
        revCombR_[i].assign(kCombLens[i] + 23, 0.0f);
        revIdx_[i] = 0;
        revLpL_[i] = revLpR_[i] = 0.0f;
    }
    adlib_.setSampleRate(sampleRate_);
    sam_.setSampleRate(sampleRate_);
    robot_.setSampleRate(sampleRate_);

    // Rich multi-timbral harmonic fallback buffer for Granular synthesis (sweeping chord + bell harmonics)
    const size_t fbLen = static_cast<size_t>(sampleRate_ * 1.2);
    fallbackGrainBuf_.resize(fbLen);
    for (size_t i = 0; i < fbLen; ++i) {
        const double t = static_cast<double>(i) / sampleRate_;
        const double f1 = 110.0 * std::pow(2.0, 0.5 * std::sin(kTwoPi * 0.8 * t));
        const double f2 = f1 * 1.4983; // Perfect fifth
        const double f3 = f1 * 2.0 + 18.0 * std::sin(kTwoPi * 3.1 * t);
        const double s = 0.40 * std::sin(kTwoPi * f1 * t)
                       + 0.30 * std::sin(kTwoPi * f2 * t + 1.2 * std::sin(kTwoPi * f1 * 2.0 * t))
                       + 0.25 * std::tanh(2.0 * std::sin(kTwoPi * f3 * t));
        fallbackGrainBuf_[i] = static_cast<float>(s);
    }
    directGrainPos_ = 0.0;
    directGrainPhase_ = 0.0;
    rebuildEvalOrder();
}

void SoundLabEngine::setPatch(const SoundLabPatch& patch) {
    const bool adlibChanged =
        (patch_.adlib.enabled != patch.adlib.enabled) ||
        (patch_.adlib.algorithm != patch.adlib.algorithm) ||
        (patch_.adlib.feedback != patch.adlib.feedback) ||
        (patch_.adlib.modMult != patch.adlib.modMult) ||
        (patch_.adlib.carMult != patch.adlib.carMult) ||
        (patch_.adlib.modLevel != patch.adlib.modLevel) ||
        (patch_.adlib.carLevel != patch.adlib.carLevel) ||
        (patch_.adlib.modWave != patch.adlib.modWave) ||
        (patch_.adlib.carWave != patch.adlib.carWave) ||
        (patch_.adlib.modAtk != patch.adlib.modAtk) ||
        (patch_.adlib.carAtk != patch.adlib.carAtk);
    patch_ = patch;
    patch_.validate();
    rebuildEvalOrder();
    if (playing_ && patch_.adlib.enabled && (!adlibTriggered_ || adlibChanged)) {
        triggerAdLibLayer(currentMidi_);
    } else if (!patch_.adlib.enabled && adlibTriggered_) {
        adlib_.allNotesOff();
        adlibTriggered_ = false;
    }
}

void SoundLabEngine::rebuildEvalOrder() {
    evalOrder_.clear();
    fxInjectionIdx_ = -1;
    const int n = static_cast<int>(std::min<size_t>(patch_.modules.size(), kMaxSoundLabModules));
    std::array<bool, kMaxSoundLabModules> visited{};

    auto findIdx = [&](int id) -> int {
        for (int i = 0; i < n; ++i) {
            if (patch_.modules[static_cast<size_t>(i)].id == id) return i;
        }
        return -1;
    };

    // Lazily ensure delay buffers exist only for delay-based modules (saves >20 MB RAM!)
    for (int i = 0; i < n; ++i) {
        const auto mtype = patch_.modules[static_cast<size_t>(i)].type;
        auto& r = rt_[static_cast<size_t>(i)];
        if (needsDelayBuffer(mtype)) {
            if (r.delayL.size() != kDelayBufSize) r.delayL.assign(kDelayBufSize, 0.0f);
            if (r.delayR.size() != kDelayBufSize) r.delayR.assign(kDelayBufSize, 0.0f);
        }
    }

    // Topological DFS from Output backward so sources evaluate first
    auto dfs = [&](auto& self, int idx, int depth) -> void {
        if (idx < 0 || idx >= n || visited[static_cast<size_t>(idx)] || depth > n) return;
        visited[static_cast<size_t>(idx)] = true;
        const int targetId = patch_.modules[static_cast<size_t>(idx)].id;
        for (const auto& c : patch_.connections) {
            if (c.toId == targetId) {
                self(self, findIdx(c.fromId), depth + 1);
            }
        }
        evalOrder_.push_back(idx);
    };

    for (int i = 0; i < n; ++i) {
        if (patch_.modules[static_cast<size_t>(i)].type == SoundLabModuleType::Output) {
            dfs(dfs, i, 0);
        }
    }
    for (int i = 0; i < n; ++i) {
        if (!visited[static_cast<size_t>(i)]) dfs(dfs, i, 0);
    }

    // Precompile flat per-module connection and mod-route tables (eliminates O(M*C*M) inside audio loop!)
    for (int i = 0; i < kMaxSoundLabModules; ++i) {
        compiledConns_[static_cast<size_t>(i)].clear();
        compiledModRoutes_[static_cast<size_t>(i)].clear();
    }
    for (int idx : evalOrder_) {
        if (idx < 0 || idx >= n) continue;
        const auto& mod = patch_.modules[static_cast<size_t>(idx)];
        auto& cc = compiledConns_[static_cast<size_t>(idx)];
        for (const auto& c : patch_.connections) {
            if (c.toId != mod.id) continue;
            const int srcIdx = findIdx(c.fromId);
            if (srcIdx >= 0) {
                cc.push_back(CompiledConn{srcIdx, c.modParamIdx, c.depth});
            }
        }
        auto& cm = compiledModRoutes_[static_cast<size_t>(idx)];
        for (const auto& mr : patch_.modRoutes) {
            if (mr.targetModuleId == mod.id && mr.targetParamIdx >= 0 && mr.targetParamIdx < 6) {
                cm.push_back(CompiledModRoute{mr.source, mr.targetParamIdx, mr.depth, mr.curve});
            }
        }
        // Pick the first non-source, non-LFO, non-Output FX module as injection target for external layers
        if (fxInjectionIdx_ < 0 && !mod.bypassed &&
            !soundLabModuleIsSource(mod.type) &&
            mod.type != SoundLabModuleType::LFO &&
            mod.type != SoundLabModuleType::Output) {
            fxInjectionIdx_ = idx;
        }
    }
}

void SoundLabEngine::triggerAdLibLayer(double midiOverride) {
    if (!patch_.adlib.enabled) {
        adlibTriggered_ = false;
        return;
    }
    Opl2Patch ap{};
    ap.id = "sl_opl";
    ap.name = "SoundLab OPL";
    ap.modChar = static_cast<uint8_t>(0x20 | (patch_.adlib.modMult & 0x0F));
    ap.carChar = static_cast<uint8_t>(0x20 | (patch_.adlib.carMult & 0x0F));
    ap.modScale = static_cast<uint8_t>(std::clamp(patch_.adlib.modLevel, 0, 63));
    ap.carScale = static_cast<uint8_t>(std::clamp(patch_.adlib.carLevel, 0, 63));
    ap.modAttack = static_cast<uint8_t>(((patch_.adlib.modAtk & 0x0F) << 4) | (patch_.adlib.modDec & 0x0F));
    ap.carAttack = static_cast<uint8_t>(((patch_.adlib.carAtk & 0x0F) << 4) | (patch_.adlib.carDec & 0x0F));
    ap.modSustain = static_cast<uint8_t>(((patch_.adlib.modSus & 0x0F) << 4) | (patch_.adlib.modRel & 0x0F));
    ap.carSustain = static_cast<uint8_t>(((patch_.adlib.carSus & 0x0F) << 4) | (patch_.adlib.carRel & 0x0F));
    ap.modWave = static_cast<uint8_t>(patch_.adlib.modWave & 0x07);
    ap.carWave = static_cast<uint8_t>(patch_.adlib.carWave & 0x07);
    ap.feedConn = static_cast<uint8_t>(((patch_.adlib.feedback & 0x07) << 1) | (patch_.adlib.algorithm & 0x01));
    ap.defaultFreqHz = 220.0f;

    const double midi = (midiOverride > 0.0)
        ? midiOverride
        : (static_cast<double>(activeMidi_) + static_cast<double>(patch_.pitchSemis));
    const float hz = static_cast<float>(440.0 * std::pow(2.0, (std::clamp(midi, 12.0, 115.0) - 69.0) / 12.0));
    adlib_.triggerCustom(ap, hz);
    adlibTriggered_ = true;
}

void SoundLabEngine::trigger(int midiNote, float velocity01) {
    activeMidi_ = (midiNote >= 0) ? std::clamp(midiNote, 12, 108) : patch_.baseMidi;
    velocity_ = std::clamp(velocity01, 0.05f, 1.0f);
    timeSec_ = 0.0;
    lfo1Phase_ = lfo2Phase_ = stepPhase_ = shPhase_ = 0.0;
    lastStepIdx_ = -1;
    stepTimeSec_ = 0.0;
    stepVel_ = std::max(0.1f, patch_.gateSeq[0]);
    stepActive_ = (patch_.subStepRate <= 0.01f) || (patch_.gateSeq[0] > 0.05f);
    const double initMidi = static_cast<double>(activeMidi_) + static_cast<double>(patch_.pitchSemis)
        + ((patch_.subStepRate > 0.01f) ? static_cast<double>(patch_.pitchSeq[0]) : 0.0);
    currentMidi_ = initMidi;
    targetMidi_ = initMidi;
    env1Val_ = 1.0;
    env2Val_ = 0.0;
    lfo1Val_ = lfo2Val_ = 0.0f;
    shValue_ = shSmooth_ = 0.0f;
    playing_ = true;
    paused_ = false;
    for (size_t i = 0; i < patch_.modules.size() && i < kMaxSoundLabModules; ++i) {
        rt_[i].resetDsp();
    }
    for (int c = 0; c < kNumCombs; ++c) {
        std::fill(revCombL_[c].begin(), revCombL_[c].end(), 0.0f);
        std::fill(revCombR_[c].begin(), revCombR_[c].end(), 0.0f);
        revIdx_[c] = 0;
        revLpL_[c] = revLpR_[c] = 0.0f;
    }
    directGrainPos_ = 0.0;
    directGrainPhase_ = 0.0;
    sam_.reset();
    sam_.setText(patch_.sam.text.c_str(), patch_.sam.speed);
    robot_.reset();
    triggerAdLibLayer(initMidi);
}

void SoundLabEngine::stop() {
    playing_ = false;
    paused_ = false;
    timeSec_ = 0.0;
    adlib_.allNotesOff();
}

void SoundLabEngine::setPaused(bool paused) { paused_ = paused; }
void SoundLabEngine::setLoop(bool loop) { loop_ = loop; }

float SoundLabEngine::evalLfoWave(double ph, int wave, float shVal) const {
    const double p = ph - std::floor(ph);
    switch (wave) {
        case 1: return static_cast<float>(1.0 - 4.0 * std::abs(p - 0.5));  // Triangle
        case 2: return static_cast<float>(2.0 * p - 1.0);                  // Saw Up
        case 3: return static_cast<float>(1.0 - 2.0 * p);                  // Saw Down
        case 4: return (p < 0.5) ? 1.0f : -1.0f;                           // Square
        case 5: return shVal;                                              // Sample & Hold
        case 6: return shSmooth_;                                          // Smooth Chaos
        default: return static_cast<float>(std::sin(kTwoPi * p));          // Sine
    }
}

float SoundLabEngine::evalCurve(float v, int curve) const {
    if (curve == 1) {
        return (v >= 0.0f) ? (v * v) : -(v * v);
    }
    if (curve == 2) {
        const float t = std::clamp(v * 0.5f + 0.5f, 0.0f, 1.0f);
        const float s = t * t * (3.0f - 2.0f * t);
        return s * 2.0f - 1.0f;
    }
    return v;
}

float SoundLabEngine::evalModSource(SoundLabModSource src, double /*dt*/) const {
    switch (src) {
        case SoundLabModSource::LFO1: return lfo1Val_;
        case SoundLabModSource::LFO2: return lfo2Val_;
        case SoundLabModSource::Env1: return static_cast<float>(env1Val_);
        case SoundLabModSource::Env2: return static_cast<float>(env2Val_);
        case SoundLabModSource::StepSeq: {
            const int st = static_cast<int>(stepPhase_) & 15;
            return patch_.stepSeq[static_cast<size_t>(st)] * 2.0f - 1.0f;
        }
        case SoundLabModSource::RandomSH: return shValue_;
        case SoundLabModSource::Velocity: return (velocity_ * stepVel_) * 2.0f - 1.0f;
        case SoundLabModSource::KeyTrack: return std::clamp((static_cast<float>(currentMidi_) - 60.0f) / 36.0f, -1.0f, 1.0f);
        case SoundLabModSource::Macro1: return patch_.macros[0] * 2.0f - 1.0f;
        case SoundLabModSource::Macro2: return patch_.macros[1] * 2.0f - 1.0f;
        case SoundLabModSource::Macro3: return patch_.macros[2] * 2.0f - 1.0f;
        case SoundLabModSource::Macro4: return patch_.macros[3] * 2.0f - 1.0f;
        default: return 0.0f;
    }
}

void SoundLabEngine::renderStereo(float* outInterleaved, size_t frames) {
    if (!outInterleaved || frames == 0) return;
    if (!playing_ || paused_) {
        std::fill_n(outInterleaved, frames * 2, 0.0f);
        return;
    }

    const double sr = std::max(8000.0, sampleRate_);
    const double dt = 1.0 / sr;
    const double totalDur = std::max(0.1, static_cast<double>(patch_.durationSec));
    const int nMods = static_cast<int>(std::min<size_t>(patch_.modules.size(), kMaxSoundLabModules));
    const double tempoScale = patch_.tempoSync ? (static_cast<double>(patch_.tempoBpm) / 120.0) : 1.0;
    const double lfo1Inc = static_cast<double>(patch_.lfo1RateHz) * tempoScale * dt;
    const double lfo2Inc = static_cast<double>(patch_.lfo2RateHz) * tempoScale * dt;
    const double stepRateHz = (patch_.subStepRate > 0.01f)
        ? (static_cast<double>(patch_.tempoBpm) / 60.0 * static_cast<double>(patch_.subStepRate))
        : 0.0;
    const double stepInc = stepRateHz * dt;
    const double shInc = std::max(0.5, static_cast<double>(patch_.lfo1RateHz) * 2.0 * tempoScale) * dt;
    const double glideCoeff = (patch_.glideMs > 0.5f)
        ? (1.0 - std::exp(-1.0 / (static_cast<double>(patch_.glideMs) * 0.001 * sr)))
        : 1.0;
    const double invPitchDecay = 1.0 / std::max(0.01, static_cast<double>(patch_.pitchEnvDecaySec));
    const double stepDurSec = (stepRateHz > 0.01) ? (1.0 / stepRateHz) : totalDur;
    const double env1DecayRate = (stepRateHz > 0.01) ? std::clamp(2.2 / stepDurSec, 2.5, 22.0) : 3.2;

    for (size_t i = 0; i < frames; ++i) {
        if (timeSec_ >= totalDur) {
            if (loop_) {
                timeSec_ = 0.0;
                stepPhase_ = 0.0;
                lastStepIdx_ = -1;
                stepTimeSec_ = 0.0;
                if (patch_.adlib.enabled) triggerAdLibLayer(currentMidi_);
            } else {
                playing_ = false;
                std::fill_n(outInterleaved + i * 2, (frames - i) * 2, 0.0f);
                return;
            }
        }

        // 1. Advance global LFOs & Chaos S&H
        lfo1Phase_ += lfo1Inc;
        if (lfo1Phase_ >= 1.0) lfo1Phase_ -= std::floor(lfo1Phase_);
        lfo2Phase_ += lfo2Inc;
        if (lfo2Phase_ >= 1.0) lfo2Phase_ -= std::floor(lfo2Phase_);

        shPhase_ += shInc;
        if (shPhase_ >= 1.0) {
            shPhase_ -= std::floor(shPhase_);
            rng_ = rng_ * 1664525u + 1013904223u;
            shValue_ = (static_cast<float>(rng_ >> 8) / static_cast<float>(0x00FFFFFFu)) * 2.0f - 1.0f;
        }
        shSmooth_ += static_cast<float>(shInc * 6.0) * (shValue_ - shSmooth_);

        lfo1Val_ = evalLfoWave(lfo1Phase_, patch_.lfo1Wave, shValue_);
        lfo2Val_ = evalLfoWave(lfo2Phase_, patch_.lfo2Wave, shValue_);

        // 2. Advance 16-Step Rhythmic Pitch & Gate Sequencer
        if (stepInc > 0.0) {
            const int curStep = static_cast<int>(stepPhase_) & 15;
            if (curStep != lastStepIdx_) {
                lastStepIdx_ = curStep;
                const float g = patch_.gateSeq[static_cast<size_t>(curStep)];
                if (g > 0.05f) {
                    stepActive_ = true;
                    stepVel_ = g;
                    stepTimeSec_ = 0.0;
                    targetMidi_ = static_cast<double>(activeMidi_) + static_cast<double>(patch_.pitchSemis)
                                + static_cast<double>(patch_.pitchSeq[static_cast<size_t>(curStep)]);
                    if (patch_.glideMs <= 0.5f) currentMidi_ = targetMidi_;
                    if (patch_.adlib.enabled) triggerAdLibLayer(targetMidi_);
                } else {
                    stepActive_ = false;
                }
            }
            stepPhase_ += stepInc;
            if (stepPhase_ >= 16.0) stepPhase_ -= 16.0;
        } else {
            stepActive_ = true;
            stepVel_ = 1.0f;
            targetMidi_ = static_cast<double>(activeMidi_) + static_cast<double>(patch_.pitchSemis);
        }

        // Smooth portamento glide + pitch envelope + LFO pitch modulation
        currentMidi_ += (targetMidi_ - currentMidi_) * glideCoeff;
        const double pitchEnvOff = static_cast<double>(patch_.pitchEnvSemis) * std::exp(-stepTimeSec_ * invPitchDecay);
        const double lfoPitchOff = static_cast<double>(lfo1Val_) * static_cast<double>(patch_.lfoPitchSemis);
        const double effMidi = std::clamp(currentMidi_ + pitchEnvOff + lfoPitchOff, 12.0, 118.0);
        const double baseHz = 440.0 * std::pow(2.0, (effMidi - 69.0) / 12.0);

        // Env1 (retriggers on every active rhythmic step!) & Env2 (slow evolving arc across full duration)
        env1Val_ = stepActive_ ? (std::exp(-stepTimeSec_ * env1DecayRate) * static_cast<double>(stepVel_)) : (env1Val_ * 0.996);
        const double atk2 = std::min(1.0, timeSec_ / std::max(0.05, totalDur * 0.12));
        const double rel2 = std::min(1.0, std::max(0.0, (totalDur - timeSec_) / std::max(0.05, totalDur * 0.15)));
        env2Val_ = atk2 * rel2;

        // Global fade-in/out to prevent clicks at boundaries
        const float masterEnv = static_cast<float>(std::min(1.0, timeSec_ / 0.004) * std::min(1.0, std::max(0.0, (totalDur - timeSec_) / 0.04)));

        // 3. Render External Synthesis Layers (ADLIB, SAM, Robot, Sample/Granular) FIRST so they can feed through modular FX!
        float extL = 0.0f, extR = 0.0f;
        if (patch_.adlib.enabled && adlibTriggered_) {
            float al = 0.0f, ar = 0.0f;
            adlib_.renderSample(al, ar);
            extL += al * patch_.adlib.mix;
            extR += ar * patch_.adlib.mix;
        }
        if (patch_.sam.enabled) {
            const float sv = sam_.process(timeSec_, static_cast<float>(baseHz), patch_.sam.mouth, patch_.sam.throat) * patch_.sam.mix;
            extL += sv;
            extR += sv;
        }
        if (patch_.robot.enabled) {
            const float rv = robot_.process(patch_.robot.preset, timeSec_, totalDur, static_cast<float>(baseHz),
                                            patch_.robot.formantShift, patch_.robot.buzz, patch_.robot.ringMod) * patch_.robot.mix;
            extL += rv;
            extR += rv;
        }
        if (patch_.sample.enabled || patch_.sample.granularEnabled) {
            const bool hasUserSmp = (patch_.sampleBuf && !patch_.sampleBuf->monoSamples.empty());
            const std::vector<float>& smp = hasUserSmp ? patch_.sampleBuf->monoSamples : fallbackGrainBuf_;
            const int smpSr = hasUserSmp ? patch_.sampleBuf->sampleRate : static_cast<int>(sr);
            if (!smp.empty()) {
                const size_t nSmp = smp.size();
                const double pitchSemi = static_cast<double>(patch_.sample.pitchShiftSemis) + (effMidi - static_cast<double>(patch_.baseMidi));
                const double pR = std::pow(2.0, std::clamp(pitchSemi, -36.0, 36.0) / 12.0) *
                                  (static_cast<double>(smpSr) / sr) /
                                  std::max(0.25, static_cast<double>(patch_.sample.timeStretch));
                const size_t l0 = static_cast<size_t>(std::clamp(patch_.sample.loopStart01, 0.0f, 0.95f) * nSmp);
                const size_t l1 = std::max(l0 + 1, static_cast<size_t>(std::clamp(patch_.sample.loopEnd01, 0.05f, 1.0f) * nSmp));
                const size_t span = l1 - l0;
                float svL = 0.0f, svR = 0.0f;
                if (patch_.sample.granularEnabled) {
                    const double gLen = std::max(64.0, static_cast<double>(patch_.sample.grainSizeMs) * 0.001 * sr);
                    directGrainPhase_ += 1.0 / gLen;
                    if (directGrainPhase_ >= 1.0) {
                        directGrainPhase_ = 0.0;
                        directGrainPos_ = static_cast<double>(l0) + std::fmod(
                            (directGrainPos_ - static_cast<double>(l0)) + gLen * std::max(0.05, static_cast<double>(patch_.sample.grainDensity)),
                            static_cast<double>(span));
                    }
                    const double dir = patch_.sample.reverse ? -1.0 : 1.0;
                    const double rawPosL = directGrainPos_ + dir * directGrainPhase_ * gLen * pR;
                    const double rawPosR = directGrainPos_ + dir * directGrainPhase_ * gLen * pR * 1.008 + 73.0;
                    const size_t idxL = l0 + (static_cast<size_t>(std::abs(rawPosL)) % span);
                    const size_t idxR = l0 + (static_cast<size_t>(std::abs(rawPosR)) % span);
                    const float win = static_cast<float>(0.5 - 0.5 * std::cos(kTwoPi * directGrainPhase_));
                    svL = smp[std::min(idxL, nSmp - 1)] * win * patch_.sample.mix;
                    svR = smp[std::min(idxR, nSmp - 1)] * win * patch_.sample.mix;
                } else {
                    const size_t pos = static_cast<size_t>(timeSec_ * sr * pR);
                    const size_t sIdx = patch_.sample.reverse ? (l1 - 1 - (pos % span)) : (l0 + (pos % span));
                    svL = svR = smp[std::min(sIdx, nSmp - 1)] * patch_.sample.mix;
                }
                extL += svL;
                extR += svR;
            }
        }

        const bool injectExtIntoFx = patch_.routeLayersThroughFx && (fxInjectionIdx_ >= 0) && (std::abs(extL) + std::abs(extR) > 1e-7f);

        float masterOutL = 0.0f;
        float masterOutR = 0.0f;

        // 4. Evaluate Compiled Modular Graph
        for (int idx : evalOrder_) {
            if (idx < 0 || idx >= nMods) continue;
            const auto& mod = patch_.modules[static_cast<size_t>(idx)];
            auto& r = rt_[static_cast<size_t>(idx)];

            float inL = 0.0f, inR = 0.0f;
            if (injectExtIntoFx && idx == fxInjectionIdx_) {
                inL += extL;
                inR += extR;
            }
            std::array<float, 6> p = mod.params;

            // Precompiled direct audio & audio-rate modulation routing
            for (const auto& c : compiledConns_[static_cast<size_t>(idx)]) {
                const auto& srMod = rt_[static_cast<size_t>(c.srcIdx)];
                if (c.modParamIdx < 0) {
                    inL += srMod.prevL * c.depth;
                    inR += srMod.prevR * c.depth;
                } else if (c.modParamIdx < 6) {
                    const float mono = 0.5f * (srMod.prevL + srMod.prevR);
                    p[static_cast<size_t>(c.modParamIdx)] = std::clamp(p[static_cast<size_t>(c.modParamIdx)] + mono * c.depth, 0.0f, 1.0f);
                }
            }

            // Precompiled modulation matrix routes
            for (const auto& mr : compiledModRoutes_[static_cast<size_t>(idx)]) {
                const float mv = evalCurve(evalModSource(mr.source, dt), mr.curve);
                p[static_cast<size_t>(mr.paramIdx)] = std::clamp(p[static_cast<size_t>(mr.paramIdx)] + mv * mr.depth, 0.0f, 1.0f);
            }

            if (mod.bypassed) {
                r.outL = inL;
                r.outR = inR;
                r.prevL = r.outL;
                r.prevR = r.outR;
                continue;
            }

            float oL = inL, oR = inR;
            switch (mod.type) {
                case SoundLabModuleType::Oscillator: {
                    // Smooth continuous pitch offset (-24..+24 semitones) — NO clunky integer stepping!
                    const double semiShift = (static_cast<double>(p[4]) - 0.5) * 48.0;
                    const double f = std::clamp(baseHz * std::pow(2.0, semiShift / 12.0), 18.0, sr * 0.44);
                    const double det = 1.0 + (static_cast<double>(p[2]) * 0.024);
                    const double det2 = 1.0 / det;
                    r.phase1 += f * dt; if (r.phase1 >= 1.0) r.phase1 -= std::floor(r.phase1);
                    r.phase2 += f * det * dt; if (r.phase2 >= 1.0) r.phase2 -= std::floor(r.phase2);
                    r.phase3 += (f * 0.5) * dt; if (r.phase3 >= 1.0) r.phase3 -= std::floor(r.phase3);
                    r.lfoPhase += f * det2 * dt; if (r.lfoPhase >= 1.0) r.lfoPhase -= std::floor(r.lfoPhase);

                    auto evalWave = [&](double ph, float w, float pw) -> float {
                        if (w < 0.20f) return static_cast<float>(std::sin(kTwoPi * ph));
                        if (w < 0.40f) return static_cast<float>(2.0 * std::abs(2.0 * ph - 1.0) - 1.0);
                        if (w < 0.62f) return static_cast<float>(2.0 * ph - 1.0);
                        if (w < 0.84f) return (ph < std::clamp(pw, 0.05f, 0.95f)) ? 1.0f : -1.0f;
                        // Supersaw / Hard-Sync Formant wave
                        const double syncPh = std::fmod(ph * (1.5 + pw * 3.5), 1.0);
                        return static_cast<float>((2.0 * syncPh - 1.0) * (1.0 - ph));
                    };
                    const float s1 = evalWave(r.phase1, p[0], p[1]);
                    const float s2 = evalWave(r.phase2, p[0], p[1]);
                    const float s3 = evalWave(r.lfoPhase, p[0], p[1]);
                    const float sub = static_cast<float>(std::sin(kTwoPi * r.phase3)) * p[3];
                    const float gateAmp = (stepInc > 0.0) ? static_cast<float>(0.22 + 0.78 * env1Val_) : 1.0f;
                    oL = (s1 * 0.50f + s2 * 0.35f + s3 * 0.15f + sub * 0.55f) * p[5] * gateAmp;
                    oR = (s1 * 0.50f + s3 * 0.35f + s2 * 0.15f + sub * 0.55f) * p[5] * gateAmp;
                    break;
                }
                case SoundLabModuleType::Wavetable: {
                    const double det = 1.0 + static_cast<double>(p[2]) * 0.022;
                    r.phase1 += baseHz * dt; if (r.phase1 >= 1.0) r.phase1 -= std::floor(r.phase1);
                    r.phase2 += baseHz * det * dt; if (r.phase2 >= 1.0) r.phase2 -= std::floor(r.phase2);
                    const int bank = std::clamp(static_cast<int>(p[0] * 7.99f), 0, 7);
                    const double m = static_cast<double>(p[1]);
                    auto wtSample = [&](double ph) -> float {
                        const double w = kTwoPi * ph;
                        switch (bank) {
                            case 0: // Analog Morph (Sine -> Saw -> Pulse)
                                return static_cast<float>((1.0 - m) * std::sin(w) + m * std::tanh(2.5 * (2.0 * ph - 1.0)));
                            case 1: // Metallic FM Bell
                                return static_cast<float>(std::sin(w + (0.5 + 4.5 * m) * std::sin(3.414 * w)));
                            case 2: // Acid Vocal Formant
                                return static_cast<float>(std::sin(w) * 0.4 + std::sin((3.0 + m * 6.0) * w) * (1.0 - ph) * 0.7);
                            case 3: // Drawbar Organ
                                return static_cast<float>(0.45 * std::sin(w) + 0.30 * std::sin(2.0 * w) + 0.25 * m * std::sin(3.0 * w) + 0.25 * (1.0 - m) * std::sin(4.0 * w));
                            case 4: // Wavefold Synth
                                return static_cast<float>(std::sin((1.0 + m * 5.0) * std::sin(w)));
                            case 5: // Harsh Digital Glitch
                                return static_cast<float>(std::round(std::sin(w + 2.0 * m * std::sin(5.0 * w)) * (3.0 + 9.0 * (1.0 - m))) / (3.0 + 9.0 * (1.0 - m)));
                            case 6: // Shimmer Choir Pad
                                return static_cast<float>(0.5 * std::sin(w) + 0.3 * std::sin(2.0 * w + m * 3.14) + 0.25 * std::sin(5.0 * w) * m);
                            default: // Sub-Harmonic Growl
                                return static_cast<float>(std::tanh((1.0 + 3.0 * m) * (std::sin(w) + 0.6 * std::sin(1.5 * w) + 0.4 * std::sin(7.0 * w))));
                        }
                    };
                    const float gateAmp = (stepInc > 0.0) ? static_cast<float>(0.30 + 0.70 * env1Val_) : 1.0f;
                    oL = wtSample(r.phase1) * p[3] * gateAmp;
                    oR = wtSample(r.phase2) * p[3] * gateAmp;
                    break;
                }
                case SoundLabModuleType::Noise: {
                    // Working CrushRate (p[1]: clock decimation 250Hz..Nyquist) + Color (p[0]: sub rumble -> white -> metallic HP)
                    const double crushHz = 250.0 * std::pow(sr * 0.45 / 250.0, 1.0 - static_cast<double>(p[1]) * 0.88);
                    r.noisePhase += crushHz * dt;
                    if (r.noisePhase >= 1.0) {
                        r.noisePhase -= std::floor(r.noisePhase);
                        rng_ = rng_ * 1664525u + 1013904223u;
                        r.noiseHeld = (static_cast<float>(rng_ >> 8) / static_cast<float>(0x00FFFFFFu)) * 2.0f - 1.0f;
                    }
                    const float w = r.noiseHeld;
                    if (p[0] < 0.5f) {
                        const float lp = 0.05f + (p[0] * 2.0f) * 0.90f;
                        r.prevL = flushDenorm(r.prevL + lp * (w - r.prevL));
                        oL = oR = r.prevL * p[2];
                    } else {
                        const float hpMix = (p[0] - 0.5f) * 2.0f;
                        r.prevL = flushDenorm(r.prevL * 0.75f + w * 0.25f);
                        const float hp = w - r.prevL;
                        oL = oR = (w * (1.0f - hpMix) + hp * hpMix) * p[2];
                    }
                    break;
                }
                case SoundLabModuleType::FmOperator: {
                    // Ratio 0.25..10.0 (musical harmonic or inharmonic ratios), working Wave (p[3]), ModIndex (p[1]), Feedback (p[2])
                    static constexpr double kFmRatios[16] = {
                        0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0,
                        5.0, 6.0, 7.0, 8.0, 1.4142, 2.718, 3.1415, 5.656
                    };
                    const int rIdx = std::clamp(static_cast<int>(p[0] * 15.99f), 0, 15);
                    const double f = std::clamp(baseHz * kFmRatios[rIdx], 18.0, sr * 0.44);
                    r.phase1 += f * dt; if (r.phase1 >= 1.0) r.phase1 -= std::floor(r.phase1);
                    const double modIn = static_cast<double>(inL + inR) * 0.5 * (p[1] * 8.0) + static_cast<double>(r.prevL) * (p[2] * 3.0);
                    const double ph = r.phase1 + modIn / kTwoPi;
                    const double fp = ph - std::floor(ph);
                    double raw = 0.0;
                    if (p[3] < 0.25f) raw = std::sin(kTwoPi * fp);
                    else if (p[3] < 0.50f) raw = (fp < 0.5) ? std::sin(kTwoPi * fp) : 0.0; // OPL Half-Sine
                    else if (p[3] < 0.75f) raw = std::abs(std::sin(kTwoPi * fp)) * 2.0 - 1.0; // OPL Abs-Sine
                    else raw = 2.0 * fp - 1.0; // Saw-FM
                    const float gateAmp = (stepInc > 0.0) ? static_cast<float>(0.15 + 0.85 * env1Val_) : 1.0f;
                    oL = oR = static_cast<float>(raw) * p[4] * gateAmp;
                    break;
                }
                case SoundLabModuleType::Envelope: {
                    // True ADSR with working Release (p[3]) + step-retrigger support!
                    const double a = std::max(0.002, static_cast<double>(p[0]) * 0.65);
                    const double d = std::max(0.015, static_cast<double>(p[1]) * 1.1);
                    const double s = static_cast<double>(p[2]);
                    const double rel = std::max(0.015, static_cast<double>(p[3]) * 1.2);
                    const double relCoeff = std::exp(-dt / rel);
                    const double tEnv = (stepInc > 0.0) ? stepTimeSec_ : timeSec_;
                    if (stepActive_ && (totalDur - timeSec_) > rel * 0.5) {
                        const double targetEnv = (tEnv < a) ? (tEnv / a) : (s + (1.0 - s) * std::exp(-(tEnv - a) / d));
                        r.envVal = targetEnv * static_cast<double>(stepVel_);
                    } else {
                        r.envVal = flushDenormD(r.envVal * relCoeff);
                    }
                    oL = static_cast<float>(inL * r.envVal);
                    oR = static_cast<float>(inR * r.envVal);
                    break;
                }
                case SoundLabModuleType::LFO: {
                    const double rate = 0.08 + static_cast<double>(p[1]) * 22.0;
                    r.lfoPhase += rate * dt; if (r.lfoPhase >= 1.0) r.lfoPhase -= std::floor(r.lfoPhase);
                    const int w = std::clamp(static_cast<int>(p[0] * 5.99f), 0, 5);
                    const float lfo = evalLfoWave(r.lfoPhase, w, shValue_) * p[2];
                    oL = oR = lfo;
                    break;
                }
                case SoundLabModuleType::Filter: {
                    const double fc = 45.0 * std::pow(340.0, static_cast<double>(p[1]));
                    const double g = std::tan(3.14159265358979 * std::clamp(fc, 35.0, sr * 0.42) / sr);
                    const double k = 2.0 - 1.90 * std::clamp(static_cast<double>(p[2]), 0.0, 0.98);
                    const double a1 = 1.0 / (1.0 + g * (g + k));
                    const double a2 = g * a1;
                    const double a3 = g * a2;
                    auto tickSvf = [&](double in, double& ic1, double& ic2) -> float {
                        const double drvIn = std::tanh(in * (1.0 + static_cast<double>(p[3]) * 3.0));
                        const double v3 = drvIn - ic2;
                        const double v1 = a1 * ic1 + a2 * v3;
                        const double v2 = ic2 + a2 * ic1 + a3 * v3;
                        ic1 = flushDenormD(2.0 * v1 - ic1);
                        ic2 = flushDenormD(2.0 * v2 - ic2);
                        if (p[0] < 0.25f) return static_cast<float>(v2);                // LP
                        if (p[0] < 0.50f) return static_cast<float>(v1);                // BP
                        if (p[0] < 0.75f) return static_cast<float>(drvIn - k * v1 - v2); // HP
                        return static_cast<float>(drvIn - k * v1);                      // Notch
                    };
                    oL = tickSvf(inL, r.ic1L, r.ic2L);
                    oR = tickSvf(inR, r.ic1R, r.ic2R);
                    break;
                }
                case SoundLabModuleType::Distortion: {
                    const float drv = 1.0f + p[0] * 18.0f;
                    const float tone = 0.15f + p[1] * 0.85f;
                    const float dL = std::tanh(inL * drv);
                    const float dR = std::tanh(inR * drv);
                    r.eqL1 = flushDenormD(r.eqL1 + tone * (dL - r.eqL1));
                    r.eqR1 = flushDenormD(r.eqR1 + tone * (dR - r.eqR1));
                    oL = inL * (1.0f - p[2]) + static_cast<float>(r.eqL1) * p[2];
                    oR = inR * (1.0f - p[2]) + static_cast<float>(r.eqR1) * p[2];
                    break;
                }
                case SoundLabModuleType::Saturation: {
                    const float drv = 1.0f + p[0] * 5.5f;
                    oL = inL * (1.0f - p[1]) + std::tanh(inL * drv + 0.12f * inL * inL) * 0.88f * p[1];
                    oR = inR * (1.0f - p[1]) + std::tanh(inR * drv + 0.12f * inR * inR) * 0.88f * p[1];
                    break;
                }
                case SoundLabModuleType::WaveShaper: {
                    const float fold = 1.0f + p[0] * 8.0f;
                    const float bias = (p[1] - 0.5f) * 0.65f;
                    auto wf = [&](float x) { return std::sin((x + bias) * fold * 1.570796f); };
                    oL = inL * (1.0f - p[2]) + wf(inL) * p[2];
                    oR = inR * (1.0f - p[2]) + wf(inR) * p[2];
                    break;
                }
                case SoundLabModuleType::Chorus:
                case SoundLabModuleType::Flanger: {
                    if (r.delayL.size() >= kDelayBufSize) {
                        const bool isFlang = (mod.type == SoundLabModuleType::Flanger);
                        const double rate = 0.15 + p[0] * 5.0;
                        r.lfoPhase += rate * dt; if (r.lfoPhase >= 1.0) r.lfoPhase -= std::floor(r.lfoPhase);
                        const double baseMs = isFlang ? 2.2 : 14.0;
                        const double depthMs = isFlang ? 2.0 : (9.0 * p[1]);
                        const double modL = (baseMs + depthMs * (0.5 + 0.5 * std::sin(kTwoPi * r.lfoPhase))) * 0.001 * sr;
                        const double modR = (baseMs + depthMs * (0.5 - 0.5 * std::sin(kTwoPi * r.lfoPhase))) * 0.001 * sr;
                        const size_t dL = std::clamp<size_t>(static_cast<size_t>(modL), 1, kDelayBufSize - 2);
                        const size_t dR = std::clamp<size_t>(static_cast<size_t>(modR), 1, kDelayBufSize - 2);
                        const float tapL = r.delayL[(r.delayWrite + kDelayBufSize - dL) % kDelayBufSize];
                        const float tapR = r.delayR[(r.delayWrite + kDelayBufSize - dR) % kDelayBufSize];
                        const float fb = isFlang ? (p[1] * 0.76f) : 0.18f;
                        r.delayL[r.delayWrite] = std::clamp(inL + tapL * fb, -1.5f, 1.5f);
                        r.delayR[r.delayWrite] = std::clamp(inR + tapR * fb, -1.5f, 1.5f);
                        r.delayWrite = (r.delayWrite + 1) % kDelayBufSize;
                        oL = inL * (1.0f - p[2] * 0.5f) + tapL * p[2];
                        oR = inR * (1.0f - p[2] * 0.5f) + tapR * p[2];
                    }
                    break;
                }
                case SoundLabModuleType::Phaser: {
                    r.lfoPhase += (0.12 + p[0] * 4.5) * dt; if (r.lfoPhase >= 1.0) r.lfoPhase -= std::floor(r.lfoPhase);
                    const double fSweep = 220.0 + 3200.0 * (0.5 + 0.5 * std::sin(kTwoPi * r.lfoPhase)) * p[1];
                    const double tVal = std::tan(3.14159265 * std::clamp(fSweep, 80.0, sr * 0.4) / sr);
                    const double a = (tVal - 1.0) / (tVal + 1.0);
                    auto runAp = [&](double x, std::array<double, 4>& st) {
                        for (int k = 0; k < 4; ++k) {
                            const double y = a * x + st[k];
                            st[k] = flushDenormD(x - a * y);
                            x = y;
                        }
                        return static_cast<float>(x);
                    };
                    const float pL = runAp(inL + r.prevL * p[2] * 0.65f, r.apL);
                    const float pR = runAp(inR + r.prevR * p[2] * 0.65f, r.apR);
                    oL = 0.5f * (inL + pL);
                    oR = 0.5f * (inR + pR);
                    break;
                }
                case SoundLabModuleType::Delay: {
                    if (r.delayL.size() >= kDelayBufSize) {
                        const double dSec = patch_.tempoSync
                            ? ((60.0 / std::max(40.0, static_cast<double>(patch_.tempoBpm))) * (0.125 + std::round(p[0] * 6.0) * 0.125))
                            : (0.04 + p[0] * 0.75);
                        const size_t dSamples = std::clamp<size_t>(static_cast<size_t>(dSec * sr), 1, kDelayBufSize - 2);
                        const float tapL = r.delayL[(r.delayWrite + kDelayBufSize - dSamples) % kDelayBufSize];
                        const float tapR = r.delayR[(r.delayWrite + kDelayBufSize - dSamples) % kDelayBufSize];
                        const float fb = std::clamp(p[1] * 0.78f, 0.0f, 0.82f);
                        const float pp = p[2];
                        r.delayL[r.delayWrite] = std::clamp(inL + (tapL * (1.0f - pp) + tapR * pp) * fb, -1.5f, 1.5f);
                        r.delayR[r.delayWrite] = std::clamp(inR + (tapR * (1.0f - pp) + tapL * pp) * fb, -1.5f, 1.5f);
                        r.delayWrite = (r.delayWrite + 1) % kDelayBufSize;
                        oL = inL + tapL * p[3];
                        oR = inR + tapR * p[3];
                    }
                    break;
                }
                case SoundLabModuleType::Reverb: {
                    const float fb = 0.65f + p[0] * 0.27f;
                    const float damp = 0.15f + p[1] * 0.65f;
                    float sumL = 0.0f, sumR = 0.0f;
                    for (int c = 0; c < kNumCombs; ++c) {
                        const size_t lenL = revCombL_[c].size();
                        const size_t lenR = revCombR_[c].size();
                        const size_t idxL = revIdx_[c] % lenL;
                        const size_t idxR = revIdx_[c] % lenR;
                        const float cL = revCombL_[c][idxL];
                        const float cR = revCombR_[c][idxR];
                        revLpL_[c] = flushDenorm(cL * (1.0f - damp) + revLpL_[c] * damp);
                        revLpR_[c] = flushDenorm(cR * (1.0f - damp) + revLpR_[c] * damp);
                        revCombL_[c][idxL] = std::clamp(inL * 0.35f + revLpL_[c] * fb, -1.5f, 1.5f);
                        revCombR_[c][idxR] = std::clamp(inR * 0.35f + revLpR_[c] * fb, -1.5f, 1.5f);
                        ++revIdx_[c];
                        sumL += cL;
                        sumR += cR;
                    }
                    oL = inL * (1.0f - p[2] * 0.4f) + sumL * 0.25f * p[2];
                    oR = inR * (1.0f - p[2] * 0.4f) + sumR * 0.25f * p[2];
                    break;
                }
                case SoundLabModuleType::Compressor: {
                    const double pk = std::max(std::abs(inL), std::abs(inR));
                    r.compEnv = flushDenormD((pk > r.compEnv) ? (r.compEnv * 0.8 + pk * 0.2) : (r.compEnv * 0.998 + pk * 0.002));
                    const double thresh = 0.1 + p[0] * 0.7;
                    double g = 1.0;
                    if (r.compEnv > thresh && r.compEnv > 1e-5) {
                        g = (thresh + (r.compEnv - thresh) * (1.0 - p[1] * 0.82)) / r.compEnv;
                    }
                    const float mk = 0.8f + p[2] * 1.6f;
                    oL = static_cast<float>(inL * g * mk);
                    oR = static_cast<float>(inR * g * mk);
                    break;
                }
                case SoundLabModuleType::Equalizer: {
                    // True 3-band crossover (Low < 250Hz, Mid 250..2500Hz, High > 2500Hz)
                    r.eqL1 = flushDenormD(r.eqL1 * 0.965 + inL * 0.035);
                    r.eqR1 = flushDenormD(r.eqR1 * 0.965 + inR * 0.035);
                    r.eqL2 = flushDenormD(r.eqL2 * 0.72 + inL * 0.28);
                    r.eqR2 = flushDenormD(r.eqR2 * 0.72 + inR * 0.28);
                    const float lowL = static_cast<float>(r.eqL1), lowR = static_cast<float>(r.eqR1);
                    const float midL = static_cast<float>(r.eqL2 - r.eqL1), midR = static_cast<float>(r.eqR2 - r.eqR1);
                    const float hiL = inL - static_cast<float>(r.eqL2), hiR = inR - static_cast<float>(r.eqR2);
                    const float lg = 0.35f + p[0] * 1.85f, mg = 0.35f + p[1] * 1.85f, hg = 0.35f + p[2] * 1.85f;
                    oL = lowL * lg + midL * mg + hiL * hg;
                    oR = lowR * lg + midR * mg + hiR * hg;
                    break;
                }
                case SoundLabModuleType::RingMod: {
                    const double mf = 25.0 * std::pow(120.0, static_cast<double>(p[0]));
                    r.phase1 += mf * dt; if (r.phase1 >= 1.0) r.phase1 -= std::floor(r.phase1);
                    const int shp = std::clamp(static_cast<int>(p[1] * 3.99f), 0, 3);
                    const float m = (shp == 0) ? static_cast<float>(std::sin(kTwoPi * r.phase1))
                                  : (shp == 1) ? static_cast<float>(1.0 - 4.0 * std::abs(r.phase1 - 0.5))
                                  : (shp == 2) ? ((r.phase1 < 0.5) ? 1.0f : -1.0f)
                                  : static_cast<float>(std::sin(kTwoPi * r.phase1 + 2.0 * std::sin(kTwoPi * r.phase1 * 2.5)));
                    oL = inL * (1.0f - p[2]) + (inL * m) * p[2];
                    oR = inR * (1.0f - p[2]) + (inR * m) * p[2];
                    break;
                }
                case SoundLabModuleType::PitchShifter: {
                    if (r.delayL.size() >= kDelayBufSize) {
                        const double semis = (p[0] - 0.5) * 24.0 + (p[1] - 0.5) * 2.0;
                        const double ratio = std::pow(2.0, semis / 12.0);
                        r.delayL[r.delayWrite] = inL;
                        r.delayR[r.delayWrite] = inR;
                        r.grainPhase += (1.0 - ratio) / (0.045 * sr);
                        if (r.grainPhase >= 1.0) r.grainPhase -= 1.0;
                        if (r.grainPhase < 0.0) r.grainPhase += 1.0;
                        // Dual-grain crossfade removes pitch-shifter clicks!
                        const double phB = std::fmod(r.grainPhase + 0.5, 1.0);
                        const float winA = static_cast<float>(0.5 - 0.5 * std::cos(kTwoPi * r.grainPhase));
                        const float winB = static_cast<float>(0.5 - 0.5 * std::cos(kTwoPi * phB));
                        const size_t wA = std::clamp<size_t>(static_cast<size_t>(r.grainPhase * 0.045 * sr), 1, kDelayBufSize - 2);
                        const size_t wB = std::clamp<size_t>(static_cast<size_t>(phB * 0.045 * sr), 1, kDelayBufSize - 2);
                        const float wetL = r.delayL[(r.delayWrite + kDelayBufSize - wA) % kDelayBufSize] * winA
                                         + r.delayL[(r.delayWrite + kDelayBufSize - wB) % kDelayBufSize] * winB;
                        const float wetR = r.delayR[(r.delayWrite + kDelayBufSize - wA) % kDelayBufSize] * winA
                                         + r.delayR[(r.delayWrite + kDelayBufSize - wB) % kDelayBufSize] * winB;
                        r.delayWrite = (r.delayWrite + 1) % kDelayBufSize;
                        oL = inL * (1.0f - p[2]) + wetL * p[2];
                        oR = inR * (1.0f - p[2]) + wetR * p[2];
                    }
                    break;
                }
                case SoundLabModuleType::Granular: {
                    const std::vector<float>& smp = (patch_.sampleBuf && !patch_.sampleBuf->monoSamples.empty())
                        ? patch_.sampleBuf->monoSamples
                        : fallbackGrainBuf_;
                    if (!smp.empty()) {
                        const size_t nSmp = smp.size();
                        const double gLen = std::max(64.0, (10.0 + p[0] * 250.0) * 0.001 * sr);
                        const double pitchR = std::pow(2.0, ((p[2] - 0.5) * 24.0 + patch_.sample.pitchShiftSemis + (effMidi - static_cast<double>(patch_.baseMidi))) / 12.0);
                        r.grainPhase += 1.0 / gLen;
                        if (r.grainPhase >= 1.0) {
                            r.grainPhase = 0.0;
                            const double l0 = std::clamp(static_cast<double>(patch_.sample.loopStart01), 0.0, 0.95) * nSmp;
                            const double l1 = std::clamp(static_cast<double>(patch_.sample.loopEnd01), 0.05, 1.0) * nSmp;
                            r.grainPos = l0 + std::fmod(r.grainPos + gLen * std::max(0.05, static_cast<double>(p[1])), std::max(1.0, l1 - l0));
                        }
                        const double dir = patch_.sample.reverse ? -1.0 : 1.0;
                        const size_t idxL = static_cast<size_t>(std::fmod(std::abs(r.grainPos + dir * r.grainPhase * gLen * pitchR), static_cast<double>(nSmp)));
                        const size_t idxR = static_cast<size_t>(std::fmod(std::abs(r.grainPos + 97.0 + dir * r.grainPhase * gLen * pitchR * 1.01), static_cast<double>(nSmp)));
                        const float win = static_cast<float>(0.5 - 0.5 * std::cos(kTwoPi * r.grainPhase));
                        oL = inL * (1.0f - p[3] * 0.5f) + smp[idxL] * win * p[3];
                        oR = inR * (1.0f - p[3] * 0.5f) + smp[idxR] * win * p[3];
                    }
                    break;
                }
                case SoundLabModuleType::StereoWidener: {
                    const float mid = 0.5f * (inL + inR);
                    const float side = 0.5f * (inL - inR) * (p[0] * 2.0f);
                    const float pan = std::clamp(p[1], 0.0f, 1.0f);
                    oL = (mid + side) * (1.0f - pan * 0.4f);
                    oR = (mid - side) * (0.6f + pan * 0.4f);
                    break;
                }
                case SoundLabModuleType::Output: {
                    const float g = p[0] * 1.4f;
                    oL = std::tanh(inL * g);
                    oR = std::tanh(inR * g);
                    masterOutL += oL;
                    masterOutR += oR;
                    break;
                }
                default: break;
            }

            r.outL = std::isfinite(oL) ? std::clamp(oL, -1.5f, 1.5f) : 0.0f;
            r.outR = std::isfinite(oR) ? std::clamp(oR, -1.5f, 1.5f) : 0.0f;
            r.prevL = r.outL;
            r.prevR = r.outR;
        }

        // If external layers weren't routed into an FX module, mix them directly into master
        if (!injectExtIntoFx) {
            masterOutL += extL;
            masterOutR += extR;
        }

        const float gain = patch_.masterVol * masterEnv;
        outInterleaved[i * 2] = std::clamp(std::tanh(masterOutL * gain), -0.988f, 0.988f);
        outInterleaved[i * 2 + 1] = std::clamp(std::tanh(masterOutR * gain), -0.988f, 0.988f);
        timeSec_ += dt;
        stepTimeSec_ += dt;
    }
}

void SoundLabEngine::renderOffline(const SoundLabPatch& patch, int sampleRate, std::vector<float>& outInterleaved) {
    // Reuse a persistent thread_local engine to avoid multi-megabyte heap churn on every preview/export!
    thread_local SoundLabEngine eng;
    if (std::abs(eng.sampleRate_ - static_cast<double>(sampleRate)) > 1.0) {
        eng.prepare(static_cast<double>(sampleRate));
    }
    eng.setPatch(patch);
    eng.setLoop(false);
    eng.trigger(patch.baseMidi, 0.85f);

    const size_t totalFrames = static_cast<size_t>(std::clamp(patch.durationSec, 0.1f, 60.0f) * static_cast<float>(sampleRate));
    outInterleaved.assign(totalFrames * 2, 0.0f);
    eng.renderStereo(outInterleaved.data(), totalFrames);
}

} // namespace pw
