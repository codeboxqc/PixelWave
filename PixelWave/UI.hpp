#pragma once

#include "AudioEngine.hpp"
#include "AudioExporter.hpp"
#include "CreativeLab.hpp"
#include "PresetManager.hpp"
#include "MidiHardware.hpp"
#include "MidiPlayer.hpp"
#include "ProjectManager.hpp"
#include "Settings.hpp"
#include "SoundLabPatch.hpp"
#include "SynthParams.hpp"
#include "TrackerModule.hpp"
#include "WaveformRenderer.hpp"

#include <string>
#include <vector>

namespace pw {

class StudioUI {
public:
    StudioUI(AudioEngine& audio, PresetManager& presets, AppSettings& settings);

    static void applyStudioTheme();
    void initialize();
    void renderFrame(int windowWidth, int windowHeight);

private:
    void markWaveformDirty(bool pushUndo = false);
    void regeneratePreviewBuffer();
    void applyParamsToAudio(bool pushUndo = false);
    void setStatus(const std::string& msg, bool isError = false);
    void handleKeyboardShortcuts();

    void drawTopToolbar(float width);
    void drawLeftPanel();
    void drawCenterPanel();
    void drawRightPanel();
    void drawBottomPanel(float width);
    void drawPianoPanel(float width);
    void drawSequencerWindow();
    void drawSongStudioWindow();
    void drawTrackerWindow();
    void drawTrackerInstrumentsWindow();
    SynthParams buildTrackerInstSynthParams(const TrackerInstrument& ti, int midiNote, float volume01 = 0.85f) const;
    void auditionTrackerInstrument(int slotIdx, int midiNote);
    bool exportTrackerInstrumentWav(const TrackerInstrument& ti, const std::string& path, int midiNote, std::string* errOut);
    void applyTrackerInstToPiano(const TrackerInstrument& ti);
    void sendTrackerInstsToSongStudio();
    void drawMpcPadsWindow();
    void drawMasterRackWindow();
    void drawPianoRollWindow();
    void drawSfxPackGenWindow();
    void drawInstrumentCreatorWindow();
    void drawSoundLabWindow();
    void drawProLabWindow();
    void drawCrtVisualizerWindow();
    void syncSoundLabToLastInstrument(bool alsoUpdatePreview = true);
    void slApplyAndAudition(const SoundLabPatch& p, bool pushUndo = true);
    void rebuildMidiNoteBars(const struct MidiSong& song);
    void playPianoNote(int midiNote);

    void drawExportModal();
    void drawAudioSettingsModal();
    void drawProjectModal();
    void drawSavePresetModal();
    void drawRenamePresetModal();

    AudioEngine& audio_;
    PresetManager& presets_;
    AppSettings& settings_;
    AudioExporter exporter_;

    ProjectData project_{};
    UndoRedoStack undoStack_{100};

    // Cached preview waveform & before/after comparison snapshot
    std::vector<float> previewStereo_;
    std::vector<float> beforeSnapshotStereo_;
    std::vector<float> spectrumDb_;
    AudioMetrics metrics_{};
    WaveformViewState waveView_{};
    bool waveformDirty_ = true;

    // UI state
    int selectedCategoryIdx_ = 0;
    bool favoritesOnly_ = false;
    bool showPiano_ = true;
    bool showFallingNotes_ = true;
    bool showSequencer_ = false;
    bool showSongStudio_ = false;
    bool songStepRec_ = false;
    int selectedSongTrack_ = 0;
    int songStepCursor_ = 0;

    // Tracker Song Editor state
    bool showTracker_ = false;
    bool showTrackerInstruments_ = false;
    bool trackerInstActiveOnly_ = true;
    bool trackerUseInstOnKeys_ = true;
    bool trackerTestUseSongNote_ = true;
    int trackerTestMidi_ = 60;
    bool trackerRecMode_ = true;
    TrackerSong trackerSong_{};
    int trackerOrderCursor_ = 0;
    int trackerRowCursor_ = 0;
    int trackerChanCursor_ = 0;
    int trackerInstCursor_ = 1;
    int trackerEditStep_ = 1;
    char trackerTitleBuf_[64] = "PixelWave Tracker Song";
    char trackerSamBuf_[128] = "PIXELWAVE";

    // Super Studio: Visualizers, MPC Pads, Master Rack, Piano Roll, SFX Pack Gen
    int scopeMode_ = 0; // 0=Standard, 1=Lissajous XY, 2=32-Band LED, 3=16-Ch Tracker VU
    std::array<float, 32> ledPeakHold_{};

    bool showMpcPads_ = false;
    bool mpcLeftClickAssign_ = false;
    struct MpcPad {
        char label[24] = "Pad";
        int engine = 0;
        int subPatch = 0;
        int midi = 60;
        float r = 0.2f, g = 0.6f, b = 0.9f;
        bool hasCustomParams = false;
        SynthParams customParams{};
        std::shared_ptr<const SamplerBuffer> customSample;
    };
    std::array<MpcPad, 16> mpcPads_{};
    int selectedMpcPad_ = 0;

    bool showMasterRack_ = false;
    AudioEngine::MasterRackSettings masterRack_{};

    bool showPianoRoll_ = false;
    bool prUseCaptured_ = false;
    bool prNativeC4_ = true;
    SynthParams prCustomParams_{};
    std::shared_ptr<const SamplerBuffer> prCustomSample_;
    std::string prInstName_ = "Follow Live Synth";
    std::array<std::array<bool, 32>, 24> prGrid_{};
    std::array<float, 32> prAutoCutoff_{};
    bool prPlaying_ = false;
    int prStep_ = 0;
    double prAccum_ = 0.0;
    float prBpm_ = 125.0f;

