#include "UI.hpp"
#include "AdLibSynth.hpp"
#include "MidiPlayer.hpp"
#include "RobotVoiceSynth.hpp"

#include "imgui.h"

#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace pw {

namespace {

bool icontains(const std::string& haystack, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    std::string h = haystack;
    std::string n = needle;
    std::transform(h.begin(), h.end(), h.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return h.find(n) != std::string::npos;
}

void copyStr(char* dst, size_t cap, const std::string& src) {
    std::snprintf(dst, cap, "%s", src.c_str());
}

} // namespace

StudioUI::StudioUI(AudioEngine& audio, PresetManager& presets, AppSettings& settings)
    : audio_(audio), presets_(presets), settings_(settings) {}

void StudioUI::applyStudioTheme() {
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = 6.0f;
    st.ChildRounding = 6.0f;
    st.FrameRounding = 4.0f;
    st.PopupRounding = 6.0f;
    st.ScrollbarRounding = 6.0f;
    st.GrabRounding = 4.0f;
    st.TabRounding = 4.0f;
    st.WindowPadding = ImVec2(8.0f, 8.0f);
    st.FramePadding = ImVec2(7.0f, 4.0f);
    st.ItemSpacing = ImVec2(7.0f, 5.0f);
    st.ScrollbarSize = 11.0f;
    st.GrabMinSize = 10.0f;
    st.WindowBorderSize = 1.0f;
    st.FrameBorderSize = 1.0f;

    ImVec4* c = st.Colors;
    c[ImGuiCol_Text]                 = ImVec4(0.92f, 0.95f, 1.00f, 1.00f);
    c[ImGuiCol_TextDisabled]         = ImVec4(0.50f, 0.56f, 0.68f, 1.00f);
    c[ImGuiCol_WindowBg]             = ImVec4(0.07f, 0.08f, 0.11f, 1.00f);
    c[ImGuiCol_ChildBg]              = ImVec4(0.09f, 0.11f, 0.15f, 1.00f);
    c[ImGuiCol_PopupBg]              = ImVec4(0.10f, 0.12f, 0.17f, 0.98f);
    c[ImGuiCol_Border]               = ImVec4(0.18f, 0.22f, 0.31f, 1.00f);
    c[ImGuiCol_FrameBg]              = ImVec4(0.12f, 0.15f, 0.21f, 1.00f);
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.17f, 0.21f, 0.30f, 1.00f);
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.20f, 0.27f, 0.38f, 1.00f);
    c[ImGuiCol_TitleBg]              = ImVec4(0.08f, 0.10f, 0.14f, 1.00f);
    c[ImGuiCol_TitleBgActive]        = ImVec4(0.10f, 0.13f, 0.19f, 1.00f);
    c[ImGuiCol_SliderGrab]           = ImVec4(0.00f, 0.85f, 0.98f, 1.00f);
    c[ImGuiCol_SliderGrabActive]     = ImVec4(1.00f, 0.24f, 0.56f, 1.00f);
    c[ImGuiCol_CheckMark]            = ImVec4(0.00f, 0.90f, 1.00f, 1.00f);
    c[ImGuiCol_Button]               = ImVec4(0.15f, 0.19f, 0.27f, 1.00f);
    c[ImGuiCol_ButtonHovered]        = ImVec4(0.00f, 0.62f, 0.78f, 0.85f);
    c[ImGuiCol_ButtonActive]         = ImVec4(0.00f, 0.85f, 0.98f, 1.00f);
    c[ImGuiCol_Header]               = ImVec4(0.14f, 0.19f, 0.28f, 1.00f);
    c[ImGuiCol_HeaderHovered]        = ImVec4(0.00f, 0.58f, 0.74f, 0.75f);
    c[ImGuiCol_HeaderActive]         = ImVec4(0.00f, 0.78f, 0.92f, 0.95f);
    c[ImGuiCol_Tab]                  = ImVec4(0.11f, 0.14f, 0.20f, 1.00f);
    c[ImGuiCol_TabHovered]           = ImVec4(0.00f, 0.65f, 0.80f, 0.85f);
    c[ImGuiCol_TabActive]            = ImVec4(0.00f, 0.72f, 0.88f, 1.00f);
    c[ImGuiCol_PlotHistogram]        = ImVec4(0.00f, 0.85f, 0.98f, 1.00f);
    c[ImGuiCol_Separator]            = ImVec4(0.19f, 0.24f, 0.34f, 1.00f);
}

void StudioUI::initialize() {
    project_.exportSettings.outputDir = settings_.lastExportDir;
    copyStr(exportDirBuf_, sizeof(exportDirBuf_), project_.exportSettings.outputDir);
    copyStr(exportNameBuf_, sizeof(exportNameBuf_), project_.exportSettings.filename);
    copyStr(projectNameBuf_, sizeof(projectNameBuf_), project_.name);

    pendingAudioDeviceIdx_ = audio_.currentDeviceIndex();
    pendingAudioSampleRate_ = audio_.sampleRate();

    // Load default preset ("Classic 8-Bit Coin") on startup for immediate playability
    if (const Preset* coin = presets_.findById("arc_coin")) {
        project_.params = coin->params;
        project_.activePresetName = coin->name;
        activePresetId_ = coin->id;
    }

    undoStack_.reset(project_.params);
    audio_.updateParams(project_.params);
    regeneratePreviewBuffer();
    beforeSnapshotStereo_ = previewStereo_;

    if (!audio_.isDeviceReady() && !audio_.lastError().empty()) {
        setStatus(audio_.lastError(), true);
    }
}

void StudioUI::markWaveformDirty(bool pushUndo) {
    waveformDirty_ = true;
    applyParamsToAudio(pushUndo);
}

void StudioUI::applyParamsToAudio(bool pushUndo) {
    project_.params.clampAll();
    audio_.updateParams(project_.params);
    if (pushUndo) {
        undoStack_.push(project_.params);
    }
}

void StudioUI::regeneratePreviewBuffer() {
    // Render preview at adaptive rate so even 60s sounds update smoothly in UI
    const double dur = static_cast<double>(project_.params.get(ParamId::SoundDuration));
    const double previewSr = (dur > 10.0) ? 16000.0 : ((dur > 3.0) ? 24000.0 : 44100.0);
    SynthVoice::renderOffline(project_.params, previewSr, 2, previewStereo_);
    metrics_ = WaveformRenderer::analyzeStereoBuffer(previewStereo_, previewSr);

    const size_t frames = previewStereo_.size() / 2;
    std::vector<float> mono(frames);
    for (size_t i = 0; i < frames; ++i) {
        mono[i] = 0.5f * (previewStereo_[i * 2] + previewStereo_[i * 2 + 1]);
    }
    WaveformRenderer::computeMagnitudeSpectrum(mono.data(), mono.size(), previewSr, spectrumDb_, metrics_.dominantFreqHz);
    waveformDirty_ = false;
}

void StudioUI::setStatus(const std::string& msg, bool isError) {
    statusMsg_ = msg;
    statusIsError_ = isError;
}

