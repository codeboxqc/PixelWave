#pragma once

#include "AdLibSynth.hpp"
#include "Effects.hpp"
#include "Envelope.hpp"
#include "ExtraSynths.hpp"
#include "Filter.hpp"
#include "MidiPlayer.hpp"
#include "Modulation.hpp"
#include "NoiseGenerator.hpp"
#include "Oscillator.hpp"
#include "RobotVoiceSynth.hpp"
#include "SoundLabEngine.hpp"
#include "SynthParams.hpp"
#include "TrackerModule.hpp"

#include "miniaudio.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace pw {

// Wait-free single-producer / single-consumer Triple Buffer for lock-free SynthParams snapshots
template <typename T>
class TripleBuffer {
public:
    TripleBuffer() = default;

    void write(const T& value) {
        buffers_[writeIdx_] = value;
        const uint8_t prev = sharedState_.exchange(static_cast<uint8_t>(writeIdx_ | kDirtyBit), std::memory_order_acq_rel);
        writeIdx_ = prev & kIndexMask;
    }

    bool consume(T& out) {
        const uint8_t state = sharedState_.load(std::memory_order_acquire);
        if ((state & kDirtyBit) == 0u) return false;
        const uint8_t prev = sharedState_.exchange(readIdx_, std::memory_order_acq_rel);
        readIdx_ = prev & kIndexMask;
        out = buffers_[readIdx_];
        return true;
    }

    const T& latestRead() const { return buffers_[readIdx_]; }

private:
    static constexpr uint8_t kIndexMask = 0x03u;
    static constexpr uint8_t kDirtyBit = 0x80u;

    std::array<T, 3> buffers_{};
    uint8_t writeIdx_ = 0;
    uint8_t readIdx_ = 1;
    std::atomic<uint8_t> sharedState_{2};
};

// Lock-free SPSC Command Ring Buffer
template <typename T, size_t Capacity>
class SpscQueue {
public:
    bool push(const T& item) {
        const size_t h = head_.load(std::memory_order_relaxed);
        const size_t next = (h + 1) % Capacity;
        if (next == tail_.load(std::memory_order_acquire)) return false;
        ring_[h] = item;
        head_.store(next, std::memory_order_release);
        return true;
    }

    bool pop(T& out) {
        const size_t t = tail_.load(std::memory_order_relaxed);
        if (t == head_.load(std::memory_order_acquire)) return false;
        out = ring_[t];
        tail_.store((t + 1) % Capacity, std::memory_order_release);
        return true;
    }

private:
    std::array<T, Capacity> ring_{};
    std::atomic<size_t> head_{0};
    std::atomic<size_t> tail_{0};
};

// Self-contained synthesizer voice used identically in real-time playback and offline export
class SynthVoice {
public:
    SynthVoice();

    void prepare(double sampleRate);
    void trigger(const SynthParams& params, bool snapSmoothers = true);
    void setCustomSampleBuffer(std::shared_ptr<const SamplerBuffer> buf);
    void updateTargetParams(const SynthParams& params);
    const SynthParams& target() const { return target_; }
    void stop();
    void seek(double timeSec);

    void renderStereo(float* outInterleaved, size_t frames, bool loop);

    bool isActive() const { return active_; }
    double sampleRate() const { return sampleRate_; }
    double positionSec() const { return envelope_.currentTimeSec(); }
    double durationSec() const { return envelope_.effective().totalDurationSec; }

    static void renderOffline(
        const SynthParams& params,
        double sampleRate,
        int channels,
        std::vector<float>& outInterleaved,
        const std::function<void(float)>& progressCb = nullptr
    );

private:
    double sampleRate_ = 48000.0;
    bool active_ = false;
    SynthParams target_{};

    OscillatorBank osc_;
    AdLibSynth adlib_;
    RobotVoiceSynth robot_;
    SamSpeechSynth sam_;
    Ym2612Synth ym2612_;
    Sid6581Synth sid_;
    KarplusSynth karplus_;
    WavetableSynth wavetable_;
    LoFiSamplerSynth sampler_;
    NoiseGenerator noise_;
    Envelope envelope_;
    ModulationEngine mod_;
    FilterStage filter_;
    EffectsChain effects_;
    std::array<ParameterSmoother, kParamCount> smoothers_{};
    double arpPhase_ = 0.0;
    int arpStep_ = 0;
};

