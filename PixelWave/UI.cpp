#include "UI.hpp"
#include "AdLibSynth.hpp"
#include "ExtraSynths.hpp"
#include "FileDialog.hpp"
#include "MidiPlayer.hpp"
#include "RobotVoiceSynth.hpp"
#include "SoundLabEngine.hpp"

#include "imgui.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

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
    project_.exportSettings.outputDir = (settings_.lastExportDir.empty() || settings_.lastExportDir == ".")
        ? ProjectManager::getExeWavDir()
        : settings_.lastExportDir;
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

    // Initialize 16 vibrant color-coded MPC Pads & Piano Roll defaults
    static constexpr const char* kDefPadNames[16] = {
        "Kick 808", "Snare", "Hi-Hat", "Laser", "Coin", "Powerup", "SID Bass", "YM Slap",
        "Pluck C4", "Pad E4", "SAM Hey", "Robot", "FM Bell", "Choir", "Siren", "Explosion"
    };
    static constexpr int kDefPadEng[16] = {1, 1, 1, 0, 0, 0, 5, 4, 6, 7, 3, 2, 4, 7, 0, 0};
    static constexpr int kDefPadPatch[16] = {128, 129, 130, 0, 0, 0, 4, 0, 0, 6, 0, 3, 4, 6, 0, 0};
    static constexpr int kDefPadMidi[16] = {36, 48, 60, 72, 76, 64, 36, 40, 60, 64, 52, 48, 72, 60, 79, 36};
    for (int i = 0; i < 16; ++i) {
        std::snprintf(mpcPads_[static_cast<size_t>(i)].label, 24, "%s", kDefPadNames[i]);
        mpcPads_[static_cast<size_t>(i)].engine = kDefPadEng[i];
        mpcPads_[static_cast<size_t>(i)].subPatch = kDefPadPatch[i];
        mpcPads_[static_cast<size_t>(i)].midi = kDefPadMidi[i];
        const float h = static_cast<float>(i) / 16.0f;
        ImGui::ColorConvertHSVtoRGB(h, 0.78f, 0.85f,
            mpcPads_[static_cast<size_t>(i)].r,
            mpcPads_[static_cast<size_t>(i)].g,
            mpcPads_[static_cast<size_t>(i)].b);
    }
    prAutoCutoff_.fill(8000.0f);
    instHarmonics_.fill(0.0f);
    instHarmonics_[0] = 0.85f;
    instHarmonics_[2] = 0.35f;
    instHarmonics_[4] = 0.15f;
    audio_.setMasterRack(masterRack_);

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
    if (io.WantTextInput || isInAppFileDialogOpen()) return;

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

    // Poll finished 10-second live recording -> save auto-incremented WAV to <exe_dir>/rec/
    if (audio_.hasFinishedRecording()) {
        std::vector<float> recBuf = audio_.takeRecordedBuffer();
        if (!recBuf.empty()) {
            const std::filesystem::path recDir(ProjectManager::getExeRecDir());
            std::error_code ec;
            std::filesystem::create_directories(recDir, ec);

            std::filesystem::path outPath;
            for (int idx = 1; idx <= 9999; ++idx) {
                char fname[32];
                std::snprintf(fname, sizeof(fname), "rec_%04d.wav", idx);
                auto cand = recDir / fname;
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

    // Poll Hardware MIDI Keyboard Input (routes to active synth/SoundLab + Learn Mode)
    {
        MidiHwEvent ev{};
        while (midiHw_.pollEvent(ev)) {
            if (ev.note < 128) hwMidiNoteDown_[ev.note] = ev.isNoteOn;
            audio_.setLearnKeyState(ev.note, ev.isNoteOn);
            const bool learnWait = audio_.isMidiPlaying() && (audio_.midiMode() == MidiPlayMode::LearnWait);
            if (ev.isNoteOn && !learnWait) {
                playPianoNote(ev.note);
            } else if (!ev.isNoteOn) {
                midiHw_.sendNoteOff(ev.channel, ev.note);
            }
        }
    }

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(static_cast<float>(windowWidth), static_cast<float>(windowHeight)));
    constexpr ImGuiWindowFlags kRootFlags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    ImGui::Begin("##PixelWaveRoot", nullptr, kRootFlags);

    const float totalW = ImGui::GetContentRegionAvail().x;
    const float totalH = ImGui::GetContentRegionAvail().y;
    const float topH = 72.0f;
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
    drawTrackerWindow();
    drawTrackerInstrumentsWindow();
    drawMpcPadsWindow();
    drawMasterRackWindow();
    drawPianoRollWindow();
    drawSfxPackGenWindow();
    drawInstrumentCreatorWindow();
    drawSoundLabWindow();
    drawProLabWindow();
    drawCrtVisualizerWindow();
    drawInAppFileDialog(nullptr);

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

    // Flashing Red 10s Record Button -> saves to <exe_dir>/rec/rec_XXXX.wav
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
                setStatus("Recording 10s live audio to rec/...");
            }
        }
        ImGui::PopStyleColor(2);
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Record up to 10 seconds of live audio and auto-save incremented WAV into the 'rec' folder next to the exe.");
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

    // Row 2: Super Studio & Custom Instrument Modules
    ImGui::TextColored(ImVec4(0.75f, 0.82f, 0.95f, 1.0f), "STUDIO:");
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
    ImGui::SameLine();
    if (showTracker_) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.14f, 0.18f, 1.0f));
    else ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.58f, 0.12f, 0.15f, 1.0f));
    if (ImGui::Button("Tracker")) {
        showTracker_ = !showTracker_;
        if (showTracker_) audio_.setTrackerSong(trackerSong_);
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Open the 16-Channel Tracker Song Editor (.MOD / .S3M / .XM / .IT / .PWTRK) fused with all 9 synth engines.");
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, showMpcPads_ ? ImVec4(0.95f, 0.60f, 0.12f, 1.0f) : ImVec4(0.68f, 0.42f, 0.08f, 1.0f));
    if (ImGui::Button("MPC Pads")) showMpcPads_ = !showMpcPads_;
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, showMasterRack_ ? ImVec4(0.12f, 0.76f, 0.56f, 1.0f) : ImVec4(0.08f, 0.52f, 0.38f, 1.0f));
    if (ImGui::Button("Master Rack")) showMasterRack_ = !showMasterRack_;
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, showPianoRoll_ ? ImVec4(0.58f, 0.28f, 0.94f, 1.0f) : ImVec4(0.40f, 0.18f, 0.68f, 1.0f));
    if (ImGui::Button("Piano Roll")) showPianoRoll_ = !showPianoRoll_;
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, showSfxPackGen_ ? ImVec4(0.96f, 0.38f, 0.16f, 1.0f) : ImVec4(0.68f, 0.25f, 0.10f, 1.0f));
    if (ImGui::Button("SFX Pack")) showSfxPackGen_ = !showSfxPackGen_;
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, showInstCreator_ ? ImVec4(0.66f, 0.22f, 0.96f, 1.0f) : ImVec4(0.45f, 0.14f, 0.68f, 1.0f));
    if (ImGui::Button("Custom Inst Maker")) showInstCreator_ = !showInstCreator_;
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(165.0f);
    if (ImGui::BeginCombo("##UserInstMenu", "User Instruments")) {
        int uCnt = 0;
        for (const auto& p : presets_.presets()) {
            if (p.category != "Custom Instruments") continue;
            ++uCnt;
            const bool sel = (project_.activePresetName == p.name);
            if (ImGui::Selectable(p.name.c_str(), sel)) {
                beforeSnapshotStereo_ = previewStereo_;
                project_.params = p.params;
                project_.activePresetName = p.name;
                activePresetId_ = p.id;
                if (!p.customSamplePath.empty()) {
                    auto sb = std::make_shared<SamplerBuffer>();
                    if (loadWavForSampler(p.customSamplePath, *sb, nullptr)) {
                        sb->rootMidi = p.params.samplerRootMidi;
                        sb->nativeBits = static_cast<int>(p.params.samplerBits);
                        sb->loopEnabled = p.customSampleLoop;
                        const double scale = static_cast<double>(sb->sampleRate) / static_cast<double>(std::max(8000, p.customSampleOrigRate));
                        sb->loopStart = static_cast<uint32_t>(std::llround(static_cast<double>(p.customSampleLoopStart) * scale));
                        sb->loopEnd = std::min<uint32_t>(static_cast<uint32_t>(sb->monoSamples.size()), static_cast<uint32_t>(std::llround(static_cast<double>(p.customSampleLoopEnd) * scale)));
                        setGlobalSamplerBuffer(sb);
                    }
                }
                if (project_.params.synthMode == SynthEngineMode::LoFiSampler) {
                    lastPianoMidi_ = project_.params.samplerRootMidi;
                }
                slSyncToPiano_ = false;
                markWaveformDirty(true);
                audio_.updateParams(project_.params);
                if (audio_.isMidiPlaying()) audio_.midiSetUseSelectedInstrument(true);
                setStatus("Loaded User Instrument: " + p.name);
            }
        }
        if (uCnt == 0) {
            ImGui::TextDisabled("No saved instruments yet.\nUse Custom Inst Maker to save!");
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, showSoundLab_ ? ImVec4(1.0f, 0.16f, 0.56f, 1.0f) : ImVec4(0.78f, 0.10f, 0.44f, 1.0f));
    if (ImGui::Button("SOUND LAB")) {
        showSoundLab_ = !showSoundLab_;
        if (showSoundLab_ && !slInitDone_) {
            slPresets_ = loadAllSoundLabPresets();
            if (!loadSoundLabAutosave(slPatch_)) slPatch_.initDefaultPatch();
            slPatchB_ = slPatch_;
            slUndo_.reset(slPatch_);
            std::snprintf(slNameBuf_, sizeof(slNameBuf_), "%s", slPatch_.name.c_str());
            slInitDone_ = true;
            slPreviewDirty_ = true;
            audio_.setSoundLabPatch(slPatch_);
        }
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    if (ImGui::BeginCombo("##SoundLabFast", "Sound Lab Menu", ImGuiComboFlags_NoPreview)) {
        if (!slInitDone_) {
            slPresets_ = loadAllSoundLabPresets();
            if (!loadSoundLabAutosave(slPatch_)) slPatch_.initDefaultPatch();
            slPatchB_ = slPatch_;
            slUndo_.reset(slPatch_);
            slInitDone_ = true;
        }
        auto fastGen = [&](const char* prompt, int cat) {
            slSeed_ = nextSoundLabEntropySeed();
            SoundLabPatch gp = generateSoundLabPatch(prompt, cat, slSeed_, slPatch_.durationSec);
            slApplyAndAudition(gp, true);
            showSoundLab_ = true;
        };
        if (ImGui::MenuItem("Open Sound Lab Window")) showSoundLab_ = true;
        ImGui::Separator();
        if (ImGui::MenuItem("Generate New Sound")) fastGen(slPromptBuf_, slGenCat_);
        if (ImGui::MenuItem("Generate New Bass")) fastGen("disco bass", 0);
        if (ImGui::MenuItem("Generate New Guitar")) fastGen("futuristic electric guitar", 3);
        if (ImGui::MenuItem("Generate New Drum")) fastGen("disco punch drum", 4);
        if (ImGui::MenuItem("Generate New Synth")) fastGen("1980s neon synth", 5);
        if (ImGui::MenuItem("Random Experimental Sound")) fastGen("random unexpected modular glitch", 7);
        ImGui::Separator();
        if (ImGui::BeginMenu("Load Preset")) {
            if (slPresets_.empty()) ImGui::TextDisabled("No saved presets yet");
            for (const auto& pr : slPresets_) {
                if (ImGui::MenuItem(pr.name.c_str())) {
                    slApplyAndAudition(pr, true);
                    showSoundLab_ = true;
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Recent Sounds")) {
            if (slRecent_.empty()) ImGui::TextDisabled("None yet");
            for (const auto& rc : slRecent_) {
                if (ImGui::MenuItem(rc.name.c_str())) {
                    slApplyAndAudition(rc, true);
                    showSoundLab_ = true;
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Favorites")) {
            int fc = 0;
            for (const auto& pr : slPresets_) {
                if (!pr.favorite) continue;
                ++fc;
                if (ImGui::MenuItem(pr.name.c_str())) {
                    slApplyAndAudition(pr, true);
                    showSoundLab_ = true;
                }
            }
            if (fc == 0) ImGui::TextDisabled("No favorites yet");
            ImGui::EndMenu();
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, showProLab_ ? ImVec4(0.98f, 0.68f, 0.08f, 1.0f) : ImVec4(0.72f, 0.46f, 0.06f, 1.0f));
    if (ImGui::Button("PRO LAB")) {
        showProLab_ = !showProLab_;
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Open PRO LAB: Pixel-to-Wave, Sound DNA Breeder, Audio->8-Bit Demake, Full Song Composer, Game of Life + Euclidean, Era Remixer & Game-Dev/Chip Exporters (.H/.PY/.CS/.GD/.DRO/.VGM)");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, showCrtVisualizer_ ? ImVec4(0.05f, 0.85f, 0.92f, 1.0f) : ImVec4(0.06f, 0.48f, 0.58f, 1.0f));
    if (ImGui::Button("CRT 3D Viz")) {
        showCrtVisualizer_ = !showCrtVisualizer_;
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Open Live Retro CRT / 3D Spectral Waterfall, Lissajous Laser & 16-Ch Neon Visualizer");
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
                slSyncToPiano_ = false;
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
    } else if (project_.params.synthMode == SynthEngineMode::SamTTS) {
        ImGui::TextDisabled("SAM Text-to-Speech (press Enter or Speak!):");
        ImGui::SetNextItemWidth(-1.0f);
        const bool enterSpeak = ImGui::InputTextWithHint(
            "##SamText",
            "Type phrase (e.g. end world)...",
            project_.params.samText.data(),
            project_.params.samText.size(),
            ImGuiInputTextFlags_EnterReturnsTrue
        );
        if (ImGui::IsItemEdited()) {
            markWaveformDirty(false);
        }
        if (ImGui::IsItemDeactivatedAfterEdit() && !enterSpeak) {
            SamSpeechSynth tmp;
            tmp.setText(project_.params.samText.data(), project_.params.samSpeed);
            project_.params.set(ParamId::SoundDuration, static_cast<float>(std::clamp(tmp.recommendedDurationSec() + 0.15, 0.25, 10.0)));
            undoStack_.push(project_.params);
            markWaveformDirty(true);
        }
        if (enterSpeak || ImGui::Button("Speak!", ImVec2(-1.0f, 0.0f))) {
            SamSpeechSynth tmp;
            tmp.setText(project_.params.samText.data(), project_.params.samSpeed);
            project_.params.set(ParamId::SoundDuration, static_cast<float>(std::clamp(tmp.recommendedDurationSec() + 0.15, 0.25, 10.0)));
            undoStack_.push(project_.params);
            markWaveformDirty(true);
            audio_.restart();
        }
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##SamSpd", &project_.params.samSpeed, 0.4f, 2.5f, "Speed: %.2fx")) markWaveformDirty(false);
        if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##SamMouth", &project_.params.samMouth, 0.0f, 100.0f, "Mouth: %.0f%%")) markWaveformDirty(false);
        if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##SamThroat", &project_.params.samThroat, 0.0f, 100.0f, "Throat: %.0f%%")) markWaveformDirty(false);
        if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);
    } else if (project_.params.synthMode == SynthEngineMode::GenesisYM2612) {
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##YmPatch", ym2612PatchName(project_.params.ymPatchIndex))) {
            for (int i = 0; i < kYm2612PatchCount; ++i) {
                if (ImGui::Selectable(ym2612PatchName(i), i == project_.params.ymPatchIndex)) {
                    beforeSnapshotStereo_ = previewStereo_;
                    project_.params.ymPatchIndex = i;
                    markWaveformDirty(true);
                    if (audio_.isMidiPlaying()) audio_.midiSetUseSelectedInstrument(true);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::TextDisabled("YM2612 4-Op FM | 8 Algorithms | 9-bit DAC");
    } else if (project_.params.synthMode == SynthEngineMode::C64SID) {
        static constexpr const char* kSidWaves[7] = {"Sawtooth", "Pulse", "Triangle", "LFSR Noise", "Tri + Saw", "Pulse + Saw", "Tri + Pulse + Saw"};
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##SidWave", &project_.params.sidWaveform, kSidWaves, 7)) markWaveformDirty(true);
        static constexpr const char* kSidFilters[3] = {"Filter: Low-Pass", "Filter: Band-Pass", "Filter: High-Pass"};
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##SidFilt", &project_.params.sidFilterMode, kSidFilters, 3)) markWaveformDirty(true);
        if (ImGui::Checkbox("SID Ring Modulation", &project_.params.sidRingMod)) markWaveformDirty(true);
    } else if (project_.params.synthMode == SynthEngineMode::KarplusString) {
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##KpDamp", &project_.params.karplusDamping, 0.0f, 100.0f, "Damping: %.0f%%")) markWaveformDirty(false);
        if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##KpBright", &project_.params.karplusBright, 0.0f, 100.0f, "Pluck Bright: %.0f%%")) markWaveformDirty(false);
        if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);
    } else if (project_.params.synthMode == SynthEngineMode::WavetableMorph) {
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##WtBank", wavetableBankName(project_.params.wtBankIndex))) {
            for (int i = 0; i < kWavetableBankCount; ++i) {
                if (ImGui::Selectable(wavetableBankName(i), i == project_.params.wtBankIndex)) {
                    project_.params.wtBankIndex = i;
                    markWaveformDirty(true);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##WtPos", &project_.params.wtPos, 0.0f, 100.0f, "Wave Pos: %.0f%%")) markWaveformDirty(false);
        if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##WtScan", &project_.params.wtScanSpeed, 0.0f, 100.0f, "Scan LFO: %.0f%%")) markWaveformDirty(false);
        if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);
    } else if (project_.params.synthMode == SynthEngineMode::LoFiSampler) {
        auto curBuf = getGlobalSamplerBuffer();
        ImGui::TextDisabled("Sample: %s", curBuf ? curBuf->fileName.c_str() : "Built-In Retro Hit");
        if (ImGui::Button("Load .WAV Sample", ImVec2(-1.0f, 0.0f))) {
            requestOpenFile(
                "Load Sample (.wav / .mp3)",
                {{"Audio Files (*.wav;*.mp3)", "*.wav;*.mp3"}, {"All Files (*.*)", "*.*"}},
                ProjectManager::getExeWavDir(),
                [this](const std::string& fileBuf) {
                    auto loaded = std::make_shared<SamplerBuffer>();
                    std::string err;
                    if (loadWavForSampler(fileBuf, *loaded, &err)) {
                        setGlobalSamplerBuffer(loaded);
                        markWaveformDirty(false);
                        audio_.restart();
                        setStatus("Loaded sample: " + loaded->fileName);
                    } else {
                        setStatus("Sample load failed: " + err, true);
                    }
                }
            );
        }
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##SmpBits", &project_.params.samplerBits, 2.0f, 16.0f, "DPCM Bits: %.0f-bit")) markWaveformDirty(false);
        if (ImGui::IsItemDeactivatedAfterEdit()) undoStack_.push(project_.params);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderInt("##SmpRoot", &project_.params.samplerRootMidi, 24, 84, "Root MIDI: %d")) markWaveformDirty(false);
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

    // Dual-Layer / Voice Splitter ("Super Synth")
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.98f, 0.32f, 0.72f, 1.0f), "DUAL-LAYER SUPER SYNTH");
    ImGui::Separator();
    if (ImGui::Checkbox("Enable Layer B", &project_.params.dualLayerEnabled)) {
        markWaveformDirty(true);
    }
    if (project_.params.dualLayerEnabled) {
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##DualEng", synthEngineModeName(static_cast<SynthEngineMode>(project_.params.dualEngine)))) {
            for (int e = 0; e < static_cast<int>(SynthEngineMode::Count); ++e) {
                const auto sm = static_cast<SynthEngineMode>(e);
                if (ImGui::Selectable(synthEngineModeName(sm), e == project_.params.dualEngine)) {
                    project_.params.dualEngine = e;
                    markWaveformDirty(true);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderInt("##DualPatch", &project_.params.dualSubPatch, 0, 15, "Layer B Patch: %d")) markWaveformDirty(false);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderInt("##DualDetune", &project_.params.dualDetuneSemis, -24, 24, "Layer B Pitch: %+d st")) markWaveformDirty(false);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##DualMix", &project_.params.dualMixPct, 0.0f, 100.0f, "Layer B Mix: %.0f%%")) markWaveformDirty(false);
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

    // 2. Frequency Spectrum & Retro Visualizers
    static constexpr const char* kScopeLabels[4] = {"Spectrum", "2D Lissajous", "32-LED Bars", "16-Ch Tracker VU"};
    for (int i = 0; i < 4; ++i) {
        if (i > 0) ImGui::SameLine();
        const bool sel = (scopeMode_ == i);
        if (sel) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.65f, 0.78f, 1.0f));
        if (ImGui::SmallButton(kScopeLabels[i])) scopeMode_ = i;
        if (sel) ImGui::PopStyleColor();
    }

    if (scopeMode_ == 0) {
        float scopeBuf[256]{};
        audio_.copyScopeSamples(scopeBuf, 256);
        WaveformRenderer::drawSpectrumAndMeters(
            spectrumDb_, metrics_,
            audio_.meterPeakL(), audio_.meterPeakR(),
            audio_.meterRmsL(), audio_.meterRmsR(),
            scopeBuf, 256, audio_.isPlaying()
        );
    } else {
        const float vizW = std::max(120.0f, ImGui::GetContentRegionAvail().x);
        const float vizH = 148.0f;
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const ImVec2 p1(p0.x + vizW, p0.y + vizH);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p0, p1, IM_COL32(10, 14, 22, 255), 6.0f);
        dl->AddRect(p0, p1, IM_COL32(30, 180, 210, 140), 6.0f);

        if (scopeMode_ == 1) {
            // 2D Lissajous X-Y Stereo Vector Scope
            float sL[256]{}, sR[256]{};
            audio_.copyScopeStereo(sL, sR, 256);
            const float cx = p0.x + vizW * 0.5f;
            const float cy = p0.y + vizH * 0.5f;
            const float rad = std::min(vizW, vizH) * 0.42f;
            dl->AddLine(ImVec2(cx, p0.y + 6.0f), ImVec2(cx, p1.y - 6.0f), IM_COL32(40, 60, 80, 100));
            dl->AddLine(ImVec2(p0.x + 6.0f, cy), ImVec2(p1.x - 6.0f, cy), IM_COL32(40, 60, 80, 100));
            for (int i = 1; i < 256; ++i) {
                const float x0 = cx + (sL[i - 1] - sR[i - 1]) * 0.707f * rad;
                const float y0 = cy - (sL[i - 1] + sR[i - 1]) * 0.707f * rad;
                const float x1 = cx + (sL[i] - sR[i]) * 0.707f * rad;
                const float y1 = cy - (sL[i] + sR[i]) * 0.707f * rad;
                dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(50, 255, 160, 200), 1.6f);
            }
        } else if (scopeMode_ == 2) {
            // 32-Band Retro LED Spectrum Analyzer with Peak-Hold Caps
            const float pad = 8.0f;
            const float barW = (vizW - pad * 2.0f) / 32.0f;
            for (int b = 0; b < 32; ++b) {
                float mag = 0.0f;
                if (!spectrumDb_.empty()) {
                    const size_t idx = static_cast<size_t>(b) * spectrumDb_.size() / 32u;
                    mag = std::clamp((spectrumDb_[std::min(idx, spectrumDb_.size() - 1)] + 60.0f) / 60.0f, 0.0f, 1.0f);
                }
                const float liveBoost = std::clamp((audio_.meterPeakL() + audio_.meterPeakR()) * 0.65f, 0.05f, 1.2f);
                const float lvl = std::clamp(mag * liveBoost, 0.0f, 1.0f);
                ledPeakHold_[static_cast<size_t>(b)] = std::max(lvl, ledPeakHold_[static_cast<size_t>(b)] - 0.015f);

                const int segs = 12;
                const int lit = static_cast<int>(lvl * segs);
                const float bx = p0.x + pad + b * barW;
                for (int s = 0; s < lit; ++s) {
                    const float sy1 = p1.y - 6.0f - (static_cast<float>(s) / segs) * (vizH - 14.0f);
                    const float sy0 = p1.y - 6.0f - (static_cast<float>(s + 0.8f) / segs) * (vizH - 14.0f);
                    const ImU32 col = (s >= 9) ? IM_COL32(255, 65, 85, 255) : ((s >= 6) ? IM_COL32(255, 210, 50, 255) : IM_COL32(40, 240, 140, 255));
                    dl->AddRectFilled(ImVec2(bx + 1.0f, sy0), ImVec2(bx + barW - 2.0f, sy1), col, 1.0f);
                }
                const float capY = p1.y - 6.0f - ledPeakHold_[static_cast<size_t>(b)] * (vizH - 14.0f);
                dl->AddRectFilled(ImVec2(bx + 1.0f, capY - 2.0f), ImVec2(bx + barW - 2.0f, capY), IM_COL32(0, 235, 255, 255));
            }
        } else {
            // 16-Channel Tracker VU Bars
            const float pad = 10.0f;
            const float barW = (vizW - pad * 2.0f) / 16.0f;
            for (int c = 0; c < 16; ++c) {
                const float pk = std::clamp(audio_.trackerChannelPeak(c) * 1.4f, 0.0f, 1.0f);
                const float bx = p0.x + pad + c * barW;
                const float bh = pk * (vizH - 22.0f);
                dl->AddRectFilled(ImVec2(bx + 2.0f, p1.y - 16.0f - bh), ImVec2(bx + barW - 3.0f, p1.y - 16.0f),
                                  (pk > 0.8f) ? IM_COL32(255, 70, 90, 255) : IM_COL32(255, 165, 40, 255), 2.0f);
                char chNum[4];
                std::snprintf(chNum, sizeof(chNum), "%X", c + 1);
                dl->AddText(ImVec2(bx + barW * 0.35f, p1.y - 14.0f), IM_COL32(180, 195, 220, 220), chNum);
            }
        }
        ImGui::Dummy(ImVec2(vizW, vizH));
    }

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
        ImGui::SameLine();
        if (ImGui::Button("Browse...##ExpDir")) {
            requestSelectFolder(
                "Select Export Output Folder",
                exportDirBuf_,
                [this](const std::string& dir) {
                    copyStr(exportDirBuf_, sizeof(exportDirBuf_), dir);
                },
                "ExportAudio"
            );
        }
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
        drawInAppFileDialog("ExportAudio");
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
        drawInAppFileDialog("ExportAudio");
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
        ImGui::SameLine();
        if (ImGui::Button("Browse...##ProjSave")) {
            requestSaveFile(
                "Save Project As",
                projectPathBuf_,
                {{"PixelWave Project (*.pws.json)", "*.pws.json"}, {"JSON Files (*.json)", "*.json"}},
                "pws.json",
                settings_.lastProjectDir,
                [this](const std::string& p) {
                    copyStr(projectPathBuf_, sizeof(projectPathBuf_), p);
                },
                "SaveProject"
            );
        }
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
        drawInAppFileDialog("SaveProject");
        ImGui::EndPopup();
    }

    if (openProjectLoadPopup_) {
        ImGui::OpenPopup("Open Project");
        openProjectLoadPopup_ = false;
    }
    if (ImGui::BeginPopupModal("Open Project", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::InputText("Project File Path", projectPathBuf_, sizeof(projectPathBuf_));
        ImGui::SameLine();
        if (ImGui::Button("Browse...##ProjOpen")) {
            requestOpenFile(
                "Open Project",
                {{"PixelWave Project (*.pws.json)", "*.pws.json"}, {"JSON Files (*.json)", "*.json"}, {"All Files (*.*)", "*.*"}},
                settings_.lastProjectDir,
                [this](const std::string& p) {
                    copyStr(projectPathBuf_, sizeof(projectPathBuf_), p);
                },
                "OpenProject"
            );
        }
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
        drawInAppFileDialog("OpenProject");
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
    midiHw_.sendNoteOn(0, static_cast<uint8_t>(midiNote), 100);
    if (slSyncToPiano_) {
        audio_.soundLabPlay(midiNote);
    } else if ((showTracker_ || showTrackerInstruments_) && trackerUseInstOnKeys_) {
        auditionTrackerInstrument(trackerInstCursor_, midiNote);
    } else {
        audio_.triggerLivePianoNote(midiNote);
    }
    if (showSongStudio_) {
        audio_.setSongStepNote(selectedSongTrack_, songStepCursor_, midiNote);
        if (songStepRec_) {
            const int len = std::max(4, audio_.songSeqLength());
            songStepCursor_ = (songStepCursor_ + 1) % len;
        }
    }
    if (showTracker_ && trackerRecMode_ && !trackerSong_.orderList.empty() && !trackerSong_.patterns.empty()) {
        const int ord = std::clamp(trackerOrderCursor_, 0, static_cast<int>(trackerSong_.orderList.size()) - 1);
        const int patIdx = std::clamp(trackerSong_.orderList[static_cast<size_t>(ord)], 0, static_cast<int>(trackerSong_.patterns.size()) - 1);
        auto& pat = trackerSong_.patterns[static_cast<size_t>(patIdx)];
        const int r = std::clamp(trackerRowCursor_, 0, pat.rows - 1);
        const int c = std::clamp(trackerChanCursor_, 0, pat.channels - 1);
        auto& cell = pat.at(r, c);
        cell.note = midiToTrackerNote(midiNote);
        cell.inst = static_cast<uint8_t>(std::clamp(trackerInstCursor_, 1, kMaxTrackerInstruments));
        trackerRowCursor_ = (r + std::max(0, trackerEditStep_)) % pat.rows;
        audio_.setTrackerSong(trackerSong_);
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
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    {
        const auto& ins = midiHw_.inputDeviceNames();
        const char* inPreview = (midiHw_.activeInputIndex() >= 0 && midiHw_.activeInputIndex() < static_cast<int>(ins.size()))
            ? ins[static_cast<size_t>(midiHw_.activeInputIndex())].c_str() : "None";
        ImGui::SetNextItemWidth(135.0f);
        if (ImGui::BeginCombo("MIDI In##HwIn", inPreview)) {
            if (ImGui::Selectable("None", midiHw_.activeInputIndex() < 0)) midiHw_.closeInput();
            for (int i = 0; i < static_cast<int>(ins.size()); ++i) {
                if (ImGui::Selectable(ins[static_cast<size_t>(i)].c_str(), i == midiHw_.activeInputIndex())) {
                    midiHw_.openInput(i);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        const auto& outs = midiHw_.outputDeviceNames();
        const char* outPreview = (midiHw_.activeOutputIndex() >= 0 && midiHw_.activeOutputIndex() < static_cast<int>(outs.size()))
            ? outs[static_cast<size_t>(outs.size() > 0 ? midiHw_.activeOutputIndex() : 0)].c_str() : "None";
        if (midiHw_.activeOutputIndex() < 0 || midiHw_.activeOutputIndex() >= static_cast<int>(outs.size())) outPreview = "None";
        ImGui::SetNextItemWidth(135.0f);
        if (ImGui::BeginCombo("MIDI Out##HwOut", outPreview)) {
            if (ImGui::Selectable("None", midiHw_.activeOutputIndex() < 0)) midiHw_.closeOutput();
            for (int i = 0; i < static_cast<int>(outs.size()); ++i) {
                if (ImGui::Selectable(outs[static_cast<size_t>(i)].c_str(), i == midiHw_.activeOutputIndex())) {
                    midiHw_.openOutput(i);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Scan MIDI")) {
            midiHw_.refreshDevices();
        }
        if (slSyncToPiano_) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.25f, 0.65f, 1.0f), "[SoundLab->Piano]");
        }
    }

    // Header row 2: MIDI Player + Mode 1 (Auto Play) / Mode 2 (Learn / Wait Key)
    if (ImGui::Button("Load .MID")) {
        requestOpenFile(
            "Load MIDI File",
            {{"MIDI Files (*.mid;*.midi)", "*.mid;*.midi"}, {"All Files (*.*)", "*.*"}},
            "",
            [this](const std::string& fileBuf) {
                MidiSong song;
                std::string err;
                if (MidiParser::loadFromFile(fileBuf, song, &err)) {
                    loadedMidiSong_ = song;
                    loadedMidiTitle_ = song.title;
                    rebuildMidiNoteBars(song);
                    audio_.loadMidiSong(song);
                    audio_.midiPlay();
                    setStatus("Loaded MIDI: " + song.title);
                } else {
                    setStatus("MIDI Load Error: " + err, true);
                }
            }
        );
    }
    ImGui::SameLine();
    if (ImGui::Button("Demo Song")) {
        MidiSong demo = MidiParser::createBuiltInDemo();
        loadedMidiSong_ = demo;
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
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.14f, 0.18f, 1.0f));
    if (ImGui::Button("-> Tracker")) {
        if (!loadedMidiSong_.valid()) {
            loadedMidiSong_ = MidiParser::createBuiltInDemo();
            loadedMidiTitle_ = loadedMidiSong_.title;
            rebuildMidiNoteBars(loadedMidiSong_);
            audio_.loadMidiSong(loadedMidiSong_);
        }
        TrackerSong conv;
        if (convertMidiToTracker(loadedMidiSong_, conv)) {
            audio_.trackerStop();
            trackerSong_ = std::move(conv);
            std::snprintf(trackerTitleBuf_, sizeof(trackerTitleBuf_), "%s", trackerSong_.title.c_str());
            trackerOrderCursor_ = 0;
            trackerRowCursor_ = 0;
            trackerChanCursor_ = 0;
            audio_.setTrackerSong(trackerSong_);
            showTracker_ = true;
            setStatus("Converted MIDI to Tracker: " + trackerSong_.title);
        }
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Convert the loaded MIDI song into the Red Tracker Editor.");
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
        if (io.WantTextInput || io.KeyCtrl || io.KeyAlt || isInAppFileDialogOpen()) return false;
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
        const bool userActive = (wk.midi == mouseHeldMidi) || isKeyHeldOnPc(wk.offset) || (wk.midi >= 0 && wk.midi < 128 && hwMidiNoteDown_[static_cast<size_t>(wk.midi)]);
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
        std::filesystem::path dir(ProjectManager::getWritableAppSubdir("presets"));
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
            const auto dir = getPresetsDir();
            requestSaveFile(
                "Save 16-Step Pattern",
                "pattern_01.pwseq.json",
                {{"PixelWave Seq (*.pwseq.json)", "*.pwseq.json"}, {"JSON Files (*.json)", "*.json"}},
                "pwseq.json",
                dir.string(),
                [this](const std::string& fileBuf) {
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
                        setStatus("Saved 16-step pattern: " + fileBuf);
                    } else {
                        setStatus("Failed to write 16-step pattern: " + fileBuf, true);
                    }
                }
            );
        }
        ImGui::SameLine();
        if (ImGui::Button("Load 16-Step")) {
            const auto dir = getPresetsDir();
            requestOpenFile(
                "Load 16-Step Pattern",
                {{"PixelWave Seq (*.pwseq.json)", "*.pwseq.json"}, {"JSON Files (*.json)", "*.json"}},
                dir.string(),
                [this](const std::string& fileBuf) {
                    std::error_code ec;
                    if (!std::filesystem::is_regular_file(fileBuf, ec) || ec) {
                        setStatus("Cannot read pattern file: " + fileBuf, true);
                        return;
                    }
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
                            setStatus("Loaded 16-step pattern: " + fileBuf);
                        } catch (...) {
                            setStatus("Failed to parse 16-step pattern JSON.", true);
                        }
                    }
                }
            );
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
        std::filesystem::path dir(ProjectManager::getWritableAppSubdir("presets"));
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
        if (ImGui::Button("Use Last Sound -> Trk")) {
            int eng = 0, instIdx = 0;
            switch (project_.params.synthMode) {
                case SynthEngineMode::Chiptune: eng = 0; instIdx = static_cast<int>(project_.params.primaryWaveform); break;
                case SynthEngineMode::AdLibOPL2: eng = 1; instIdx = project_.params.oplPatchIndex; break;
                case SynthEngineMode::RobotVoice: eng = 2; instIdx = project_.params.robotPresetType; break;
                case SynthEngineMode::SamTTS: eng = 3; break;
                case SynthEngineMode::GenesisYM2612: eng = 4; instIdx = project_.params.ymPatchIndex; break;
                case SynthEngineMode::C64SID: eng = 5; instIdx = project_.params.sidWaveform; break;
                case SynthEngineMode::KarplusString: eng = 6; break;
                case SynthEngineMode::WavetableMorph: eng = 7; instIdx = project_.params.wtBankIndex; break;
                case SynthEngineMode::LoFiSampler: eng = 8; break;
                default: break;
            }
            audio_.setSongTrackConfig(selectedSongTrack_, eng, instIdx, 95, false);
            audio_.setSongTrackSample(selectedSongTrack_, (eng == 8) ? getGlobalSamplerBuffer() : nullptr);
            setStatus("Assigned last sound (" + project_.activePresetName + ") to Track T" + std::to_string(selectedSongTrack_ + 1));
        }
        ImGui::SameLine();
        if (ImGui::Button("Save Song")) {
            const auto dir = getPresetsDir();
            requestSaveFile(
                "Save 10-Track Polymorph Song",
                "polymorph_song.pwsong.json",
                {{"PixelWave Song (*.pwsong.json)", "*.pwsong.json"}, {"JSON Files (*.json)", "*.json"}},
                "pwsong.json",
                dir.string(),
                [this](const std::string& fileBuf) {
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
                        setStatus("Saved 10-track song: " + fileBuf);
                    } else {
                        setStatus("Failed to write 10-track song: " + fileBuf, true);
                    }
                }
            );
        }
        ImGui::SameLine();
        if (ImGui::Button("Load Song")) {
            const auto dir = getPresetsDir();
            requestOpenFile(
                "Load 10-Track Polymorph Song",
                {{"PixelWave Song (*.pwsong.json)", "*.pwsong.json"}, {"JSON Files (*.json)", "*.json"}},
                dir.string(),
                [this](const std::string& fileBuf) {
                    std::error_code ec;
                    if (!std::filesystem::is_regular_file(fileBuf, ec) || ec) {
                        setStatus("Cannot read song file: " + fileBuf, true);
                        return;
                    }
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
                            setStatus("Loaded 10-track song: " + fileBuf);
                        } catch (...) {
                            setStatus("Failed to parse 10-track song JSON.", true);
                        }
                    }
                }
            );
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
            static constexpr const char* kEngNames[9] = {"Chip", "AdLib", "Robot", "SAM", "YM2612", "SID", "Karplus", "Wave", "Sample"};
            char engId[24];
            std::snprintf(engId, sizeof(engId), "##se_%d", tr);
            ImGui::SetNextItemWidth(74.0f);
            if (ImGui::Combo(engId, &eng, kEngNames, 9)) {
                const int maxI = (eng == 1) ? (kAdLibPatchCount - 1)
                               : (eng == 2) ? (kRobotPresetCount - 1)
                               : (eng == 4) ? (kYm2612PatchCount - 1)
                               : (eng == 5) ? 6
                               : (eng == 7) ? (kWavetableBankCount - 1)
                               : (eng == 0) ? (static_cast<int>(WaveformType::Count) - 1) : 0;
                audio_.setSongTrackConfig(tr, eng, std::clamp(inst, 0, maxI), vol, muted);
            }

            ImGui::SameLine();
            char instId[24];
            std::snprintf(instId, sizeof(instId), "##si_%d", tr);
            ImGui::SetNextItemWidth(145.0f);
            static constexpr const char* kSidW[7] = {"Saw", "Pulse", "Tri", "Noise", "Tri+Saw", "Pulse+Saw", "Tri+Pls+Saw"};
            const char* curInstName = (eng == 1) ? getAdLibPatch(inst).name
                                    : (eng == 2) ? robotPresetName(inst)
                                    : (eng == 3) ? "SAM Speech"
                                    : (eng == 4) ? ym2612PatchName(inst)
                                    : (eng == 5) ? kSidW[std::clamp(inst, 0, 6)]
                                    : (eng == 6) ? "Plucked String"
                                    : (eng == 7) ? wavetableBankName(inst)
                                    : (eng == 8) ? "DPCM Sampler"
                                    : waveformName(static_cast<WaveformType>(std::clamp(inst, 0, static_cast<int>(WaveformType::Count) - 1)));
            if (ImGui::BeginCombo(instId, curInstName)) {
                const int count = (eng == 1) ? kAdLibPatchCount
                                : (eng == 2) ? kRobotPresetCount
                                : (eng == 4) ? kYm2612PatchCount
                                : (eng == 5) ? 7
                                : (eng == 7) ? kWavetableBankCount
                                : (eng == 0) ? static_cast<int>(WaveformType::Count) : 1;
                for (int k = 0; k < count; ++k) {
                    const char* itemN = (eng == 1) ? getAdLibPatch(k).name
                                      : (eng == 2) ? robotPresetName(k)
                                      : (eng == 4) ? ym2612PatchName(k)
                                      : (eng == 5) ? kSidW[k]
                                      : (eng == 7) ? wavetableBankName(k)
                                      : (eng == 0) ? waveformName(static_cast<WaveformType>(k)) : curInstName;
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

void StudioUI::drawTrackerWindow() {
    if (!showTracker_) return;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.14f, 0.04f, 0.05f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.19f, 0.05f, 0.06f, 0.95f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.45f, 0.08f, 0.10f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.72f, 0.12f, 0.15f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.85f, 0.20f, 0.22f, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_TableHeaderBg, ImVec4(0.38f, 0.07f, 0.09f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.48f, 0.11f, 0.14f, 1.0f));

    ImGui::SetNextWindowSize(ImVec2(1140.0f, 640.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("PixelWave Tracker Song Editor (.MOD / .S3M / .XM / .IT / .PWTRK)", &showTracker_)) {
        ImGui::End();
        ImGui::PopStyleColor(7);
        return;
    }

    if (trackerSong_.orderList.empty()) trackerSong_.orderList.push_back(0);
    if (trackerSong_.patterns.empty()) {
        trackerSong_.patterns.resize(1);
        trackerSong_.patterns[0].resize(64, trackerSong_.numChannels);
    }

    const bool trkPlaying = audio_.isTrackerPlaying();
    const int playOrd = trkPlaying ? audio_.trackerCurrentOrder() : trackerOrderCursor_;
    const int playRow = trkPlaying ? audio_.trackerCurrentRow() : trackerRowCursor_;
    trackerOrderCursor_ = std::clamp(trackerOrderCursor_, 0, static_cast<int>(trackerSong_.orderList.size()) - 1);
    const int activeOrd = trkPlaying ? std::clamp(playOrd, 0, static_cast<int>(trackerSong_.orderList.size()) - 1) : trackerOrderCursor_;
    const int activePatIdx = std::clamp(trackerSong_.orderList[static_cast<size_t>(activeOrd)], 0, static_cast<int>(trackerSong_.patterns.size()) - 1);
    auto& pat = trackerSong_.patterns[static_cast<size_t>(activePatIdx)];
    trackerRowCursor_ = std::clamp(trackerRowCursor_, 0, pat.rows - 1);
    trackerChanCursor_ = std::clamp(trackerChanCursor_, 0, pat.channels - 1);

    // ------------------------------------------------------------------------
    // 1. Transport & File Bar
    // ------------------------------------------------------------------------
    ImGui::PushStyleColor(ImGuiCol_Button, trkPlaying ? ImVec4(0.16f, 0.68f, 0.42f, 1.0f) : ImVec4(0.18f, 0.48f, 0.72f, 1.0f));
    if (ImGui::Button("Play Song")) {
        audio_.setTrackerSong(trackerSong_);
        audio_.trackerPlay(false, trackerOrderCursor_, 0);
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    if (ImGui::Button("Play Pat")) {
        audio_.setTrackerSong(trackerSong_);
        audio_.trackerPlay(true, trackerOrderCursor_, trackerRowCursor_);
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.62f, 0.16f, 0.34f, 1.0f));
    if (ImGui::Button("Stop##TrkStop")) {
        audio_.trackerStop();
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();

    ImGui::SetNextItemWidth(76.0f);
    if (ImGui::InputInt("BPM##TrkBpm", &trackerSong_.initialBpm, 1, 5)) {
        trackerSong_.initialBpm = std::clamp(trackerSong_.initialBpm, 32, 255);
        audio_.setTrackerSong(trackerSong_);
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(70.0f);
    if (ImGui::InputInt("Spd##TrkSpd", &trackerSong_.initialSpeed, 1, 1)) {
        trackerSong_.initialSpeed = std::clamp(trackerSong_.initialSpeed, 1, 31);
        audio_.setTrackerSong(trackerSong_);
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(68.0f);
    if (ImGui::InputInt("Step##TrkStep", &trackerEditStep_, 1, 1)) {
        trackerEditStep_ = std::clamp(trackerEditStep_, 0, 8);
    }
    ImGui::SameLine();
    ImGui::Checkbox("Rec Keys##TrkRec", &trackerRecMode_);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("When ON, clicking the 37-key Piano or pressing PC keyboard keys writes notes into the cursor row and advances by Step.");

    // Row 2: File, Export & MIDI <-> Tracker
    if (ImGui::Button("New##TrkNew")) {
        audio_.trackerStop();
        trackerSong_.initDefaultSong();
        std::snprintf(trackerTitleBuf_, sizeof(trackerTitleBuf_), "%s", trackerSong_.title.c_str());
        trackerOrderCursor_ = 0;
        trackerRowCursor_ = 0;
        trackerChanCursor_ = 0;
        audio_.setTrackerSong(trackerSong_);
        setStatus("Created new PixelWave Tracker song.");
    }
    ImGui::SameLine();
    if (ImGui::Button("Load (.mod/.s3m/.xm/.it/.pwtrk)")) {
        requestOpenFile(
            "Load Tracker Module",
            {
                {"All Tracker Modules (*.mod;*.s3m;*.xm;*.it;*.pwtrk)", "*.mod;*.s3m;*.xm;*.it;*.pwtrk;*.sm"},
                {"Amiga ProTracker (*.mod)", "*.mod"},
                {"Scream Tracker 3 (*.s3m)", "*.s3m"},
                {"FastTracker II (*.xm)", "*.xm"},
                {"Impulse Tracker (*.it)", "*.it"},
                {"PixelWave Tracker (*.pwtrk)", "*.pwtrk"},
                {"All Files (*.*)", "*.*"}
            },
            "",
            [this](const std::string& filePath) {
                audio_.trackerStop();
                TrackerSong loaded;
                std::string err;
                if (loadTrackerFile(filePath, loaded, err)) {
                    trackerSong_ = std::move(loaded);
                    std::snprintf(trackerTitleBuf_, sizeof(trackerTitleBuf_), "%s", trackerSong_.title.c_str());
                    trackerOrderCursor_ = 0;
                    trackerRowCursor_ = 0;
                    trackerChanCursor_ = 0;
                    audio_.setTrackerSong(trackerSong_);
                    setStatus("Loaded " + trackerSong_.sourceFormat + " module: " + trackerSong_.title);
                } else {
                    setStatus("Tracker load failed: " + err, true);
                }
            }
        );
    }
    ImGui::SameLine();
    if (ImGui::Button("Save (.pwtrk)")) {
        requestSaveFile(
            "Save PixelWave Tracker Song",
            "pixelwave_song.pwtrk",
            {{"PixelWave Tracker (*.pwtrk)", "*.pwtrk"}},
            "pwtrk",
            "",
            [this](const std::string& filePath) {
                std::string err;
                if (saveTrackerPwtrk(filePath, trackerSong_, err)) {
                    setStatus("Saved tracker song: " + filePath);
                } else {
                    setStatus("Save failed: " + err, true);
                }
            }
        );
    }
    ImGui::SameLine();
    if (ImGui::Button("Export .MOD")) {
        requestSaveFile(
            "Export Amiga ProTracker .MOD",
            "pixelwave_song.mod",
            {{"Amiga ProTracker (*.mod)", "*.mod"}},
            "mod",
            "",
            [this](const std::string& filePath) {
                std::string err;
                if (exportTrackerMod(filePath, trackerSong_, err)) {
                    setStatus("Exported .MOD: " + filePath);
                } else {
                    setStatus("Export .MOD failed: " + err, true);
                }
            }
        );
    }
    ImGui::SameLine();
    if (ImGui::Button("Export .WAV")) {
        const std::string wavDir = ProjectManager::getExeWavDir();
        std::error_code ec;
        std::filesystem::create_directories(wavDir, ec);
        requestSaveFile(
            "Export Tracker Song as WAV",
            "pixelwave_tracker.wav",
            {{"WAV Audio (*.wav)", "*.wav"}},
            "wav",
            wavDir,
            [this](const std::string& filePath) {
                std::vector<float> buf;
                AudioEngine::renderTrackerSongOffline(trackerSong_, buf, 48000);
                std::string err;
                if (AudioExporter::writeWavFile(filePath, buf, 48000, 2, WavBitDepth::PCM16, err)) {
                    setStatus("Exported Tracker WAV: " + filePath);
                } else {
                    setStatus("Tracker WAV export failed: " + err, true);
                }
            }
        );
    }
    ImGui::SameLine();
    if (ImGui::Button("Export .MP3")) {
        requestSaveFile(
            "Export Tracker Song as MP3",
            "pixelwave_tracker.mp3",
            {{"MP3 Audio (*.mp3)", "*.mp3"}},
            "mp3",
            ProjectManager::getExeWavDir(),
            [this](const std::string& filePath) {
                std::vector<float> buf;
                AudioEngine::renderTrackerSongOffline(trackerSong_, buf, 44100);
                std::string err;
                if (AudioExporter::writeMp3File(filePath, buf, 44100, 2, 192, nullptr, err)) {
                    setStatus("Exported Tracker MP3: " + filePath);
                } else {
                    setStatus("Tracker MP3 export failed: " + err, true);
                }
            }
        );
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.78f, 0.18f, 0.22f, 1.0f));
    if (ImGui::Button("MIDI -> Tracker")) {
        if (!loadedMidiSong_.valid()) {
            loadedMidiSong_ = MidiParser::createBuiltInDemo();
            loadedMidiTitle_ = loadedMidiSong_.title;
            rebuildMidiNoteBars(loadedMidiSong_);
            audio_.loadMidiSong(loadedMidiSong_);
        }
        TrackerSong conv;
        if (convertMidiToTracker(loadedMidiSong_, conv)) {
            audio_.trackerStop();
            trackerSong_ = std::move(conv);
            std::snprintf(trackerTitleBuf_, sizeof(trackerTitleBuf_), "%s", trackerSong_.title.c_str());
            trackerOrderCursor_ = 0;
            trackerRowCursor_ = 0;
            trackerChanCursor_ = 0;
            audio_.setTrackerSong(trackerSong_);
            setStatus("Converted MIDI to Tracker: " + trackerSong_.title);
        }
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Convert the currently loaded MIDI song into this Tracker Editor.");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.56f, 0.72f, 1.0f));
    if (ImGui::Button("Tracker -> MIDI Song")) {
        MidiSong convMidi;
        if (convertTrackerToMidi(trackerSong_, convMidi)) {
            audio_.trackerStop();
            loadedMidiSong_ = convMidi;
            loadedMidiTitle_ = convMidi.title;
            rebuildMidiNoteBars(convMidi);
            audio_.loadMidiSong(convMidi);
            audio_.midiPlay();
            setStatus("Sent Tracker song to MIDI Player & Falling Notes: " + convMidi.title);
        } else {
            setStatus("Tracker song has no notes to convert to MIDI.", true);
        }
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Send this Tracker song into the MIDI Player & Piano Falling Notes / Learn Mode and play it.");
    ImGui::SameLine();
    if (ImGui::Button("Export .MID")) {
        requestSaveFile(
            "Export Tracker Song as Standard MIDI",
            "pixelwave_tracker.mid",
            {{"MIDI File (*.mid)", "*.mid"}},
            "mid",
            "",
            [this](const std::string& filePath) {
                std::string err;
                if (exportTrackerMid(filePath, trackerSong_, err)) {
                    setStatus("Exported .MID file: " + filePath);
                } else {
                    setStatus("Export .MID failed: " + err, true);
                }
            }
        );
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Export this Tracker song as a Standard MIDI file (.mid).");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, showTrackerInstruments_ ? ImVec4(0.18f, 0.78f, 0.45f, 1.0f) : ImVec4(0.12f, 0.56f, 0.34f, 1.0f));
    if (ImGui::Button("All Instruments (Test / Save)")) {
        showTrackerInstruments_ = !showTrackerInstruments_;
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Show all tracker instruments, audition test notes, send to Piano/10-Track, or save independently (.pwinst / .wav).");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.28f, 0.80f, 1.0f));
    if (ImGui::Button("-> 10-Track")) {
        sendTrackerInstsToSongStudio();
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Load up to 10 active tracker instruments into the 10-Track Polymorph Song Studio.");

    ImGui::Separator();

    // ------------------------------------------------------------------------
    // 2. Left Sidebar: Song Info, Order List, & 32-Slot Synth/Sample Rack
    // ------------------------------------------------------------------------
    const float sideW = 290.0f;
    ImGui::BeginChild("##TrkSide", ImVec2(sideW, 0.0f), true);
    ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "Song (%s)", trackerSong_.sourceFormat.c_str());
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::InputText("##TrkTitle", trackerTitleBuf_, sizeof(trackerTitleBuf_))) {
        trackerSong_.title = trackerTitleBuf_;
    }
    ImGui::SetNextItemWidth(110.0f);
    if (ImGui::InputInt("Channels##TrkCh", &trackerSong_.numChannels, 1, 2)) {
        trackerSong_.numChannels = std::clamp(trackerSong_.numChannels, 1, kMaxTrackerChannels);
        for (auto& p : trackerSong_.patterns) {
            const int oldRows = p.rows;
            const int oldCh = p.channels;
            auto oldCells = p.cells;
            p.resize(oldRows, trackerSong_.numChannels);
            for (int r = 0; r < oldRows; ++r) {
                for (int c = 0; c < std::min(oldCh, p.channels); ++c) {
                    p.at(r, c) = oldCells[static_cast<size_t>(r * oldCh + c)];
                }
            }
        }
        audio_.setTrackerSong(trackerSong_);
    }

    ImGui::Separator();
    ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.28f, 1.0f), "Order List (%d)", static_cast<int>(trackerSong_.orderList.size()));
    if (ImGui::Button("+ Ord")) {
        trackerSong_.orderList.push_back(activePatIdx);
        trackerOrderCursor_ = static_cast<int>(trackerSong_.orderList.size()) - 1;
        audio_.setTrackerSong(trackerSong_);
    }
    ImGui::SameLine();
    if (ImGui::Button("- Ord") && trackerSong_.orderList.size() > 1) {
        trackerSong_.orderList.erase(trackerSong_.orderList.begin() + trackerOrderCursor_);
        trackerOrderCursor_ = std::clamp(trackerOrderCursor_, 0, static_cast<int>(trackerSong_.orderList.size()) - 1);
        audio_.setTrackerSong(trackerSong_);
    }
    ImGui::SameLine();
    if (ImGui::Button("+ Pat")) {
        TrackerPattern np;
        np.resize(64, trackerSong_.numChannels);
        trackerSong_.patterns.push_back(std::move(np));
        trackerSong_.orderList[static_cast<size_t>(trackerOrderCursor_)] = static_cast<int>(trackerSong_.patterns.size()) - 1;
        audio_.setTrackerSong(trackerSong_);
    }

    ImGui::BeginChild("##TrkOrdList", ImVec2(-1.0f, 110.0f), true);
    for (int oi = 0; oi < static_cast<int>(trackerSong_.orderList.size()); ++oi) {
        char oLbl[48];
        std::snprintf(oLbl, sizeof(oLbl), "%02X : Pat %02X%s", oi, trackerSong_.orderList[static_cast<size_t>(oi)], (trkPlaying && oi == playOrd) ? "  <" : "");
        if (ImGui::Selectable(oLbl, oi == trackerOrderCursor_)) {
            trackerOrderCursor_ = oi;
        }
    }
    ImGui::EndChild();
    ImGui::SetNextItemWidth(-1.0f);
    int curPatVal = trackerSong_.orderList[static_cast<size_t>(trackerOrderCursor_)];
    if (ImGui::SliderInt("##OrdPatSel", &curPatVal, 0, std::max(0, static_cast<int>(trackerSong_.patterns.size()) - 1), "Order Pattern: %02X")) {
        trackerSong_.orderList[static_cast<size_t>(trackerOrderCursor_)] = curPatVal;
        audio_.setTrackerSong(trackerSong_);
    }

    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.35f, 0.95f, 0.65f, 1.0f), "Instrument Slot (%02X)", trackerInstCursor_);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo("##TrkInstCombo", trackerSong_.instruments[static_cast<size_t>(trackerInstCursor_)].name.c_str())) {
        for (int i = 1; i <= kMaxTrackerInstruments; ++i) {
            char iLbl[80];
            std::snprintf(iLbl, sizeof(iLbl), "%02X: %s [%s]", i, trackerSong_.instruments[static_cast<size_t>(i)].name.c_str(), synthEngineModeName(trackerSong_.instruments[static_cast<size_t>(i)].engine));
            if (ImGui::Selectable(iLbl, i == trackerInstCursor_)) {
                trackerInstCursor_ = i;
                std::snprintf(trackerSamBuf_, sizeof(trackerSamBuf_), "%s", trackerSong_.instruments[static_cast<size_t>(i)].samText.c_str());
            }
        }
        ImGui::EndCombo();
    }

    auto& curInst = trackerSong_.instruments[static_cast<size_t>(trackerInstCursor_)];
    ImGui::SetNextItemWidth(-1.0f);
    int engIdx = static_cast<int>(curInst.engine);
    if (ImGui::BeginCombo("Engine##TrkEng", synthEngineModeName(curInst.engine))) {
        for (int e = 0; e < static_cast<int>(SynthEngineMode::Count); ++e) {
            const auto sm = static_cast<SynthEngineMode>(e);
            if (ImGui::Selectable(synthEngineModeName(sm), e == engIdx)) {
                curInst.engine = sm;
                audio_.setTrackerSong(trackerSong_);
            }
        }
        ImGui::EndCombo();
    }

    if (curInst.engine == SynthEngineMode::Chiptune) {
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("Wave##TrkWave", waveformName(static_cast<WaveformType>(std::clamp(curInst.waveform, 0, static_cast<int>(WaveformType::Count) - 1))))) {
            for (int w = 0; w < static_cast<int>(WaveformType::Count); ++w) {
                if (ImGui::Selectable(waveformName(static_cast<WaveformType>(w)), w == curInst.waveform)) {
                    curInst.waveform = w;
                    audio_.setTrackerSong(trackerSong_);
                }
            }
            ImGui::EndCombo();
        }
    } else if (curInst.engine == SynthEngineMode::AdLibOPL2) {
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("AdLib##TrkAdl", getAdLibPatch(curInst.subPatch).name)) {
            for (int a = 0; a < kAdLibPatchCount; ++a) {
                if (ImGui::Selectable(getAdLibPatch(a).name, a == curInst.subPatch)) {
                    curInst.subPatch = a;
                    audio_.setTrackerSong(trackerSong_);
                }
            }
            ImGui::EndCombo();
        }
    } else if (curInst.engine == SynthEngineMode::GenesisYM2612) {
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("YM2612##TrkYm", ym2612PatchName(curInst.subPatch))) {
            for (int a = 0; a < kYm2612PatchCount; ++a) {
                if (ImGui::Selectable(ym2612PatchName(a), a == curInst.subPatch)) {
                    curInst.subPatch = a;
                    audio_.setTrackerSong(trackerSong_);
                }
            }
            ImGui::EndCombo();
        }
    } else if (curInst.engine == SynthEngineMode::WavetableMorph) {
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("Bank##TrkWt", wavetableBankName(curInst.subPatch))) {
            for (int a = 0; a < kWavetableBankCount; ++a) {
                if (ImGui::Selectable(wavetableBankName(a), a == curInst.subPatch)) {
                    curInst.subPatch = a;
                    audio_.setTrackerSong(trackerSong_);
                }
            }
            ImGui::EndCombo();
        }
    } else if (curInst.engine == SynthEngineMode::SamTTS) {
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::InputText("SAM##TrkSam", trackerSamBuf_, sizeof(trackerSamBuf_))) {
            curInst.samText = trackerSamBuf_;
            audio_.setTrackerSong(trackerSong_);
        }
    } else if (curInst.engine == SynthEngineMode::LoFiSampler) {
        if (curInst.sampleBuf) {
            ImGui::TextDisabled("PCM: %zu smp (%d-bit)", curInst.sampleBuf->monoSamples.size(), curInst.sampleBits);
        } else {
            ImGui::TextDisabled("No PCM sample loaded");
        }
        if (ImGui::Button("Load .WAV##TrkWav", ImVec2(-1.0f, 0.0f))) {
            const int slot = trackerInstCursor_;
            requestOpenFile(
                "Load Tracker Instrument Sample",
                {{"Audio Files (*.wav;*.mp3)", "*.wav;*.mp3"}, {"All Files (*.*)", "*.*"}},
                ProjectManager::getExeWavDir(),
                [this, slot](const std::string& filePath) {
                    if (slot < 1 || slot > kMaxTrackerInstruments) return;
                    auto sb = std::make_shared<SamplerBuffer>();
                    std::string err;
                    if (loadWavForSampler(filePath, *sb, &err)) {
                        auto& inst = trackerSong_.instruments[static_cast<size_t>(slot)];
                        inst.sampleBuf = sb;
                        inst.name = sb->fileName;
                        audio_.setTrackerSong(trackerSong_);
                        setStatus("Loaded tracker instrument sample: " + sb->fileName);
                    } else {
                        setStatus(err, true);
                    }
                }
            );
        }
    }

    if (ImGui::Button("Copy Current Synth -> Slot", ImVec2(-1.0f, 0.0f))) {
        curInst.engine = project_.params.synthMode;
        curInst.waveform = static_cast<int>(project_.params.primaryWaveform);
        if (curInst.engine == SynthEngineMode::AdLibOPL2) curInst.subPatch = project_.params.oplPatchIndex;
        else if (curInst.engine == SynthEngineMode::RobotVoice) curInst.subPatch = project_.params.robotPresetType;
        else if (curInst.engine == SynthEngineMode::GenesisYM2612) curInst.subPatch = project_.params.ymPatchIndex;
        else if (curInst.engine == SynthEngineMode::WavetableMorph) curInst.subPatch = project_.params.wtBankIndex;
        else if (curInst.engine == SynthEngineMode::C64SID) curInst.waveform = project_.params.sidWaveform;
        else if (curInst.engine == SynthEngineMode::SamTTS) curInst.samText = project_.params.samText.data();
        else if (curInst.engine == SynthEngineMode::LoFiSampler) {
            curInst.sampleBuf = getGlobalSamplerBuffer();
            curInst.sampleRootMidi = project_.params.samplerRootMidi;
            curInst.sampleBits = static_cast<int>(std::lround(project_.params.samplerBits));
            curInst.fineTuneSemis = 0.0f;
            curInst.defaultVolume = 1.0f;
            curInst.attackSec = 0.001f;
            curInst.decaySec = 0.01f;
            curInst.sustainLvl = 1.0f;
            curInst.releaseSec = 0.025f;
        }
        curInst.name = project_.activePresetName;
        audio_.setTrackerSong(trackerSong_);
    }

    if (ImGui::Button("Test Note (C-4)##TrkSlotTest", ImVec2(sideW * 0.46f, 0.0f))) {
        auditionTrackerInstrument(trackerInstCursor_, trackerTestMidi_);
    }
    ImGui::SameLine();
    if (ImGui::Button("Save Inst##TrkSlotSave", ImVec2(-1.0f, 0.0f))) {
        const SynthParams sp = buildTrackerInstSynthParams(curInst, 60, curInst.defaultVolume);
        std::string err;
        const std::string saveName = curInst.name.empty() ? ("Tracker_Inst_" + std::to_string(trackerInstCursor_)) : curInst.name;
        if (ProjectManager::saveCustomInstrument(saveName, sp, &err, curInst.sampleBuf)) {
            presets_.reloadCustomInstruments();
            setStatus("Saved Tracker Instrument: " + saveName);
        } else {
            setStatus("Save instrument failed: " + err, true);
        }
    }

    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.30f, 0.80f, 1.0f, 1.0f), "FX Pedals (Slot %02X)", trackerInstCursor_);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##TrkFxCh", &curInst.fxChorus, 0.0f, 100.0f, "Chorus: %.0f%%")) audio_.setTrackerSong(trackerSong_);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##TrkFxDl", &curInst.fxDelay, 0.0f, 100.0f, "Delay: %.0f%%")) audio_.setTrackerSong(trackerSong_);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##TrkFxRv", &curInst.fxReverb, 0.0f, 100.0f, "Reverb: %.0f%%")) audio_.setTrackerSong(trackerSong_);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##TrkFxCr", &curInst.fxCrush, 0.0f, 100.0f, "Crush: %.0f%%")) audio_.setTrackerSong(trackerSong_);

    ImGui::Separator();
    ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.25f, 1.0f), "Remix Pattern Tools");
    if (ImGui::Button("Humanize")) {
        uint32_t rng = 0x1234567u + static_cast<uint32_t>(activePatIdx * 31);
        for (int r = 0; r < pat.rows; ++r) {
            for (int c = 0; c < pat.channels; ++c) {
                auto& cell = pat.at(r, c);
                if (cell.note >= 1 && cell.note <= 96) {
                    rng = rng * 1664525u + 1013904223u;
                    cell.vol = static_cast<uint8_t>(46 + ((rng >> 24) % 19));
                }
            }
        }
        audio_.setTrackerSong(trackerSong_);
    }
    ImGui::SameLine();
    auto transposePat = [&](int semi) {
        for (int r = 0; r < pat.rows; ++r) {
            for (int c = 0; c < pat.channels; ++c) {
                auto& cell = pat.at(r, c);
                if (cell.note >= 1 && cell.note <= 96) {
                    cell.note = static_cast<uint8_t>(std::clamp(static_cast<int>(cell.note) + semi, 1, 96));
                }
            }
        }
        audio_.setTrackerSong(trackerSong_);
    };
    if (ImGui::Button("-1st")) transposePat(-1);
    ImGui::SameLine();
    if (ImGui::Button("+1st")) transposePat(1);
    ImGui::SameLine();
    if (ImGui::Button("-12")) transposePat(-12);
    ImGui::SameLine();
    if (ImGui::Button("+12")) transposePat(12);

    if (ImGui::Button("Arp 047")) {
        for (int r = 0; r < pat.rows; ++r) {
            auto& cell = pat.at(r, trackerChanCursor_);
            if (cell.note >= 1 && cell.note <= 96) { cell.fxCmd = 0; cell.fxParam = 0x47; }
        }
        audio_.setTrackerSong(trackerSong_);
    }
    ImGui::SameLine();
    if (ImGui::Button("Arp 037")) {
        for (int r = 0; r < pat.rows; ++r) {
            auto& cell = pat.at(r, trackerChanCursor_);
            if (cell.note >= 1 && cell.note <= 96) { cell.fxCmd = 0; cell.fxParam = 0x37; }
        }
        audio_.setTrackerSong(trackerSong_);
    }
    ImGui::SameLine();
    if (ImGui::Button("Euclid Beat")) {
        for (int r = 0; r < pat.rows; ++r) {
            if (r % 4 == 0) { pat.at(r, 0).note = midiToTrackerNote(36); pat.at(r, 0).inst = 8; }
            if (r % 8 == 4 && pat.channels > 1) { pat.at(r, 1).note = midiToTrackerNote(48); pat.at(r, 1).inst = 8; }
            if (r % 2 == 0 && pat.channels > 2) { pat.at(r, 2).note = midiToTrackerNote(66); pat.at(r, 2).inst = 8; pat.at(r, 2).vol = 36; }
        }
        audio_.setTrackerSong(trackerSong_);
    }

    ImGui::EndChild();
    ImGui::SameLine();

    // ------------------------------------------------------------------------
    // 3. Main Vertical Pattern Grid
    // ------------------------------------------------------------------------
    ImGui::BeginChild("##TrkGrid", ImVec2(0.0f, 0.0f), true, ImGuiWindowFlags_HorizontalScrollbar);

    // Keyboard navigation & quick editing inside Tracker window
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput) {
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) trackerRowCursor_ = (trackerRowCursor_ + pat.rows - 1) % pat.rows;
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) trackerRowCursor_ = (trackerRowCursor_ + 1) % pat.rows;
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) trackerChanCursor_ = (trackerChanCursor_ + pat.channels - 1) % pat.channels;
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_Tab)) trackerChanCursor_ = (trackerChanCursor_ + 1) % pat.channels;
        if (ImGui::IsKeyPressed(ImGuiKey_PageUp)) trackerRowCursor_ = std::max(0, trackerRowCursor_ - 16);
        if (ImGui::IsKeyPressed(ImGuiKey_PageDown)) trackerRowCursor_ = std::min(pat.rows - 1, trackerRowCursor_ + 16);
        if (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace)) {
            pat.at(trackerRowCursor_, trackerChanCursor_) = TrackerCell{};
            trackerRowCursor_ = (trackerRowCursor_ + trackerEditStep_) % pat.rows;
            audio_.setTrackerSong(trackerSong_);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Insert)) {
            auto& cell = pat.at(trackerRowCursor_, trackerChanCursor_);
            cell.note = kTrackerNoteOff;
            cell.inst = 0;
            trackerRowCursor_ = (trackerRowCursor_ + trackerEditStep_) % pat.rows;
            audio_.setTrackerSong(trackerSong_);
        }
    }

    if (ImGui::BeginTable("##TrkPatternTbl", pat.channels + 1, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_ScrollX)) {
        ImGui::TableSetupScrollFreeze(1, 1);
        ImGui::TableSetupColumn("Row", ImGuiTableColumnFlags_WidthFixed, 34.0f);
        for (int c = 0; c < pat.channels; ++c) {
            char chHdr[24];
            std::snprintf(chHdr, sizeof(chHdr), "CH%02d%s", c + 1, trackerSong_.channelMuted[static_cast<size_t>(c)] ? " [M]" : "");
            ImGui::TableSetupColumn(chHdr, ImGuiTableColumnFlags_WidthFixed, 108.0f);
        }
        ImGui::TableHeadersRow();

        // Channel Mute / Solo quick row
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextDisabled("--");
        for (int c = 0; c < pat.channels; ++c) {
            ImGui::TableSetColumnIndex(c + 1);
            char mId[16], sId[16];
            std::snprintf(mId, sizeof(mId), "M##tm%d", c);
            std::snprintf(sId, sizeof(sId), "S##ts%d", c);
            bool muted = trackerSong_.channelMuted[static_cast<size_t>(c)];
            if (muted) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.70f, 0.22f, 0.22f, 1.0f));
            if (ImGui::SmallButton(mId)) {
                trackerSong_.channelMuted[static_cast<size_t>(c)] = !muted;
                audio_.setTrackerSong(trackerSong_);
            }
            if (muted) ImGui::PopStyleColor();
            ImGui::SameLine();
            bool solo = trackerSong_.channelSolo[static_cast<size_t>(c)];
            if (solo) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.70f, 0.45f, 1.0f));
            if (ImGui::SmallButton(sId)) {
                trackerSong_.channelSolo[static_cast<size_t>(c)] = !solo;
                audio_.setTrackerSong(trackerSong_);
            }
            if (solo) ImGui::PopStyleColor();
        }

        for (int r = 0; r < pat.rows; ++r) {
            ImGui::TableNextRow();
            const bool isPlayRow = trkPlaying && (r == playRow);
            if (isPlayRow) {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(25, 110, 85, 160));
                ImGui::SetScrollHereY(0.45f);
            } else if ((r % 4) == 0) {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(38, 42, 56, 120));
            }

            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored((r % 4 == 0) ? ImVec4(0.95f, 0.80f, 0.35f, 1.0f) : ImVec4(0.55f, 0.60f, 0.70f, 1.0f), "%02X", r);

            for (int c = 0; c < pat.channels; ++c) {
                ImGui::TableSetColumnIndex(c + 1);
                const auto& cell = pat.at(r, c);
                char nStr[4], fxStr[4], iStr[4], vStr[4];
                formatTrackerNote(cell.note, nStr);
                formatTrackerFx(cell.fxCmd, cell.fxParam, fxStr);
                if (cell.inst > 0) std::snprintf(iStr, sizeof(iStr), "%02X", cell.inst); else std::memcpy(iStr, "..", 3);
                if (cell.vol <= 64) std::snprintf(vStr, sizeof(vStr), "%02X", cell.vol); else std::memcpy(vStr, "..", 3);

                char cellText[32];
                std::snprintf(cellText, sizeof(cellText), "%s %s %s %s##c_%d_%d", nStr, iStr, vStr, fxStr, r, c);
                const bool isCursor = (r == trackerRowCursor_ && c == trackerChanCursor_);
                if (isCursor) {
                    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.75f, 0.25f, 0.55f, 0.85f));
                }
                if (ImGui::Selectable(cellText, isCursor)) {
                    trackerRowCursor_ = r;
                    trackerChanCursor_ = c;
                    if (cell.inst > 0) trackerInstCursor_ = cell.inst;
                }
                if (isCursor) ImGui::PopStyleColor();
            }
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();

    ImGui::End();
    ImGui::PopStyleColor(7);
}