void StudioUI::handleKeyboardShortcuts() {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput) return;

    if (ImGui::IsKeyPressed(ImGuiKey_Space)) {
        if (audio_.isPlaying() && !audio_.isPaused()) audio_.stop();
        else audio_.restart();
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z)) {
        if (undoStack_.undo(project_.params)) {
            markWaveformDirty(false);
            setStatus("Undo applied.");
        }
    }
    if (io.KeyCtrl && (ImGui::IsKeyPressed(ImGuiKey_Y) || (io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z)))) {
        if (undoStack_.redo(project_.params)) {
            markWaveformDirty(false);
            setStatus("Redo applied.");
        }
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) {
        openProjectSavePopup_ = true;
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O)) {
        openProjectLoadPopup_ = true;
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_E)) {
        openExportPopup_ = true;
    }

    // Ergonomic Piano QWERTY Layout (Home Row A..' = White Keys, Top Row W..]= Black Keys)
    if (!io.KeyCtrl && !io.KeyAlt) {
        if (ImGui::IsKeyPressed(ImGuiKey_Z) || ImGui::IsKeyPressed(ImGuiKey_Minus)) {
            pianoBaseOctave_ = std::max(1, pianoBaseOctave_ - 1);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_X) || ImGui::IsKeyPressed(ImGuiKey_Equal)) {
            pianoBaseOctave_ = std::min(6, pianoBaseOctave_ + 1);
        }

        struct KeyMapEntry { ImGuiKey key; int semitoneOffset; };
        static constexpr KeyMapEntry kPianoKeys[] = {
            // Home row: White keys (C .. F+1)
            {ImGuiKey_A, 0},  {ImGuiKey_S, 2},  {ImGuiKey_D, 4},  {ImGuiKey_F, 5},
            {ImGuiKey_G, 7},  {ImGuiKey_H, 9},  {ImGuiKey_J, 11}, {ImGuiKey_K, 12},
            {ImGuiKey_L, 14}, {ImGuiKey_Semicolon, 16}, {ImGuiKey_Apostrophe, 17},
            // Top row: Black keys in real piano positions (C#, D#, F#, G#, A#, C#+1, D#+1, F#+1)
            {ImGuiKey_W, 1},  {ImGuiKey_E, 3},
            {ImGuiKey_T, 6},  {ImGuiKey_Y, 8},  {ImGuiKey_U, 10},
            {ImGuiKey_O, 13}, {ImGuiKey_P, 15},
            {ImGuiKey_RightBracket, 18}
        };

        const int baseMidi = (pianoBaseOctave_ + 1) * 12;
        if (baseMidi != prevPianoKeyBaseMidi_) {
            for (size_t i = 0; i < 19; ++i) {
                if (prevPianoKeyDown_[i]) {
                    audio_.setLearnKeyState(prevPianoKeyBaseMidi_ + kPianoKeys[i].semitoneOffset, false);
                    prevPianoKeyDown_[i] = false;
                }
            }
            prevPianoKeyBaseMidi_ = baseMidi;
        }

        const bool inLearnMode = audio_.isMidiPlaying() && (audio_.midiMode() == MidiPlayMode::LearnWait);
        for (size_t i = 0; i < 19; ++i) {
            const auto& entry = kPianoKeys[i];
            const int midi = baseMidi + entry.semitoneOffset;
            const bool isDown = ImGui::IsKeyDown(entry.key);
            if (isDown && !prevPianoKeyDown_[i]) {
                if (inLearnMode) {
                    audio_.setLearnKeyState(midi, true);
                } else {
                    playPianoNote(midi);
                }
            } else if (!isDown && prevPianoKeyDown_[i]) {
                audio_.setLearnKeyState(midi, false);
            }
            prevPianoKeyDown_[i] = isDown;
        }
    }
}

void StudioUI::renderFrame(int windowWidth, int windowHeight) {
    handleKeyboardShortcuts();

    // Poll finished background export job
    if (exporter_.hasFinishedResult()) {
        lastExportResult_ = exporter_.consumeResult();
        hasLastExportResult_ = true;
        if (lastExportResult_.success) {
            char buf[256];
            std::snprintf(buf, sizeof(buf), "Exported & verified: %s (%.2fs, %.1f KB)",
                          lastExportResult_.outputPath.c_str(),
                          lastExportResult_.verifiedDurationSec,
                          static_cast<double>(lastExportResult_.fileSizeBytes) / 1024.0);
            setStatus(buf, false);
        } else {
            setStatus("Export failed: " + lastExportResult_.errorMessage, true);
        }
    }

    if (waveformDirty_) {
        regeneratePreviewBuffer();
    }

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(static_cast<float>(windowWidth), static_cast<float>(windowHeight)));
    constexpr ImGuiWindowFlags kRootFlags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    ImGui::Begin("##PixelWaveRoot", nullptr, kRootFlags);

    const float totalW = ImGui::GetContentRegionAvail().x;
    const float totalH = ImGui::GetContentRegionAvail().y;
    const float topH = 42.0f;
    const float pianoH = showPiano_ ? 172.0f : 0.0f;
    const float bottomH = 82.0f;
    const float midH = std::max(180.0f, totalH - topH - pianoH - bottomH - (showPiano_ ? 18.0f : 12.0f));

    // A. TOP TOOLBAR
    ImGui::BeginChild("##TopToolbar", ImVec2(totalW, topH), true, ImGuiWindowFlags_NoScrollbar);
    drawTopToolbar(totalW);
    ImGui::EndChild();

    // B/C/D. MAIN 3-COLUMN WORKSPACE
    const float leftW = std::clamp(totalW * 0.22f, 250.0f, 320.0f);
    const float rightW = std::clamp(totalW * 0.33f, 340.0f, 470.0f);
    const float centerW = std::max(280.0f, totalW - leftW - rightW - 14.0f);

    ImGui::BeginChild("##LeftPanel", ImVec2(leftW, midH), true);
    drawLeftPanel();
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##CenterPanel", ImVec2(centerW, midH), true);
    drawCenterPanel();
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##RightPanel", ImVec2(rightW, midH), true);
    drawRightPanel();
    ImGui::EndChild();

    // D2. INTERACTIVE PIANO KEYBOARD
    if (showPiano_) {
        ImGui::BeginChild("##PianoPanel", ImVec2(totalW, pianoH), true, ImGuiWindowFlags_NoScrollbar);
        drawPianoPanel(totalW);
        ImGui::EndChild();
    }

    // E. BOTTOM TIMELINE & EXPORT BAR
    ImGui::BeginChild("##BottomPanel", ImVec2(totalW, bottomH), true, ImGuiWindowFlags_NoScrollbar);
    drawBottomPanel(totalW);
    ImGui::EndChild();

    // Modals
    drawExportModal();
    drawAudioSettingsModal();
    drawProjectModal();
    drawSavePresetModal();
    drawRenamePresetModal();

    ImGui::End();
}

void StudioUI::drawTopToolbar(float /*width*/) {
    ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "PIXELWAVE");
    ImGui::SameLine(0.0f, 2.0f);
    ImGui::TextColored(ImVec4(1.0f, 0.28f, 0.58f, 1.0f), "STUDIO");
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();

    if (ImGui::Button("New")) {
        beforeSnapshotStereo_ = previewStereo_;
        project_ = ProjectData{};
        project_.exportSettings.outputDir = settings_.lastExportDir;
        copyStr(projectNameBuf_, sizeof(projectNameBuf_), project_.name);
        activePresetId_.clear();
        undoStack_.reset(project_.params);
        markWaveformDirty(false);
        setStatus("Created new project with default parameters.");
    }
    ImGui::SameLine();
    if (ImGui::Button("Open")) openProjectLoadPopup_ = true;
    ImGui::SameLine();
    if (ImGui::Button("Save")) openProjectSavePopup_ = true;
    ImGui::SameLine();

    ImGui::BeginDisabled(!undoStack_.canUndo());
    if (ImGui::Button("Undo")) {
        if (undoStack_.undo(project_.params)) {
            markWaveformDirty(false);
            setStatus("Undo applied.");
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();

    ImGui::BeginDisabled(!undoStack_.canRedo());
    if (ImGui::Button("Redo")) {
        if (undoStack_.redo(project_.params)) {
            markWaveformDirty(false);
            setStatus("Redo applied.");
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();

    // Transport Controls
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.52f, 0.65f, 1.0f));
    if (ImGui::Button("Play")) audio_.play();
    ImGui::PopStyleColor();
    ImGui::SameLine();
    if (ImGui::Button(audio_.isPaused() ? "Resume" : "Pause")) audio_.pause();
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.62f, 0.16f, 0.34f, 1.0f));
    if (ImGui::Button("Stop")) audio_.stop();
    ImGui::PopStyleColor();
    ImGui::SameLine();
    if (ImGui::Button("Restart")) audio_.restart();
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.48f, 0.36f, 1.0f));
    if (ImGui::Button("Export WAV/MP3")) openExportPopup_ = true;
    ImGui::PopStyleColor();
    ImGui::SameLine();
    if (ImGui::Button("Audio Settings")) {
        audio_.refreshDevices();
        pendingAudioDeviceIdx_ = audio_.currentDeviceIndex();
        pendingAudioSampleRate_ = audio_.sampleRate();
        openAudioPopup_ = true;
    }

    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    if (ImGui::Checkbox("Simple Mode", &settings_.simpleMode)) {
        settings_.save();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Simple Mode shows essential beginner controls; uncheck for all 40 modulation sliders.");
    }
    ImGui::SameLine();
    ImGui::Checkbox("Piano", &showPiano_);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Show/hide interactive Piano Keyboard & 2-row PC keyboard synth.");
    }
}