struct AudioDeviceInfo {
    std::string name;
    int index = -1;
    bool isDefault = false;
};

class AudioEngine {
public:
    static constexpr size_t kScopeSize = 2048;

    AudioEngine();
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool initialize(int sampleRate = 48000, int deviceIndex = -1);
    void shutdown();

    void refreshDevices();
    const std::vector<AudioDeviceInfo>& playbackDevices() const { return devices_; }
    int currentDeviceIndex() const { return currentDeviceIndex_; }
    int sampleRate() const { return sampleRate_; }
    bool isDeviceReady() const { return deviceInitialized_; }
    const std::string& lastError() const { return lastError_; }

    // Wait-free controls called from UI thread
    void updateParams(const SynthParams& params);
    void play();
    void stop();
    void pause();
    void restart();
    void preview();
    void seek(double timeSec);
    void setLoop(bool enabled);
    void playTestTone();

    // MIDI Player & Interactive Piano Teaching Mode
    void loadMidiSong(const MidiSong& song);
    void midiPlay();
    void midiStop();
    void midiPause();
    void midiSetMode(MidiPlayMode mode);
    void midiSetSpeed(double speed);
    void midiSeek(double timeSec);
    void midiSetUseSelectedInstrument(bool useSelected);
    void triggerLivePianoNote(int midiNote);
    void setLearnKeyState(int midiNote, bool down);

    // 10-second live audio recorder (real-time safe, preallocated)
    void startRecording(double durationSec = 10.0);
    void stopRecording();
    bool isRecording() const { return recActive_.load(std::memory_order_acquire); }
    double recordingRemainingSec() const { return recRemainingSec_.load(std::memory_order_relaxed); }
    bool hasFinishedRecording() const { return recFinished_.load(std::memory_order_acquire); }
    std::vector<float> takeRecordedBuffer();

    // 16-Step Chiptune Sequencer
    void setSequencerPlaying(bool playing);
    bool isSequencerPlaying() const { return seqPlaying_.load(std::memory_order_relaxed); }
    void setSequencerBpm(float bpm);
    float sequencerBpm() const { return seqBpm_.load(std::memory_order_relaxed); }
    void setSequencerStep(int track, int step, bool active);
    bool sequencerStepActive(int track, int step) const;
    void setSequencerBassNote(int step, int midiNote);
    int sequencerBassNote(int step) const;
    int currentSequencerStep() const { return seqCurrentStep_.load(std::memory_order_relaxed); }

    // 10-Track Polymorph Song Sequencer (Chiptune / AdLib OPL2 / Robot Voice)
    static constexpr int kSongTracks = 10;
    static constexpr int kSongMaxSteps = 32;
    void setSongSeqPlaying(bool playing);
    bool isSongSeqPlaying() const { return songSeqPlaying_.load(std::memory_order_relaxed); }
    void setSongSeqBpm(float bpm);
    float songSeqBpm() const { return songSeqBpm_.load(std::memory_order_relaxed); }
    void setSongSeqLength(int steps);
    int songSeqLength() const { return songSeqLength_.load(std::memory_order_relaxed); }
    int currentSongSeqStep() const { return songSeqCurrentStep_.load(std::memory_order_relaxed); }
    void setSongTrackConfig(int track, int engineMode, int instrumentIdx, int volumePct, bool muted);
    void setSongTrackSample(int track, std::shared_ptr<const SamplerBuffer> buf);
    void getSongTrackConfig(int track, int& engineMode, int& instrumentIdx, int& volumePct, bool& muted) const;
    void setSongStepNote(int track, int step, int midiNote);
    int songStepNote(int track, int step) const;

    // Live Microphone -> Robot / Dalek Vocoder
    bool setMicVocoderEnabled(bool enable);
    bool isMicVocoderEnabled() const { return micEnabled_.load(std::memory_order_relaxed); }