// ============================================================================
// Super Studio Window 1: 16-Pad Live MPC Deck (Amber/Gold Theme)
// ============================================================================
void StudioUI::drawMpcPadsWindow() {
    if (!showMpcPads_) return;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.14f, 0.10f, 0.04f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.55f, 0.34f, 0.06f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.85f, 0.52f, 0.10f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.95f, 0.65f, 0.15f, 0.85f));
    ImGui::SetNextWindowSize(ImVec2(530.0f, 510.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("MPC Live Performance Pad Deck (16 Pads)", &showMpcPads_)) {
        ImGui::End();
        ImGui::PopStyleColor(4);
        return;
    }

    auto assignCurrentToPad = [&](int idx) {
        auto& pad = mpcPads_[static_cast<size_t>(idx)];
        pad.customParams = project_.params;
        pad.customSample = (project_.params.synthMode == SynthEngineMode::LoFiSampler) ? getGlobalSamplerBuffer() : nullptr;
        pad.hasCustomParams = true;
        pad.engine = static_cast<int>(project_.params.synthMode);
        // For LoFiSampler (SoundLab / WAV / Tracker), lock pad root MIDI so it plays at exact 1:1 original speed & tone!
        pad.midi = (project_.params.synthMode == SynthEngineMode::LoFiSampler)
            ? project_.params.samplerRootMidi
            : lastPianoMidi_;
        if (project_.params.synthMode == SynthEngineMode::SamTTS && project_.params.samText[0] != '\0') {
            std::snprintf(pad.label, sizeof(pad.label), "%s", project_.params.samText.data());
        } else if (!project_.activePresetName.empty()) {
            std::snprintf(pad.label, sizeof(pad.label), "%s", project_.activePresetName.c_str());
        } else {
            std::snprintf(pad.label, sizeof(pad.label), "%s", synthEngineModeName(project_.params.synthMode));
        }
        setStatus("Assigned current FX (" + std::string(pad.label) + ") to Pad #" + std::to_string(idx + 1));
    };

    auto triggerPad = [&](int idx) {
        const auto& pad = mpcPads_[static_cast<size_t>(idx)];
        if (pad.hasCustomParams) {
            SynthParams sp = pad.customParams;
            const float hz = 440.0f * std::pow(2.0f, static_cast<float>(pad.midi - 69) / 12.0f);
            const float prevF = std::max(20.0f, sp.get(ParamId::Frequency));
            const float ratio = hz / prevF;
            sp.set(ParamId::Frequency, hz);
            if (std::abs(sp.get(ParamId::PitchSweep)) >= 1.0f) {
                sp.set(ParamId::PitchStart, std::clamp(sp.get(ParamId::PitchStart) * ratio, 20.0f, 20000.0f));
                sp.set(ParamId::PitchEnd, std::clamp(sp.get(ParamId::PitchEnd) * ratio, 20.0f, 20000.0f));
            } else {
                sp.set(ParamId::PitchStart, hz);
                sp.set(ParamId::PitchEnd, hz);
            }
            audio_.triggerCustomPolyNote(sp, pad.customSample);
            return;
        }
        SynthParams sp = project_.params;
        sp.synthMode = static_cast<SynthEngineMode>(std::clamp(pad.engine, 0, static_cast<int>(SynthEngineMode::Count) - 1));
        sp.oplPatchIndex = std::clamp(pad.subPatch, 0, kAdLibPatchCount - 1);
        sp.robotPresetType = std::clamp(pad.subPatch, 0, kRobotPresetCount - 1);
        sp.ymPatchIndex = std::clamp(pad.subPatch, 0, kYm2612PatchCount - 1);
        sp.wtBankIndex = std::clamp(pad.subPatch, 0, kWavetableBankCount - 1);
        const float hz = 440.0f * std::pow(2.0f, static_cast<float>(pad.midi - 69) / 12.0f);
        sp.set(ParamId::Frequency, hz);
        sp.set(ParamId::PitchStart, hz);
        sp.set(ParamId::PitchEnd, hz);
        sp.set(ParamId::SoundDuration, 0.55f);
        audio_.triggerCustomPolyNote(sp, nullptr);
    };

    ImGui::PushStyleColor(ImGuiCol_Button, mpcLeftClickAssign_ ? ImVec4(0.88f, 0.24f, 0.22f, 1.0f) : ImVec4(0.20f, 0.62f, 0.36f, 1.0f));
    if (ImGui::Button(mpcLeftClickAssign_ ? "Left-Click: SET PAD (Current FX)" : "Left-Click: PLAY Pad")) {
        mpcLeftClickAssign_ = !mpcLeftClickAssign_;
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::TextDisabled("Shift+Left or Right-Click also sets pad");

    for (int i = 0; i < 16; ++i) {
        if (i % 4 != 0) ImGui::SameLine();
        auto& pad = mpcPads_[static_cast<size_t>(i)];
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(pad.r * 0.72f, pad.g * 0.72f, pad.b * 0.72f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(pad.r, pad.g, pad.b, 1.0f));
        char pLbl[64];
        std::snprintf(pLbl, sizeof(pLbl), "%s\n[%s%s]##mp%d",
                      pad.label,
                      synthEngineModeName(static_cast<SynthEngineMode>(pad.engine)),
                      pad.hasCustomParams ? "*" : "",
                      i);
        if (ImGui::Button(pLbl, ImVec2(118.0f, 68.0f))) {
            selectedMpcPad_ = i;
            if (mpcLeftClickAssign_ || ImGui::GetIO().KeyShift) {
                assignCurrentToPad(i);
            }
            triggerPad(i);
        }
        if (ImGui::IsItemClicked(1)) {
            selectedMpcPad_ = i;
            assignCurrentToPad(i);
            triggerPad(i);
        }
        ImGui::PopStyleColor(2);
    }

    ImGui::Separator();
    auto& sp = mpcPads_[static_cast<size_t>(selectedMpcPad_)];
    ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.25f, 1.0f), "Pad #%d (%s)", selectedMpcPad_ + 1, sp.hasCustomParams ? "Custom FX Captured" : "Default");
    ImGui::SetNextItemWidth(150.0f);
    ImGui::InputText("Label##PadLbl", sp.label, sizeof(sp.label));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(90.0f);
    ImGui::SliderInt("MIDI##PadMidi", &sp.midi, 24, 96);
    ImGui::SameLine();
    if (ImGui::Button("Capture Current FX")) {
        assignCurrentToPad(selectedMpcPad_);
        triggerPad(selectedMpcPad_);
    }
    ImGui::SameLine();
    if (ImGui::Button("Clear Custom")) {
        sp.hasCustomParams = false;
        sp.customSample.reset();
    }

    ImGui::End();
    ImGui::PopStyleColor(4);
}