void StudioUI::drawLeftPanel() {
    // 1. SYNTH ENGINE & WAVEFORM SELECTION
    ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "SYNTH ENGINE & WAVEFORMS");
    ImGui::Separator();

    int modeIdx = static_cast<int>(project_.params.synthMode);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo("##SynthEngine", synthEngineModeName(project_.params.synthMode))) {
        for (int i = 0; i < static_cast<int>(SynthEngineMode::Count); ++i) {
            const auto sm = static_cast<SynthEngineMode>(i);
            if (ImGui::Selectable(synthEngineModeName(sm), i == modeIdx)) {
                beforeSnapshotStereo_ = previewStereo_;
                project_.params.synthMode = sm;
                markWaveformDirty(true);
                if (audio_.isMidiPlaying()) audio_.midiSetUseSelectedInstrument(true);
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Switch between Chiptune/SFX, authentic Nuked OPL3 AdLib (YM3812), or Robot Formant Voice.");

    if (project_.params.synthMode == SynthEngineMode::AdLibOPL2) {
        const auto& curPatch = getAdLibPatch(project_.params.oplPatchIndex);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##AdLibPatch", curPatch.name)) {
            for (int i = 0; i < kAdLibPatchCount; ++i) {
                const auto& pt = getAdLibPatch(i);
                if (ImGui::Selectable(pt.name, i == project_.params.oplPatchIndex)) {
                    beforeSnapshotStereo_ = previewStereo_;
                    project_.params.oplPatchIndex = i;
                    project_.params.set(ParamId::Frequency, pt.defaultFreqHz);
                    markWaveformDirty(true);
                    if (audio_.isMidiPlaying()) audio_.midiSetUseSelectedInstrument(true);
                }
            }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Select from all 128 General MIDI AdLib OPL2 instruments + 5 AdLib percussion voices.");
        ImGui::TextDisabled("YM3812 2-Op FM | Mod:%02X Car:%02X FB:%02X", curPatch.modScale, curPatch.carScale, curPatch.feedConn);
    } else if (project_.params.synthMode == SynthEngineMode::RobotVoice) {
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##RobotMode", robotPresetName(project_.params.robotPresetType))) {
            for (int i = 0; i < kRobotPresetCount; ++i) {
                if (ImGui::Selectable(robotPresetName(i), i == project_.params.robotPresetType)) {
                    beforeSnapshotStereo_ = previewStereo_;
                    project_.params.robotPresetType = i;
                    markWaveformDirty(true);
                    if (audio_.isMidiPlaying()) audio_.midiSetUseSelectedInstrument(true);
                }
            }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Select Robot Voice phoneme, syllable phrase, or Dalek/Vocoder mode.");

        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##RobotFormant", &project_.params.robotFormantShift, -50.0f, 50.0f, "Formant Shift: %.0f%%")) {
            markWaveformDirty(false);
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);

        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##RobotBuzz", &project_.params.robotBuzz, 0.0f, 100.0f, "Glottal Buzz: %.0f%%")) {
            markWaveformDirty(false);
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);

        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##RobotRing", &project_.params.robotRingMod, 0.0f, 100.0f, "Dalek Ring Mod: %.0f%%")) {
            markWaveformDirty(false);
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);
    } else {
        int primIdx = static_cast<int>(project_.params.primaryWaveform);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo("##PrimaryWave", waveformName(project_.params.primaryWaveform))) {
        for (int i = 0; i < static_cast<int>(WaveformType::Count); ++i) {
            const auto wt = static_cast<WaveformType>(i);
            if (ImGui::Selectable(waveformName(wt), i == primIdx)) {
                beforeSnapshotStereo_ = previewStereo_;
                project_.params.primaryWaveform = wt;
                markWaveformDirty(true);
                if (audio_.isMidiPlaying()) audio_.midiSetUseSelectedInstrument(true);
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Primary Oscillator Waveform (10 supported waveforms).");

    int secIdx = static_cast<int>(project_.params.secondaryWaveform);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo("##SecondaryWave", (std::string("Blend/Osc2: ") + waveformName(project_.params.secondaryWaveform)).c_str())) {
        for (int i = 0; i < static_cast<int>(WaveformType::Count); ++i) {
            const auto wt = static_cast<WaveformType>(i);
            if (ImGui::Selectable(waveformName(wt), i == secIdx)) {
                beforeSnapshotStereo_ = previewStereo_;
                project_.params.secondaryWaveform = wt;
                markWaveformDirty(true);
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Secondary Waveform for Waveform Blend & Oscillator 2.");

    if (project_.params.primaryWaveform == WaveformType::Custom || project_.params.secondaryWaveform == WaveformType::Custom) {
        if (WaveformRenderer::drawCustomWaveEditor(project_.params)) {
            markWaveformDirty(false);
        }
    }

    // Oscillator sync, FM, harmonics
    if (ImGui::Checkbox("Hard Sync", &project_.params.oscHardSync)) {
        markWaveformDirty(true);
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Resets Oscillator 2 phase whenever Oscillator 1 completes a cycle.");

    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##FMIdx", &project_.params.fmIndex, 0.0f, 100.0f, "FM Mod: %.0f%%")) {
        markWaveformDirty(false);
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);

    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##HarmBoost", &project_.params.harmonicBoost, 0.0f, 100.0f, "Harmonics: %.0f%%")) {
        markWaveformDirty(false);
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);
    } // end Chiptune mode

    // Quick Noise Generator access
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "NOISE GENERATOR");
    ImGui::Separator();
    float nLvl = project_.params.get(ParamId::NoiseLevel);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##QuickNoiseLvl", &nLvl, 0.0f, 100.0f, "Noise Mix: %.0f%%")) {
        project_.params.set(ParamId::NoiseLevel, nLvl);
        markWaveformDirty(false);
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);

    int nCol = std::clamp(static_cast<int>(std::round(project_.params.get(ParamId::NoiseColor))), 0, 2);
    const char* colorLabels[3] = {"White", "Pink", "Metallic"};
    for (int i = 0; i < 3; ++i) {
        if (i > 0) ImGui::SameLine();
        if (ImGui::RadioButton(colorLabels[i], nCol == i)) {
            project_.params.set(ParamId::NoiseColor, static_cast<float>(i));
            markWaveformDirty(true);
        }
    }

    // 2. SOUND-EFFECT GENERATOR & PRESETS
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(1.0f, 0.34f, 0.62f, 1.0f), "SOUND-EFFECT PRESETS");
    ImGui::Separator();

    if (ImGui::SmallButton("+ Save Preset")) {
        openSavePresetPopup_ = true;
    }
    ImGui::SameLine();
    ImGui::Checkbox("Favorites", &favoritesOnly_);

    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##PresetSearch", "Filter presets...", presetSearch_, sizeof(presetSearch_));

    const auto cats = presets_.categories();
    if (ImGui::BeginTabBar("##PresetCats", ImGuiTabBarFlags_FittingPolicyScroll)) {
        for (size_t c = 0; c < cats.size(); ++c) {
            if (ImGui::BeginTabItem(cats[c].c_str())) {
                selectedCategoryIdx_ = static_cast<int>(c);
                ImGui::EndTabItem();
            }
        }
        ImGui::EndTabBar();
    }

    const std::string activeCat = (selectedCategoryIdx_ >= 0 && selectedCategoryIdx_ < static_cast<int>(cats.size()))
        ? cats[static_cast<size_t>(selectedCategoryIdx_)] : "Arcade";

    ImGui::BeginChild("##PresetList", ImVec2(0.0f, 0.0f), true);
    std::string deleteId;
    for (const auto& p : presets_.presets()) {
        if (!favoritesOnly_ && p.category != activeCat && presetSearch_[0] == '\0') continue;
        if (favoritesOnly_ && !p.favorite) continue;
        if (!icontains(p.name, presetSearch_) && !icontains(p.category, presetSearch_)) continue;

        ImGui::PushID(p.id.c_str());
        const bool isFav = p.favorite;
        if (ImGui::SmallButton(isFav ? "*" : ".")) {
            presets_.toggleFavorite(p.id);
            presets_.saveUserPresets(settings_.userPresetsPath);
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Toggle Favorite");
        ImGui::SameLine();

        const bool selected = (p.id == activePresetId_);
        if (ImGui::Selectable(p.name.c_str(), selected, ImGuiSelectableFlags_AllowOverlap)) {
            beforeSnapshotStereo_ = previewStereo_;
            project_.params = p.params;
            project_.activePresetName = p.name;
            activePresetId_ = p.id;
            markWaveformDirty(true);
            if (audio_.isMidiPlaying()) {
                audio_.midiSetUseSelectedInstrument(true);
            } else {
                audio_.preview();
            }
            setStatus("Loaded preset: " + p.name);
        }
        if (!p.builtIn && ImGui::BeginPopupContextItem("UserPresetCtx")) {
            if (ImGui::MenuItem("Rename")) {
                renameTargetId_ = p.id;
                copyStr(renamePresetBuf_, sizeof(renamePresetBuf_), p.name);
                openRenamePresetPopup_ = true;
            }
            if (ImGui::MenuItem("Delete")) {
                deleteId = p.id;
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    if (!deleteId.empty()) {
        if (presets_.deleteUserPreset(deleteId)) {
            presets_.saveUserPresets(settings_.userPresetsPath);
            setStatus("Deleted custom preset.");
        }
    }
    ImGui::EndChild();
}

void StudioUI::drawCenterPanel() {
    // Action strip for waveform snapshot / regeneration / preview
    if (ImGui::SmallButton("Snapshot 'Before'")) {
        beforeSnapshotStereo_ = previewStereo_;
        waveView_.showComparison = true;
        setStatus("Saved current waveform as 'Before' comparison snapshot.");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Regenerate")) {
        regeneratePreviewBuffer();
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Preview Sound")) {
        audio_.preview();
    }
    ImGui::SameLine();
    if (!project_.activePresetName.empty()) {
        ImGui::TextColored(ImVec4(0.60f, 0.72f, 0.88f, 1.0f), "Active: %s", project_.activePresetName.c_str());
    }

    // 1. Main Interactive Waveform Display
    double seekTime = 0.0;
    const double dur = static_cast<double>(project_.params.get(ParamId::SoundDuration));
    if (WaveformRenderer::drawWaveformPanel(
            previewStereo_, beforeSnapshotStereo_, 44100.0, dur,
            audio_.playbackPositionSec(), audio_.isPlaying(), waveView_, seekTime)) {
        audio_.seek(seekTime);
    }

    ImGui::Spacing();

    // 2. Frequency Spectrum & Real-Time Amplitude VU Meters
    float scopeBuf[256]{};
    audio_.copyScopeSamples(scopeBuf, 256);
    WaveformRenderer::drawSpectrumAndMeters(
        spectrumDb_, metrics_,
        audio_.meterPeakL(), audio_.meterPeakR(),
        audio_.meterRmsL(), audio_.meterRmsR(),
        scopeBuf, 256, audio_.isPlaying()
    );

    ImGui::Spacing();
    ImGui::Separator();

    // 3. Interactive Draggable Envelope & Duration Editor
    bool envDragFinished = false;
    if (WaveformRenderer::drawEnvelopeEditor(project_.params, waveView_, envDragFinished)) {
        markWaveformDirty(false);
    }
    if (envDragFinished) {
        undoStack_.push(project_.params);
    }
}

void StudioUI::drawRightPanel() {
    ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f),
                       settings_.simpleMode ? "ESSENTIAL CONTROLS" : "40 MODULATION CONTROLS");
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset All")) {
        beforeSnapshotStereo_ = previewStereo_;
        project_.params.resetDefaults();
        markWaveformDirty(true);
        setStatus("Reset all 40 parameters to defaults.");
    }

    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##ParamSearch", "Search parameters (e.g. cutoff, vibrato, reverb)...",
                             paramSearch_, sizeof(paramSearch_));

    ImGui::BeginChild("##SlidersScroll", ImVec2(0.0f, 0.0f), false);

    const auto& table = getParamMetaTable();
    for (int g = 0; g < static_cast<int>(ParamGroup::Count); ++g) {
        const auto grp = static_cast<ParamGroup>(g);

        // Count visible parameters in this group under current filter/mode
        int visibleCount = 0;
        for (const auto& m : table) {
            if (m.group != grp) continue;
            if (settings_.simpleMode && !m.showInSimpleMode && paramSearch_[0] == '\0') continue;
            if (!icontains(m.name, paramSearch_) && !icontains(m.tooltip, paramSearch_)) continue;
            ++visibleCount;
        }
        if (visibleCount == 0) continue;

        if (ImGui::CollapsingHeader(paramGroupName(grp), ImGuiTreeNodeFlags_DefaultOpen)) {
            for (const auto& m : table) {
                if (m.group != grp) continue;
                if (settings_.simpleMode && !m.showInSimpleMode && paramSearch_[0] == '\0') continue;
                if (!icontains(m.name, paramSearch_) && !icontains(m.tooltip, paramSearch_)) continue;

                ImGui::PushID(static_cast<int>(m.id));
                float val = project_.params.get(m.id);

                // Label column
                ImGui::AlignTextToFramePadding();
                const float availW = ImGui::GetContentRegionAvail().x;
                const float labelW = std::min(126.0f, availW * 0.34f);
                const float resetW = 24.0f;
                const float numW = 68.0f;
                const float sliderW = std::max(70.0f, availW - labelW - numW - resetW - 18.0f);

                ImGui::TextUnformatted(m.name);
                if (ImGui::IsItemHovered()) {
                    ImGui::BeginTooltip();
                    ImGui::PushTextWrapPos(300.0f);
                    ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "%s (%g .. %g %s)",
                                       m.name, m.minVal, m.maxVal, m.unit);
                    ImGui::TextUnformatted(m.tooltip);
                    ImGui::PopTextWrapPos();
                    ImGui::EndTooltip();
                }

                ImGui::SameLine(labelW);
                ImGui::SetNextItemWidth(sliderW);

                bool edited = false;
                if (m.id == ParamId::NoiseColor) {
                    int idx = std::clamp(static_cast<int>(std::round(val)), 0, 2);
                    const char* names[3] = {"White", "Pink", "Metallic"};
                    if (ImGui::SliderInt("##sl", &idx, 0, 2, names[idx])) {
                        val = static_cast<float>(idx);
                        edited = true;
                    }
                } else if (m.integerStep) {
                    int iv = static_cast<int>(std::round(val));
                    if (ImGui::SliderInt("##sl", &iv, static_cast<int>(m.minVal), static_cast<int>(m.maxVal))) {
                        val = static_cast<float>(iv);
                        edited = true;
                    }
                } else {
                    const ImGuiSliderFlags flags = m.logarithmic ? ImGuiSliderFlags_Logarithmic : ImGuiSliderFlags_None;
                    if (ImGui::SliderFloat("##sl", &val, m.minVal, m.maxVal, "", flags)) {
                        edited = true;
                    }
                }
                const bool sliderFinished = ImGui::IsItemDeactivatedAfterEdit();

                // Editable numeric value beside slider
                ImGui::SameLine();
                ImGui::SetNextItemWidth(numW);
                const char* fmt = m.integerStep ? "%.0f" : ((m.maxVal <= 60.0f && m.minVal >= 0.0f) ? "%.2f" : "%.1f");
                if (ImGui::InputFloat("##num", &val, 0.0f, 0.0f, fmt, ImGuiInputTextFlags_EnterReturnsTrue)) {
                    edited = true;
                    project_.params.set(m.id, val);
                    markWaveformDirty(true);
                } else if (edited) {
                    project_.params.set(m.id, val);
                    markWaveformDirty(false);
                }
                if (sliderFinished) {
                    undoStack_.push(project_.params);
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Enter exact value in %s (press Enter)", m.unit[0] ? m.unit : "units");
                }

                // Reset individual slider button
                ImGui::SameLine();
                if (ImGui::SmallButton("R")) {
                    project_.params.set(m.id, m.defaultVal);
                    markWaveformDirty(true);
                }
                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip("Reset %s to default (%g %s)", m.name, m.defaultVal, m.unit);
                }

                ImGui::PopID();
            }
        }
    }

    ImGui::EndChild();
}