    // 16-Channel Tracker Song Engine (fused with all 9 synth engines + .MOD/.S3M/.XM/.IT/.PWTRK)
    void setTrackerSong(const TrackerSong& song);
    void trackerPlay(bool loopPattern = false, int startOrder = 0, int startRow = 0);
    void trackerStop();
    bool isTrackerPlaying() const { return trackerPlaying_.load(std::memory_order_relaxed); }
    int trackerCurrentOrder() const { return trackerOrderAtomic_.load(std::memory_order_relaxed); }
    int trackerCurrentRow() const { return trackerRowAtomic_.load(std::memory_order_relaxed); }
    float trackerChannelPeak(int ch) const {
        if (ch < 0 || ch >= kMaxTrackerChannels) return 0.0f;
        return trackerChPeaks_[static_cast<size_t>(ch)].load(std::memory_order_relaxed);
    }
    static SynthParams buildTrackerVoiceParams(const TrackerInstrument& ti, int midiNote, float vol01, float maxDurSec = 12.0f);
    void auditionTrackerInstrument(int instIdx, int midiNote, float vol01 = -1.0f, float maxDurSec = 3.0f);
    void stopTrackerAudition();
    static void renderTrackerSongOffline(const TrackerSong& song, std::vector<float>& outInterleaved, int sampleRate);

    // Master Studio Rack (4-Band EQ + Compressor + Tone Switch) & Custom Poly Note
    struct MasterRackSettings {
        bool enabled = true;
        float eqLowDb = 0.0f;     // -12..+12 dB (100 Hz)
        float eqLowMidDb = 0.0f;  // -12..+12 dB (500 Hz)
        float eqHighMidDb = 0.0f; // -12..+12 dB (2.5 kHz)
        float eqHighDb = 0.0f;    // -12..+12 dB (8 kHz)
        float compThreshDb = -6.0f; // -24..0 dB
        float compDriveDb = 0.0f;   // 0..+12 dB
        int toneMode = 0;           // 0=Clean, 1=Warm Tape, 2=GameBoy, 3=Arcade
    };
    void setMasterRack(const MasterRackSettings& rack);
    float masterRackGainReductionDb() const { return masterGrDb_.load(std::memory_order_relaxed); }
    void triggerCustomPolyNote(const SynthParams& params, std::shared_ptr<const SamplerBuffer> customSample = nullptr);

    // Sound Lab Modular Synthesis Engine (runs alongside Tracker without stopping it)
    void setSoundLabPatch(const SoundLabPatch& patch);
    void soundLabPlay(int midiNote = -1);
    void soundLabStop();
    void soundLabPause();
    void soundLabSetLoop(bool loop);
    bool isSoundLabPlaying() const { return slPlaying_.load(std::memory_order_relaxed); }
    bool isSoundLabPaused() const { return slPaused_.load(std::memory_order_relaxed); }
    bool isSoundLabLooping() const { return slLoop_.load(std::memory_order_relaxed); }
    double soundLabPositionSec() const { return slPosSec_.load(std::memory_order_relaxed); }

    // Atomic telemetry read by UI thread
    bool isPlaying() const { return isPlaying_.load(std::memory_order_relaxed); }
    bool isPaused() const { return isPaused_.load(std::memory_order_relaxed); }
    bool isLooping() const { return loopEnabled_.load(std::memory_order_relaxed); }
    double playbackPositionSec() const { return playbackPositionSec_.load(std::memory_order_relaxed); }