// ============================================================================
// Super Studio Window 2: Master Studio Rack (Emerald/Teal Theme)
// ============================================================================
void StudioUI::drawMasterRackWindow() {
    if (!showMasterRack_) return;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.13f, 0.11f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.07f, 0.40f, 0.32f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.10f, 0.65f, 0.50f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.18f, 0.85f, 0.66f, 0.85f));
    ImGui::SetNextWindowSize(ImVec2(430.0f, 360.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Master Studio Rack (4-Band EQ + Comp + Tone)", &showMasterRack_)) {
        ImGui::End();
        ImGui::PopStyleColor(4);
        return;
    }

    bool changed = false;
    changed |= ImGui::Checkbox("Enable Master Studio Rack", &masterRack_.enabled);
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(0.30f, 0.95f, 0.72f, 1.0f), "GR: -%.1f dB", audio_.masterRackGainReductionDb());

    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.35f, 0.92f, 0.78f, 1.0f), "4-Band Mastering EQ");
    changed |= ImGui::SliderFloat("Low (100Hz)", &masterRack_.eqLowDb, -12.0f, 12.0f, "%+.1f dB");
    changed |= ImGui::SliderFloat("Low-Mid (500Hz)", &masterRack_.eqLowMidDb, -12.0f, 12.0f, "%+.1f dB");
    changed |= ImGui::SliderFloat("High-Mid (2.5k)", &masterRack_.eqHighMidDb, -12.0f, 12.0f, "%+.1f dB");
    changed |= ImGui::SliderFloat("High (8kHz)", &masterRack_.eqHighDb, -12.0f, 12.0f, "%+.1f dB");

    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.35f, 0.92f, 0.78f, 1.0f), "Master Limiter / Compressor");
    changed |= ImGui::SliderFloat("Threshold", &masterRack_.compThreshDb, -24.0f, 0.0f, "%.1f dB");
    changed |= ImGui::SliderFloat("Drive / Makeup", &masterRack_.compDriveDb, 0.0f, 12.0f, "+%.1f dB");

    ImGui::Separator();
    const char* toneNames[4] = {"Clean Studio", "Warm Tape", "GameBoy Speaker", "Arcade Cabinet"};
    changed |= ImGui::Combo("Retro Tone", &masterRack_.toneMode, toneNames, 4);
    if (ImGui::Button("Reset Rack")) {
        masterRack_ = AudioEngine::MasterRackSettings{};
        changed = true;
    }
    if (changed) audio_.setMasterRack(masterRack_);

    ImGui::End();
    ImGui::PopStyleColor(4);
}