void StudioUI::drawBottomPanel(float /*width*/) {
    // Row 1: Duration, Playback Scrubber, Loop
    float durSec = project_.params.get(ParamId::SoundDuration);
    ImGui::SetNextItemWidth(85.0f);
    if (ImGui::DragFloat("Dur (s)", &durSec, 0.01f, 0.01f, 60.0f, "%.2f s")) {
        project_.params.set(ParamId::SoundDuration, durSec);
        markWaveformDirty(false);
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);

    ImGui::SameLine();
    float durMs = project_.params.get(ParamId::SoundDuration) * 1000.0f;
    ImGui::SetNextItemWidth(85.0f);
    if (ImGui::DragFloat("ms", &durMs, 5.0f, 10.0f, 60000.0f, "%.0f ms")) {
        project_.params.set(ParamId::SoundDuration, durMs * 0.001f);
        markWaveformDirty(false);
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);

    ImGui::SameLine();
    bool loop = audio_.isLooping();
    if (ImGui::Checkbox("Loop", &loop)) {
        audio_.setLoop(loop);
    }

    ImGui::SameLine();
    float posSec = static_cast<float>(audio_.playbackPositionSec());
    const float maxDur = std::max(0.01f, project_.params.get(ParamId::SoundDuration));
    ImGui::SetNextItemWidth(220.0f);
    char posOverlay[48];
    std::snprintf(posOverlay, sizeof(posOverlay), "Pos: %.2fs / %.2fs", posSec, maxDur);
    if (ImGui::SliderFloat("##PlayPos", &posSec, 0.0f, maxDur, posOverlay)) {
        audio_.seek(static_cast<double>(posSec));
    }

    // Status or Export Progress on right side of Row 1
    ImGui::SameLine();
    if (exporter_.isExporting()) {
        ImGui::ProgressBar(exporter_.progress(), ImVec2(-1.0f, 0.0f), "Exporting...");
    } else {
        const ImVec4 col = statusIsError_ ? ImVec4(1.0f, 0.35f, 0.42f, 1.0f) : ImVec4(0.58f, 0.90f, 0.78f, 1.0f);
        ImGui::TextColored(col, "%s", statusMsg_.c_str());
    }

    // Row 2: Quick Export Settings & One-Click Export
    auto& es = project_.exportSettings;
    const char* fmtNames[2] = {"WAV", "MP3"};
    int fmtIdx = static_cast<int>(es.format);
    ImGui::SetNextItemWidth(70.0f);
    if (ImGui::Combo("Fmt", &fmtIdx, fmtNames, 2)) {
        es.format = static_cast<ExportFormat>(fmtIdx);
    }

    ImGui::SameLine();
    const int rates[3] = {44100, 48000, 96000};
    const char* rateNames[3] = {"44.1 kHz", "48 kHz", "96 kHz"};
    int srIdx = (es.sampleRate == 44100) ? 0 : ((es.sampleRate == 96000) ? 2 : 1);
    ImGui::SetNextItemWidth(92.0f);
    if (ImGui::Combo("Rate", &srIdx, rateNames, 3)) {
        es.sampleRate = rates[srIdx];
    }

    ImGui::SameLine();
    if (es.format == ExportFormat::WAV) {
        const WavBitDepth depths[3] = {WavBitDepth::PCM16, WavBitDepth::PCM24, WavBitDepth::Float32};
        const char* depthNames[3] = {"16-bit PCM", "24-bit PCM", "32-bit Float"};
        int bdIdx = (es.bitDepth == WavBitDepth::PCM24) ? 1 : ((es.bitDepth == WavBitDepth::Float32) ? 2 : 0);
        ImGui::SetNextItemWidth(105.0f);
        if (ImGui::Combo("Depth", &bdIdx, depthNames, 3)) {
            es.bitDepth = depths[bdIdx];
        }
    } else {
        const int brs[4] = {128, 192, 256, 320};
        const char* brNames[4] = {"128 kbps", "192 kbps", "256 kbps", "320 kbps"};
        int brIdx = (es.mp3Bitrate == 128) ? 0 : ((es.mp3Bitrate == 256) ? 2 : ((es.mp3Bitrate == 320) ? 3 : 1));
        ImGui::SetNextItemWidth(98.0f);
        if (ImGui::Combo("Bitrate", &brIdx, brNames, 4)) {
            es.mp3Bitrate = brs[brIdx];
        }
    }

    ImGui::SameLine();
    const char* chNames[2] = {"Mono", "Stereo"};
    int chIdx = (es.channels == 1) ? 0 : 1;
    ImGui::SetNextItemWidth(80.0f);
    if (ImGui::Combo("Ch", &chIdx, chNames, 2)) {
        es.channels = (chIdx == 0) ? 1 : 2;
    }

    ImGui::SameLine();
    ImGui::SetNextItemWidth(150.0f);
    if (ImGui::InputText("##QuickName", exportNameBuf_, sizeof(exportNameBuf_))) {
        es.filename = exportNameBuf_;
    }

    ImGui::SameLine();
    ImGui::BeginDisabled(exporter_.isExporting());
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.58f, 0.72f, 1.0f));
    if (ImGui::Button("Quick Export")) {
        es.outputDir = exportDirBuf_;
        es.filename = exportNameBuf_;
        settings_.lastExportDir = es.outputDir;
        settings_.save();
        if (exporter_.startExportAsync(project_.params, es)) {
            setStatus("Rendering & verifying audio export...");
        }
    }
    ImGui::PopStyleColor();
    ImGui::EndDisabled();
}

