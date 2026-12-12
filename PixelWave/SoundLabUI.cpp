#include "UI.hpp"
#include "FileDialog.hpp"
#include "SoundLabEngine.hpp"
#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace pw {

void StudioUI::syncSoundLabToLastInstrument(bool alsoUpdatePreview) {
    const int sr = std::max(8000, audio_.sampleRate());
    SoundLabPatch snap = slPatch_;
    snap.durationSec = std::clamp(slPatch_.durationSec, 0.2f, 10.0f);
    std::vector<float> st;
    SoundLabEngine::renderOffline(snap, sr, st);
    const size_t frames = st.size() / 2u;

    auto sb = std::make_shared<SamplerBuffer>();
    sb->sampleRate = sr;
    sb->rootMidi = slPatch_.baseMidi;
    sb->nativeBits = 16;
    sb->fileName = slPatch_.name;
    sb->monoSamples.resize(frames);
    sb->rightSamples.resize(frames);
    for (size_t i = 0; i < frames; ++i) {
        sb->monoSamples[i] = st[i * 2u];
        sb->rightSamples[i] = st[i * 2u + 1u];
    }

    if (alsoUpdatePreview) {
        slPreviewWave_.resize(256);
        std::vector<float> mono(frames);
        for (size_t i = 0; i < frames; ++i) {
            mono[i] = 0.5f * (sb->monoSamples[i] + sb->rightSamples[i]);
        }
        for (size_t i = 0; i < 256; ++i) {
            const size_t idx = (frames > 0) ? (i * frames / 256u) : 0;
            slPreviewWave_[i] = (idx < mono.size()) ? mono[idx] : 0.0f;
        }
        float dom = 0.0f;
        WaveformRenderer::computeMagnitudeSpectrum(mono.data(), mono.size(), static_cast<double>(sr), slSpectrumDb_, dom);
        slPreviewDirty_ = false;
    }

    setGlobalSamplerBuffer(sb);

    // Reset project_.params cleanly so NO stale Coin/Preset pitch sweep, filter, FX, or wrong Frequency alters speed or tone!
    project_.params.resetDefaults();
    project_.params.synthMode = SynthEngineMode::LoFiSampler;
    project_.params.samplerRootMidi = slPatch_.baseMidi;
    project_.params.samplerBits = 16.0f;
    const float rootHz = 440.0f * std::pow(2.0f, static_cast<float>(slPatch_.baseMidi - 69) / 12.0f);
    project_.params.set(ParamId::Frequency, rootHz);
    project_.params.set(ParamId::PitchStart, rootHz);
    project_.params.set(ParamId::PitchEnd, rootHz);
    project_.params.set(ParamId::PitchSweep, 0.0f);
    project_.params.set(ParamId::FineTune, 0.0f);
    project_.params.set(ParamId::Attack, 1.0f);
    project_.params.set(ParamId::Decay, 10.0f);
    project_.params.set(ParamId::Sustain, 100.0f);
    project_.params.set(ParamId::Release, 25.0f);
    project_.params.set(ParamId::SoundDuration, snap.durationSec);
    project_.params.set(ParamId::FilterCutoff, 20000.0f);
    project_.params.set(ParamId::Resonance, 0.0f);
    project_.params.set(ParamId::MasterVolume, 100.0f);
    project_.params.set(ParamId::OutputGain, 0.0f);
    project_.params.set(ParamId::MasterDynamics, 0.0f);
    project_.activePresetName = slPatch_.name;
    lastPianoMidi_ = slPatch_.baseMidi;

    // Also keep Custom Instrument Creator draft synced if it hasn't been manually edited away
    instDraft_ = project_.params;
    instSampleBuf_ = sb;
    std::snprintf(instNameBuf_, sizeof(instNameBuf_), "%s", slPatch_.name.c_str());
    instDraftInit_ = true;
    instPreviewDirty_ = true;

    audio_.updateParams(project_.params);
    waveformDirty_ = true;
    slLastInstDirty_ = false;
}

void StudioUI::slApplyAndAudition(const SoundLabPatch& p, bool pushUndo) {
    slPatch_ = p;
    slPatch_.validate();
    std::snprintf(slNameBuf_, sizeof(slNameBuf_), "%s", slPatch_.name.c_str());
    if (pushUndo) slUndo_.push(slPatch_);
    saveSoundLabAutosave(slPatch_);
    slVariations_.push_back(slPatch_);
    if (slVariations_.size() > 24) slVariations_.erase(slVariations_.begin());
    slVariationIdx_ = static_cast<int>(slVariations_.size()) - 1;

    slRecent_.insert(slRecent_.begin(), slPatch_);
    if (slRecent_.size() > 10) slRecent_.pop_back();

    slSyncToPiano_ = true;
    audio_.setSoundLabPatch(slPatch_);
    audio_.soundLabPlay(slPatch_.baseMidi);

    syncSoundLabToLastInstrument(true);
}