// ============================================================================
// Super Studio Window 3: Piano Roll & Automation (Electric Violet Theme)
// ============================================================================
void StudioUI::drawPianoRollWindow() {
    if (!showPianoRoll_) return;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.10f, 0.06f, 0.16f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.34f, 0.14f, 0.56f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.55f, 0.24f, 0.88f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.70f, 0.42f, 1.0f, 0.85f));
    ImGui::SetNextWindowSize(ImVec2(820.0f, 520.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Piano Roll & Filter Automation (32-Step)", &showPianoRoll_)) {
        ImGui::End();
        ImGui::PopStyleColor(4);
        return;
    }

    if (ImGui::Button(prPlaying_ ? "Stop##PR" : "Play##PR")) {
        prPlaying_ = !prPlaying_;
        prAccum_ = 0.0;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(90.0f);
    ImGui::SliderFloat("BPM##PR", &prBpm_, 60.0f, 220.0f, "%.0f");
    ImGui::SameLine();
    if (ImGui::Button("Use Current / Last FX")) {
        prCustomParams_ = project_.params;
        prCustomSample_ = (project_.params.synthMode == SynthEngineMode::LoFiSampler) ? getGlobalSamplerBuffer() : nullptr;
        prUseCaptured_ = true;
        prInstName_ = !project_.activePresetName.empty() ? project_.activePresetName : synthEngineModeName(project_.params.synthMode);
        setStatus("Piano Roll locked to custom FX: " + prInstName_);
    }
    ImGui::SameLine();
    if (ImGui::Button(prUseCaptured_ ? "Switch to Live Synth" : "Following Live Synth")) {
        prUseCaptured_ = !prUseCaptured_;
        if (!prUseCaptured_) prInstName_ = "Follow Live Synth";
    }
    ImGui::SameLine();
    ImGui::Checkbox("C4=Orig Speed", &prNativeC4_);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Maps C4 in Piano Roll to the exact native speed/pitch of SoundLab & Custom Samples.");
    ImGui::SameLine();
    if (ImGui::Button("Clear##PR")) {
        for (auto& r : prGrid_) r.fill(false);
    }
    ImGui::SameLine();
    if (ImGui::Button("Send -> Red Tracker")) {
        TrackerPattern& pat = trackerSong_.patterns[0];
        for (int s = 0; s < 32 && s < pat.rows; ++s) {
            int ch = 0;
            for (int n = 0; n < 24 && ch < pat.channels; ++n) {
                if (prGrid_[static_cast<size_t>(n)][static_cast<size_t>(s)]) {
                    pat.at(s, ch).note = midiToTrackerNote(48 + (23 - n));
                    pat.at(s, ch).inst = static_cast<uint8_t>(std::clamp(trackerInstCursor_, 1, kMaxTrackerInstruments));
                    ++ch;
                }
            }
        }
        audio_.setTrackerSong(trackerSong_);
        showTracker_ = true;
        setStatus("Sent Piano Roll notes to Red Tracker Pattern 00!");
    }
    const SynthParams& activePrParams = prUseCaptured_ ? prCustomParams_ : project_.params;
    ImGui::TextColored(ImVec4(0.80f, 0.62f, 1.0f, 1.0f), "Instrument: %s [%s]",
                       prUseCaptured_ ? prInstName_.c_str() : (project_.activePresetName.empty() ? "Live" : project_.activePresetName.c_str()),
                       synthEngineModeName(activePrParams.synthMode));

    auto triggerPrNote = [&](int midi, float cutoffHz, float durSec) {
        SynthParams sp = activePrParams;
        const int effMidi = (sp.synthMode == SynthEngineMode::LoFiSampler && prNativeC4_)
            ? std::clamp(sp.samplerRootMidi + (midi - 60), 12, 108)
            : midi;
        const float hz = 440.0f * std::pow(2.0f, static_cast<float>(effMidi - 69) / 12.0f);
        const float prevF = std::max(20.0f, sp.get(ParamId::Frequency));
        const float ratio = hz / prevF;
        sp.set(ParamId::Frequency, hz);
        if (std::abs(sp.get(ParamId::PitchSweep)) >= 1.0f) {
            sp.set(ParamId::PitchStart, std::clamp(sp.get(ParamId::PitchStart) * ratio, 20.0f, 20000.0f));
            sp.set(ParamId::PitchEnd, std::clamp(sp.get(ParamId::PitchEnd) * ratio, 20.0f, 20000.0f));
        } else {
            sp.set(ParamId::PitchStart, hz);
            sp.set(ParamId::PitchEnd, hz);
        }
        if (sp.synthMode != SynthEngineMode::LoFiSampler || cutoffHz < 13500.0f) {
            sp.set(ParamId::FilterCutoff, cutoffHz);
        }
        if (sp.get(ParamId::MasterVolume) < 15.0f) sp.set(ParamId::MasterVolume, 75.0f);
        if (sp.synthMode == SynthEngineMode::LoFiSampler) {
            sp.set(ParamId::SoundDuration, std::clamp(sp.get(ParamId::SoundDuration), std::max(0.24f, durSec), 4.0f));
        } else if (sp.synthMode != SynthEngineMode::SamTTS) {
            sp.set(ParamId::SoundDuration, std::max(0.24f, durSec));
        }
        const auto smp = prUseCaptured_ ? prCustomSample_ : getGlobalSamplerBuffer();
        audio_.triggerCustomPolyNote(sp, smp);
    };

    if (prPlaying_) {
        prAccum_ += ImGui::GetIO().DeltaTime;
        const double stepSec = 60.0 / (std::max(40.0f, prBpm_) * 4.0);
        if (prAccum_ >= stepSec) {
            prAccum_ -= stepSec;
            for (int n = 0; n < 24; ++n) {
                if (prGrid_[static_cast<size_t>(n)][static_cast<size_t>(prStep_)]) {
                    triggerPrNote(48 + (23 - n), prAutoCutoff_[static_cast<size_t>(prStep_)], static_cast<float>(stepSec * 1.6));
                }
            }
            prStep_ = (prStep_ + 1) % 32;
        }
    }

    ImGui::BeginChild("##PRGrid", ImVec2(0.0f, 330.0f), true, ImGuiWindowFlags_HorizontalScrollbar);
    static constexpr const char* kPrNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    for (int n = 0; n < 24; ++n) {
        const int midi = 48 + (23 - n);
        ImGui::Text("%s%d", kPrNames[midi % 12], (midi / 12) - 1);
        ImGui::SameLine(42.0f);
        for (int s = 0; s < 32; ++s) {
            if (s > 0) ImGui::SameLine(0.0f, 2.0f);
            bool on = prGrid_[static_cast<size_t>(n)][static_cast<size_t>(s)];
            const bool isPlay = prPlaying_ && (s == prStep_);
            ImVec4 col = on ? ImVec4(0.68f, 0.34f, 1.0f, 1.0f) : ImVec4(0.18f, 0.14f, 0.28f, 1.0f);
            if (isPlay) col = on ? ImVec4(1.0f, 0.85f, 0.25f, 1.0f) : ImVec4(0.32f, 0.25f, 0.45f, 1.0f);
            ImGui::PushStyleColor(ImGuiCol_Button, col);
            char bId[24];
            std::snprintf(bId, sizeof(bId), "##pr_%d_%d", n, s);
            if (ImGui::Button(bId, ImVec2(20.0f, 14.0f))) {
                prGrid_[static_cast<size_t>(n)][static_cast<size_t>(s)] = !on;
                if (!on) {
                    triggerPrNote(midi, prAutoCutoff_[static_cast<size_t>(s)], 0.35f);
                }
            }
            ImGui::PopStyleColor();
        }
    }
    ImGui::EndChild();

    ImGui::TextColored(ImVec4(0.75f, 0.55f, 1.0f, 1.0f), "Filter Cutoff Automation Lane (Click/Drag bars)");
    for (int s = 0; s < 32; ++s) {
        if (s > 0) ImGui::SameLine(0.0f, 2.0f);
        char aId[24];
        std::snprintf(aId, sizeof(aId), "##pa_%d", s);
        ImGui::VSliderFloat(aId, ImVec2(20.0f, 70.0f), &prAutoCutoff_[static_cast<size_t>(s)], 250.0f, 16000.0f, "");
    }

    ImGui::End();
    ImGui::PopStyleColor(4);
}

// ============================================================================
// Super Studio Window 4: Game Dev SFX Pack Generator (Coral/Orange Theme)
// ============================================================================
void StudioUI::drawSfxPackGenWindow() {
    if (!showSfxPackGen_) return;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.16f, 0.08f, 0.05f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.58f, 0.20f, 0.08f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.90f, 0.34f, 0.14f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 0.48f, 0.22f, 0.85f));
    ImGui::SetNextWindowSize(ImVec2(430.0f, 280.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Game Dev SFX Pack Batch Generator", &showSfxPackGen_)) {
        ImGui::End();
        ImGui::PopStyleColor(4);
        return;
    }

    const char* packTypes[16] = {
        "Current / Last Used FX (Variations)",
        "Coins & Pickups",
        "Lasers & Zaps",
        "Explosions & Hits",
        "Powerups & LevelUp",
        "Jumps & Bounces",
        "UI Clicks & Menu Beeps",
        "Alarms & Sirens",
        "AdLib FM Arcade Pack",
        "Sega YM2612 Hits & Bass",
        "C64 SID Chiptune FX",
        "SAM Retro Voice Alerts",
        "Robot / Dalek Voice FX",
        "Karplus Plucked Strings",
        "Wavetable Sci-Fi Sweeps",
        "ALL FX Mega Mix (Every Engine!)"
    };
    ImGui::Combo("Pack Type", &sfxPackType_, packTypes, 16);
    ImGui::SliderInt("Variations", &sfxPackCount_, 3, 50);
    const char* fmts[2] = {"WAV (16-bit)", "MP3 (192 kbps)"};
    ImGui::Combo("Format", &sfxPackFmt_, fmts, 2);
    ImGui::InputText("Output Folder", sfxPackDir_, sizeof(sfxPackDir_));
    ImGui::SameLine();
    if (ImGui::Button("Browse...##SfxDir")) {
        requestSelectFolder(
            "Select SFX Pack Output Folder",
            sfxPackDir_,
            [this](const std::string& dir) {
                copyStr(sfxPackDir_, sizeof(sfxPackDir_), dir);
            }
        );
    }

    ImGui::Spacing();
    if (ImGui::Button("Generate & Export SFX Pack!", ImVec2(-1.0f, 36.0f))) {
        std::error_code ec;
        std::filesystem::create_directories(sfxPackDir_, ec);
        uint32_t rng = 0x9E3779B9u + static_cast<uint32_t>(sfxPackType_ * 97);
        auto rand01 = [&]() {
            rng = rng * 1664525u + 1013904223u;
            return static_cast<float>(rng >> 8) / static_cast<float>(0x00FFFFFFu);
        };
        int okCount = 0;
        for (int i = 0; i < sfxPackCount_; ++i) {
            const int mode = (sfxPackType_ == 15) ? (1 + (i % 14)) : sfxPackType_;
            SynthParams sp;
            sp.resetDefaults();
            if (mode == 0) { // Current / Last Used FX Variations (Variation #0 = Exact 1:1 original sound & speed!)
                sp = project_.params;
                const float pitchMul = (i == 0) ? 1.0f : (0.84f + rand01() * 0.34f);
                sp.set(ParamId::Frequency, std::clamp(sp.get(ParamId::Frequency) * pitchMul, 25.0f, 14000.0f));
                sp.set(ParamId::PitchStart, std::clamp(sp.get(ParamId::PitchStart) * pitchMul, 25.0f, 14000.0f));
                sp.set(ParamId::PitchEnd, std::clamp(sp.get(ParamId::PitchEnd) * pitchMul, 25.0f, 14000.0f));
                if (i > 0) {
                    sp.samSpeed = std::clamp(sp.samSpeed * (0.88f + rand01() * 0.25f), 0.4f, 2.5f);
                    sp.karplusBright = std::clamp(sp.karplusBright * (0.75f + rand01() * 0.4f), 5.0f, 100.0f);
                    sp.wtPos = rand01() * 100.0f;
                }
            } else if (mode == 1) { // Coins & Pickups
                sp.synthMode = SynthEngineMode::Chiptune;
                sp.primaryWaveform = WaveformType::Square;
                sp.set(ParamId::Frequency, 750.0f + rand01() * 500.0f);
                sp.set(ParamId::PitchSweep, 400.0f + rand01() * 400.0f);
                sp.set(ParamId::SoundDuration, 0.22f + rand01() * 0.14f);
            } else if (mode == 2) { // Lasers & Zaps
                sp.synthMode = SynthEngineMode::Chiptune;
                sp.primaryWaveform = WaveformType::Sawtooth;
                sp.set(ParamId::Frequency, 1200.0f + rand01() * 900.0f);
                sp.set(ParamId::PitchSweep, -900.0f - rand01() * 600.0f);
                sp.set(ParamId::SoundDuration, 0.18f + rand01() * 0.18f);
            } else if (mode == 3) { // Explosions & Hits
                sp.synthMode = SynthEngineMode::Chiptune;
                sp.set(ParamId::NoiseLevel, 85.0f);
                sp.set(ParamId::NoiseColor, 2.0f);
                sp.set(ParamId::Frequency, 85.0f + rand01() * 70.0f);
                sp.set(ParamId::BitCrusher, 35.0f + rand01() * 35.0f);
                sp.set(ParamId::SoundDuration, 0.45f + rand01() * 0.45f);
            } else if (mode == 4) { // Powerups
                sp.synthMode = SynthEngineMode::C64SID;
                sp.arpMode = 1 + (i % 3);
                sp.set(ParamId::Frequency, 320.0f + rand01() * 240.0f);
                sp.set(ParamId::SoundDuration, 0.45f + rand01() * 0.25f);
            } else if (mode == 5) { // Jumps
                sp.synthMode = SynthEngineMode::Chiptune;
                sp.set(ParamId::Frequency, 240.0f + rand01() * 180.0f);
                sp.set(ParamId::PitchSweep, 360.0f + rand01() * 320.0f);
                sp.set(ParamId::SoundDuration, 0.20f + rand01() * 0.12f);
            } else if (mode == 6) { // UI Clicks & Beeps
                sp.synthMode = SynthEngineMode::Chiptune;
                sp.primaryWaveform = (i % 2 == 0) ? WaveformType::Square : WaveformType::Triangle;
                sp.set(ParamId::Frequency, 600.0f + rand01() * 1200.0f);
                sp.set(ParamId::SoundDuration, 0.06f + rand01() * 0.08f);
            } else if (mode == 7) { // Alarms & Sirens
                sp.synthMode = SynthEngineMode::Chiptune;
                sp.set(ParamId::Frequency, 520.0f + rand01() * 300.0f);
                sp.set(ParamId::VibratoDepth, 45.0f);
                sp.set(ParamId::VibratoSpeed, 6.0f + rand01() * 8.0f);
                sp.set(ParamId::SoundDuration, 0.55f);
            } else if (mode == 8) { // AdLib FM Arcade
                sp.synthMode = SynthEngineMode::AdLibOPL2;
                sp.oplPatchIndex = (i * 11) % kAdLibPatchCount;
                sp.set(ParamId::Frequency, 180.0f + rand01() * 440.0f);
                sp.set(ParamId::SoundDuration, 0.45f);
            } else if (mode == 9) { // Sega YM2612
                sp.synthMode = SynthEngineMode::GenesisYM2612;
                sp.ymPatchIndex = i % kYm2612PatchCount;
                sp.set(ParamId::Frequency, 110.0f + rand01() * 330.0f);
                sp.set(ParamId::SoundDuration, 0.48f);
            } else if (mode == 10) { // C64 SID
                sp.synthMode = SynthEngineMode::C64SID;
                sp.sidWaveform = i % 7;
                sp.sidFilterMode = i % 3;
                sp.set(ParamId::Frequency, 180.0f + rand01() * 420.0f);
                sp.set(ParamId::SoundDuration, 0.45f);
            } else if (mode == 11) { // SAM Retro Voice Alerts
                static constexpr const char* kSamPhrases[6] = {"GAME OVER", "LEVEL UP", "WARNING", "READY", "DANGER", "POWER ON"};
                sp.synthMode = SynthEngineMode::SamTTS;
                std::snprintf(sp.samText.data(), sp.samText.size(), "%s", kSamPhrases[i % 6]);
                sp.set(ParamId::Frequency, 120.0f + rand01() * 45.0f);
                sp.set(ParamId::SoundDuration, 0.95f);
            } else if (mode == 12) { // Robot / Dalek
                sp.synthMode = SynthEngineMode::RobotVoice;
                sp.robotPresetType = i % kRobotPresetCount;
                sp.set(ParamId::Frequency, 110.0f + rand01() * 60.0f);
                sp.set(ParamId::SoundDuration, 0.65f);
            } else if (mode == 13) { // Karplus Plucks
                sp.synthMode = SynthEngineMode::KarplusString;
                sp.set(ParamId::Frequency, 220.0f + rand01() * 440.0f);
                sp.karplusBright = 50.0f + rand01() * 45.0f;
                sp.set(ParamId::SoundDuration, 0.75f);
            } else { // Wavetable Sci-Fi
                sp.synthMode = SynthEngineMode::WavetableMorph;
                sp.wtBankIndex = i % kWavetableBankCount;
                sp.wtPos = rand01() * 100.0f;
                sp.set(ParamId::Frequency, 200.0f + rand01() * 380.0f);
                sp.set(ParamId::SoundDuration, 0.65f);
            }
            std::vector<float> buf;
            SynthVoice::renderOffline(sp, 44100.0, 2, buf);
            char fn[512];
            std::snprintf(fn, sizeof(fn), "%s/sfx_%02d.%s", sfxPackDir_, i + 1, (sfxPackFmt_ == 0) ? "wav" : "mp3");
            std::string err;
            const bool ok = (sfxPackFmt_ == 0)
                ? AudioExporter::writeWavFile(fn, buf, 44100, 2, WavBitDepth::PCM16, err)
                : AudioExporter::writeMp3File(fn, buf, 44100, 2, 192, nullptr, err);
            if (ok) ++okCount;
        }
        setStatus("Exported " + std::to_string(okCount) + " SFX files to " + std::string(sfxPackDir_) + "/");
    }

    ImGui::End();
    ImGui::PopStyleColor(4);
}