void StudioUI::drawExportModal() {
    if (openExportPopup_) {
        ImGui::OpenPopup("Export Audio");
        openExportPopup_ = false;
    }
    if (ImGui::BeginPopupModal("Export Audio", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        auto& es = project_.exportSettings;
        ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "Offline High-Precision Audio Export");
        ImGui::TextDisabled("MP3 Encoder Backend: %s", AudioExporter::mp3BackendName().c_str());
        ImGui::Separator();

        ImGui::InputText("Output Folder", exportDirBuf_, sizeof(exportDirBuf_));
        ImGui::InputText("Filename", exportNameBuf_, sizeof(exportNameBuf_));

        int fmtIdx = static_cast<int>(es.format);
        ImGui::RadioButton("WAV (Uncompressed)", &fmtIdx, 0);
        ImGui::SameLine();
        ImGui::RadioButton("MP3 (MPEG-1 Layer III)", &fmtIdx, 1);
        es.format = static_cast<ExportFormat>(fmtIdx);

        const int rates[3] = {44100, 48000, 96000};
        const char* rateNames[3] = {"44100 Hz", "48000 Hz", "96000 Hz (MP3 resamples cleanly to 48 kHz)"};
        int srIdx = (es.sampleRate == 44100) ? 0 : ((es.sampleRate == 96000) ? 2 : 1);
        if (ImGui::Combo("Sample Rate", &srIdx, rateNames, 3)) es.sampleRate = rates[srIdx];

        if (es.format == ExportFormat::WAV) {
            const WavBitDepth depths[3] = {WavBitDepth::PCM16, WavBitDepth::PCM24, WavBitDepth::Float32};
            const char* depthNames[3] = {"16-bit PCM", "24-bit PCM", "32-bit IEEE Float"};
            int bdIdx = (es.bitDepth == WavBitDepth::PCM24) ? 1 : ((es.bitDepth == WavBitDepth::Float32) ? 2 : 0);
            if (ImGui::Combo("Bit Depth", &bdIdx, depthNames, 3)) es.bitDepth = depths[bdIdx];
        } else {
            const int brs[4] = {128, 192, 256, 320};
            const char* brNames[4] = {"128 kbps", "192 kbps", "256 kbps", "320 kbps"};
            int brIdx = (es.mp3Bitrate == 128) ? 0 : ((es.mp3Bitrate == 256) ? 2 : ((es.mp3Bitrate == 320) ? 3 : 1));
            if (ImGui::Combo("MP3 Bitrate", &brIdx, brNames, 4)) es.mp3Bitrate = brs[brIdx];
        }

        int chIdx = (es.channels == 1) ? 0 : 1;
        ImGui::RadioButton("Mono", &chIdx, 0);
        ImGui::SameLine();
        ImGui::RadioButton("Stereo", &chIdx, 1);
        es.channels = (chIdx == 0) ? 1 : 2;

        float dur = project_.params.get(ParamId::SoundDuration);
        if (ImGui::DragFloat("Duration (s)", &dur, 0.01f, 0.01f, 60.0f, "%.3f s")) {
            project_.params.set(ParamId::SoundDuration, dur);
            markWaveformDirty(false);
        }

        if (exporter_.isExporting()) {
            ImGui::ProgressBar(exporter_.progress(), ImVec2(360.0f, 0.0f), "Encoding & Verifying...");
        } else if (hasLastExportResult_) {
            if (lastExportResult_.success) {
                ImGui::TextColored(ImVec4(0.35f, 0.95f, 0.60f, 1.0f),
                                   "Verified OK: %s (%d Hz, %d ch, %.3fs, peak %.3f)",
                                   lastExportResult_.outputPath.c_str(),
                                   lastExportResult_.verifiedSampleRate,
                                   lastExportResult_.verifiedChannels,
                                   lastExportResult_.verifiedDurationSec,
                                   lastExportResult_.verifiedPeak);
            } else {
                ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.42f, 1.0f), "Error: %s",
                                   lastExportResult_.errorMessage.c_str());
            }
        }

        ImGui::Separator();
        ImGui::BeginDisabled(exporter_.isExporting());
        if (ImGui::Button("Start Export", ImVec2(140.0f, 0.0f))) {
            es.outputDir = exportDirBuf_;
            es.filename = exportNameBuf_;
            settings_.lastExportDir = es.outputDir;
            settings_.save();
            exporter_.startExportAsync(project_.params, es);
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Close", ImVec2(100.0f, 0.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void StudioUI::drawAudioSettingsModal() {
    if (openAudioPopup_) {
        ImGui::OpenPopup("Audio Device Settings");
        openAudioPopup_ = false;
    }
    if (ImGui::BeginPopupModal("Audio Device Settings", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        const auto& devs = audio_.playbackDevices();
        const char* previewName = "System Default";
        for (const auto& d : devs) {
            if (d.index == pendingAudioDeviceIdx_) {
                previewName = d.name.c_str();
                break;
            }
        }

        if (ImGui::BeginCombo("Playback Device", previewName)) {
            if (ImGui::Selectable("System Default", pendingAudioDeviceIdx_ < 0)) {
                pendingAudioDeviceIdx_ = -1;
            }
            for (const auto& d : devs) {
                std::string label = d.name + (d.isDefault ? " (Default)" : "");
                if (ImGui::Selectable(label.c_str(), d.index == pendingAudioDeviceIdx_)) {
                    pendingAudioDeviceIdx_ = d.index;
                }
            }
            ImGui::EndCombo();
        }

        const int rates[3] = {44100, 48000, 96000};
        const char* rateNames[3] = {"44100 Hz", "48000 Hz", "96000 Hz"};
        int srIdx = (pendingAudioSampleRate_ == 44100) ? 0 : ((pendingAudioSampleRate_ == 96000) ? 2 : 1);
        if (ImGui::Combo("Engine Sample Rate", &srIdx, rateNames, 3)) {
            pendingAudioSampleRate_ = rates[srIdx];
        }

        if (ImGui::Button("Test Audio Device (440 Hz Tone)")) {
            audio_.playTestTone();
        }
        ImGui::SameLine();
        if (ImGui::Button("Refresh Devices")) {
            audio_.refreshDevices();
        }

        if (!audio_.isDeviceReady()) {
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Status: %s", audio_.lastError().c_str());
        } else {
            ImGui::TextColored(ImVec4(0.35f, 0.95f, 0.60f, 1.0f), "Status: Active (%d Hz, Lock-Free RT Callback)", audio_.sampleRate());
        }

        ImGui::Separator();
        if (ImGui::Button("Apply", ImVec2(110.0f, 0.0f))) {
            if (audio_.initialize(pendingAudioSampleRate_, pendingAudioDeviceIdx_)) {
                audio_.updateParams(project_.params);
                settings_.audioDeviceIndex = pendingAudioDeviceIdx_;
                settings_.audioSampleRate = pendingAudioSampleRate_;
                settings_.save();
                setStatus("Audio device configured successfully.");
            } else {
                setStatus(audio_.lastError(), true);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Close", ImVec2(100.0f, 0.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void StudioUI::drawProjectModal() {
    if (openProjectSavePopup_) {
        ImGui::OpenPopup("Save Project");
        openProjectSavePopup_ = false;
    }
    if (ImGui::BeginPopupModal("Save Project", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::InputText("Project Name", projectNameBuf_, sizeof(projectNameBuf_));
        ImGui::InputText("File Path (.json)", projectPathBuf_, sizeof(projectPathBuf_));
        if (ImGui::Button("Save JSON", ImVec2(120.0f, 0.0f))) {
            project_.name = projectNameBuf_;
            project_.filePath = projectPathBuf_;
            std::string err;
            if (ProjectManager::saveProject(project_, project_.filePath, &err)) {
                setStatus("Saved project: " + project_.filePath);
                ImGui::CloseCurrentPopup();
            } else {
                setStatus("Save error: " + err, true);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100.0f, 0.0f))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    if (openProjectLoadPopup_) {
        ImGui::OpenPopup("Open Project");
        openProjectLoadPopup_ = false;
    }
    if (ImGui::BeginPopupModal("Open Project", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::InputText("Project File Path", projectPathBuf_, sizeof(projectPathBuf_));
        if (ImGui::Button("Load JSON", ImVec2(120.0f, 0.0f))) {
            ProjectData loaded;
            std::string err;
            if (ProjectManager::loadProject(projectPathBuf_, loaded, &err)) {
                beforeSnapshotStereo_ = previewStereo_;
                project_ = std::move(loaded);
                copyStr(projectNameBuf_, sizeof(projectNameBuf_), project_.name);
                copyStr(exportDirBuf_, sizeof(exportDirBuf_), project_.exportSettings.outputDir);
                copyStr(exportNameBuf_, sizeof(exportNameBuf_), project_.exportSettings.filename);
                undoStack_.reset(project_.params);
                markWaveformDirty(false);
                setStatus("Loaded project: " + project_.name);
                ImGui::CloseCurrentPopup();
            } else {
                setStatus("Load error: " + err, true);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100.0f, 0.0f))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void StudioUI::drawSavePresetModal() {
    if (openSavePresetPopup_) {
        ImGui::OpenPopup("Save Custom Preset");
        openSavePresetPopup_ = false;
    }
    if (ImGui::BeginPopupModal("Save Custom Preset", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::InputText("Preset Name", newPresetNameBuf_, sizeof(newPresetNameBuf_));
        if (ImGui::Button("Save Preset", ImVec2(120.0f, 0.0f))) {
            const std::string id = presets_.saveUserPreset(newPresetNameBuf_, "User", project_.params);
            activePresetId_ = id;
            project_.activePresetName = newPresetNameBuf_;
            std::string err;
            if (presets_.saveUserPresets(settings_.userPresetsPath, &err)) {
                setStatus(std::string("Saved custom preset: ") + newPresetNameBuf_);
            } else {
                setStatus("Preset saved in memory, disk write warning: " + err, true);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100.0f, 0.0f))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void StudioUI::drawRenamePresetModal() {
    if (openRenamePresetPopup_) {
        ImGui::OpenPopup("Rename Preset");
        openRenamePresetPopup_ = false;
    }
    if (ImGui::BeginPopupModal("Rename Preset", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::InputText("New Name", renamePresetBuf_, sizeof(renamePresetBuf_));
        if (ImGui::Button("Rename", ImVec2(110.0f, 0.0f))) {
            if (presets_.renameUserPreset(renameTargetId_, renamePresetBuf_)) {
                presets_.saveUserPresets(settings_.userPresetsPath);
                setStatus("Renamed preset.");
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100.0f, 0.0f))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void StudioUI::playPianoNote(int midiNote) {
    midiNote = std::clamp(midiNote, 12, 108);
    lastPianoMidi_ = midiNote;
    const float prevFreq = std::max(20.0f, project_.params.get(ParamId::Frequency));
    const float freqHz = 440.0f * std::pow(2.0f, static_cast<float>(midiNote - 69) / 12.0f);
    const float ratio = freqHz / prevFreq;

    project_.params.set(ParamId::Frequency, freqHz);
    if (std::abs(project_.params.get(ParamId::PitchSweep)) >= 1.0f) {
        project_.params.set(ParamId::PitchStart, std::clamp(project_.params.get(ParamId::PitchStart) * ratio, 20.0f, 20000.0f));
        project_.params.set(ParamId::PitchEnd, std::clamp(project_.params.get(ParamId::PitchEnd) * ratio, 20.0f, 20000.0f));
    } else {
        project_.params.set(ParamId::PitchStart, freqHz);
        project_.params.set(ParamId::PitchEnd, freqHz);
    }
    audio_.updateParams(project_.params);
    audio_.triggerLivePianoNote(midiNote);
    audio_.restart();
    waveformDirty_ = true;
}

void StudioUI::drawPianoPanel(float /*width*/) {
    static constexpr const char* kNoteNames[12] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    auto formatNote = [](int midi, char* buf, size_t sz) {
        const int note = ((midi % 12) + 12) % 12;
        const int oct = (midi / 12) - 1;
        std::snprintf(buf, sz, "%s%d", kNoteNames[note], oct);
    };

    // Header row 1: Piano & Live Note / Solfege
    ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "PIANO");
    ImGui::SameLine();
    if (ImGui::Button("-##OctDown") && pianoBaseOctave_ > 1) {
        --pianoBaseOctave_;
    }
    ImGui::SameLine();
    ImGui::Text("Oct: C%d-C%d", pianoBaseOctave_, pianoBaseOctave_ + 3);
    ImGui::SameLine();
    if (ImGui::Button("+##OctUp") && pianoBaseOctave_ < 6) {
        ++pianoBaseOctave_;
    }
    ImGui::SameLine();
    ImGui::Checkbox("Auto-Scroll", &autoScrollPiano_);
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();

    const uint64_t aLo = audio_.activeNotesLo();
    const uint64_t aHi = audio_.activeNotesHi();
    const uint64_t bLo = audio_.bassNotesLo();
    const uint64_t bHi = audio_.bassNotesHi();
    const uint64_t tLo = audio_.targetNotesLo();
    const uint64_t tHi = audio_.targetNotesHi();
    const uint64_t hLo = audio_.heldLearnLo();
    const uint64_t hHi = audio_.heldLearnHi();

    auto hasNote = [](uint64_t lo, uint64_t hi, int m) -> bool {
        if (m < 0 || m >= 128) return false;
        return (m < 64) ? (((lo >> m) & 1ULL) != 0ULL) : (((hi >> (m - 64)) & 1ULL) != 0ULL);
    };

    // Auto-scroll octave to keep target note or melody note inside [baseMidi, baseMidi + 36]
    if (autoScrollPiano_ && audio_.isMidiPlaying()) {
        int focusMidi = -1;
        for (int m = 0; m < 128; ++m) {
            if (hasNote(tLo, tHi, m)) { focusMidi = m; break; }
        }
        if (focusMidi < 0) {
            for (int m = 0; m < 128; ++m) {
                if (hasNote(aLo, aHi, m)) { focusMidi = m; break; }
            }
        }
        if (focusMidi >= 24 && focusMidi <= 108) {
            const int curMin = (pianoBaseOctave_ + 1) * 12;
            const int curMax = curMin + 18; // Keep inside ergonomic A..' / W..] keyboard range!
            if (focusMidi < curMin || focusMidi > curMax) {
                const int targetOct = std::clamp((focusMidi / 12) - 1, 1, 6);
                pianoBaseOctave_ = targetOct;
            }
        }
    }

    char noteBuf[16];
    formatNote(lastPianoMidi_, noteBuf, sizeof(noteBuf));
    const float lastFreq = 440.0f * std::pow(2.0f, static_cast<float>(lastPianoMidi_ - 69) / 12.0f);
    ImGui::TextColored(ImVec4(1.0f, 0.82f, 0.28f, 1.0f), "%s (%.1f Hz)", noteBuf, lastFreq);

    // Header row 2: MIDI Player + Mode 1 (Auto Play) / Mode 2 (Learn / Wait Key)
    if (ImGui::Button("Load .MID")) {
#ifdef _WIN32
        char fileBuf[512] = "";
        OPENFILENAMEA ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.lpstrFilter = "MIDI Files (*.mid;*.midi)\0*.mid;*.midi\0All Files (*.*)\0*.*\0";
        ofn.lpstrFile = fileBuf;
        ofn.nMaxFile = sizeof(fileBuf);
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (GetOpenFileNameA(&ofn)) {
            MidiSong song;
            std::string err;
            if (MidiParser::loadFromFile(fileBuf, song, &err)) {
                loadedMidiTitle_ = song.title;
                audio_.loadMidiSong(song);
                audio_.midiPlay();
                setStatus("Loaded MIDI: " + song.title);
            } else {
                setStatus("MIDI Load Error: " + err, true);
            }
        }
#endif
    }
    ImGui::SameLine();
    if (ImGui::Button("Demo Song")) {
        MidiSong demo = MidiParser::createBuiltInDemo();
        loadedMidiTitle_ = demo.title;
        audio_.loadMidiSong(demo);
        audio_.midiPlay();
        setStatus("Loaded built-in MIDI demo.");
    }
    ImGui::SameLine();
    if (ImGui::Button(audio_.isMidiPlaying() && !audio_.isMidiPaused() ? "Pause##Midi" : "Play##Midi")) {
        if (!audio_.isMidiPlaying()) audio_.midiPlay();
        else audio_.midiPause();
    }
    ImGui::SameLine();
    if (ImGui::Button("Stop##Midi")) {
        audio_.midiStop();
    }
    ImGui::SameLine();
    const char* midiModes[2] = {"Mode 1: Auto Play (Jam)", "Mode 2: Learn (Wait Key)"};
    ImGui::SetNextItemWidth(175.0f);
    if (ImGui::Combo("##MidiMode", &midiModeUi_, midiModes, 2)) {
        audio_.midiSetMode(midiModeUi_ == 1 ? MidiPlayMode::LearnWait : MidiPlayMode::AutoPlay);
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(85.0f);
    if (ImGui::SliderFloat("##MidiSpd", &midiSpeedUi_, 0.25f, 2.0f, "%.2fx")) {
        audio_.midiSetSpeed(static_cast<double>(midiSpeedUi_));
    }
    ImGui::SameLine();

    // Live Solfege & Teaching HUD
    if (audio_.isMidiPlaying() && midiModeUi_ == 1) {
        std::string targets;
        for (int m = 0; m < 128; ++m) {
            if (hasNote(tLo, tHi, m)) {
                if (!targets.empty()) targets += " + ";
                targets += formatMidiNoteWithSolfege(m);
            }
        }
        if (targets.empty()) targets = "...";
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.20f, 1.0f), "PRESS: %s", targets.c_str());
        ImGui::SameLine();
        ImGui::Text("| Hit:%d Miss:%d Streak:%d (%dms)",
                    audio_.learnHits(), audio_.learnMisses(), audio_.learnStreak(), audio_.learnLastTimingMs());
    } else if (audio_.isMidiPlaying()) {
        std::string playing;
        int count = 0;
        for (int m = 0; m < 128 && count < 4; ++m) {
            if (hasNote(aLo, aHi, m)) {
                if (!playing.empty()) playing += " ";
                playing += formatMidiNoteWithSolfege(m);
                ++count;
            }
        }
        ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "%s: %s",
                           loadedMidiTitle_.c_str(), playing.empty() ? "(playing)" : playing.c_str());
    } else {
        ImGui::TextDisabled("MIDI: %s  |  White: [A..']  Black: [W,E  T,Y,U  O,P  ]]  Oct: [Z/X]", loadedMidiTitle_.c_str());
    }

    // Header row 3: MIDI Song Progress Meter / Scrubber + Voice Override Toggle
    {
        const double dur = std::max(0.01, audio_.midiDurationSec());
        const double pos = std::clamp(audio_.midiPositionSec(), 0.0, dur);
        float posF = static_cast<float>(pos);

        if (ImGui::Button("<< -5s##MidiBack")) {
            audio_.midiSeek(std::max(0.0, pos - 5.0));
        }
        ImGui::SameLine();
        if (ImGui::Button("+5s >>##MidiFwd")) {
            audio_.midiSeek(std::min(dur, pos + 5.0));
        }
        ImGui::SameLine();

        auto fmtTime = [](double sec, char* out, size_t sz) {
            const int total = std::max(0, static_cast<int>(sec));
            std::snprintf(out, sz, "%d:%02d", total / 60, total % 60);
        };
        char curBuf[16], durBuf[16];
        fmtTime(pos, curBuf, sizeof(curBuf));
        fmtTime(dur, durBuf, sizeof(durBuf));

        ImGui::SetNextItemWidth(std::max(180.0f, ImGui::GetContentRegionAvail().x - 195.0f));
        char overlay[48];
        std::snprintf(overlay, sizeof(overlay), "%s / %s", curBuf, durBuf);
        if (ImGui::SliderFloat("##MidiScrub", &posF, 0.0f, static_cast<float>(dur), overlay)) {
            audio_.midiSeek(static_cast<double>(posF));
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Drag or click to advance or rewind the MIDI song.");

        ImGui::SameLine();
        const bool useSel = audio_.isMidiUsingSelectedInstrument();
        if (useSel) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.50f, 0.65f, 1.0f));
        }
        if (ImGui::Button(useSel ? "Voice: Selected" : "Voice: GM Auto", ImVec2(-1.0f, 0.0f))) {
            audio_.midiSetUseSelectedInstrument(!useSel);
        }
        if (useSel) {
            ImGui::PopStyleColor();
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("GM Auto uses the MIDI file's own instruments. Automatically switches to 'Selected' when you pick a new instrument/preset.");
        }
    }

    // Piano canvas (3 octaves + top C = 37 keys: 22 white, 15 black)
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float canvasW = std::max(300.0f, avail.x);
    const float canvasH = std::max(54.0f, avail.y - 2.0f);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##PianoCanvas", ImVec2(canvasW, canvasH));

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const int baseMidi = (pianoBaseOctave_ + 1) * 12;
    constexpr int kNumKeys = 37; // 3 full octaves + top C
    constexpr int kNumWhite = 22;
    const float whiteW = canvasW / static_cast<float>(kNumWhite);
    const float blackW = whiteW * 0.60f;
    const float blackH = canvasH * 0.62f;

    auto isBlack = [](int semi) {
        return semi == 1 || semi == 3 || semi == 6 || semi == 8 || semi == 10;
    };

    struct KeyMapHint { int offset; const char* label; ImGuiKey key; };
    static constexpr KeyMapHint kHints[] = {
        {0, "A", ImGuiKey_A},   {1, "W", ImGuiKey_W},   {2, "S", ImGuiKey_S},   {3, "E", ImGuiKey_E},
        {4, "D", ImGuiKey_D},   {5, "F", ImGuiKey_F},   {6, "T", ImGuiKey_T},   {7, "G", ImGuiKey_G},
        {8, "Y", ImGuiKey_Y},   {9, "H", ImGuiKey_H},   {10, "U", ImGuiKey_U},  {11, "J", ImGuiKey_J},
        {12, "K", ImGuiKey_K},  {13, "O", ImGuiKey_O},  {14, "L", ImGuiKey_L},  {15, "P", ImGuiKey_P},
        {16, ";", ImGuiKey_Semicolon}, {17, "'", ImGuiKey_Apostrophe}, {18, "]", ImGuiKey_RightBracket}
    };

    const ImGuiIO& io = ImGui::GetIO();
    auto isKeyHeldOnPc = [&](int offset) -> bool {
        if (io.WantTextInput || io.KeyCtrl || io.KeyAlt) return false;
        for (const auto& h : kHints) {
            if (h.offset == offset && ImGui::IsKeyDown(h.key)) return true;
        }
        return false;
    };
    auto hintForOffset = [&](int offset) -> const char* {
        for (const auto& h : kHints) {
            if (h.offset == offset) return h.label;
        }
        return nullptr;
    };

    struct KeyRect { int midi; int offset; ImVec2 a; ImVec2 b; bool black; };
    std::vector<KeyRect> whites;
    std::vector<KeyRect> blacks;
    whites.reserve(kNumWhite);
    blacks.reserve(15);

    int wIdx = 0;
    for (int k = 0; k < kNumKeys; ++k) {
        const int semi = k % 12;
        const int midi = baseMidi + k;
        if (!isBlack(semi)) {
            const float x0 = p0.x + static_cast<float>(wIdx) * whiteW;
            const float x1 = x0 + whiteW - 1.0f;
            whites.push_back({midi, k, ImVec2(x0, p0.y), ImVec2(x1, p0.y + canvasH), false});
            ++wIdx;
        } else {
            // Position black key straddling the boundary before current white index wIdx
            const float cx = p0.x + static_cast<float>(wIdx) * whiteW;
            blacks.push_back({midi, k, ImVec2(cx - blackW * 0.5f, p0.y), ImVec2(cx + blackW * 0.5f, p0.y + blackH), true});
        }
    }

    // Mouse hit-testing (black keys first, then white keys)
    int hoveredMidi = -1;
    if (ImGui::IsItemHovered()) {
        const ImVec2 mp = io.MousePos;
        for (const auto& bk : blacks) {
            if (mp.x >= bk.a.x && mp.x <= bk.b.x && mp.y >= bk.a.y && mp.y <= bk.b.y) {
                hoveredMidi = bk.midi;
                break;
            }
        }
        if (hoveredMidi < 0) {
            for (const auto& wk : whites) {
                if (mp.x >= wk.a.x && mp.x <= wk.b.x && mp.y >= wk.a.y && mp.y <= wk.b.y) {
                    hoveredMidi = wk.midi;
                    break;
                }
            }
        }
    }

    const bool inLearnMode = audio_.isMidiPlaying() && (audio_.midiMode() == MidiPlayMode::LearnWait);
    if (hoveredMidi >= 0 && (ImGui::IsMouseClicked(0) || (ImGui::IsMouseDown(0) && hoveredMidi != lastMousePianoMidi_))) {
        if (inLearnMode && lastMousePianoMidi_ >= 0 && lastMousePianoMidi_ != hoveredMidi) {
            audio_.setLearnKeyState(lastMousePianoMidi_, false);
        }
        lastMousePianoMidi_ = hoveredMidi;
        if (inLearnMode) {
            audio_.setLearnKeyState(hoveredMidi, true);
        } else {
            playPianoNote(hoveredMidi);
        }
    }
    if (!ImGui::IsMouseDown(0)) {
        if (inLearnMode && lastMousePianoMidi_ >= 0) {
            audio_.setLearnKeyState(lastMousePianoMidi_, false);
        }
        lastMousePianoMidi_ = -1;
    }

    const int mouseHeldMidi = ImGui::IsMouseDown(0) ? hoveredMidi : -1;

    // Draw white keys
    for (const auto& wk : whites) {
        const bool userActive = (wk.midi == mouseHeldMidi) || isKeyHeldOnPc(wk.offset);
        const bool midiMelody = hasNote(aLo, aHi, wk.midi);
        const bool midiBass = hasNote(bLo, bHi, wk.midi);
        const bool midiTarget = hasNote(tLo, tHi, wk.midi);
        const bool heldLearn = hasNote(hLo, hHi, wk.midi);
        const bool isLast = (wk.midi == lastPianoMidi_);
        const ImU32 fill = (inLearnMode && heldLearn && midiTarget) ? IM_COL32(60, 235, 110, 255)
                         : (inLearnMode && heldLearn && !midiTarget) ? IM_COL32(255, 70, 70, 255)
                         : midiTarget ? IM_COL32(255, 210, 40, 255)
                         : (userActive || midiMelody) ? IM_COL32(0, 220, 255, 255)
                         : midiBass ? IM_COL32(255, 95, 175, 255)
                         : (isLast ? IM_COL32(210, 245, 255, 255) : IM_COL32(240, 242, 248, 255));
        dl->AddRectFilled(wk.a, wk.b, fill, 3.0f, ImDrawFlags_RoundCornersBottom);
        dl->AddRect(wk.a, wk.b, (midiTarget || (inLearnMode && heldLearn)) ? IM_COL32(255, 255, 255, 255) : IM_COL32(30, 34, 46, 255),
                    3.0f, ImDrawFlags_RoundCornersBottom, (midiTarget || (inLearnMode && heldLearn)) ? 2.5f : 1.0f);

        if (const char* hint = hintForOffset(wk.offset)) {
            dl->AddText(ImVec2(wk.a.x + whiteW * 0.35f, wk.b.y - 28.0f), IM_COL32(90, 100, 120, 220), hint);
        }
        if (wk.offset % 12 == 0) {
            char lbl[12];
            formatNote(wk.midi, lbl, sizeof(lbl));
            dl->AddText(ImVec2(wk.a.x + 3.0f, wk.b.y - 14.0f), IM_COL32(20, 24, 34, 255), lbl);
        }
    }

    // Draw black keys on top
    for (const auto& bk : blacks) {
        const bool userActive = (bk.midi == mouseHeldMidi) || isKeyHeldOnPc(bk.offset);
        const bool midiMelody = hasNote(aLo, aHi, bk.midi);
        const bool midiBass = hasNote(bLo, bHi, bk.midi);
        const bool midiTarget = hasNote(tLo, tHi, bk.midi);
        const bool heldLearn = hasNote(hLo, hHi, bk.midi);
        const bool isLast = (bk.midi == lastPianoMidi_);
        const ImU32 fill = (inLearnMode && heldLearn && midiTarget) ? IM_COL32(60, 235, 110, 255)
                         : (inLearnMode && heldLearn && !midiTarget) ? IM_COL32(255, 70, 70, 255)
                         : midiTarget ? IM_COL32(255, 200, 20, 255)
                         : (userActive || midiBass) ? IM_COL32(255, 70, 148, 255)
                         : midiMelody ? IM_COL32(0, 195, 235, 255)
                         : (isLast ? IM_COL32(110, 45, 85, 255) : IM_COL32(24, 26, 36, 255));
        dl->AddRectFilled(bk.a, bk.b, fill, 2.0f, ImDrawFlags_RoundCornersBottom);
        dl->AddRect(bk.a, bk.b, (midiTarget || (inLearnMode && heldLearn)) ? IM_COL32(255, 255, 255, 255) : IM_COL32(8, 10, 16, 255),
                    2.0f, ImDrawFlags_RoundCornersBottom, (midiTarget || (inLearnMode && heldLearn)) ? 2.0f : 1.0f);

        if (const char* hint = hintForOffset(bk.offset)) {
            dl->AddText(ImVec2(bk.a.x + blackW * 0.28f, bk.b.y - 16.0f), IM_COL32(210, 215, 230, 220), hint);
        }
    }
}

} // namespace pw