void StudioUI::drawSoundLabWindow() {
    if (!showSoundLab_) return;

    if (!slInitDone_) {
        slPresets_ = loadAllSoundLabPresets();
        if (!loadSoundLabAutosave(slPatch_)) slPatch_.initDefaultPatch();
        slPatchB_ = slPatch_;
        slUndo_.reset(slPatch_);
        std::snprintf(slNameBuf_, sizeof(slNameBuf_), "%s", slPatch_.name.c_str());
        slInitDone_ = true;
        slPreviewDirty_ = true;
        audio_.setSoundLabPatch(slPatch_);
    }

    // Premium Dark Pink / Magenta / Purple / Electric Blue Workstation Palette
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.05f, 0.05f, 0.08f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.08f, 0.07f, 0.12f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.42f, 0.06f, 0.24f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.85f, 0.12f, 0.48f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 0.18f, 0.58f, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.10f, 0.30f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.85f, 0.16f, 0.52f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(1.0f, 0.22f, 0.60f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Tab, ImVec4(0.20f, 0.08f, 0.26f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TabActive, ImVec4(0.88f, 0.14f, 0.50f, 1.0f));

    ImGui::SetNextWindowSize(ImVec2(1180.0f, 740.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("SOUND LAB — CREATE NEW SOUND", &showSoundLab_)) {
        ImGui::End();
        ImGui::PopStyleColor(10);
        return;
    }

    // Refresh offline preview waveform, spectrum, AND last-instrument buffer when patch changes (avoid mid-drag lag)
    if (slLastInstDirty_ && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        syncSoundLabToLastInstrument(true);
    } else if (slPreviewDirty_) {
        SoundLabPatch prevP = slPatch_;
        prevP.durationSec = std::min(slPatch_.durationSec, 2.0f);
        std::vector<float> st;
        SoundLabEngine::renderOffline(prevP, 22050, st);
        const size_t frames = st.size() / 2;
        slPreviewWave_.resize(256);
        std::vector<float> mono(frames);
        for (size_t i = 0; i < frames; ++i) mono[i] = 0.5f * (st[i * 2] + st[i * 2 + 1]);
        for (size_t i = 0; i < 256; ++i) {
            const size_t idx = (frames > 0) ? (i * frames / 256u) : 0;
            slPreviewWave_[i] = (idx < mono.size()) ? mono[idx] : 0.0f;
        }
        float dom = 0.0f;
        WaveformRenderer::computeMagnitudeSpectrum(mono.data(), mono.size(), 22050.0, slSpectrumDb_, dom);
        slPreviewDirty_ = false;
    }

    auto commitPatch = [&](bool pushUndo = true) {
        slPatch_.validate();
        if (pushUndo) slUndo_.push(slPatch_);
        saveSoundLabAutosave(slPatch_);
        slPreviewDirty_ = true;
        slLastInstDirty_ = true;
        audio_.setSoundLabPatch(slPatch_);
    };

    // ========================================================================
    // 1. TOP BAR: INSTANT GENERATOR + LIVE TRANSPORT + A/B + UNDO/REDO
    // ========================================================================
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.95f, 0.14f, 0.54f, 1.0f));
    if (ImGui::Button("GENERATE NEW SOUND", ImVec2(175.0f, 32.0f))) {
        slSeed_ = nextSoundLabEntropySeed();
        SoundLabPatch gp = generateSoundLabPatch(slPromptBuf_, slGenCat_, slSeed_, slPatch_.durationSec);
        slApplyAndAudition(gp, true);
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.16f, 0.90f, 1.0f));
    if (ImGui::Button("WILD RANDOM", ImVec2(106.0f, 32.0f))) {
        slSeed_ = nextSoundLabEntropySeed();
        SoundLabPatch gp = generateSoundLabPatch("", 7, slSeed_, slPatch_.durationSec);
        slApplyAndAudition(gp, true);
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Pick ANY random synthesis architecture, scale, groove, FM/OPL/SAM/Robot/Granular & modulation!");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.62f, 0.78f, 1.0f));
    if (ImGui::Button("MUTATE", ImVec2(72.0f, 32.0f))) {
        slSeed_ = nextSoundLabEntropySeed();
        slApplyAndAudition(mutateSoundLabPatch(slPatch_, slSeed_), true);
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Mutate the current patch's modulation, pitch/gate pattern, LFOs & FX into a brand-new variation!");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(210.0f);
    ImGui::InputTextWithHint("##SLPrompt", "Describe (acid 303, robot, laser, drum)...", slPromptBuf_, sizeof(slPromptBuf_));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(105.0f);
    if (ImGui::BeginCombo("##SLCat", soundLabCategoryName(slGenCat_))) {
        for (int c = 0; c < kSoundLabCategoryCount; ++c) {
            if (ImGui::Selectable(soundLabCategoryName(c), c == slGenCat_)) slGenCat_ = c;
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    static constexpr const char* kDurLabels[5] = {"5s", "10s", "15s", "30s", "Custom"};
    static constexpr float kDurVals[4] = {5.0f, 10.0f, 15.0f, 30.0f};
    ImGui::SetNextItemWidth(74.0f);
    if (ImGui::Combo("##SLDurP", &slDurPreset_, kDurLabels, 5)) {
        if (slDurPreset_ < 4) {
            slPatch_.durationSec = kDurVals[slDurPreset_];
            commitPatch(true);
        }
    }
    if (slDurPreset_ == 4) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(72.0f);
        if (ImGui::SliderFloat("##SLDurC", &slPatch_.durationSec, 0.2f, 60.0f, "%.1fs")) commitPatch(false);
    }

    ImGui::SameLine();
    if (ImGui::Button("Play")) {
        audio_.setSoundLabPatch(slPatch_);
        audio_.soundLabPlay(slPatch_.baseMidi);
    }
    ImGui::SameLine();
    if (ImGui::Button(audio_.isSoundLabPaused() ? "Resume" : "Pause")) audio_.soundLabPause();
    ImGui::SameLine();
    if (ImGui::Button("Stop")) audio_.soundLabStop();
    ImGui::SameLine();
    bool loopOn = audio_.isSoundLabLooping();
    if (loopOn) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.72f, 0.92f, 1.0f));
    if (ImGui::Button("Loop")) audio_.soundLabSetLoop(!loopOn);
    if (loopOn) ImGui::PopStyleColor();

    // Row 2: Variation history, A/B compare, Undo/Redo, Master Vol/Pitch/Tempo
    if (ImGui::SmallButton("< Prev Var") && slVariationIdx_ > 0) {
        --slVariationIdx_;
        slPatch_ = slVariations_[static_cast<size_t>(slVariationIdx_)];
        commitPatch(false);
        audio_.soundLabPlay(slPatch_.baseMidi);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Next Var >") && slVariationIdx_ + 1 < static_cast<int>(slVariations_.size())) {
        ++slVariationIdx_;
        slPatch_ = slVariations_[static_cast<size_t>(slVariationIdx_)];
        commitPatch(false);
        audio_.soundLabPlay(slPatch_.baseMidi);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Regenerate")) {
        slSeed_ = nextSoundLabEntropySeed();
        slApplyAndAudition(generateSoundLabPatch(slPromptBuf_, slGenCat_, slSeed_, slPatch_.durationSec), true);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(slCompareB_ ? "A/B: [B]" : "A/B: [A]")) {
        std::swap(slPatch_, slPatchB_);
        slCompareB_ = !slCompareB_;
        commitPatch(false);
        audio_.soundLabPlay(slPatch_.baseMidi);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Copy->B")) {
        slPatchB_ = slPatch_;
        setStatus("Copied Sound Lab state to Slot B.");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Undo") && slUndo_.canUndo()) {
        if (slUndo_.undo(slPatch_)) commitPatch(false);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Redo") && slUndo_.canRedo()) {
        if (slUndo_.redo(slPatch_)) commitPatch(false);
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(90.0f);
    if (ImGui::SliderFloat("Vol", &slPatch_.masterVol, 0.0f, 1.4f, "%.2f")) commitPatch(false);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(90.0f);
    if (ImGui::SliderFloat("Pitch", &slPatch_.pitchSemis, -24.0f, 24.0f, "%+.0f st")) commitPatch(false);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(85.0f);
    if (ImGui::SliderFloat("BPM", &slPatch_.tempoBpm, 60.0f, 220.0f, "%.0f")) commitPatch(false);
    ImGui::SameLine();
    if (ImGui::Checkbox("Sync", &slPatch_.tempoSync)) commitPatch(true);

    ImGui::Separator();

    // ========================================================================
    // 2. WORKSTATION TABS
    // ========================================================================
    if (ImGui::BeginTabBar("##SoundLabTabs")) {
        // --------------------------------------------------------------------
        // TAB 1: WAVEFORM, SPECTRUM, SPECTROGRAM & LIVE SCOPE
        // --------------------------------------------------------------------
        if (ImGui::BeginTabItem("Visualizers & Scope")) {
            const float availW = std::max(300.0f, ImGui::GetContentRegionAvail().x);
            ImDrawList* dl = ImGui::GetWindowDrawList();

            ImGui::TextColored(ImVec4(1.0f, 0.30f, 0.68f, 1.0f), "NEON WAVEFORM & LIVE PLAYHEAD (%.2fs / %.2fs)",
                               audio_.soundLabPositionSec(), slPatch_.durationSec);
            const ImVec2 w0 = ImGui::GetCursorScreenPos();
            const ImVec2 w1(w0.x + availW, w0.y + 150.0f);
            dl->AddRectFilled(w0, w1, IM_COL32(12, 10, 20, 255), 6.0f);
            dl->AddRect(w0, w1, IM_COL32(255, 46, 147, 160), 6.0f);
            const float midY = w0.y + 75.0f;
            dl->AddLine(ImVec2(w0.x, midY), ImVec2(w1.x, midY), IM_COL32(80, 40, 100, 120));
            if (slPreviewWave_.size() > 1) {
                for (size_t i = 1; i < slPreviewWave_.size(); ++i) {
                    const float x0 = w0.x + (static_cast<float>(i - 1) / 255.0f) * availW;
                    const float x1 = w0.x + (static_cast<float>(i) / 255.0f) * availW;
                    const float y0 = midY - slPreviewWave_[i - 1] * 64.0f;
                    const float y1 = midY - slPreviewWave_[i] * 64.0f;
                    dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(255, 46, 147, 255), 2.2f);
                }
            }
            if (audio_.isSoundLabPlaying() && slPatch_.durationSec > 0.01f) {
                const float px = w0.x + std::clamp(static_cast<float>(audio_.soundLabPositionSec() / slPatch_.durationSec), 0.0f, 1.0f) * availW;
                dl->AddLine(ImVec2(px, w0.y), ImVec2(px, w1.y), IM_COL32(0, 212, 255, 230), 2.0f);
            }
            ImGui::Dummy(ImVec2(availW, 156.0f));

            ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "FREQUENCY SPECTRUM & HARMONIC ENERGY");
            const ImVec2 s0 = ImGui::GetCursorScreenPos();
            const ImVec2 s1(s0.x + availW, s0.y + 150.0f);
            dl->AddRectFilled(s0, s1, IM_COL32(10, 12, 22, 255), 6.0f);
            dl->AddRect(s0, s1, IM_COL32(0, 212, 255, 140), 6.0f);
            if (!slSpectrumDb_.empty()) {
                const size_t nBins = std::min<size_t>(64, slSpectrumDb_.size());
                const float bw = availW / static_cast<float>(nBins);
                for (size_t b = 0; b < nBins; ++b) {
                    const size_t idx = b * slSpectrumDb_.size() / nBins;
                    const float norm = std::clamp((slSpectrumDb_[idx] + 64.0f) / 64.0f, 0.0f, 1.0f);
                    const float bh = norm * 136.0f;
                    const ImU32 col = IM_COL32(157 + static_cast<int>(norm * 98), 46, 220, 235);
                    dl->AddRectFilled(ImVec2(s0.x + b * bw + 1.0f, s1.y - 4.0f - bh),
                                      ImVec2(s0.x + (b + 1) * bw - 1.0f, s1.y - 4.0f), col, 2.0f);
                }
            }
            ImGui::Dummy(ImVec2(availW, 156.0f));

            ImGui::TextColored(ImVec4(0.68f, 0.35f, 1.0f, 1.0f), "MODULATION STEP SEQUENCER PREVIEW");
            for (int i = 0; i < 16; ++i) {
                if (i > 0) ImGui::SameLine(0.0f, 4.0f);
                char sid[16];
                std::snprintf(sid, sizeof(sid), "##sl_st_%d", i);
                if (ImGui::VSliderFloat(sid, ImVec2((availW - 60.0f) / 16.0f, 80.0f), &slPatch_.stepSeq[static_cast<size_t>(i)], 0.0f, 1.0f, "")) {
                    commitPatch(false);
                }
            }
            ImGui::EndTabItem();
        }

        // --------------------------------------------------------------------
        // TAB 2: ULTIMATE MODULAR PATCH EDITOR (22 MODULE TYPES, DRAG & WIRE)
        // --------------------------------------------------------------------
        if (ImGui::BeginTabItem("Modular Patch Editor")) {
            // Top bar for Modular Graph
            ImGui::SetNextItemWidth(150.0f);
            if (ImGui::BeginCombo("##SLAddMod", soundLabModuleName(static_cast<SoundLabModuleType>(slAddModType_)))) {
                for (int t = 0; t < static_cast<int>(SoundLabModuleType::Count); ++t) {
                    if (ImGui::Selectable(soundLabModuleName(static_cast<SoundLabModuleType>(t)), t == slAddModType_)) slAddModType_ = t;
                }
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            if (ImGui::Button("+ Add Module") && slPatch_.modules.size() < kMaxSoundLabModules) {
                SoundLabModule nm;
                nm.id = slPatch_.nextModuleId();
                nm.type = static_cast<SoundLabModuleType>(slAddModType_);
                nm.name = soundLabModuleName(nm.type);
                nm.posX = 120.0f + static_cast<float>((slPatch_.modules.size() % 5) * 140);
                nm.posY = 60.0f + static_cast<float>((slPatch_.modules.size() / 5) * 110);
                slPatch_.modules.push_back(nm);
                slSelectedModId_ = nm.id;
                commitPatch(true);
            }
            ImGui::SameLine();
            if (ImGui::Button("Duplicate Selected") && slPatch_.modules.size() < kMaxSoundLabModules) {
                for (const auto& m : slPatch_.modules) {
                    if (m.id == slSelectedModId_ && m.type != SoundLabModuleType::Output) {
                        SoundLabModule dup = m;
                        dup.id = slPatch_.nextModuleId();
                        dup.name += " Copy";
                        dup.posX += 35.0f;
                        dup.posY += 35.0f;
                        slPatch_.modules.push_back(dup);
                        slSelectedModId_ = dup.id;
                        commitPatch(true);
                        break;
                    }
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Preset: Disco Bass")) slApplyAndAudition(generateSoundLabPatch("disco bass", 0, 101, slPatch_.durationSec), true);
            ImGui::SameLine();
            if (ImGui::Button("Preset: E-Guitar")) slApplyAndAudition(generateSoundLabPatch("futuristic electric guitar", 3, 202, slPatch_.durationSec), true);
            ImGui::SameLine();
            if (ImGui::Button("Preset: Modular Chaos")) slApplyAndAudition(generateSoundLabPatch("modular glitch", 7, 303, slPatch_.durationSec), true);

            // Split: Node Canvas (left) + Selected Module Inspector (right)
            const float inspW = 285.0f;
            ImGui::BeginChild("##SLCanvas", ImVec2(ImGui::GetContentRegionAvail().x - inspW - 8.0f, 0.0f), true, ImGuiWindowFlags_NoScrollbar);
            const ImVec2 origin = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();

            // Draw connections
            auto findModPos = [&](int id, ImVec2& outPos) -> bool {
                for (const auto& m : slPatch_.modules) {
                    if (m.id == id) { outPos = ImVec2(origin.x + m.posX, origin.y + m.posY); return true; }
                }
                return false;
            };
            for (const auto& c : slPatch_.connections) {
                ImVec2 a, b;
                if (findModPos(c.fromId, a) && findModPos(c.toId, b)) {
                    const ImVec2 pA(a.x + 132.0f, a.y + 34.0f);
                    const ImVec2 pB(b.x, b.y + 34.0f);
                    const ImU32 col = (c.modParamIdx < 0) ? IM_COL32(255, 46, 147, 220) : IM_COL32(0, 212, 255, 220);
                    dl->AddBezierCubic(pA, ImVec2(pA.x + 48.0f, pA.y), ImVec2(pB.x - 48.0f, pB.y), pB, col, 2.5f);
                }
            }

            // Draw draggable module nodes
            for (size_t i = 0; i < slPatch_.modules.size(); ++i) {
                auto& m = slPatch_.modules[i];
                ImGui::SetCursorScreenPos(ImVec2(origin.x + m.posX, origin.y + m.posY));
                ImGui::PushID(m.id);
                const bool sel = (m.id == slSelectedModId_);
                ImGui::PushStyleColor(ImGuiCol_ChildBg, sel ? ImVec4(0.26f, 0.10f, 0.34f, 0.96f) : ImVec4(0.12f, 0.11f, 0.18f, 0.94f));
                ImGui::BeginChild("##NodeBox", ImVec2(132.0f, 68.0f), true, ImGuiWindowFlags_NoScrollbar);
                ImGui::TextColored(soundLabModuleIsSource(m.type) ? ImVec4(0.0f, 0.88f, 1.0f, 1.0f) : ImVec4(1.0f, 0.35f, 0.72f, 1.0f),
                                   "%s", m.name.c_str());
                if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0)) {
                    const ImVec2 d = ImGui::GetIO().MouseDelta;
                    m.posX = std::clamp(m.posX + d.x, 4.0f, 900.0f);
                    m.posY = std::clamp(m.posY + d.y, 4.0f, 450.0f);
                }
                if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(0)) slSelectedModId_ = m.id;

                if (ImGui::SmallButton("In")) {
                    if (slWiringFromId_ > 0 && slWiringFromId_ != m.id && slPatch_.connections.size() < kMaxSoundLabConns) {
                        slPatch_.connections.push_back({slWiringFromId_, m.id, -1, 1.0f});
                        slWiringFromId_ = -1;
                        commitPatch(true);
                    }
                }
                ImGui::SameLine();
                const bool isWireSrc = (slWiringFromId_ == m.id);
                if (isWireSrc) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.2f, 0.6f, 1.0f));
                if (ImGui::SmallButton("Out")) slWiringFromId_ = isWireSrc ? -1 : m.id;
                if (isWireSrc) ImGui::PopStyleColor();
                ImGui::SameLine();
                if (ImGui::SmallButton(m.bypassed ? "Byp" : "On")) {
                    m.bypassed = !m.bypassed;
                    commitPatch(true);
                }
                ImGui::EndChild();
                ImGui::PopStyleColor();
                ImGui::PopID();
            }
            ImGui::EndChild();
            ImGui::SameLine();

            // Module Inspector
            ImGui::BeginChild("##SLModInsp", ImVec2(0.0f, 0.0f), true);
            for (size_t i = 0; i < slPatch_.modules.size(); ++i) {
                auto& m = slPatch_.modules[i];
                if (m.id != slSelectedModId_) continue;
                ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.72f, 1.0f), "Module #%d: %s", m.id, soundLabModuleName(m.type));
                ImGui::Separator();
                const int pc = soundLabModuleParamCount(m.type);
                for (int p = 0; p < pc; ++p) {
                    if (ImGui::SliderFloat(soundLabModuleParamName(m.type, p), &m.params[static_cast<size_t>(p)], 0.0f, 1.0f, "%.2f")) {
                        commitPatch(false);
                    }
                    if (ImGui::IsItemDeactivatedAfterEdit()) commitPatch(true);
                }
                if (m.type != SoundLabModuleType::Output && ImGui::Button("Delete Module", ImVec2(-1.0f, 0.0f))) {
                    const int delId = m.id;
                    slPatch_.connections.erase(std::remove_if(slPatch_.connections.begin(), slPatch_.connections.end(),
                        [&](const SoundLabConn& c) { return c.fromId == delId || c.toId == delId; }), slPatch_.connections.end());
                    slPatch_.modules.erase(slPatch_.modules.begin() + static_cast<ptrdiff_t>(i));
                    slSelectedModId_ = slPatch_.modules.empty() ? 1 : slPatch_.modules[0].id;
                    commitPatch(true);
                    break;
                }
                ImGui::Separator();
                ImGui::TextDisabled("Connections:");
                for (size_t ci = 0; ci < slPatch_.connections.size(); ++ci) {
                    auto& c = slPatch_.connections[ci];
                    if (c.fromId != m.id && c.toId != m.id) continue;
                    char cl[48];
                    std::snprintf(cl, sizeof(cl), "%d -> %d (%.2f)##xc%zu", c.fromId, c.toId, c.depth, ci);
                    if (ImGui::SmallButton(cl)) {
                        slPatch_.connections.erase(slPatch_.connections.begin() + static_cast<ptrdiff_t>(ci));
                        commitPatch(true);
                        break;
                    }
                }
                break;
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        // --------------------------------------------------------------------
        // TAB 3: DEEP MODULATION MATRIX & MACROS
        // --------------------------------------------------------------------
        if (ImGui::BeginTabItem("Modulation Matrix")) {
            ImGui::TextColored(ImVec4(0.0f, 0.88f, 1.0f, 1.0f), "MACROS & LFO RATES");
            for (int m = 0; m < 4; ++m) {
                if (m > 0) ImGui::SameLine();
                ImGui::SetNextItemWidth(130.0f);
                char ml[24];
                std::snprintf(ml, sizeof(ml), "Macro %d", m + 1);
                if (ImGui::SliderFloat(ml, &slPatch_.macros[static_cast<size_t>(m)], 0.0f, 1.0f, "%.2f")) commitPatch(false);
            }
            static constexpr const char* kLfoWaves[7] = {"Sine", "Tri", "SawUp", "SawDn", "Square", "S&H", "Chaos"};
            ImGui::SetNextItemWidth(155.0f);
            if (ImGui::SliderFloat("LFO 1 Rate", &slPatch_.lfo1RateHz, 0.05f, 30.0f, "%.2f Hz")) commitPatch(false);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(95.0f);
            if (ImGui::Combo("Wave##L1W", &slPatch_.lfo1Wave, kLfoWaves, 7)) commitPatch(true);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(155.0f);
            if (ImGui::SliderFloat("LFO 2 Rate", &slPatch_.lfo2RateHz, 0.05f, 30.0f, "%.2f Hz")) commitPatch(false);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(95.0f);
            if (ImGui::Combo("Wave##L2W", &slPatch_.lfo2Wave, kLfoWaves, 7)) commitPatch(true);

            ImGui::SetNextItemWidth(135.0f);
            if (ImGui::SliderFloat("Pitch Env", &slPatch_.pitchEnvSemis, -48.0f, 48.0f, "%+.1f st")) commitPatch(false);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(120.0f);
            if (ImGui::SliderFloat("Env Decay", &slPatch_.pitchEnvDecaySec, 0.01f, 3.0f, "%.2fs")) commitPatch(false);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(125.0f);
            if (ImGui::SliderFloat("LFO Pitch", &slPatch_.lfoPitchSemis, -24.0f, 24.0f, "%+.1f st")) commitPatch(false);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(115.0f);
            if (ImGui::SliderFloat("Glide", &slPatch_.glideMs, 0.0f, 300.0f, "%.0f ms")) commitPatch(false);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(105.0f);
            if (ImGui::SliderFloat("Step/Beat", &slPatch_.subStepRate, 0.0f, 8.0f, "%.0f")) commitPatch(false);
            ImGui::SameLine();
            if (ImGui::Checkbox("Layers->FX", &slPatch_.routeLayersThroughFx)) commitPatch(true);

            ImGui::TextColored(ImVec4(1.0f, 0.40f, 0.72f, 1.0f), "16-STEP PITCH OFFSET (st) & RHYTHMIC GATE");
            const float seqAvailW = std::max(320.0f, ImGui::GetContentRegionAvail().x);
            const float colW = (seqAvailW - 70.0f) / 16.0f;
            for (int i = 0; i < 16; ++i) {
                if (i > 0) ImGui::SameLine(0.0f, 3.0f);
                char pid[16];
                std::snprintf(pid, sizeof(pid), "##sl_p%d", i);
                if (ImGui::VSliderInt(pid, ImVec2(colW, 48.0f), &slPatch_.pitchSeq[static_cast<size_t>(i)], -12, 19, "%d")) commitPatch(false);
            }
            for (int i = 0; i < 16; ++i) {
                if (i > 0) ImGui::SameLine(0.0f, 3.0f);
                char gid[16];
                std::snprintf(gid, sizeof(gid), "##sl_g%d", i);
                if (ImGui::VSliderFloat(gid, ImVec2(colW, 34.0f), &slPatch_.gateSeq[static_cast<size_t>(i)], 0.0f, 1.0f, "")) commitPatch(false);
            }

            ImGui::Separator();
            if (ImGui::Button("+ Add Mod Route") && slPatch_.modRoutes.size() < kMaxSoundLabModRoutes && !slPatch_.modules.empty()) {
                slPatch_.modRoutes.push_back({SoundLabModSource::LFO1, slPatch_.modules[0].id, 0, 0.35f, 0, true});
                commitPatch(true);
            }

            for (size_t i = 0; i < slPatch_.modRoutes.size(); ++i) {
                auto& r = slPatch_.modRoutes[i];
                ImGui::PushID(static_cast<int>(i));
                ImGui::SetNextItemWidth(115.0f);
                int srcI = static_cast<int>(r.source);
                if (ImGui::BeginCombo("##Src", soundLabModSourceName(r.source))) {
                    for (int s = 0; s < static_cast<int>(SoundLabModSource::Count); ++s) {
                        if (ImGui::Selectable(soundLabModSourceName(static_cast<SoundLabModSource>(s)), s == srcI)) {
                            r.source = static_cast<SoundLabModSource>(s);
                            commitPatch(true);
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(140.0f);
                if (ImGui::BeginCombo("##TgtMod", ("Mod #" + std::to_string(r.targetModuleId)).c_str())) {
                    for (const auto& m : slPatch_.modules) {
                        if (ImGui::Selectable((std::to_string(m.id) + ": " + m.name).c_str(), m.id == r.targetModuleId)) {
                            r.targetModuleId = m.id;
                            commitPatch(true);
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(95.0f);
                if (ImGui::SliderInt("Param##mrp", &r.targetParamIdx, 0, 5)) commitPatch(false);
                ImGui::SameLine();
                ImGui::SetNextItemWidth(140.0f);
                if (ImGui::SliderFloat("Depth##mrd", &r.depth, -1.0f, 1.0f, "%+.2f")) commitPatch(false);
                ImGui::SameLine();
                static constexpr const char* kCurves[3] = {"Linear", "Exp", "S-Curve"};
                ImGui::SetNextItemWidth(90.0f);
                if (ImGui::Combo("##Curve", &r.curve, kCurves, 3)) commitPatch(true);
                ImGui::SameLine();
                if (ImGui::Button("X")) {
                    slPatch_.modRoutes.erase(slPatch_.modRoutes.begin() + static_cast<ptrdiff_t>(i));
                    commitPatch(true);
                    ImGui::PopID();
                    break;
                }
                ImGui::PopID();
            }
            ImGui::EndTabItem();
        }

        // --------------------------------------------------------------------
        // TAB 4: ADLIB / OPL EDITOR + SAMPLE / GRANULAR SYNTHESIS
        // --------------------------------------------------------------------
        if (ImGui::BeginTabItem("ADLIB OPL + Sample / Granular")) {
            ImGui::Columns(2, "##SL_AdlSmp", true);

            ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.25f, 1.0f), "ADLIB / OPL2/OPL3 OPERATOR EDITOR");
            if (ImGui::Checkbox("Enable ADLIB FM Layer", &slPatch_.adlib.enabled)) {
                commitPatch(true);
                if (slPatch_.adlib.enabled && !audio_.isSoundLabPlaying()) audio_.soundLabPlay(slPatch_.baseMidi);
            }
            if (ImGui::SliderFloat("ADLIB Mix", &slPatch_.adlib.mix, 0.0f, 1.0f, "%.2f")) commitPatch(false);
            if (ImGui::Combo("Algorithm", &slPatch_.adlib.algorithm, "FM (Mod->Car)\0Additive (Mod+Car)\0")) commitPatch(true);
            if (ImGui::SliderInt("Feedback", &slPatch_.adlib.feedback, 0, 7)) commitPatch(false);
            if (ImGui::SliderInt("Mod Mult", &slPatch_.adlib.modMult, 0, 15)) commitPatch(false);
            if (ImGui::SliderInt("Car Mult", &slPatch_.adlib.carMult, 0, 15)) commitPatch(false);
            if (ImGui::SliderInt("Mod Index (Atten)", &slPatch_.adlib.modLevel, 0, 63)) commitPatch(false);
            if (ImGui::SliderInt("Car Level (Atten)", &slPatch_.adlib.carLevel, 0, 63)) commitPatch(false);
            if (ImGui::SliderInt("Mod Wave", &slPatch_.adlib.modWave, 0, 7)) commitPatch(false);
            if (ImGui::SliderInt("Car Wave", &slPatch_.adlib.carWave, 0, 7)) commitPatch(false);
            if (ImGui::SliderInt("Mod Attack", &slPatch_.adlib.modAtk, 0, 15)) commitPatch(false);
            if (ImGui::SliderInt("Mod Decay", &slPatch_.adlib.modDec, 0, 15)) commitPatch(false);
            if (ImGui::SliderInt("Car Attack", &slPatch_.adlib.carAtk, 0, 15)) commitPatch(false);
            if (ImGui::SliderInt("Car Sustain", &slPatch_.adlib.carSus, 0, 15)) commitPatch(false);
            if (ImGui::SliderInt("Car Release", &slPatch_.adlib.carRel, 0, 15)) commitPatch(false);

            ImGui::NextColumn();
            ImGui::TextColored(ImVec4(0.0f, 0.88f, 1.0f, 1.0f), "SAMPLE & GRANULAR TRANSFORM");
            if (ImGui::Checkbox("Enable Direct Sample Layer", &slPatch_.sample.enabled)) {
                commitPatch(true);
                if (slPatch_.sample.enabled && !audio_.isSoundLabPlaying()) audio_.soundLabPlay(slPatch_.baseMidi);
            }
            if (ImGui::Checkbox("Enable Granular Clouds", &slPatch_.sample.granularEnabled)) {
                commitPatch(true);
                if (slPatch_.sample.granularEnabled && !audio_.isSoundLabPlaying()) audio_.soundLabPlay(slPatch_.baseMidi);
            }
            if (ImGui::Button("Import .WAV Sample...")) {
                requestOpenFile(
                    "Import Sample into Sound Lab",
                    {{"Audio (*.wav;*.mp3)", "*.wav;*.mp3"}, {"All Files (*.*)", "*.*"}},
                    ProjectManager::getExeWavDir(),
                    [this](const std::string& filePath) {
                        auto sb = std::make_shared<SamplerBuffer>();
                        std::string err;
                        if (loadWavForSampler(filePath, *sb, &err)) {
                            slPatch_.sampleBuf = sb;
                            slPatch_.sample.wavPath = filePath;
                            slPatch_.sample.enabled = true;
                            slPatch_.validate();
                            slUndo_.push(slPatch_);
                            saveSoundLabAutosave(slPatch_);
                            slPreviewDirty_ = true;
                            slLastInstDirty_ = true;
                            audio_.setSoundLabPatch(slPatch_);
                            setStatus("Imported Sound Lab sample: " + sb->fileName);
                        } else {
                            setStatus(err, true);
                        }
                    }
                );
            }
            if (slPatch_.sampleBuf) {
                ImGui::SameLine();
                ImGui::TextDisabled("%s (%zu smp)", slPatch_.sampleBuf->fileName.c_str(), slPatch_.sampleBuf->monoSamples.size());
            }
            if (ImGui::SliderFloat("Sample Mix", &slPatch_.sample.mix, 0.0f, 1.0f, "%.2f")) commitPatch(false);
            if (ImGui::SliderFloat("Pitch Shift", &slPatch_.sample.pitchShiftSemis, -24.0f, 24.0f, "%+.1f st")) commitPatch(false);
            if (ImGui::SliderFloat("Time Stretch", &slPatch_.sample.timeStretch, 0.25f, 4.0f, "%.2fx")) commitPatch(false);
            if (ImGui::Checkbox("Reverse Playback", &slPatch_.sample.reverse)) commitPatch(true);
            if (ImGui::SliderFloat("Loop Start", &slPatch_.sample.loopStart01, 0.0f, 0.95f, "%.2f")) commitPatch(false);
            if (ImGui::SliderFloat("Loop End", &slPatch_.sample.loopEnd01, 0.05f, 1.0f, "%.2f")) commitPatch(false);
            if (ImGui::SliderFloat("Grain Size", &slPatch_.sample.grainSizeMs, 10.0f, 300.0f, "%.0f ms")) commitPatch(false);
            if (ImGui::SliderFloat("Grain Density", &slPatch_.sample.grainDensity, 0.1f, 1.0f, "%.2f")) commitPatch(false);

            ImGui::Separator();
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.72f, 1.0f), "SAM SPEECH & ROBOT VOICE LAYERS");
            if (ImGui::Checkbox("Enable SAM Speech Layer", &slPatch_.sam.enabled)) commitPatch(true);
            if (slPatch_.sam.enabled) {
                char samTxt[128]{};
                std::snprintf(samTxt, sizeof(samTxt), "%s", slPatch_.sam.text.c_str());
                if (ImGui::InputText("SAM Phrase##SLSam", samTxt, sizeof(samTxt))) {
                    slPatch_.sam.text = samTxt;
                    commitPatch(false);
                }
                if (ImGui::SliderFloat("SAM Mix", &slPatch_.sam.mix, 0.0f, 1.0f, "%.2f")) commitPatch(false);
            }
            if (ImGui::Checkbox("Enable Robot Voice Layer", &slPatch_.robot.enabled)) commitPatch(true);
            if (slPatch_.robot.enabled) {
                if (ImGui::SliderInt("Robot Mode", &slPatch_.robot.preset, 0, kRobotPresetCount - 1)) commitPatch(false);
                if (ImGui::SliderFloat("Robot Mix", &slPatch_.robot.mix, 0.0f, 1.0f, "%.2f")) commitPatch(false);
            }

            ImGui::Columns(1);
            ImGui::EndTabItem();
        }

        // --------------------------------------------------------------------
        // TAB 5: PRESETS & TRACKER INTEGRATION
        // --------------------------------------------------------------------
        if (ImGui::BeginTabItem("Presets & Tracker Export")) {
            ImGui::Columns(2, "##SL_PreTrk", true);

            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.72f, 1.0f), "PRESET MANAGER (soundlab_presets/)");
            ImGui::InputText("Preset Name", slNameBuf_, sizeof(slNameBuf_));
            if (ImGui::Button("SAVE PRESET")) {
                slPatch_.name = slNameBuf_;
                std::string err;
                if (saveSoundLabPreset(slPatch_, &err)) {
                    slPresets_ = loadAllSoundLabPresets();
                    setStatus("Saved Sound Lab preset: " + slPatch_.name);
                } else {
                    setStatus(err, true);
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("SAVE AS NEW")) {
                slPatch_.name = std::string(slNameBuf_) + " New";
                std::snprintf(slNameBuf_, sizeof(slNameBuf_), "%s", slPatch_.name.c_str());
                saveSoundLabPreset(slPatch_, nullptr);
                slPresets_ = loadAllSoundLabPresets();
            }
            ImGui::SameLine();
            if (ImGui::Button(slPatch_.favorite ? "Favorited *" : "Favorite")) {
                slPatch_.favorite = !slPatch_.favorite;
                saveSoundLabPreset(slPatch_, nullptr);
                slPresets_ = loadAllSoundLabPresets();
            }

            ImGui::BeginChild("##SLPresetList", ImVec2(-1.0f, 260.0f), true);
            for (size_t i = 0; i < slPresets_.size(); ++i) {
                const auto& pr = slPresets_[i];
                char lbl[128];
                std::snprintf(lbl, sizeof(lbl), "%s[%s] %s##slp%zu", pr.favorite ? "* " : "", pr.category.c_str(), pr.name.c_str(), i);
                if (ImGui::Selectable(lbl, pr.name == slPatch_.name)) {
                    slApplyAndAudition(pr, true);
                }
            }
            ImGui::EndChild();
            if (ImGui::Button("Delete Selected Preset") && !slPatch_.id.empty()) {
                deleteSoundLabPresetFile(slPatch_.id);
                slPresets_ = loadAllSoundLabPresets();
            }

            ImGui::NextColumn();
            ImGui::TextColored(ImVec4(0.0f, 0.88f, 1.0f, 1.0f), "TRACKER & AUDIO EXPORT");
            ImGui::SliderInt("Tracker Slot (01..32)", &slTrackerSlot_, 1, kMaxTrackerInstruments);

            auto sendPatchToTrackerSlot = [&](const SoundLabPatch& src, int slot, const std::string& label) {
                const int sr = std::max(8000, audio_.sampleRate());
                SoundLabPatch oneShot = src;
                oneShot.durationSec = std::clamp(src.durationSec, 0.2f, 10.0f);
                std::vector<float> st;
                SoundLabEngine::renderOffline(oneShot, sr, st);
                const size_t frames = st.size() / 2u;
                auto sb = std::make_shared<SamplerBuffer>();
                sb->sampleRate = sr;
                sb->rootMidi = oneShot.baseMidi;
                sb->nativeBits = 16;
                sb->fileName = label;
                sb->monoSamples.resize(frames);
                sb->rightSamples.resize(frames);
                for (size_t k = 0; k < frames; ++k) {
                    sb->monoSamples[k] = st[k * 2u];
                    sb->rightSamples[k] = st[k * 2u + 1u];
                }
                auto& ti = trackerSong_.instruments[static_cast<size_t>(std::clamp(slot, 1, kMaxTrackerInstruments))];
                ti.name = label;
                ti.engine = SynthEngineMode::LoFiSampler;
                ti.sampleBuf = sb;
                ti.sampleRootMidi = oneShot.baseMidi;
                ti.sampleBits = 16;
                ti.fineTuneSemis = 0.0f;
                ti.defaultVolume = 1.0f;
                ti.attackSec = 0.001f;
                ti.decaySec = 0.01f;
                ti.sustainLvl = 1.0f;
                ti.releaseSec = 0.025f;
                audio_.setTrackerSong(trackerSong_);
            };

            if (ImGui::Button("Send Sound to Tracker Slot", ImVec2(-1.0f, 30.0f))) {
                sendPatchToTrackerSlot(slPatch_, slTrackerSlot_, slPatch_.name);
                showTracker_ = true;
                setStatus("Sent '" + slPatch_.name + "' to Tracker Slot " + std::to_string(slTrackerSlot_));
            }
            if (ImGui::Button("Insert Sound into Tracker Cursor", ImVec2(-1.0f, 30.0f))) {
                sendPatchToTrackerSlot(slPatch_, slTrackerSlot_, slPatch_.name);
                if (!trackerSong_.orderList.empty() && !trackerSong_.patterns.empty()) {
                    const int pIdx = std::clamp(trackerSong_.orderList[static_cast<size_t>(trackerOrderCursor_)], 0, static_cast<int>(trackerSong_.patterns.size()) - 1);
                    auto& cell = trackerSong_.patterns[static_cast<size_t>(pIdx)].at(trackerRowCursor_, trackerChanCursor_);
                    cell.note = midiToTrackerNote(slPatch_.baseMidi);
                    cell.inst = static_cast<uint8_t>(slTrackerSlot_);
                    audio_.setTrackerSong(trackerSong_);
                }
                showTracker_ = true;
            }
            if (ImGui::Button("Generate Complete Drum Kit (Slots 9-12)", ImVec2(-1.0f, 30.0f))) {
                sendPatchToTrackerSlot(generateSoundLabPatch("kick", 4, nextSoundLabEntropySeed(), 0.45f), 9, "SL Kick");
                sendPatchToTrackerSlot(generateSoundLabPatch("snare", 4, nextSoundLabEntropySeed(), 0.35f), 10, "SL Snare");
                sendPatchToTrackerSlot(generateSoundLabPatch("hat", 4, nextSoundLabEntropySeed(), 0.20f), 11, "SL HiHat");
                sendPatchToTrackerSlot(generateSoundLabPatch("percussion", 4, nextSoundLabEntropySeed(), 0.35f), 12, "SL Perc");
                showTracker_ = true;
                setStatus("Generated 4-piece Sound Lab Drum Kit in Tracker Slots 9-12!");
            }
            ImGui::Separator();
            if (ImGui::Button("Export Sound Lab WAV", ImVec2(170.0f, 30.0f))) {
                const std::string wavDir = ProjectManager::getExeWavDir();
                std::error_code ec;
                std::filesystem::create_directories(wavDir, ec);
                requestSaveFile(
                    "Export Sound Lab WAV",
                    "soundlab_sound.wav",
                    {{"WAV Audio (*.wav)", "*.wav"}},
                    "wav",
                    wavDir,
                    [this](const std::string& fp) {
                        std::vector<float> buf;
                        SoundLabEngine::renderOffline(slPatch_, 48000, buf);
                        std::string err;
                        if (AudioExporter::writeWavFile(fp, buf, 48000, 2, WavBitDepth::PCM16, err)) {
                            setStatus("Exported Sound Lab WAV: " + fp);
                        } else {
                            setStatus("WAV export failed: " + err, true);
                        }
                    }
                );
            }
            ImGui::SameLine();
            if (ImGui::Button("Export Sound Lab MP3", ImVec2(-1.0f, 30.0f))) {
                requestSaveFile(
                    "Export Sound Lab MP3",
                    "soundlab_sound.mp3",
                    {{"MP3 Audio (*.mp3)", "*.mp3"}},
                    "mp3",
                    ProjectManager::getExeWavDir(),
                    [this](const std::string& fp) {
                        std::vector<float> buf;
                        SoundLabEngine::renderOffline(slPatch_, 44100, buf);
                        std::string err;
                        if (AudioExporter::writeMp3File(fp, buf, 44100, 2, 192, nullptr, err)) {
                            setStatus("Exported Sound Lab MP3: " + fp);
                        } else {
                            setStatus("MP3 export failed: " + err, true);
                        }
                    }
                );
            }

            ImGui::Columns(1);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
    ImGui::PopStyleColor(10);
}

} // namespace pw