// ============================================================================
// Super Studio Window 5: Custom Instrument Creator & Loop Forge (Royal Purple)
// ============================================================================
void StudioUI::drawInstrumentCreatorWindow() {
    if (!showInstCreator_) return;

    if (!instDraftInit_) {
        instDraft_ = project_.params;
        instSampleBuf_ = (project_.params.synthMode == SynthEngineMode::LoFiSampler) ? getGlobalSamplerBuffer() : nullptr;
        instDraftInit_ = true;
        instPreviewDirty_ = true;
    }

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.11f, 0.04f, 0.18f, 0.97f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.15f, 0.06f, 0.24f, 0.95f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.36f, 0.10f, 0.58f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.58f, 0.18f, 0.88f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.76f, 0.38f, 1.0f, 0.90f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.45f, 0.15f, 0.68f, 1.0f));

    ImGui::SetNextWindowSize(ImVec2(880.0f, 560.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Custom Instrument Creator & Loop Forge (instrument/)", &showInstCreator_)) {
        ImGui::End();
        ImGui::PopStyleColor(6);
        return;
    }

    auto rebuildCustomWaveFromHarmonics = [&]() {
        float maxAmp = 0.001f;
        for (int i = 0; i < kCustomWaveSize; ++i) {
            const double p = static_cast<double>(i) / static_cast<double>(kCustomWaveSize);
            double sum = 0.0;
            for (int h = 0; h < 16; ++h) {
                sum += static_cast<double>(instHarmonics_[static_cast<size_t>(h)]) * std::sin(kTwoPi * static_cast<double>(h + 1) * p);
            }
            instDraft_.customWave[static_cast<size_t>(i)] = static_cast<float>(sum);
            maxAmp = std::max(maxAmp, std::abs(instDraft_.customWave[static_cast<size_t>(i)]));
        }
        for (float& s : instDraft_.customWave) {
            s = std::clamp(s / maxAmp, -1.0f, 1.0f);
        }
        instDraft_.synthMode = SynthEngineMode::Chiptune;
        instDraft_.primaryWaveform = WaveformType::Custom;
        instDraft_.set(ParamId::WaveformBlend, 0.0f);
        if (instDraft_.get(ParamId::MasterVolume) < 20.0f) instDraft_.set(ParamId::MasterVolume, 75.0f);
        project_.params = instDraft_;
        markWaveformDirty(false);
        instPreviewDirty_ = true;
    };

    if (instPreviewDirty_) {
        SynthParams prevP = instDraft_;
        prevP.set(ParamId::SoundDuration, std::min(prevP.get(ParamId::SoundDuration), 1.0f));
        SynthVoice pv;
        pv.prepare(16000.0);
        pv.trigger(prevP, true);
        if (prevP.synthMode == SynthEngineMode::LoFiSampler) {
            const auto sb = instSampleBuf_ ? instSampleBuf_ : getGlobalSamplerBuffer();
            if (sb) pv.setCustomSampleBuffer(sb);
        }
        const size_t frames = static_cast<size_t>(std::max(0.1f, prevP.get(ParamId::SoundDuration)) * 16000.0f);
        std::vector<float> st(frames * 2u, 0.0f);
        pv.renderStereo(st.data(), frames, false);
        instPreviewWave_.resize(200);
        for (size_t i = 0; i < 200; ++i) {
            const size_t idx = (frames > 0) ? (i * frames / 200u) : 0;
            instPreviewWave_[i] = (idx * 2u < st.size()) ? st[idx * 2u] : 0.0f;
        }
        instPreviewDirty_ = false;
    }

    if (instLoopPreview_) {
        instLoopAccum_ += ImGui::GetIO().DeltaTime;
        const double loopPeriod = std::clamp(static_cast<double>(instDraft_.get(ParamId::SoundDuration)), 0.35, 3.0);
        if (instLoopAccum_ >= loopPeriod) {
            instLoopAccum_ = 0.0;
            audio_.triggerCustomPolyNote(instDraft_, instSampleBuf_ ? instSampleBuf_ : getGlobalSamplerBuffer());
        }
    }

    // Left column: Saved Custom Instruments (1..100+) auto-loaded from <exe_dir>/instrument/
    ImGui::BeginChild("##InstSavedList", ImVec2(240.0f, 0.0f), true);
    ImGui::TextColored(ImVec4(0.85f, 0.62f, 1.0f, 1.0f), "Saved Instruments");
    if (ImGui::SmallButton("Refresh Folder")) {
        presets_.reloadCustomInstruments();
    }
    ImGui::Separator();

    int customCount = 0;
    for (const auto& p : presets_.presets()) {
        if (p.category != "Custom Instruments") continue;
        ++customCount;
        const bool sel = (project_.activePresetName == p.name);
        if (ImGui::Selectable(p.name.c_str(), sel)) {
            project_.params = p.params;
            project_.activePresetName = p.name;
            activePresetId_ = p.id;
            instDraft_ = p.params;
            if (!p.customSamplePath.empty()) {
                auto sb = std::make_shared<SamplerBuffer>();
                if (loadWavForSampler(p.customSamplePath, *sb, nullptr)) {
                    sb->rootMidi = p.params.samplerRootMidi;
                    sb->nativeBits = static_cast<int>(p.params.samplerBits);
                    sb->loopEnabled = p.customSampleLoop;
                    const double scale = static_cast<double>(sb->sampleRate) / static_cast<double>(std::max(8000, p.customSampleOrigRate));
                    sb->loopStart = static_cast<uint32_t>(std::llround(static_cast<double>(p.customSampleLoopStart) * scale));
                    sb->loopEnd = std::min<uint32_t>(static_cast<uint32_t>(sb->monoSamples.size()), static_cast<uint32_t>(std::llround(static_cast<double>(p.customSampleLoopEnd) * scale)));
                    instSampleBuf_ = sb;
                    setGlobalSamplerBuffer(sb);
                }
            } else {
                instSampleBuf_.reset();
            }
            if (project_.params.synthMode == SynthEngineMode::LoFiSampler) {
                lastPianoMidi_ = project_.params.samplerRootMidi;
            }
            slSyncToPiano_ = false;
            std::snprintf(instNameBuf_, sizeof(instNameBuf_), "%s", p.name.c_str());
            instPreviewDirty_ = true;
            markWaveformDirty(true);
            audio_.updateParams(project_.params);
        }
    }
    if (customCount == 0) {
        ImGui::TextDisabled("No custom instruments yet.\nSave one on the right!");
    } else {
        ImGui::Separator();
        ImGui::TextDisabled("Loaded: %d instrument(s)", customCount);
    }
    ImGui::EndChild();
    ImGui::SameLine();

    // Right column: Live Tone & Loop Graphics + Save
    ImGui::BeginChild("##InstForge", ImVec2(0.0f, 0.0f), true);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.92f, 0.18f, 0.58f, 1.0f));
    if (ImGui::Button("Random Instrument")) {
        uint32_t st = nextSoundLabEntropySeed();
        auto nextU32 = [&]() -> uint32_t {
            uint32_t z = (st += 0x9E3779B9u);
            z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
            z = (z ^ (z >> 13)) * 0xC2B2AE35u;
            return z ^ (z >> 16);
        };
        auto r01 = [&]() -> float { return static_cast<float>(nextU32() >> 8) / static_cast<float>(0x01000000u); };
        auto rRange = [&](float lo, float hi) -> float { return lo + (hi - lo) * r01(); };
        auto rInt = [&](int lo, int hi) -> int { return (hi <= lo) ? lo : (lo + static_cast<int>(nextU32() % static_cast<uint32_t>(hi - lo + 1))); };

        static constexpr const char* kAdj[12] = {"Neon", "Hyper", "Cosmic", "Analog", "Cyber", "Crystal", "Velvet", "Solar", "Retro", "Acid", "Quantum", "Turbo"};
        static constexpr const char* kNoun[12] = {"Synth", "Bell", "Bass", "Pluck", "Lead", "Organ", "Pad", "Brass", "Voice", "Wave", "Chord", "Pulse"};

        instDraft_.resetDefaults();
        instSampleBuf_.reset();
        const int mode = rInt(0, 8);
        const int midiNote = rInt(42, 69);
        const float noteHz = 440.0f * std::pow(2.0f, static_cast<float>(midiNote - 69) / 12.0f);
        instDraft_.set(ParamId::Frequency, noteHz);
        instDraft_.set(ParamId::PitchStart, noteHz);
        instDraft_.set(ParamId::PitchEnd, noteHz);
        instDraft_.set(ParamId::MasterVolume, 85.0f);
        instDraft_.set(ParamId::Attack, rRange(2.0f, 90.0f));
        instDraft_.set(ParamId::Decay, rRange(60.0f, 650.0f));
        instDraft_.set(ParamId::Sustain, rRange(25.0f, 95.0f));
        instDraft_.set(ParamId::Release, rRange(80.0f, 650.0f));
        instDraft_.set(ParamId::SoundDuration, rRange(0.75f, 2.2f));
        instDraft_.set(ParamId::FilterCutoff, rRange(650.0f, 16500.0f));
        instDraft_.set(ParamId::Resonance, rRange(5.0f, 78.0f));
        instDraft_.set(ParamId::VibratoDepth, (r01() < 0.55f) ? rRange(6.0f, 45.0f) : 0.0f);
        instDraft_.set(ParamId::VibratoSpeed, rRange(2.0f, 9.5f));
        instDraft_.set(ParamId::Distortion, (r01() < 0.45f) ? rRange(8.0f, 55.0f) : 0.0f);
        instDraft_.set(ParamId::OscillatorDetune, rRange(-22.0f, 22.0f));
        instDraft_.set(ParamId::StereoWidth, rRange(60.0f, 185.0f));
        instDraft_.set(ParamId::DelayMix, (r01() < 0.50f) ? rRange(12.0f, 48.0f) : 0.0f);
        instDraft_.set(ParamId::ReverbMix, (r01() < 0.60f) ? rRange(12.0f, 52.0f) : 0.0f);
        instDraft_.arpMode = (r01() < 0.25f) ? rInt(1, 5) : 0;

        std::string genName;
        if (mode == 0) {
            // Sculpted 16-harmonic Custom Wave
            const int recipe = rInt(0, 4);
            for (int h = 0; h < 16; ++h) {
                const float inv = 1.0f / static_cast<float>(h + 1);
                if (recipe == 0) instHarmonics_[static_cast<size_t>(h)] = (h % 2 == 0) ? rRange(-1.0f, 1.0f) * inv : 0.0f; // Hollow reed/clarinet
                else if (recipe == 1) instHarmonics_[static_cast<size_t>(h)] = (h < 6 || h == 9 || h == 13) ? rRange(-0.9f, 0.9f) : 0.0f; // Metallic/Bell
                else if (recipe == 2) instHarmonics_[static_cast<size_t>(h)] = rRange(0.2f, 1.0f) * inv * ((h % 2 == 0) ? 1.0f : -0.7f); // Warm Brass/Saw
                else if (recipe == 3) instHarmonics_[static_cast<size_t>(h)] = (h == 0 || h == 1 || h == 3 || h == 7) ? rRange(0.3f, 1.0f) : rRange(-0.2f, 0.2f); // Organ Drawbar
                else instHarmonics_[static_cast<size_t>(h)] = rRange(-1.0f, 1.0f) * std::pow(inv, rRange(0.25f, 1.1f)); // Wild Harmonic
            }
            instHarmonics_[0] = std::max(0.35f, std::abs(instHarmonics_[0]));
            rebuildCustomWaveFromHarmonics();
            genName = std::string(kAdj[rInt(0, 11)]) + " " + kNoun[rInt(0, 11)];
        } else if (mode == 1) {
            instDraft_.synthMode = SynthEngineMode::AdLibOPL2;
            instDraft_.oplPatchIndex = rInt(0, kAdLibPatchCount - 1);
            genName = std::string("OPL ") + getAdLibPatch(instDraft_.oplPatchIndex).name;
        } else if (mode == 2) {
            instDraft_.synthMode = SynthEngineMode::GenesisYM2612;
            instDraft_.ymPatchIndex = rInt(0, kYm2612PatchCount - 1);
            genName = std::string("FM ") + ym2612PatchName(instDraft_.ymPatchIndex);
        } else if (mode == 3) {
            instDraft_.synthMode = SynthEngineMode::C64SID;
            instDraft_.sidWaveform = rInt(0, 6);
            instDraft_.sidFilterMode = rInt(0, 2);
            instDraft_.sidRingMod = (r01() < 0.35f);
            instDraft_.set(ParamId::PulseWidth, rRange(12.0f, 82.0f));
            genName = std::string(kAdj[rInt(0, 11)]) + " SID";
        } else if (mode == 4) {
            instDraft_.synthMode = SynthEngineMode::WavetableMorph;
            instDraft_.wtBankIndex = rInt(0, kWavetableBankCount - 1);
            instDraft_.wtPos = rRange(0.0f, 100.0f);
            instDraft_.wtScanSpeed = rRange(8.0f, 85.0f);
            genName = std::string("WT ") + wavetableBankName(instDraft_.wtBankIndex);
        } else if (mode == 5) {
            instDraft_.synthMode = SynthEngineMode::KarplusString;
            instDraft_.karplusBright = rRange(25.0f, 98.0f);
            instDraft_.karplusDamping = rRange(5.0f, 55.0f);
            genName = std::string(kAdj[rInt(0, 11)]) + " String";
        } else if (mode == 6) {
            instDraft_.synthMode = SynthEngineMode::RobotVoice;
            instDraft_.robotPresetType = rInt(0, kRobotPresetCount - 1);
            instDraft_.robotFormantShift = rRange(-40.0f, 40.0f);
            instDraft_.robotBuzz = rRange(40.0f, 95.0f);
            instDraft_.robotRingMod = rRange(15.0f, 85.0f);
            genName = std::string("Vox ") + robotPresetName(instDraft_.robotPresetType);
        } else if (mode == 7) {
            static constexpr const char* kSamInstWords[8] = {"PIXELWAVE", "CYBER", "FUTURE", "LASER", "POWER", "HYPER", "SYNTH", "ROBOT"};
            instDraft_.synthMode = SynthEngineMode::SamTTS;
            const char* w = kSamInstWords[rInt(0, 7)];
            std::snprintf(instDraft_.samText.data(), instDraft_.samText.size(), "%s", w);
            instDraft_.samSpeed = rRange(0.70f, 1.45f);
            instDraft_.samMouth = rRange(25.0f, 85.0f);
            instDraft_.samThroat = rRange(20.0f, 85.0f);
            instDraft_.set(ParamId::SoundDuration, 1.8f);
            genName = std::string("SAM ") + w;
        } else {
            // SoundLab Procedural Stereo Hybrid Instrument at exact 1:1 native speed!
            const int sr = std::max(8000, audio_.sampleRate());
            SoundLabPatch slp = generateSoundLabPatch("", 7, nextU32(), 2.2f);
            std::vector<float> stBuf;
            SoundLabEngine::renderOffline(slp, sr, stBuf);
            const size_t frames = stBuf.size() / 2u;
            auto sb = std::make_shared<SamplerBuffer>();
            sb->sampleRate = sr;
            sb->rootMidi = slp.baseMidi;
            sb->nativeBits = 16;
            sb->fileName = slp.name;
            sb->monoSamples.resize(frames);
            sb->rightSamples.resize(frames);
            for (size_t k = 0; k < frames; ++k) {
                sb->monoSamples[k] = stBuf[k * 2u];
                sb->rightSamples[k] = stBuf[k * 2u + 1u];
            }
            instSampleBuf_ = sb;
            setGlobalSamplerBuffer(sb);
            instDraft_.resetDefaults();
            instDraft_.synthMode = SynthEngineMode::LoFiSampler;
            instDraft_.samplerRootMidi = slp.baseMidi;
            instDraft_.samplerBits = 16.0f;
            const float rootHz = 440.0f * std::pow(2.0f, static_cast<float>(slp.baseMidi - 69) / 12.0f);
            instDraft_.set(ParamId::Frequency, rootHz);
            instDraft_.set(ParamId::PitchStart, rootHz);
            instDraft_.set(ParamId::PitchEnd, rootHz);
            instDraft_.set(ParamId::PitchSweep, 0.0f);
            instDraft_.set(ParamId::FineTune, 0.0f);
            instDraft_.set(ParamId::Attack, 1.0f);
            instDraft_.set(ParamId::Decay, 10.0f);
            instDraft_.set(ParamId::Sustain, 100.0f);
            instDraft_.set(ParamId::Release, 25.0f);
            instDraft_.set(ParamId::SoundDuration, 2.2f);
            instDraft_.set(ParamId::FilterCutoff, 20000.0f);
            instDraft_.set(ParamId::Resonance, 0.0f);
            instDraft_.set(ParamId::MasterVolume, 100.0f);
            instDraft_.set(ParamId::MasterDynamics, 0.0f);
            lastPianoMidi_ = slp.baseMidi;
            genName = slp.name;
        }

        if (genName.find('#') == std::string::npos) {
            char tag[16];
            std::snprintf(tag, sizeof(tag), " #%03X", nextU32() & 0xFFFu);
            genName += tag;
        }
        std::snprintf(instNameBuf_, sizeof(instNameBuf_), "%s", genName.c_str());

        project_.params = instDraft_;
        project_.activePresetName = instNameBuf_;
        if (instSampleBuf_) setGlobalSamplerBuffer(instSampleBuf_);
        slSyncToPiano_ = false;
        audio_.updateParams(project_.params);
        instPreviewDirty_ = true;
        markWaveformDirty(true);
        audio_.triggerCustomPolyNote(instDraft_, instSampleBuf_ ? instSampleBuf_ : getGlobalSamplerBuffer());
        setStatus("Generated Random Instrument: " + genName);
    }
    ImGui::PopStyleColor();
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Generate a brand-new unique instrument across Harmonics, AdLib, YM2612, SID, Wavetable, Karplus, Robot, SAM, & SoundLab!");
    ImGui::SameLine();
    if (ImGui::Button("Capture Last Synth / Note")) {
        instDraft_ = project_.params;
        instSampleBuf_ = (project_.params.synthMode == SynthEngineMode::LoFiSampler) ? getGlobalSamplerBuffer() : nullptr;
        const int capMidi = (instDraft_.synthMode == SynthEngineMode::LoFiSampler)
            ? instDraft_.samplerRootMidi
            : lastPianoMidi_;
        const float hz = 440.0f * std::pow(2.0f, static_cast<float>(capMidi - 69) / 12.0f);
        instDraft_.set(ParamId::Frequency, hz);
        instDraft_.set(ParamId::PitchStart, hz);
        instDraft_.set(ParamId::PitchEnd, hz);
        if (!project_.activePresetName.empty()) {
            std::snprintf(instNameBuf_, sizeof(instNameBuf_), "%s", project_.activePresetName.c_str());
        }
        instPreviewDirty_ = true;
        setStatus("Captured exact last sound (" + std::string(instNameBuf_) + ") at 1:1 speed!");
    }
    ImGui::SameLine();
    if (ImGui::Button("Play Note")) {
        audio_.triggerCustomPolyNote(instDraft_, instSampleBuf_ ? instSampleBuf_ : getGlobalSamplerBuffer());
    }
    ImGui::SameLine();
    ImGui::Checkbox("Loop Live", &instLoopPreview_);
    ImGui::SameLine();
    if (ImGui::Button("Load to Piano")) {
        project_.params = instDraft_;
        project_.activePresetName = instNameBuf_;
        if (instDraft_.synthMode == SynthEngineMode::LoFiSampler && instSampleBuf_) {
            setGlobalSamplerBuffer(instSampleBuf_);
            lastPianoMidi_ = instDraft_.samplerRootMidi;
        }
        slSyncToPiano_ = false;
        audio_.updateParams(project_.params);
        markWaveformDirty(true);
        setStatus("Loaded custom instrument to Piano: " + std::string(instNameBuf_));
    }

    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.88f, 0.65f, 1.0f, 1.0f), "Live Harmonic Tone Shaper (Drag bars to sculpt wave)");
    const float availW = std::max(200.0f, ImGui::GetContentRegionAvail().x);
    for (int h = 0; h < 16; ++h) {
        if (h > 0) ImGui::SameLine(0.0f, 3.0f);
        char hId[24];
        std::snprintf(hId, sizeof(hId), "##ih_%d", h);
        if (ImGui::VSliderFloat(hId, ImVec2((availW - 48.0f) / 16.0f, 82.0f), &instHarmonics_[static_cast<size_t>(h)], -1.0f, 1.0f, "")) {
            rebuildCustomWaveFromHarmonics();
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            audio_.triggerCustomPolyNote(instDraft_, getGlobalSamplerBuffer());
        }
    }

    // Live Waveform Preview Graph
    ImGui::TextColored(ImVec4(0.45f, 0.92f, 1.0f, 1.0f), "Live Instrument Tone Preview");
    const ImVec2 wp0 = ImGui::GetCursorScreenPos();
    const ImVec2 wp1(wp0.x + availW, wp0.y + 84.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(wp0, wp1, IM_COL32(18, 8, 30, 255), 6.0f);
    dl->AddRect(wp0, wp1, IM_COL32(180, 90, 255, 160), 6.0f);
    if (instPreviewWave_.size() > 1) {
        const float midY = wp0.y + 42.0f;
        for (size_t i = 1; i < instPreviewWave_.size(); ++i) {
            const float x0 = wp0.x + (static_cast<float>(i - 1) / 199.0f) * availW;
            const float x1 = wp0.x + (static_cast<float>(i) / 199.0f) * availW;
            const float y0 = midY - instPreviewWave_[i - 1] * 36.0f;
            const float y1 = midY - instPreviewWave_[i] * 36.0f;
            dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(190, 110, 255, 255), 2.0f);
        }
    }
    ImGui::Dummy(ImVec2(availW, 88.0f));

    // Tone & Loop Controls
    int engIdx = static_cast<int>(instDraft_.synthMode);
    if (ImGui::BeginCombo("Engine##InstEng", synthEngineModeName(instDraft_.synthMode))) {
        for (int e = 0; e < static_cast<int>(SynthEngineMode::Count); ++e) {
            const auto sm = static_cast<SynthEngineMode>(e);
            if (ImGui::Selectable(synthEngineModeName(sm), e == engIdx)) {
                instDraft_.synthMode = sm;
                instPreviewDirty_ = true;
            }
        }
        ImGui::EndCombo();
    }

    float cutoff = instDraft_.get(ParamId::FilterCutoff);
    if (ImGui::SliderFloat("Brightness (Cutoff)", &cutoff, 120.0f, 18000.0f, "%.0f Hz")) {
        instDraft_.set(ParamId::FilterCutoff, cutoff);
        instPreviewDirty_ = true;
    }
    float sus = instDraft_.get(ParamId::Sustain);
    if (ImGui::SliderFloat("Loop Sustain", &sus, 0.0f, 100.0f, "%.0f%%")) {
        instDraft_.set(ParamId::Sustain, sus);
        instPreviewDirty_ = true;
    }
    float vibD = instDraft_.get(ParamId::VibratoDepth);
    if (ImGui::SliderFloat("Loop Vibrato", &vibD, 0.0f, 100.0f, "%.0f%%")) {
        instDraft_.set(ParamId::VibratoDepth, vibD);
        instPreviewDirty_ = true;
    }
    float drive = instDraft_.get(ParamId::Distortion);
    if (ImGui::SliderFloat("Tone Drive", &drive, 0.0f, 100.0f, "%.0f%%")) {
        instDraft_.set(ParamId::Distortion, drive);
        instPreviewDirty_ = true;
    }
    float det = instDraft_.get(ParamId::OscillatorDetune);
    if (ImGui::SliderFloat("Chorus Detune", &det, -50.0f, 50.0f, "%.1f ct")) {
        instDraft_.set(ParamId::OscillatorDetune, det);
        instPreviewDirty_ = true;
    }

    ImGui::Separator();
    ImGui::InputText("Instrument Name", instNameBuf_, sizeof(instNameBuf_));
    if (ImGui::Button("Quick Save (Use Name Above)", ImVec2(240.0f, 34.0f))) {
        std::string err;
        const auto saveSmp = (instDraft_.synthMode == SynthEngineMode::LoFiSampler)
            ? (instSampleBuf_ ? instSampleBuf_ : getGlobalSamplerBuffer())
            : nullptr;
        if (ProjectManager::saveCustomInstrument(instNameBuf_, instDraft_, &err, saveSmp)) {
            presets_.reloadCustomInstruments();
            project_.params = instDraft_;
            project_.activePresetName = instNameBuf_;
            if (saveSmp) setGlobalSamplerBuffer(saveSmp);
            slSyncToPiano_ = false;
            audio_.updateParams(project_.params);
            markWaveformDirty(true);
            setStatus("Saved custom instrument: " + std::string(instNameBuf_) + " -> instrument/");
        } else {
            setStatus("Save instrument failed: " + err, true);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Save As... (Choose File Name)", ImVec2(-1.0f, 34.0f))) {
        const std::string instDir = ProjectManager::getExeInstrumentDir();
        std::error_code ec;
        std::filesystem::create_directories(instDir, ec);
        char defBuf[256];
        std::snprintf(defBuf, sizeof(defBuf), "%s.pwinst.json", instNameBuf_[0] ? instNameBuf_ : "custom_inst");
        const SynthParams draftCopy = instDraft_;
        const auto saveSmp = (instDraft_.synthMode == SynthEngineMode::LoFiSampler)
            ? (instSampleBuf_ ? instSampleBuf_ : getGlobalSamplerBuffer())
            : nullptr;
        requestSaveFile(
            "Save Custom Instrument As",
            defBuf,
            {{"PixelWave Instrument (*.pwinst.json)", "*.pwinst.json"}},
            "pwinst.json",
            instDir,
            [this, draftCopy, saveSmp](std::string pathStr) {
                if (pathStr.size() < 12 || pathStr.compare(pathStr.size() - 12, 12, ".pwinst.json") != 0) {
                    pathStr += ".pwinst.json";
                }
                std::string stem = std::filesystem::path(pathStr).filename().string();
                if (stem.size() > 12) stem.resize(stem.size() - 12);
                std::snprintf(instNameBuf_, sizeof(instNameBuf_), "%s", stem.c_str());
                std::string err;
                if (ProjectManager::saveCustomInstrumentToPath(pathStr, stem, draftCopy, &err, saveSmp)) {
                    presets_.reloadCustomInstruments();
                    project_.params = draftCopy;
                    project_.activePresetName = stem;
                    if (saveSmp) setGlobalSamplerBuffer(saveSmp);
                    slSyncToPiano_ = false;
                    audio_.updateParams(project_.params);
                    markWaveformDirty(true);
                    setStatus("Saved custom instrument: " + stem + " (" + pathStr + ")");
                } else {
                    setStatus("Save instrument failed: " + err, true);
                }
            }
        );
    }

    ImGui::EndChild();
    ImGui::End();
    ImGui::PopStyleColor(6);
}