    bool isMidiPlaying() const { return midiIsPlaying_.load(std::memory_order_relaxed); }
    bool isMidiPaused() const { return midiIsPaused_.load(std::memory_order_relaxed); }
    bool isMidiWaiting() const { return midiWaiting_.load(std::memory_order_relaxed); }
    bool isMidiUsingSelectedInstrument() const { return midiUseSelectedAtomic_.load(std::memory_order_relaxed); }
    MidiPlayMode midiMode() const { return static_cast<MidiPlayMode>(midiModeAtomic_.load(std::memory_order_relaxed)); }
    double midiPositionSec() const { return midiPositionSec_.load(std::memory_order_relaxed); }
    double midiDurationSec() const { return midiDurationSec_.load(std::memory_order_relaxed); }
    int midiLastNote() const { return midiLastNote_.load(std::memory_order_relaxed); }
    uint64_t activeNotesLo() const { return activeNotesLo_.load(std::memory_order_relaxed); }
    uint64_t activeNotesHi() const { return activeNotesHi_.load(std::memory_order_relaxed); }
    uint64_t bassNotesLo() const { return bassNotesLo_.load(std::memory_order_relaxed); }
    uint64_t bassNotesHi() const { return bassNotesHi_.load(std::memory_order_relaxed); }
    uint64_t targetNotesLo() const { return targetNotesLo_.load(std::memory_order_relaxed); }
    uint64_t targetNotesHi() const { return targetNotesHi_.load(std::memory_order_relaxed); }
    uint64_t heldLearnLo() const { return heldLearnLo_.load(std::memory_order_relaxed); }
    uint64_t heldLearnHi() const { return heldLearnHi_.load(std::memory_order_relaxed); }
    int learnHits() const { return learnHits_.load(std::memory_order_relaxed); }
    int learnMisses() const { return learnMisses_.load(std::memory_order_relaxed); }
    int learnStreak() const { return learnStreak_.load(std::memory_order_relaxed); }
    int learnLastTimingMs() const { return learnLastTimingMs_.load(std::memory_order_relaxed); }
    float meterPeakL() const { return peakL_.load(std::memory_order_relaxed); }
    float meterPeakR() const { return peakR_.load(std::memory_order_relaxed); }
    float meterRmsL() const { return rmsL_.load(std::memory_order_relaxed); }
    float meterRmsR() const { return rmsR_.load(std::memory_order_relaxed); }

    void copyScopeSamples(float* dest, size_t count) const;
    void copyScopeStereo(float* destL, float* destR, size_t count) const;

private:
    enum class CmdType : uint8_t {
        Play,
        Stop,
        Pause,
        Restart,
        Preview,
        Seek,
        TestTone,
        MidiLoad,
        MidiPlay,
        MidiStop,
        MidiPause,
        MidiSetMode,
        MidiSetSpeed,
        MidiSeek,
        MidiSetVoiceOverride,
        LiveNote,
        LearnKeyState
    };
    struct AudioCmd {
        CmdType type = CmdType::Stop;
        double value = 0.0;
    };

