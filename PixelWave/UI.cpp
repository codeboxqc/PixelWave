#include "UI.hpp"
#include "AdLibSynth.hpp"
#include "MidiPlayer.hpp"
#include "RobotVoiceSynth.hpp"

#include "imgui.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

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

    // Full 37-Key 3-Row Piano QWERTY Layout (`..=, Q..\, A..' covering all 37 keys 0..36)
    if (!io.KeyCtrl && !io.KeyAlt) {
        if (ImGui::IsKeyPressed(ImGuiKey_Z)) {
            pianoBaseOctave_ = std::max(1, pianoBaseOctave_ - 1);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_X)) {
            pianoBaseOctave_ = std::min(6, pianoBaseOctave_ + 1);
        }

        struct KeyMapEntry { ImGuiKey key; int semitoneOffset; };
        static constexpr KeyMapEntry kPianoKeys[37] = {
            // Row 1: ` .. = (0..12)
            {ImGuiKey_GraveAccent, 0}, {ImGuiKey_1, 1}, {ImGuiKey_2, 2}, {ImGuiKey_3, 3},
            {ImGuiKey_4, 4}, {ImGuiKey_5, 5}, {ImGuiKey_6, 6}, {ImGuiKey_7, 7},
            {ImGuiKey_8, 8}, {ImGuiKey_9, 9}, {ImGuiKey_0, 10}, {ImGuiKey_Minus, 11},
            {ImGuiKey_Equal, 12},
            // Row 2: Q .. \ (13..25)
            {ImGuiKey_Q, 13}, {ImGuiKey_W, 14}, {ImGuiKey_E, 15}, {ImGuiKey_R, 16},
            {ImGuiKey_T, 17}, {ImGuiKey_Y, 18}, {ImGuiKey_U, 19}, {ImGuiKey_I, 20},
            {ImGuiKey_O, 21}, {ImGuiKey_P, 22}, {ImGuiKey_LeftBracket, 23},
            {ImGuiKey_RightBracket, 24}, {ImGuiKey_Backslash, 25},
            // Row 3: A .. ' (26..36)
            {ImGuiKey_A, 26}, {ImGuiKey_S, 27}, {ImGuiKey_D, 28}, {ImGuiKey_F, 29},
            {ImGuiKey_G, 30}, {ImGuiKey_H, 31}, {ImGuiKey_J, 32}, {ImGuiKey_K, 33},
            {ImGuiKey_L, 34}, {ImGuiKey_Semicolon, 35}, {ImGuiKey_Apostrophe, 36}
        };

        const int baseMidi = (pianoBaseOctave_ + 1) * 12;
        if (baseMidi != prevPianoKeyBaseMidi_) {
            for (size_t i = 0; i < 37; ++i) {
                if (prevPianoKeyDown_[i]) {
                    audio_.setLearnKeyState(prevPianoKeyBaseMidi_ + kPianoKeys[i].semitoneOffset, false);
                    prevPianoKeyDown_[i] = false;
                }
            }
            prevPianoKeyBaseMidi_ = baseMidi;
        }

        const bool inLearnMode = audio_.isMidiPlaying() && (audio_.midiMode() == MidiPlayMode::LearnWait);
        for (size_t i = 0; i < 37; ++i) {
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

    // Poll finished 10-second live recording -> save auto-incremented WAV to <exe_dir>/wax/
    if (audio_.hasFinishedRecording()) {
        std::vector<float> recBuf = audio_.takeRecordedBuffer();
        if (!recBuf.empty()) {
            std::filesystem::path waxDir;
#ifdef _WIN32
            char exePath[MAX_PATH] = "";
            if (GetModuleFileNameA(nullptr, exePath, MAX_PATH) > 0) {
                waxDir = std::filesystem::path(exePath).parent_path() / "wax";
            } else {
                waxDir = std::filesystem::current_path() / "wax";
            }
#else
            waxDir = std::filesystem::current_path() / "wax";
#endif
            std::error_code ec;
            std::filesystem::create_directories(waxDir, ec);

            std::filesystem::path outPath;
            for (int idx = 1; idx <= 9999; ++idx) {
                char fname[32];
                std::snprintf(fname, sizeof(fname), "rec_%04d.wav", idx);
                auto cand = waxDir / fname;
                if (!std::filesystem::exists(cand, ec)) {
                    outPath = cand;
                    break;
                }
            }

            std::string err;
            if (!outPath.empty() && AudioExporter::writeWavFile(outPath.string(), recBuf, audio_.sampleRate(), 2, WavBitDepth::PCM16, err)) {
                const double recSec = static_cast<double>(recBuf.size() / 2u) / static_cast<double>(std::max(8000, audio_.sampleRate()));
                char msg[320];
                std::snprintf(msg, sizeof(msg), "Recorded %.1fs -> %s", recSec, outPath.string().c_str());
                setStatus(msg, false);
            } else {
                setStatus("Recording save failed: " + (err.empty() ? "unknown error" : err), true);
            }
        }
    }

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
    const bool showRoll = showPiano_ && showFallingNotes_ && audio_.isMidiPlaying() && !midiNoteBars_.empty();
    const float pianoH = showPiano_ ? (showRoll ? 260.0f : 172.0f) : 0.0f;
    const float bottomH = 82.0f;
    const float midH = std::max(160.0f, totalH - topH - pianoH - bottomH - (showPiano_ ? 18.0f : 12.0f));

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
    drawSequencerWindow();
    drawSongStudioWindow();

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

    // Flashing Red 10s Record Button -> saves to <exe_dir>/wax/rec_XXXX.wav
    {
        const bool isRec = audio_.isRecording();
        ImVec4 recColor(0.80f, 0.12f, 0.15f, 1.0f);
        char recLabel[32] = "REC 10s";
        if (isRec) {
            const float pulse = 0.5f + 0.5f * static_cast<float>(std::sin(ImGui::GetTime() * 10.0));
            recColor = ImVec4(0.45f + 0.55f * pulse, 0.06f + 0.14f * pulse, 0.08f + 0.10f * pulse, 1.0f);
            std::snprintf(recLabel, sizeof(recLabel), "REC %.1fs", audio_.recordingRemainingSec());
        }
        ImGui::PushStyleColor(ImGuiCol_Button, recColor);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.95f, 0.22f, 0.24f, 1.0f));
        if (ImGui::Button(recLabel)) {
            if (isRec) {
                audio_.stopRecording();
            } else {
                audio_.startRecording(10.0);
                setStatus("Recording 10s live audio to wax/...");
            }
        }
        ImGui::PopStyleColor(2);
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Record up to 10 seconds of live audio and auto-save incremented WAV into the 'wax' folder next to the exe.");
        }
    }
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
        ImGui::SetTooltip("Show/hide interactive Piano Keyboard & 3-row PC keyboard synth.");
    }
    ImGui::SameLine();
    const bool micOn = audio_.isMicVocoderEnabled();
    if (micOn) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.65f, 0.20f, 0.85f, 1.0f));
    if (ImGui::Button(micOn ? "Mic Vocoder: ON" : "Mic Vocoder")) {
        if (!audio_.setMicVocoderEnabled(!micOn)) {
            setStatus("Mic Vocoder failed: " + audio_.lastError(), true);
        } else {
            setStatus(!micOn ? "Live Mic -> Robot/Dalek Vocoder active!" : "Mic Vocoder stopped.");
        }
    }
    if (micOn) ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Route live microphone through the Robot Voice formant & Dalek ring-modulator (recorded by REC 10s).");
    }
    ImGui::SameLine();
    if (showSequencer_) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.52f, 0.72f, 1.0f));
    if (ImGui::Button("16-Step Seq")) {
        showSequencer_ = !showSequencer_;
    }
    if (showSequencer_) ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Open the 16-Step Chiptune Drum & Bass Sequencer.");
    }
    ImGui::SameLine();
    if (showSongStudio_) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.25f, 0.55f, 1.0f));
    if (ImGui::Button("Song Studio (10-Trk)")) {
        showSongStudio_ = !showSongStudio_;
    }
    if (showSongStudio_) ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Open the 10-Track Polymorph Song Sequencer (Chiptune / AdLib OPL2 / Robot Voice).");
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

    // Classic NES/C64 50/60 Hz Arpeggiator
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "ARPEGGIATOR (NES/C64)");
    ImGui::Separator();
    static constexpr const char* kArpModes[6] = {
        "Off", "Major (0-4-7)", "Minor (0-3-7)", "Octave (0-12)", "Fifth (0-7-12)", "Sus4 (0-5-7)"
    };
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("##ArpMode", &project_.params.arpMode, kArpModes, 6)) {
        markWaveformDirty(true);
    }
    if (project_.params.arpMode > 0) {
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##ArpRate", &project_.params.arpRateHz, 5.0f, 120.0f, "Arp Rate: %.0f Hz")) {
            markWaveformDirty(false);
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);
    }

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
    if (showSongStudio_) {
        audio_.setSongStepNote(selectedSongTrack_, songStepCursor_, midiNote);
        if (songStepRec_) {
            const int len = std::max(4, audio_.songSeqLength());
            songStepCursor_ = (songStepCursor_ + 1) % len;
        }
    }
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
    ImGui::Checkbox("Falling Notes", &showFallingNotes_);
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
            const int curMax = curMin + 36; // Full 37-key range (`..=, Q..\, A..')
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
                rebuildMidiNoteBars(song);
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
        rebuildMidiNoteBars(demo);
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
        static constexpr const char* kOffsetLabels[37] = {
            "`", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=",
            "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "[", "]", "\\",
            "A", "S", "D", "F", "G", "H", "J", "K", "L", ";", "'"
        };
        const int baseM = (pianoBaseOctave_ + 1) * 12;
        std::string targets;
        for (int m = 0; m < 128; ++m) {
            if (hasNote(tLo, tHi, m)) {
                if (!targets.empty()) targets += " + ";
                targets += formatMidiNoteWithSolfege(m);
                const int off = m - baseM;
                if (off >= 0 && off < 37) {
                    targets += " [";
                    targets += kOffsetLabels[off];
                    targets += "]";
                }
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
        ImGui::TextDisabled("MIDI: %s  |  Keys: [`..=] [Q..\\\\] [A..']  |  Oct: [Z/X]", loadedMidiTitle_.c_str());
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
    // Optional Synthesia Falling Notes Roll directly above the 37 keys
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float canvasW = std::max(300.0f, avail.x);
    const float totalCanvasH = std::max(54.0f, avail.y - 2.0f);
    const bool drawRoll = showFallingNotes_ && audio_.isMidiPlaying() && !midiNoteBars_.empty() && totalCanvasH > 120.0f;
    const float rollH = drawRoll ? 86.0f : 0.0f;
    const float canvasH = std::max(54.0f, totalCanvasH - rollH);
    const ImVec2 rollP0 = ImGui::GetCursorScreenPos();
    const ImVec2 p0(rollP0.x, rollP0.y + rollH);
    if (drawRoll) {
        ImGui::Dummy(ImVec2(canvasW, rollH));
    }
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
    static constexpr KeyMapHint kHints[37] = {
        {0, "`", ImGuiKey_GraveAccent}, {1, "1", ImGuiKey_1}, {2, "2", ImGuiKey_2}, {3, "3", ImGuiKey_3},
        {4, "4", ImGuiKey_4}, {5, "5", ImGuiKey_5}, {6, "6", ImGuiKey_6}, {7, "7", ImGuiKey_7},
        {8, "8", ImGuiKey_8}, {9, "9", ImGuiKey_9}, {10, "0", ImGuiKey_0}, {11, "-", ImGuiKey_Minus},
        {12, "=", ImGuiKey_Equal},
        {13, "Q", ImGuiKey_Q}, {14, "W", ImGuiKey_W}, {15, "E", ImGuiKey_E}, {16, "R", ImGuiKey_R},
        {17, "T", ImGuiKey_T}, {18, "Y", ImGuiKey_Y}, {19, "U", ImGuiKey_U}, {20, "I", ImGuiKey_I},
        {21, "O", ImGuiKey_O}, {22, "P", ImGuiKey_P}, {23, "[", ImGuiKey_LeftBracket},
        {24, "]", ImGuiKey_RightBracket}, {25, "\\", ImGuiKey_Backslash},
        {26, "A", ImGuiKey_A}, {27, "S", ImGuiKey_S}, {28, "D", ImGuiKey_D}, {29, "F", ImGuiKey_F},
        {30, "G", ImGuiKey_G}, {31, "H", ImGuiKey_H}, {32, "J", ImGuiKey_J}, {33, "K", ImGuiKey_K},
        {34, "L", ImGuiKey_L}, {35, ";", ImGuiKey_Semicolon}, {36, "'", ImGuiKey_Apostrophe}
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

    // Draw Synthesia Falling Notes Piano Roll above keys
    if (drawRoll) {
        dl->AddRectFilled(rollP0, ImVec2(rollP0.x + canvasW, rollP0.y + rollH), IM_COL32(14, 17, 26, 255));
        dl->AddLine(ImVec2(rollP0.x, rollP0.y + rollH - 1.0f), ImVec2(rollP0.x + canvasW, rollP0.y + rollH - 1.0f), IM_COL32(0, 210, 255, 160), 1.5f);
        dl->PushClipRect(rollP0, ImVec2(rollP0.x + canvasW, rollP0.y + rollH), true);

        static constexpr ImU32 kPitchColors[12] = {
            IM_COL32(0, 210, 255, 230),   // C  (Do)  - Cyan
            IM_COL32(80, 170, 255, 230),  // C#       - Light Blue
            IM_COL32(70, 225, 165, 230),  // D  (Re)  - Mint
            IM_COL32(120, 235, 120, 230), // D#       - Light Green
            IM_COL32(165, 235, 70, 230),  // E  (Mi)  - Lime
            IM_COL32(255, 175, 55, 230),  // F  (Fa)  - Amber
            IM_COL32(255, 130, 75, 230),  // F#       - Coral
            IM_COL32(255, 90, 145, 230),  // G  (Sol) - Pink
            IM_COL32(235, 95, 210, 230),  // G#       - Orchid
            IM_COL32(175, 115, 255, 230), // A  (La)  - Violet
            IM_COL32(130, 140, 255, 230), // A#       - Indigo
            IM_COL32(95, 200, 235, 230)   // B  (Si)  - Sky
        };

        const bool isLearnRoll = audio_.isMidiPlaying() && (audio_.midiMode() == MidiPlayMode::LearnWait);
        const double curPos = audio_.midiPositionSec();
        constexpr double kLookaheadSec = 2.5;
        for (const auto& bar : midiNoteBars_) {
            if (bar.endSec < curPos || bar.startSec > curPos + kLookaheadSec) continue;
            if (bar.midiNote < baseMidi || bar.midiNote >= baseMidi + kNumKeys) continue;

            float kx0 = 0.0f, kx1 = 0.0f;
            bool foundKey = false;
            for (const auto& bk : blacks) {
                if (bk.midi == bar.midiNote) { kx0 = bk.a.x + 1.0f; kx1 = bk.b.x - 1.0f; foundKey = true; break; }
            }
            if (!foundKey) {
                for (const auto& wk : whites) {
                    if (wk.midi == bar.midiNote) { kx0 = wk.a.x + 2.0f; kx1 = wk.b.x - 2.0f; foundKey = true; break; }
                }
            }
            if (!foundKey) continue;

            const float yBot = rollP0.y + rollH - static_cast<float>((bar.startSec - curPos) / kLookaheadSec) * rollH;
            const float yTop = rollP0.y + rollH - static_cast<float>((bar.endSec - curPos) / kLookaheadSec) * rollH;
            const float clampedTop = std::min(yBot - 5.0f, std::max(rollP0.y, yTop));
            const float clampedBot = std::min(rollP0.y + rollH, yBot);
            if (clampedBot <= clampedTop) continue;

            const bool isCurrentTarget = isLearnRoll && hasNote(tLo, tHi, bar.midiNote) && (bar.startSec <= curPos + 0.04);
            const bool isHeldTarget = isCurrentTarget && hasNote(hLo, hHi, bar.midiNote);
            ImU32 barCol = kPitchColors[bar.midiNote % 12];
            if (bar.isBass && !isCurrentTarget) {
                // Slightly softer shade for left-hand bass backing
                barCol = IM_COL32(165, 95, 195, 195);
            }
            if (isCurrentTarget) {
                barCol = isHeldTarget ? IM_COL32(60, 235, 110, 255) : IM_COL32(255, 215, 40, 255);
            }

            dl->AddRectFilled(ImVec2(kx0, clampedTop), ImVec2(kx1, clampedBot), barCol, 3.0f);
            if (isCurrentTarget) {
                dl->AddRect(ImVec2(kx0, clampedTop), ImVec2(kx1, clampedBot), IM_COL32(255, 255, 255, 255), 3.0f, 0, 2.0f);
            } else {
                dl->AddRect(ImVec2(kx0, clampedTop), ImVec2(kx1, clampedBot), IM_COL32(15, 18, 28, 180), 3.0f, 0, 1.0f);
            }
            if ((clampedBot - clampedTop) >= 13.0f && (kx1 - kx0) >= 16.0f) {
                char nLbl[12];
                formatNote(bar.midiNote, nLbl, sizeof(nLbl));
                dl->AddText(ImVec2(kx0 + 2.0f, clampedBot - 13.0f), IM_COL32(10, 14, 22, 240), nLbl);
            }
        }
        dl->PopClipRect();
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
            const ImU32 blueCol = (userActive || midiMelody || (inLearnMode && heldLearn))
                                ? IM_COL32(10, 35, 115, 255)
                                : IM_COL32(20, 95, 255, 255);
            dl->AddText(ImVec2(wk.a.x + whiteW * 0.34f, wk.b.y - 30.0f), blueCol, hint);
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
    dl->AddText(ImVec2(bk.a.x + blackW * 0.28f, bk.b.y - 16.0f), IM_COL32(95, 185, 255, 255), hint);
        }
    }
}

void StudioUI::rebuildMidiNoteBars(const MidiSong& song) {
    midiNoteBars_.clear();
    double activeStart[16][128]{};
    bool activeOn[16][128]{};
    for (const auto& ev : song.events) {
        const uint8_t ch = ev.channel & 0x0Fu;
        const uint8_t n = ev.data1 & 0x7Fu;
        if (ch == 9) continue; // skip percussion bars
        if (ev.type == 0x90u) {
            activeStart[ch][n] = ev.timeSec;
            activeOn[ch][n] = true;
        } else if (ev.type == 0x80u && activeOn[ch][n]) {
            activeOn[ch][n] = false;
            midiNoteBars_.push_back({activeStart[ch][n], std::max(activeStart[ch][n] + 0.08, ev.timeSec), n, (ch == 1 || n < 55)});
        }
    }
}

void StudioUI::drawSequencerWindow() {
    if (!showSequencer_) return;
    auto getPresetsDir = []() -> std::filesystem::path {
        std::filesystem::path dir;
#ifdef _WIN32
        char exePath[MAX_PATH] = "";
        if (GetModuleFileNameA(nullptr, exePath, MAX_PATH) > 0) {
            dir = std::filesystem::path(exePath).parent_path() / "presets";
        } else {
            dir = std::filesystem::current_path() / "presets";
        }
#else
        dir = std::filesystem::current_path() / "presets";
#endif
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        return dir;
    };

    ImGui::SetNextWindowSize(ImVec2(680.0f, 260.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("16-Step Chiptune Sequencer", &showSequencer_)) {
        bool playing = audio_.isSequencerPlaying();
        if (ImGui::Button(playing ? "Stop Seq" : "Play Seq")) {
            audio_.setSequencerPlaying(!playing);
        }
        ImGui::SameLine();
        float bpm = audio_.sequencerBpm();
        ImGui::SetNextItemWidth(140.0f);
        if (ImGui::SliderFloat("BPM", &bpm, 60.0f, 220.0f, "%.0f BPM")) {
            audio_.setSequencerBpm(bpm);
        }
        ImGui::SameLine();
        if (ImGui::Button("Save 16-Step")) {
#ifdef _WIN32
            const auto dir = getPresetsDir();
            const std::string initDir = dir.string();
            char fileBuf[512] = "pattern_01.pwseq.json";
            OPENFILENAMEA ofn{};
            ofn.lStructSize = sizeof(ofn);
            ofn.lpstrFilter = "PixelWave Seq (*.pwseq.json)\0*.pwseq.json\0JSON Files (*.json)\0*.json\0";
            ofn.lpstrFile = fileBuf;
            ofn.nMaxFile = sizeof(fileBuf);
            ofn.lpstrInitialDir = initDir.c_str();
            ofn.lpstrDefExt = "pwseq.json";
            ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
            if (GetSaveFileNameA(&ofn)) {
                nlohmann::json j;
                j["bpm"] = audio_.sequencerBpm();
                for (int tr = 0; tr < 4; ++tr) {
                    nlohmann::json row = nlohmann::json::array();
                    for (int st = 0; st < 16; ++st) row.push_back(audio_.sequencerStepActive(tr, st) ? 1 : 0);
                    j["tracks"].push_back(row);
                }
                nlohmann::json bnotes = nlohmann::json::array();
                for (int st = 0; st < 16; ++st) bnotes.push_back(audio_.sequencerBassNote(st));
                j["bass_notes"] = bnotes;
                std::ofstream ofs(fileBuf);
                if (ofs) {
                    ofs << j.dump(2);
                    setStatus(std::string("Saved 16-step pattern: ") + fileBuf);
                }
            }
#endif
        }
        ImGui::SameLine();
        if (ImGui::Button("Load 16-Step")) {
#ifdef _WIN32
            const auto dir = getPresetsDir();
            const std::string initDir = dir.string();
            char fileBuf[512] = "";
            OPENFILENAMEA ofn{};
            ofn.lStructSize = sizeof(ofn);
            ofn.lpstrFilter = "PixelWave Seq (*.pwseq.json)\0*.pwseq.json\0JSON Files (*.json)\0*.json\0";
            ofn.lpstrFile = fileBuf;
            ofn.nMaxFile = sizeof(fileBuf);
            ofn.lpstrInitialDir = initDir.c_str();
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (GetOpenFileNameA(&ofn)) {
                std::ifstream ifs(fileBuf);
                if (ifs) {
                    try {
                        auto j = nlohmann::json::parse(ifs);
                        if (j.contains("bpm")) audio_.setSequencerBpm(j["bpm"].get<float>());
                        if (j.contains("tracks") && j["tracks"].is_array()) {
                            for (int tr = 0; tr < 4 && tr < static_cast<int>(j["tracks"].size()); ++tr) {
                                for (int st = 0; st < 16 && st < static_cast<int>(j["tracks"][tr].size()); ++st) {
                                    audio_.setSequencerStep(tr, st, j["tracks"][tr][st].get<int>() != 0);
                                }
                            }
                        }
                        if (j.contains("bass_notes") && j["bass_notes"].is_array()) {
                            for (int st = 0; st < 16 && st < static_cast<int>(j["bass_notes"].size()); ++st) {
                                audio_.setSequencerBassNote(st, j["bass_notes"][st].get<int>());
                            }
                        }
                        setStatus(std::string("Loaded 16-step pattern: ") + fileBuf);
                    } catch (...) {
                        setStatus("Failed to parse 16-step pattern JSON.", true);
                    }
                }
            }
#endif
        }
        ImGui::SameLine();
        const int curStep = audio_.currentSequencerStep();
        ImGui::TextDisabled("Step %02d/16", curStep + 1);
        ImGui::Separator();

        static constexpr const char* kTrackNames[4] = {"Kick  ", "Snare ", "HiHat ", "Bass  "};
        for (int tr = 0; tr < 4; ++tr) {
            ImGui::Text("%s", kTrackNames[tr]);
            for (int st = 0; st < 16; ++st) {
                ImGui::SameLine();
                const bool active = audio_.sequencerStepActive(tr, st);
                const bool isPlayhead = playing && (curStep == st);
                ImVec4 col = active ? ImVec4(0.0f, 0.72f, 0.88f, 1.0f) : ImVec4(0.18f, 0.20f, 0.28f, 1.0f);
                if (isPlayhead) {
                    col = active ? ImVec4(1.0f, 0.82f, 0.22f, 1.0f) : ImVec4(0.38f, 0.42f, 0.52f, 1.0f);
                }
                ImGui::PushStyleColor(ImGuiCol_Button, col);
                char btnId[32];
                std::snprintf(btnId, sizeof(btnId), "%s##sq_%d_%d", active ? "X" : ".", tr, st);
                if (ImGui::Button(btnId, ImVec2(28.0f, 24.0f))) {
                    audio_.setSequencerStep(tr, st, !active);
                }
                ImGui::PopStyleColor();
            }
        }
    }
    ImGui::End();
}

void StudioUI::drawSongStudioWindow() {
    if (!showSongStudio_) return;

    auto getPresetsDir = []() -> std::filesystem::path {
        std::filesystem::path dir;
#ifdef _WIN32
        char exePath[MAX_PATH] = "";
        if (GetModuleFileNameA(nullptr, exePath, MAX_PATH) > 0) {
            dir = std::filesystem::path(exePath).parent_path() / "presets";
        } else {
            dir = std::filesystem::current_path() / "presets";
        }
#else
        dir = std::filesystem::current_path() / "presets";
#endif
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        return dir;
    };

    auto shortNote = [](int midi, char* out, size_t sz) {
        if (midi < 0) { std::snprintf(out, sz, "---"); return; }
        static constexpr const char* kN[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        std::snprintf(out, sz, "%s%d", kN[midi % 12], (midi / 12) - 1);
    };

    ImGui::SetNextWindowSize(ImVec2(1080.0f, 440.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("10-Track Polymorph Song Studio (Chiptune / AdLib / Robot)", &showSongStudio_)) {
        bool playing = audio_.isSongSeqPlaying();
        if (ImGui::Button(playing ? "Stop Song" : "Play Song")) {
            audio_.setSongSeqPlaying(!playing);
        }
        ImGui::SameLine();
        float bpm = audio_.songSeqBpm();
        ImGui::SetNextItemWidth(115.0f);
        if (ImGui::SliderFloat("##SongBpm", &bpm, 60.0f, 220.0f, "%.0f BPM")) {
            audio_.setSongSeqBpm(bpm);
        }
        ImGui::SameLine();
        int len = audio_.songSeqLength();
        ImGui::SetNextItemWidth(95.0f);
        if (ImGui::SliderInt("##SongLen", &len, 8, AudioEngine::kSongMaxSteps, "%d Steps")) {
            audio_.setSongSeqLength(len);
        }
        ImGui::SameLine();
        if (songStepRec_) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.16f, 0.20f, 1.0f));
        if (ImGui::Button(songStepRec_ ? "Step-Rec Keys: ON" : "Step-Rec Keys")) {
            songStepRec_ = !songStepRec_;
        }
        if (songStepRec_) ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("When ON, pressing any Piano/QWERTY key writes that note into the selected Track & Step cursor and advances.");

        ImGui::SameLine();
        if (ImGui::Button("Rest (---)")) {
            audio_.setSongStepNote(selectedSongTrack_, songStepCursor_, -1);
            songStepCursor_ = (songStepCursor_ + 1) % std::max(4, len);
        }
        ImGui::SameLine();
        if (ImGui::Button("Clear Trk")) {
            for (int st = 0; st < AudioEngine::kSongMaxSteps; ++st) {
                audio_.setSongStepNote(selectedSongTrack_, st, -1);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Save Song")) {
#ifdef _WIN32
            const auto dir = getPresetsDir();
            const std::string initDir = dir.string();
            char fileBuf[512] = "polymorph_song.pwsong.json";
            OPENFILENAMEA ofn{};
            ofn.lStructSize = sizeof(ofn);
            ofn.lpstrFilter = "PixelWave Song (*.pwsong.json)\0*.pwsong.json\0JSON Files (*.json)\0*.json\0";
            ofn.lpstrFile = fileBuf;
            ofn.nMaxFile = sizeof(fileBuf);
            ofn.lpstrInitialDir = initDir.c_str();
            ofn.lpstrDefExt = "pwsong.json";
            ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
            if (GetSaveFileNameA(&ofn)) {
                nlohmann::json j;
                j["bpm"] = audio_.songSeqBpm();
                j["length"] = audio_.songSeqLength();
                j["tracks"] = nlohmann::json::array();
                for (int tr = 0; tr < AudioEngine::kSongTracks; ++tr) {
                    int eng = 0, inst = 0, vol = 85;
                    bool muted = false;
                    audio_.getSongTrackConfig(tr, eng, inst, vol, muted);
                    nlohmann::json jt;
                    jt["engine"] = eng;
                    jt["instrument"] = inst;
                    jt["volume"] = vol;
                    jt["muted"] = muted;
                    jt["notes"] = nlohmann::json::array();
                    for (int st = 0; st < AudioEngine::kSongMaxSteps; ++st) {
                        jt["notes"].push_back(audio_.songStepNote(tr, st));
                    }
                    j["tracks"].push_back(jt);
                }
                std::ofstream ofs(fileBuf);
                if (ofs) {
                    ofs << j.dump(2);
                    setStatus(std::string("Saved 10-track song: ") + fileBuf);
                }
            }
#endif
        }
        ImGui::SameLine();
        if (ImGui::Button("Load Song")) {
#ifdef _WIN32
            const auto dir = getPresetsDir();
            const std::string initDir = dir.string();
            char fileBuf[512] = "";
            OPENFILENAMEA ofn{};
            ofn.lStructSize = sizeof(ofn);
            ofn.lpstrFilter = "PixelWave Song (*.pwsong.json)\0*.pwsong.json\0JSON Files (*.json)\0*.json\0";
            ofn.lpstrFile = fileBuf;
            ofn.nMaxFile = sizeof(fileBuf);
            ofn.lpstrInitialDir = initDir.c_str();
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (GetOpenFileNameA(&ofn)) {
                std::ifstream ifs(fileBuf);
                if (ifs) {
                    try {
                        auto j = nlohmann::json::parse(ifs);
                        if (j.contains("bpm")) audio_.setSongSeqBpm(j["bpm"].get<float>());
                        if (j.contains("length")) audio_.setSongSeqLength(j["length"].get<int>());
                        if (j.contains("tracks") && j["tracks"].is_array()) {
                            for (int tr = 0; tr < AudioEngine::kSongTracks && tr < static_cast<int>(j["tracks"].size()); ++tr) {
                                const auto& jt = j["tracks"][tr];
                                audio_.setSongTrackConfig(
                                    tr,
                                    jt.value("engine", 0),
                                    jt.value("instrument", 0),
                                    jt.value("volume", 85),
                                    jt.value("muted", false)
                                );
                                if (jt.contains("notes") && jt["notes"].is_array()) {
                                    for (int st = 0; st < AudioEngine::kSongMaxSteps && st < static_cast<int>(jt["notes"].size()); ++st) {
                                        audio_.setSongStepNote(tr, st, jt["notes"][st].get<int>());
                                    }
                                }
                            }
                        }
                        setStatus(std::string("Loaded 10-track song: ") + fileBuf);
                    } catch (...) {
                        setStatus("Failed to parse 10-track song JSON.", true);
                    }
                }
            }
#endif
        }

        const int curPlayStep = audio_.currentSongSeqStep();
        ImGui::Separator();

        ImGui::BeginChild("##SongTracksScroll", ImVec2(0.0f, 0.0f), false, ImGuiWindowFlags_HorizontalScrollbar);
        for (int tr = 0; tr < AudioEngine::kSongTracks; ++tr) {
            int eng = 0, inst = 0, vol = 85;
            bool muted = false;
            audio_.getSongTrackConfig(tr, eng, inst, vol, muted);
            const bool isSelTrk = (tr == selectedSongTrack_);

            char trLbl[24];
            std::snprintf(trLbl, sizeof(trLbl), "T%02d", tr + 1);
            if (isSelTrk) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.72f, 0.90f, 1.0f));
            if (ImGui::Button(trLbl, ImVec2(34.0f, 24.0f))) {
                selectedSongTrack_ = tr;
            }
            if (isSelTrk) ImGui::PopStyleColor();

            ImGui::SameLine();
            char mId[24];
            std::snprintf(mId, sizeof(mId), "%s##sm_%d", muted ? "M" : " ", tr);
            if (muted) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.70f, 0.18f, 0.22f, 1.0f));
            if (ImGui::Button(mId, ImVec2(22.0f, 24.0f))) {
                audio_.setSongTrackConfig(tr, eng, inst, vol, !muted);
            }
            if (muted) ImGui::PopStyleColor();

            ImGui::SameLine();
            static constexpr const char* kEngNames[3] = {"Chip", "AdLib", "Robot"};
            char engId[24];
            std::snprintf(engId, sizeof(engId), "##se_%d", tr);
            ImGui::SetNextItemWidth(68.0f);
            if (ImGui::Combo(engId, &eng, kEngNames, 3)) {
                const int maxI = (eng == 1) ? (kAdLibPatchCount - 1) : (eng == 2 ? (kRobotPresetCount - 1) : (static_cast<int>(WaveformType::Count) - 1));
                audio_.setSongTrackConfig(tr, eng, std::clamp(inst, 0, maxI), vol, muted);
            }

            ImGui::SameLine();
            char instId[24];
            std::snprintf(instId, sizeof(instId), "##si_%d", tr);
            ImGui::SetNextItemWidth(145.0f);
            const char* curInstName = (eng == 1) ? getAdLibPatch(inst).name
                                    : (eng == 2) ? robotPresetName(inst)
                                    : waveformName(static_cast<WaveformType>(std::clamp(inst, 0, static_cast<int>(WaveformType::Count) - 1)));
            if (ImGui::BeginCombo(instId, curInstName)) {
                const int count = (eng == 1) ? kAdLibPatchCount : (eng == 2 ? kRobotPresetCount : static_cast<int>(WaveformType::Count));
                for (int k = 0; k < count; ++k) {
                    const char* itemN = (eng == 1) ? getAdLibPatch(k).name
                                      : (eng == 2) ? robotPresetName(k)
                                      : waveformName(static_cast<WaveformType>(k));
                    if (ImGui::Selectable(itemN, k == inst)) {
                        audio_.setSongTrackConfig(tr, eng, k, vol, muted);
                    }
                }
                ImGui::EndCombo();
            }

            ImGui::SameLine();
            char volId[24];
            std::snprintf(volId, sizeof(volId), "##sv_%d", tr);
            ImGui::SetNextItemWidth(48.0f);
            if (ImGui::SliderInt(volId, &vol, 0, 100, "%d%%")) {
                audio_.setSongTrackConfig(tr, eng, inst, vol, muted);
            }

            for (int st = 0; st < len; ++st) {
                ImGui::SameLine();
                const int note = audio_.songStepNote(tr, st);
                const bool isPlayhead = playing && (curPlayStep == st);
                const bool isCursor = (tr == selectedSongTrack_ && st == songStepCursor_);
                ImVec4 col = (note >= 0) ? ImVec4(0.14f, 0.56f, 0.72f, 1.0f) : ImVec4(0.16f, 0.18f, 0.25f, 1.0f);
                if (isCursor) col = ImVec4(0.85f, 0.30f, 0.60f, 1.0f);
                if (isPlayhead) col = (note >= 0) ? ImVec4(1.0f, 0.82f, 0.22f, 1.0f) : ImVec4(0.36f, 0.40f, 0.50f, 1.0f);

                char nLbl[16];
                shortNote(note, nLbl, sizeof(nLbl));
                char cellId[32];
                std::snprintf(cellId, sizeof(cellId), "%s##sc_%d_%d", nLbl, tr, st);
                ImGui::PushStyleColor(ImGuiCol_Button, col);
                if (ImGui::Button(cellId, ImVec2(34.0f, 24.0f))) {
                    selectedSongTrack_ = tr;
                    songStepCursor_ = st;
                    if (note >= 0) {
                        lastPianoMidi_ = note;
                    }
                }
                if (ImGui::IsItemClicked(1)) {
                    audio_.setSongStepNote(tr, st, -1); // Right-click clears note
                }
                ImGui::PopStyleColor();
            }
        }
        ImGui::EndChild();
    }
    ImGui::End();
}

} // namespace pw