SynthParams StudioUI::buildTrackerInstSynthParams(const TrackerInstrument& ti, int midiNote, float volume01) const {
    return AudioEngine::buildTrackerVoiceParams(ti, midiNote, volume01, (ti.engine == SynthEngineMode::SamTTS) ? 2.5f : 12.0f);
}

void StudioUI::auditionTrackerInstrument(int slotIdx, int midiNote) {
    if (slotIdx < 1 || slotIdx > kMaxTrackerInstruments) return;
    const auto& ti = trackerSong_.instruments[static_cast<size_t>(slotIdx)];
    if (ti.engine == SynthEngineMode::LoFiSampler && (!ti.sampleBuf || ti.sampleBuf->monoSamples.empty())) {
        setStatus("Instrument slot has no PCM sample loaded.", true);
        return;
    }
    // Use the exact same TrackerEngineState voice path & song instrument directly in AudioEngine (3s max)
    audio_.auditionTrackerInstrument(slotIdx, midiNote, ti.defaultVolume, 3.0f);
}

bool StudioUI::exportTrackerInstrumentWav(const TrackerInstrument& ti, const std::string& path, int midiNote, std::string* errOut) {
    std::string localErr;
    if (ti.engine == SynthEngineMode::LoFiSampler && ti.sampleBuf && !ti.sampleBuf->monoSamples.empty()) {
        if (AudioExporter::writeWavFile(path, ti.sampleBuf->monoSamples, std::max(8000, ti.sampleBuf->sampleRate), 1, WavBitDepth::PCM16, localErr)) {
            return true;
        }
        if (errOut) *errOut = localErr;
        return false;
    }

    // Render synth instrument note offline using SynthVoice
    constexpr int kSr = 44100;
    const float durSec = (ti.engine == SynthEngineMode::SamTTS) ? 2.2f : 1.6f;
    const size_t totalFrames = static_cast<size_t>(durSec * static_cast<float>(kSr));
    SynthParams sp = buildTrackerInstSynthParams(ti, midiNote, ti.defaultVolume);
    sp.set(ParamId::SoundDuration, durSec);

    SynthVoice voice;
    voice.prepare(kSr);
    voice.trigger(sp, true);
    if (ti.engine == SynthEngineMode::LoFiSampler && ti.sampleBuf) {
        voice.setCustomSampleBuffer(ti.sampleBuf);
    }

    std::vector<float> interleaved(totalFrames * 2, 0.0f);
    voice.renderStereo(interleaved.data(), totalFrames, false);
    for (float& s : interleaved) s = std::clamp(s, -1.0f, 1.0f);
    if (AudioExporter::writeWavFile(path, interleaved, kSr, 2, WavBitDepth::PCM16, localErr)) {
        return true;
    }
    if (errOut) *errOut = localErr;
    return false;
}