    static void dataCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount);
    static void captureCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount);
    void processAudioCallback(float* outInterleaved, uint32_t frames);

    ma_context context_{};
    bool contextInitialized_ = false;
    ma_device device_{};
    bool deviceInitialized_ = false;
    ma_device captureDevice_{};
    bool captureInitialized_ = false;

    std::vector<AudioDeviceInfo> devices_;
    std::vector<ma_device_id> deviceIds_;
    int currentDeviceIndex_ = -1;
    int sampleRate_ = 48000;
    std::string lastError_;

    // Audio-thread-owned state (never touched directly by UI while device runs)
    SynthVoice voice_;
    static constexpr size_t kPolyVoiceCount = 8;
    std::array<std::unique_ptr<SynthVoice>, kPolyVoiceCount> polyVoices_;
    std::array<uint32_t, kPolyVoiceCount> polyAges_{};
    uint32_t polyAgeCounter_ = 0;
    std::array<float, 1024> polyScratch_{};
    SynthParams audioParams_{};
    bool rtPlaying_ = false;
    bool rtPaused_ = false;
    uint32_t testToneRemaining_ = 0;
    double testTonePhase_ = 0.0;

    void triggerPolyNote(const SynthParams& params, std::shared_ptr<const SamplerBuffer> customSample = nullptr);

    // 16-Step Sequencer state (lock-free atomic grid + audio-thread step timer)
    std::array<std::array<std::atomic<uint8_t>, 16>, 4> seqGrid_{};
    std::array<std::atomic<int>, 16> seqBassNotes_{};
    std::atomic<bool> seqPlaying_{false};
    std::atomic<float> seqBpm_{120.0f};
    std::atomic<int> seqCurrentStep_{0};
    double seqStepAccum_ = 0.0;
    int seqStepIdx_ = 0;

    // 10-Track Polymorph Song Sequencer state
    struct SongTrackAtomic {
        std::atomic<int> engineMode{0};     // 0=Chiptune, 1=AdLibOPL2, 2=RobotVoice
        std::atomic<int> instrumentIdx{0};  // Wave / AdLib patch / Robot mode
        std::atomic<int> volumePct{85};
        std::atomic<bool> muted{false};
        std::array<std::atomic<int>, kSongMaxSteps> notes{};
    };
    std::array<SongTrackAtomic, kSongTracks> songTracks_{};
    std::array<std::shared_ptr<const SamplerBuffer>, kSongTracks> songTrackSamples_{};
    mutable std::mutex songSampleMutex_;
    std::array<int, kSongTracks> songLastOplNotes_{};
    std::atomic<bool> songSeqPlaying_{false};
    std::atomic<float> songSeqBpm_{120.0f};
    std::atomic<int> songSeqLength_{16};
    std::atomic<int> songSeqCurrentStep_{0};
    double songSeqAccum_ = 0.0;
    int songSeqIdx_ = 0;

    // Live Mic Vocoder
    SpscQueue<float, 16384> micRing_;
    RobotVoiceSynth micRobot_;
    FilterStage micFilter_;
    EffectsChain micEffects_;
    std::atomic<bool> micEnabled_{false};

    // 16-Channel Tracker Engine State
    struct TrackerChannelState {
        int activeMidi = -1;
        int instIdx = 1;
        float vol01 = 1.0f;
        double baseFreqHz = 261.63;
        double curFreqHz = 261.63;
        double targetFreqHz = 261.63;
        uint8_t fxCmd = 0;
        uint8_t fxParam = 0;
        double vibPhase = 0.0;
        bool active = false;
    };
    struct TrackerEngineState {
        std::array<std::unique_ptr<SynthVoice>, kMaxTrackerChannels> voices;
        std::array<TrackerChannelState, kMaxTrackerChannels> ch{};
        int speed = 6;
        int bpm = 125;
        int orderIdx = 0;
        int rowIdx = 0;
        int tickIdx = 0;
        double sampleAccum = 0.0;
        bool loopPattern = false;
        bool finished = false;
        void initVoices(double sampleRate);
        void processRow(const TrackerSong& song, double sampleRate);
        void processTick(const TrackerSong& song, double sampleRate);
        void renderFrames(const TrackerSong& song, float* outInterleaved, uint32_t frames, double sampleRate, bool stopAtEnd,
                          std::array<std::atomic<float>, kMaxTrackerChannels>* peaksOut = nullptr);
    };
    std::mutex trackerMutex_;
    TrackerSong trackerSong_;
    TrackerEngineState trackerState_;
    struct TrackerAuditionReq {
        int instIdx = 1;
        int midiNote = 60;
        float vol01 = -1.0f;
        float maxDurSec = 3.0f;
        bool stopOnly = false;
    };
    SpscQueue<TrackerAuditionReq, 16> trackerAuditionQueue_;
    std::unique_ptr<SynthVoice> trackerAuditionVoice_;
    std::atomic<bool> trackerPlaying_{false};
    std::atomic<bool> trackerLoopPattern_{false};
    std::atomic<int> trackerOrderAtomic_{0};
    std::atomic<int> trackerRowAtomic_{0};
    std::array<std::atomic<float>, kMaxTrackerChannels> trackerChPeaks_{};

    // Master Studio Rack DSP
    TripleBuffer<MasterRackSettings> masterRackBridge_;
    MasterRackSettings masterRack_{};
    struct MasterBiquad {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double x1L = 0, x2L = 0, y1L = 0, y2L = 0;
        double x1R = 0, x2R = 0, y1R = 0, y2R = 0;
        void setShelfLow(double sr, double freq, double db);
        void setShelfHigh(double sr, double freq, double db);
        void setPeak(double sr, double freq, double q, double db);
        void tick(float& l, float& r);
    };
    std::array<MasterBiquad, 4> masterEq_{};
    float compEnv_ = 0.0f;
    float gbPrevL_ = 0.0f, gbPrevR_ = 0.0f;
    std::atomic<float> masterGrDb_{0.0f};
    struct CustomNoteReq {
        SynthParams params{};
        std::shared_ptr<const SamplerBuffer> sampleBuf;
    };
    SpscQueue<CustomNoteReq, 16> customNoteQueue_;

    // Sound Lab Engine IPC & State
    enum class SoundLabCmdType : uint8_t { Play, Stop, Pause, Loop };
    struct SoundLabCmd { SoundLabCmdType type = SoundLabCmdType::Stop; int arg = 0; };
    SpscQueue<SoundLabCmd, 16> slCmdQueue_;
    std::mutex slPatchMutex_;
    SoundLabPatch slPendingPatch_;
    std::atomic<bool> slPatchDirty_{false};
    SoundLabEngine soundLab_;
    std::vector<float> slScratch_;
    std::atomic<bool> slPlaying_{false};
    std::atomic<bool> slPaused_{false};
    std::atomic<bool> slLoop_{false};
    std::atomic<double> slPosSec_{0.0};

    // MIDI playback & teaching state (audio thread; zero-leak shared_ptr handoff)
    AdLibSynth midiOpl_;
    std::mutex midiSongMutex_;
    std::shared_ptr<const MidiSong> pendingMidiSong_;
    std::shared_ptr<const MidiSong> activeMidiSong_;
    std::vector<std::shared_ptr<const MidiSong>> retiredMidiSongs_;
    bool midiPlaying_ = false;
    bool midiPaused_ = false;
    MidiPlayMode midiMode_ = MidiPlayMode::AutoPlay;
    bool midiUseSelected_ = false;
    double midiSpeed_ = 1.0;
    double midiTimeSec_ = 0.0;
    size_t midiCursor_ = 0;
    std::array<uint8_t, 16> midiPrograms_{};
    std::array<uint8_t, 128> midiActiveCount_{};
    std::array<uint8_t, 128> midiBassCount_{};
    bool midiWaitingForUser_ = false;
    std::array<bool, 128> targetNotes_{};
    std::array<bool, 128> heldLearnNotes_{};
    std::array<MidiEvent, 16> targetChordEvents_{};
    size_t targetChordCount_ = 0;
    double targetWaitSec_ = 0.0;

    void advanceMidiEvents(double dtSec);
    void updateNoteBitmasks();

    // Lock-free IPC channels
    TripleBuffer<SynthParams> paramBridge_;
    SpscQueue<AudioCmd, 64> cmdQueue_;

    // Telemetry atomics
    std::atomic<bool> isPlaying_{false};
    std::atomic<bool> isPaused_{false};
    std::atomic<bool> loopEnabled_{false};
    std::atomic<double> playbackPositionSec_{0.0};

    std::atomic<bool> midiIsPlaying_{false};
    std::atomic<bool> midiIsPaused_{false};
    std::atomic<bool> midiWaiting_{false};
    std::atomic<bool> midiUseSelectedAtomic_{false};
    std::atomic<int> midiModeAtomic_{0};
    std::atomic<double> midiPositionSec_{0.0};
    std::atomic<double> midiDurationSec_{0.0};
    std::atomic<int> midiLastNote_{60};
    std::atomic<uint64_t> activeNotesLo_{0};
    std::atomic<uint64_t> activeNotesHi_{0};
    std::atomic<uint64_t> bassNotesLo_{0};
    std::atomic<uint64_t> bassNotesHi_{0};
    std::atomic<uint64_t> targetNotesLo_{0};
    std::atomic<uint64_t> targetNotesHi_{0};
    std::atomic<uint64_t> heldLearnLo_{0};
    std::atomic<uint64_t> heldLearnHi_{0};
    std::atomic<int> learnHits_{0};
    std::atomic<int> learnMisses_{0};
    std::atomic<int> learnStreak_{0};
    std::atomic<int> learnLastTimingMs_{0};

    // Preallocated 10-second stereo recording buffer
    std::vector<float> recBuffer_;
    size_t recTargetFrames_ = 0;
    size_t recWriteFrames_ = 0;
    std::atomic<bool> recActive_{false};
    std::atomic<bool> recFinished_{false};
    std::atomic<double> recRemainingSec_{0.0};
    std::atomic<float> peakL_{0.0f};
    std::atomic<float> peakR_{0.0f};
    std::atomic<float> rmsL_{0.0f};
    std::atomic<float> rmsR_{0.0f};

    std::array<float, kScopeSize> scopeRing_{};
    std::array<float, kScopeSize> scopeRingL_{};
    std::array<float, kScopeSize> scopeRingR_{};
    std::atomic<uint32_t> scopeWritePos_{0};
};

} // namespace pw