    bool showSfxPackGen_ = false;
    int sfxPackType_ = 0;
    int sfxPackCount_ = 10;
    int sfxPackFmt_ = 0; // 0=WAV, 1=MP3
    char sfxPackDir_[256] = "sfx_pack";

    // Purple Custom Instrument Creator & Loop Forge
    bool showInstCreator_ = false;
    bool instDraftInit_ = false;
    SynthParams instDraft_{};
    std::shared_ptr<const SamplerBuffer> instSampleBuf_;
    char instNameBuf_[64] = "My Custom Inst";
    bool instLoopPreview_ = false;
    double instLoopAccum_ = 0.0;
    std::array<float, 16> instHarmonics_{};
    std::vector<float> instPreviewWave_;
    bool instPreviewDirty_ = true;

    // SOUND LAB — CREATE NEW SOUND (Pink / Magenta Workstation)
    bool showSoundLab_ = false;
    bool slInitDone_ = false;
    bool slSyncToPiano_ = false;
    MidiHardware midiHw_{};
    std::array<bool, 128> hwMidiNoteDown_{};
    SoundLabPatch slPatch_{};
    SoundLabPatch slPatchB_{};
    bool slCompareB_ = false;
    SoundLabUndoStack slUndo_{50};
    std::vector<SoundLabPatch> slVariations_;
    int slVariationIdx_ = -1;
    std::vector<SoundLabPatch> slPresets_;
    std::vector<SoundLabPatch> slRecent_;
    char slPromptBuf_[256] = "Create a completely original disco bass";
    char slNameBuf_[64] = "Neon Disco Bass";
    int slGenCat_ = 0;
    int slDurPreset_ = 0; // 0=5s, 1=10s, 2=15s, 3=30s, 4=Custom
    uint32_t slSeed_ = 1337u;
    int slSelectedModId_ = 1;
    int slWiringFromId_ = -1;
    int slAddModType_ = 0;
    int slTrackerSlot_ = 1;
    std::vector<float> slPreviewWave_;
    std::vector<float> slSpectrumDb_;
    bool slPreviewDirty_ = true;
    bool slLastInstDirty_ = false;

    // PRO LAB (8 Next-Gen Creative Tools) & Retro CRT 3D Visualizer
    bool showProLab_ = false;
    bool showCrtVisualizer_ = false;
    struct ProLabUiState {
        PixelArtCanvas pixelCanvas{};
        int pixelColorIdx = 0;
        SoundLabPatch dnaParentA{};
        SoundLabPatch dnaParentB{};
        bool dnaInit = false;
        float dnaBias = 0.5f;
        float dnaMut = 0.35f;
        std::array<SoundLabPatch, 6> dnaChildren{};
        bool dnaHasChildren = false;
        int demakeChipIdx = 0;
        int demakeBpm = 128;
        bool demakeAddAcc = true;
        std::string demakeStatus;
        int composerGenreIdx = 0;
        int composerBpm = 0;
        LifeEuclidState lifeEuclid{};
        double lifeEuclidAccum = 0.0;
        TrackerSong eraBackupSong{};
        bool hasEraBackup = false;
        int devCodeLang = 0;
        char devSymBuf_[64] = "pixelwave_sfx";
        int crtVizMode = 3;
        std::array<std::array<float, 32>, 28> crtWaterfall{};
        int crtWfRow = 0;
    } proLab_{};

    bool autoScrollPiano_ = true;
    struct PianoNoteBar { double startSec; double endSec; int midiNote; bool isBass; };
    std::vector<PianoNoteBar> midiNoteBars_;
    int pianoBaseOctave_ = 3; // C3..C6 (3 octaves + top C)
    int lastPianoMidi_ = 69;  // A4
    int lastMousePianoMidi_ = -1;
    std::array<bool, 37> prevPianoKeyDown_{};
    int prevPianoKeyBaseMidi_ = 48;
    MidiSong loadedMidiSong_{};
    std::string loadedMidiTitle_ = "None";
    int midiModeUi_ = 0;      // 0 = AutoPlay, 1 = LearnWait
    float midiSpeedUi_ = 1.0f;
    std::string activePresetId_;
    char paramSearch_[64] = "";
    char presetSearch_[64] = "";

    // Modals
    bool openExportPopup_ = false;
    bool openAudioPopup_ = false;
    bool openProjectSavePopup_ = false;
    bool openProjectLoadPopup_ = false;
    bool openSavePresetPopup_ = false;
    bool openRenamePresetPopup_ = false;

    char projectPathBuf_[512] = "pixelwave_project.pws.json";
    char projectNameBuf_[128] = "Untitled Project";
    char exportDirBuf_[512] = ".";
    char exportNameBuf_[128] = "pixelwave_sfx";
    char newPresetNameBuf_[128] = "My Retro SFX";
    char renamePresetBuf_[128] = "";
    std::string renameTargetId_;

    int pendingAudioDeviceIdx_ = -1;
    int pendingAudioSampleRate_ = 48000;

    std::string statusMsg_ = "Ready";
    bool statusIsError_ = false;
    ExportResult lastExportResult_{};
    bool hasLastExportResult_ = false;
};

} // namespace pw