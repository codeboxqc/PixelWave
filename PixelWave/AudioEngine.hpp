#pragma once

#include "AdLibSynth.hpp"
#include "Effects.hpp"
#include "Envelope.hpp"
#include "Filter.hpp"
#include "MidiPlayer.hpp"
#include "Modulation.hpp"
#include "NoiseGenerator.hpp"
#include "Oscillator.hpp"
#include "RobotVoiceSynth.hpp"
#include "SynthParams.hpp"

#include "miniaudio.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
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
    void updateTargetParams(const SynthParams& params);
    void stop();
    void seek(double timeSec);

    void renderStereo(float* outInterleaved, size_t frames, bool loop);

    bool isActive() const { return active_; }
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
    NoiseGenerator noise_;
    Envelope envelope_;
    ModulationEngine mod_;
    FilterStage filter_;
    EffectsChain effects_;
    std::array<ParameterSmoother, kParamCount> smoothers_{};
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
    void processAudioCallback(float* outInterleaved, uint32_t frames);

    ma_context context_{};
    bool contextInitialized_ = false;
    ma_device device_{};
    bool deviceInitialized_ = false;

    std::vector<AudioDeviceInfo> devices_;
    std::vector<ma_device_id> deviceIds_;
    int currentDeviceIndex_ = -1;
    int sampleRate_ = 48000;
    std::string lastError_;

    // Audio-thread-owned state (never touched directly by UI while device runs)
    SynthVoice voice_;
    SynthParams audioParams_{};
    bool rtPlaying_ = false;
    bool rtPaused_ = false;
    uint32_t testToneRemaining_ = 0;
    double testTonePhase_ = 0.0;

    // MIDI playback & teaching state (audio thread)
    AdLibSynth midiOpl_;
    std::vector<std::unique_ptr<MidiSong>> loadedSongs_;
    const MidiSong* activeMidiSong_ = nullptr;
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
    std::atomic<float> peakL_{0.0f};
    std::atomic<float> peakR_{0.0f};
    std::atomic<float> rmsL_{0.0f};
    std::atomic<float> rmsR_{0.0f};

    std::array<float, kScopeSize> scopeRing_{};
    std::atomic<uint32_t> scopeWritePos_{0};
};

} // namespace pw