void StudioUI::applyTrackerInstToPiano(const TrackerInstrument& ti) {
    beforeSnapshotStereo_ = previewStereo_;
    project_.params = buildTrackerInstSynthParams(ti, 60, ti.defaultVolume);
    project_.activePresetName = ti.name.empty() ? "Tracker Instrument" : ti.name;
    if (ti.engine == SynthEngineMode::LoFiSampler && ti.sampleBuf) {
        setGlobalSamplerBuffer(ti.sampleBuf);
    }
    slSyncToPiano_ = false;
    markWaveformDirty(true);
    audio_.updateParams(project_.params);
    if (audio_.isMidiPlaying()) audio_.midiSetUseSelectedInstrument(true);
    setStatus("Piano & Synth now using Tracker Instrument: " + project_.activePresetName);
}

void StudioUI::sendTrackerInstsToSongStudio() {
    auto trackerEngineToSongEng = [](SynthEngineMode m) -> int {
        switch (m) {
        case SynthEngineMode::Chiptune: return 0;
        case SynthEngineMode::AdLibOPL2: return 1;
        case SynthEngineMode::RobotVoice: return 2;
        case SynthEngineMode::SamTTS: return 3;
        case SynthEngineMode::GenesisYM2612: return 4;
        case SynthEngineMode::C64SID: return 5;
        case SynthEngineMode::KarplusString: return 6;
        case SynthEngineMode::WavetableMorph: return 7;
        case SynthEngineMode::LoFiSampler: return 8;
        default: return 0;
        }
    };

    int assigned = 0;
    for (int i = 1; i <= kMaxTrackerInstruments && assigned < AudioEngine::kSongTracks; ++i) {
        const auto& ti = trackerSong_.instruments[static_cast<size_t>(i)];
        const bool hasSample = (ti.engine == SynthEngineMode::LoFiSampler && ti.sampleBuf && !ti.sampleBuf->monoSamples.empty());
        const bool nonDefault = hasSample || (ti.engine != SynthEngineMode::Chiptune) || (ti.name != "Chip Lead" && ti.name.rfind("Empty", 0) != 0);
        if (!nonDefault) continue;

        const int eng = trackerEngineToSongEng(ti.engine);
        int instIdx = ti.subPatch;
        if (ti.engine == SynthEngineMode::Chiptune || ti.engine == SynthEngineMode::C64SID) instIdx = ti.waveform;
        const int volPct = std::clamp(static_cast<int>(ti.defaultVolume * 100.0f), 10, 100);
        audio_.setSongTrackConfig(assigned, eng, instIdx, volPct, false);
        audio_.setSongTrackSample(assigned, (ti.engine == SynthEngineMode::LoFiSampler) ? ti.sampleBuf : nullptr);
        ++assigned;
    }
    showSongStudio_ = true;
    setStatus("Loaded " + std::to_string(assigned) + " tracker instrument(s) into 10-Track Polymorph Studio!");
}

void StudioUI::drawTrackerInstrumentsWindow() {
    if (!showTrackerInstruments_) return;

    ImGui::SetNextWindowSize(ImVec2(820.0f, 520.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Tracker Instruments — All Sounds (Test & Save)", &showTrackerInstruments_)) {
        ImGui::End();
        return;
    }

    ImGui::TextColored(ImVec4(0.35f, 0.95f, 0.65f, 1.0f), "Song: %s (%s)",
                       trackerSong_.title.c_str(), trackerSong_.sourceFormat.c_str());
    ImGui::SameLine();
    ImGui::Checkbox("Active / Used Only", &trackerInstActiveOnly_);
    ImGui::SameLine();
    ImGui::Checkbox("Keys Play Tracker Inst", &trackerUseInstOnKeys_);
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.28f, 0.80f, 1.0f));
    if (ImGui::Button("Send Top 10 -> 10-Track")) {
        sendTrackerInstsToSongStudio();
    }
    ImGui::PopStyleColor();

    ImGui::Checkbox("Use Song Note (Exact Pitch)", &trackerTestUseSongNote_);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(130.0f);
    ImGui::SliderInt("Manual Note##TrkAllNote", &trackerTestMidi_, 24, 96, "%d");
    ImGui::SameLine();
    if (ImGui::Button("C-3")) { trackerTestMidi_ = 48; trackerTestUseSongNote_ = false; }
    ImGui::SameLine();
    if (ImGui::Button("C-4")) { trackerTestMidi_ = 60; trackerTestUseSongNote_ = false; }
    ImGui::SameLine();
    if (ImGui::Button("C-5")) { trackerTestMidi_ = 72; trackerTestUseSongNote_ = false; }
    ImGui::SameLine();
    if (ImGui::Button("Stop Test")) audio_.stopTrackerAudition();

    // Scan song order/patterns to find exact pitch & volume each instrument is played at in the tracker song
    std::array<bool, kMaxTrackerInstruments + 1> usedInPat{};
    std::array<int, kMaxTrackerInstruments + 1> songMidi{};
    std::array<float, kMaxTrackerInstruments + 1> songVol{};
    songMidi.fill(-1);
    for (int i = 1; i <= kMaxTrackerInstruments; ++i) {
        songVol[static_cast<size_t>(i)] = trackerSong_.instruments[static_cast<size_t>(i)].defaultVolume;
    }
    std::array<int, kMaxTrackerChannels> chInst{};
    chInst.fill(1);
    auto scanPat = [&](const TrackerPattern& pat) {
        for (int r = 0; r < pat.rows; ++r) {
            for (int c = 0; c < pat.channels && c < kMaxTrackerChannels; ++c) {
                const auto& cell = pat.at(r, c);
                if (cell.inst >= 1 && cell.inst <= kMaxTrackerInstruments) {
                    chInst[static_cast<size_t>(c)] = cell.inst;
                    usedInPat[static_cast<size_t>(cell.inst)] = true;
                }
                if (cell.note >= 1 && cell.note <= 96) {
                    const int inst = std::clamp(chInst[static_cast<size_t>(c)], 1, kMaxTrackerInstruments);
                    usedInPat[static_cast<size_t>(inst)] = true;
                    if (songMidi[static_cast<size_t>(inst)] < 0) {
                        songMidi[static_cast<size_t>(inst)] = trackerNoteToMidi(cell.note);
                        if (cell.vol <= 64) {
                            songVol[static_cast<size_t>(inst)] = static_cast<float>(cell.vol) / 64.0f;
                        }
                    }
                }
            }
        }
    };
    if (!trackerSong_.orderList.empty() && !trackerSong_.patterns.empty()) {
        for (int pIdx : trackerSong_.orderList) {
            if (pIdx >= 0 && pIdx < static_cast<int>(trackerSong_.patterns.size())) {
                scanPat(trackerSong_.patterns[static_cast<size_t>(pIdx)]);
            }
        }
    } else {
        for (const auto& pat : trackerSong_.patterns) scanPat(pat);
    }

    static constexpr const char* kMidiNoteNames[12] = {"C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"};
    auto fmtMidi = [&](int m, char* out, size_t cap) {
        const int mc = std::clamp(m, 12, 108);
        std::snprintf(out, cap, "%s%d", kMidiNoteNames[mc % 12], (mc / 12) - 1);
    };

    ImGui::Separator();
    if (ImGui::BeginTable("##TrkAllInstTable", 6,
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable,
        ImVec2(0.0f, 0.0f))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Slot", ImGuiTableColumnFlags_WidthFixed, 42.0f);
        ImGui::TableSetupColumn("Instrument Name", ImGuiTableColumnFlags_WidthStretch, 1.15f);
        ImGui::TableSetupColumn("Type / Source", ImGuiTableColumnFlags_WidthStretch, 1.15f);
        ImGui::TableSetupColumn("Test (3s max)", ImGuiTableColumnFlags_WidthFixed, 92.0f);
        ImGui::TableSetupColumn("Select", ImGuiTableColumnFlags_WidthFixed, 118.0f);
        ImGui::TableSetupColumn("Save Independently", ImGuiTableColumnFlags_WidthFixed, 152.0f);
        ImGui::TableHeadersRow();

        int shownCount = 0;
        for (int i = 1; i <= kMaxTrackerInstruments; ++i) {
            const auto& ti = trackerSong_.instruments[static_cast<size_t>(i)];
            const bool hasSample = (ti.engine == SynthEngineMode::LoFiSampler && ti.sampleBuf && !ti.sampleBuf->monoSamples.empty());
            const bool isEmptySampler = (ti.engine == SynthEngineMode::LoFiSampler && !hasSample);
            const bool isActive = !isEmptySampler && (hasSample || usedInPat[static_cast<size_t>(i)] || (ti.engine != SynthEngineMode::Chiptune) || (ti.name != "Chip Lead" && ti.name.rfind("Empty", 0) != 0));
            if (trackerInstActiveOnly_ && !isActive) continue;
            ++shownCount;

            ImGui::TableNextRow();
            ImGui::PushID(i);

            // Col 0: Slot
            ImGui::TableSetColumnIndex(0);
            char slotLbl[16];
            std::snprintf(slotLbl, sizeof(slotLbl), "%02X", i);
            const bool isCur = (i == trackerInstCursor_);
            if (isCur) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.65f, 0.90f, 1.0f));
            if (ImGui::SmallButton(slotLbl)) {
                trackerInstCursor_ = i;
                std::snprintf(trackerSamBuf_, sizeof(trackerSamBuf_), "%s", ti.samText.c_str());
            }
            if (isCur) ImGui::PopStyleColor();

            // Col 1: Name
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(ti.name.empty() ? "(Unnamed)" : ti.name.c_str());

            // Col 2: Type / Source
            ImGui::TableSetColumnIndex(2);
            if (ti.engine == SynthEngineMode::LoFiSampler) {
                if (hasSample) {
                    ImGui::TextColored(ImVec4(0.30f, 0.90f, 1.0f, 1.0f), "WAV (%zu smp, %dHz%s)",
                                       ti.sampleBuf->monoSamples.size(), ti.sampleBuf->sampleRate,
                                       ti.sampleBuf->loopEnabled ? ", Loop" : "");
                } else {
                    ImGui::TextDisabled("WAV (empty)");
                }
            } else if (ti.engine == SynthEngineMode::AdLibOPL2) {
                ImGui::Text("AdLib: %s", getAdLibPatch(ti.subPatch).name);
            } else if (ti.engine == SynthEngineMode::GenesisYM2612) {
                ImGui::Text("YM2612: %s", ym2612PatchName(ti.subPatch));
            } else {
                ImGui::Text("%s", synthEngineModeName(ti.engine));
            }

            // Col 3: Test Note (plays exact song note & volume by default, <= 3s max)
            ImGui::TableSetColumnIndex(3);
            const int useMidi = (trackerTestUseSongNote_ && songMidi[static_cast<size_t>(i)] >= 0)
                ? songMidi[static_cast<size_t>(i)]
                : trackerTestMidi_;
            const float useVol = (trackerTestUseSongNote_ && songMidi[static_cast<size_t>(i)] >= 0)
                ? songVol[static_cast<size_t>(i)]
                : ti.defaultVolume;
            char noteTxt[12];
            fmtMidi(useMidi, noteTxt, sizeof(noteTxt));
            char testBtnLbl[32];
            std::snprintf(testBtnLbl, sizeof(testBtnLbl), "Play %s", noteTxt);
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.62f, 0.34f, 1.0f));
            if (ImGui::SmallButton(testBtnLbl)) {
                trackerInstCursor_ = i;
                std::snprintf(trackerSamBuf_, sizeof(trackerSamBuf_), "%s", ti.samText.c_str());
                audio_.auditionTrackerInstrument(i, useMidi, useVol, 3.0f);
            }
            ImGui::PopStyleColor();

            // Col 4: Select in Tracker / Copy to Main Synth
            ImGui::TableSetColumnIndex(4);
            if (isCur) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.65f, 0.90f, 1.0f));
            if (ImGui::SmallButton(isCur ? "Active" : "Select")) {
                trackerInstCursor_ = i;
                std::snprintf(trackerSamBuf_, sizeof(trackerSamBuf_), "%s", ti.samText.c_str());
            }
            if (isCur) ImGui::PopStyleColor();
            ImGui::SameLine();
            if (ImGui::SmallButton("->Synth")) {
                trackerInstCursor_ = i;
                applyTrackerInstToPiano(ti);
            }

            // Col 5: Save Independently (User Inst + .WAV)
            ImGui::TableSetColumnIndex(5);
            if (ImGui::SmallButton("Save Inst")) {
                const SynthParams sp = buildTrackerInstSynthParams(ti, 60, ti.defaultVolume);
                std::string err;
                const std::string saveName = ti.name.empty() ? ("Tracker_Inst_" + std::to_string(i)) : ti.name;
                if (ProjectManager::saveCustomInstrument(saveName, sp, &err, ti.sampleBuf)) {
                    presets_.reloadCustomInstruments();
                    setStatus("Saved User Instrument: " + saveName);
                } else {
                    setStatus("Save failed: " + err, true);
                }
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("WAV")) {
                const std::string wavDir = ProjectManager::getExeWavDir();
                std::error_code ec;
                std::filesystem::create_directories(wavDir, ec);
                std::string defName = ti.name.empty() ? ("tracker_inst_" + std::to_string(i)) : ti.name;
                for (char& ch : defName) {
                    if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '_' && ch != '-') ch = '_';
                }
                defName += ".wav";
                const TrackerInstrument tiCopy = ti;
                const int midi = useMidi;
                requestSaveFile(
                    "Export Tracker Instrument WAV",
                    defName,
                    {{"WAV Audio (*.wav)", "*.wav"}},
                    "wav",
                    wavDir,
                    [this, tiCopy, midi](const std::string& filePath) {
                        std::string err;
                        if (exportTrackerInstrumentWav(tiCopy, filePath, midi, &err)) {
                            setStatus("Saved instrument WAV: " + filePath);
                        } else {
                            setStatus("WAV export failed: " + err, true);
                        }
                    }
                );
            }

            ImGui::PopID();
        }
        ImGui::EndTable();
        if (shownCount == 0) {
            ImGui::TextDisabled("No active instruments in this song. Uncheck 'Active / Used Only' to view all 32 slots.");
        }
    }
    ImGui::End();
}

} // namespace pw