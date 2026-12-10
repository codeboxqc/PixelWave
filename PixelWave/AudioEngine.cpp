#include "AudioEngine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace pw {

// ============================================================================
// SynthVoice
// ============================================================================

SynthVoice::SynthVoice() {
    prepare(48000.0);
}

void SynthVoice::prepare(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
    osc_.setSampleRate(sampleRate_);
    adlib_.setSampleRate(sampleRate_);
    robot_.setSampleRate(sampleRate_);
    sam_.setSampleRate(sampleRate_);
    ym2612_.setSampleRate(sampleRate_);
    sid_.setSampleRate(sampleRate_);
    karplus_.setSampleRate(sampleRate_);
    wavetable_.setSampleRate(sampleRate_);
    sampler_.setSampleRate(sampleRate_);
    noise_.setSampleRate(sampleRate_);
    mod_.setSampleRate(sampleRate_);
    filter_.setSampleRate(sampleRate_);
    effects_.setSampleRate(sampleRate_);
    for (int i = 0; i < kParamCount; ++i) {
        smoothers_[static_cast<size_t>(i)].configure(sampleRate_, 8.0);
        smoothers_[static_cast<size_t>(i)].snap(target_.get(static_cast<ParamId>(i)));
    }
}

void SynthVoice::trigger(const SynthParams& params, bool snapSmoothers) {
    target_ = params;
    target_.clampAll();

    osc_.reset();
    osc_.setSampleRate(sampleRate_);
    osc_.setInitialPhase(target_.get(ParamId::OscillatorPhase));
    adlib_.setSampleRate(sampleRate_);
    robot_.reset();
    robot_.setSampleRate(sampleRate_);
    sam_.setSampleRate(sampleRate_);
    sam_.reset();
    sam_.setText(target_.samText.data(), target_.samSpeed);
    ym2612_.setSampleRate(sampleRate_);
    ym2612_.reset(target_.ymPatchIndex);
    sid_.setSampleRate(sampleRate_);
    sid_.reset();
    karplus_.setSampleRate(sampleRate_);
    wavetable_.setSampleRate(sampleRate_);
    wavetable_.reset();
    sampler_.setSampleRate(sampleRate_);
    sampler_.setSampleBuffer(getGlobalSamplerBuffer());
    sampler_.reset();
    noise_.reset();
    noise_.setSampleRate(sampleRate_);
    mod_.reset();
    mod_.setSampleRate(sampleRate_);
    filter_.reset();
    filter_.setSampleRate(sampleRate_);
    effects_.reset();
    effects_.setSampleRate(sampleRate_);

    envelope_.configure(
        sampleRate_,
        target_.get(ParamId::Attack),
        target_.get(ParamId::Decay),
        target_.get(ParamId::Sustain),
        target_.get(ParamId::Release),
        target_.get(ParamId::SoundDuration)
    );
    envelope_.reset();
    arpPhase_ = 0.0;
    arpStep_ = 0;

    if (snapSmoothers) {
        for (int i = 0; i < kParamCount; ++i) {
            smoothers_[static_cast<size_t>(i)].snap(target_.get(static_cast<ParamId>(i)));
        }
    }
    if (target_.synthMode == SynthEngineMode::AdLibOPL2) {
        const double initFreq = std::clamp(
            static_cast<double>(target_.get(ParamId::Frequency)) *
            std::pow(2.0, static_cast<double>(target_.get(ParamId::FineTune)) / 1200.0),
            16.0, 12000.0
        );
        adlib_.trigger(target_.oplPatchIndex, static_cast<float>(initFreq));
    } else if (target_.synthMode == SynthEngineMode::KarplusString) {
        const double initFreq = std::clamp(
            static_cast<double>(target_.get(ParamId::Frequency)) *
            std::pow(2.0, static_cast<double>(target_.get(ParamId::FineTune)) / 1200.0),
            30.0, 12000.0
        );
        karplus_.trigger(static_cast<float>(initFreq), target_.karplusBright);
    }
    active_ = true;
}

void SynthVoice::setCustomSampleBuffer(std::shared_ptr<const SamplerBuffer> buf) {
    sampler_.setSampleBuffer(std::move(buf));
    sampler_.reset();
}

void SynthVoice::updateTargetParams(const SynthParams& params) {
    target_ = params;
    target_.clampAll();

    const double prevTime = envelope_.currentTimeSec();
    envelope_.configure(
        sampleRate_,
        target_.get(ParamId::Attack),
        target_.get(ParamId::Decay),
        target_.get(ParamId::Sustain),
        target_.get(ParamId::Release),
        target_.get(ParamId::SoundDuration)
    );
    envelope_.seek(std::min(prevTime, envelope_.effective().totalDurationSec));
}

void SynthVoice::stop() {
    active_ = false;
    envelope_.reset();
    arpPhase_ = 0.0;
    arpStep_ = 0;
}

void SynthVoice::seek(double timeSec) {
    envelope_.seek(timeSec);
}

void SynthVoice::renderStereo(float* outInterleaved, size_t frames, bool loop) {
    if (!outInterleaved || frames == 0) return;
    if (!active_) {
        std::fill_n(outInterleaved, frames * 2, 0.0f);
        return;
    }

    auto sm = [&](ParamId id) -> float {
        return smoothers_[static_cast<size_t>(id)].process(target_.get(id));
    };

    for (size_t i = 0; i < frames; ++i) {
        if (envelope_.isFinished()) {
            if (loop) {
                envelope_.reset();
    arpPhase_ = 0.0;
    arpStep_ = 0;
                osc_.setInitialPhase(target_.get(ParamId::OscillatorPhase));
                robot_.reset();
                mod_.reset();
                if (target_.synthMode == SynthEngineMode::AdLibOPL2) {
                    adlib_.trigger(target_.oplPatchIndex, target_.get(ParamId::Frequency));
                }
            } else {
                adlib_.releaseKey();
                std::fill_n(outInterleaved + i * 2, (frames - i) * 2, 0.0f);
                active_ = false;
                break;
            }
        }

        const float freqHz = sm(ParamId::Frequency);
        const float fineTune = sm(ParamId::FineTune);
        const float waveBlend = sm(ParamId::WaveformBlend) * 0.01f;
        const float pulseWidth = sm(ParamId::PulseWidth) * 0.01f;
        const float oscPhase = sm(ParamId::OscillatorPhase);
        const float subOsc = sm(ParamId::SubOscLevel) * 0.01f;
        const float detune = sm(ParamId::OscillatorDetune);
        const float oscMix = sm(ParamId::OscillatorMix) * 0.01f;

        const float pitchStart = sm(ParamId::PitchStart);
        const float pitchEnd = sm(ParamId::PitchEnd);
        const float pitchSweep = sm(ParamId::PitchSweep);
        const float pitchSweepTime = sm(ParamId::PitchSweepTime);
        const float vibDepth = sm(ParamId::VibratoDepth);
        const float vibSpeed = sm(ParamId::VibratoSpeed);

        const float masterVol = sm(ParamId::MasterVolume) * 0.01f;
        const float tremDepth = sm(ParamId::TremoloDepth);
        const float tremSpeed = sm(ParamId::TremoloSpeed);

        const float baseCutoff = sm(ParamId::FilterCutoff);
        const float resonance = sm(ParamId::Resonance);
        const float filterEnvAmt = sm(ParamId::FilterEnvAmount);
        const float filterSweepTime = sm(ParamId::FilterSweepTime);
        const float bitDepth = sm(ParamId::BitDepth);
        const float srReduction = sm(ParamId::SampleRateReduction);

        const float noiseLevel = sm(ParamId::NoiseLevel) * 0.01f;
        const float noiseFreq = sm(ParamId::NoiseFrequency);
        const auto noiseColor = static_cast<NoiseColor>(
            std::clamp(static_cast<int>(std::lround(target_.get(ParamId::NoiseColor))), 0, static_cast<int>(NoiseColor::Count) - 1)
        );
        const float distortion = sm(ParamId::Distortion);
        const float bitCrusher = sm(ParamId::BitCrusher);
        const float ringMod = sm(ParamId::RingModulation);

        const float stereoWidth = sm(ParamId::StereoWidth);
        const float pan = sm(ParamId::Pan);
        const float delayMix = sm(ParamId::DelayMix);
        const float reverbMix = sm(ParamId::ReverbMix);

        const float outputGain = sm(ParamId::OutputGain);
        const float masterDynamics = sm(ParamId::MasterDynamics);

        const double t = envelope_.currentTimeSec();
        const float env = envelope_.nextSample();

        float modPitchHz = mod_.computePitchHz(
            t, freqHz, pitchStart, pitchEnd, pitchSweep, pitchSweepTime, vibDepth, vibSpeed
        );

        // Classic NES/C64 50/60 Hz Fast Arpeggiator
        if (target_.arpMode > 0) {
            const double arpRate = std::clamp(static_cast<double>(target_.arpRateHz), 5.0, 120.0);
            arpPhase_ += arpRate / sampleRate_;
            if (arpPhase_ >= 1.0) {
                arpPhase_ -= std::floor(arpPhase_);
                arpStep_ = (arpStep_ + 1) % 3;
            }
            static constexpr int kArpTable[6][3] = {
                {0, 0, 0},   // Off
                {0, 4, 7},   // Major
                {0, 3, 7},   // Minor
                {0, 12, 0},  // Octave
                {0, 7, 12},  // Fifth + Oct
                {0, 5, 7}    // Sus4
            };
            const int modeIdx = std::clamp(target_.arpMode, 0, 5);
            const int semi = kArpTable[modeIdx][arpStep_];
            if (semi != 0) {
                modPitchHz = static_cast<float>(std::clamp(static_cast<double>(modPitchHz) * std::pow(2.0, static_cast<double>(semi) / 12.0), 20.0, sampleRate_ * 0.45));
            }
        }

        const float nSample = (noiseLevel > 0.0f) ? (noise_.processColor(noiseColor, noiseFreq) * noiseLevel) : 0.0f;
        const float tremGain = mod_.computeTremoloGain(tremDepth, tremSpeed);
        const float amp = env * masterVol * tremGain;

        float left = 0.0f;
        float right = 0.0f;
        float ringFreq = modPitchHz;

        const double tunedHz = static_cast<double>(modPitchHz) * std::pow(2.0, static_cast<double>(fineTune) / 1200.0);

        if (target_.synthMode == SynthEngineMode::AdLibOPL2) {
            adlib_.setFrequency(static_cast<float>(tunedHz));
            const auto& eff = envelope_.effective();
            if (t >= std::max(0.0, eff.totalDurationSec - eff.releaseSec)) {
                adlib_.releaseKey();
            }
            float oplL = 0.0f, oplR = 0.0f;
            adlib_.renderSample(oplL, oplR);
            const float oplAmp = masterVol * tremGain * std::min(1.0f, env * 4.0f);
            left = (oplL + nSample * env) * oplAmp;
            right = (oplR + nSample * env) * oplAmp;
        } else if (target_.synthMode == SynthEngineMode::RobotVoice) {
            const float rv = robot_.process(
                target_.robotPresetType,
                t,
                envelope_.effective().totalDurationSec,
                static_cast<float>(tunedHz),
                target_.robotFormantShift,
                target_.robotBuzz,
                target_.robotRingMod
            );
            left = (rv + nSample) * amp;
            right = (rv + nSample) * amp;
        } else if (target_.synthMode == SynthEngineMode::SamTTS) {
            const float sv = sam_.process(t, static_cast<float>(tunedHz), target_.samMouth, target_.samThroat);
            left = (sv + nSample) * amp;
            right = (sv + nSample) * amp;
        } else if (target_.synthMode == SynthEngineMode::GenesisYM2612) {
            const auto& eff = envelope_.effective();
            const bool keyOn = (t < std::max(0.0, eff.totalDurationSec - eff.releaseSec));
            const float yv = ym2612_.process(static_cast<float>(tunedHz), keyOn);
            const float ymAmp = masterVol * tremGain * std::min(1.0f, env * 4.0f);
            left = (yv + nSample * env) * ymAmp;
            right = (yv + nSample * env) * ymAmp;
        } else if (target_.synthMode == SynthEngineMode::C64SID) {
            const float cutoff = mod_.computeFilterCutoffHz(t, baseCutoff, filterEnvAmt, filterSweepTime);
            const float sv = sid_.process(
                static_cast<float>(tunedHz), pulseWidth,
                target_.sidWaveform, target_.sidFilterMode,
                cutoff, resonance, target_.sidRingMod
            );
            left = (sv + nSample) * amp;
            right = (sv + nSample) * amp;
        } else if (target_.synthMode == SynthEngineMode::KarplusString) {
            const float kv = karplus_.process(static_cast<float>(tunedHz), target_.karplusDamping);
            left = (kv + nSample) * amp;
            right = (kv + nSample) * amp;
        } else if (target_.synthMode == SynthEngineMode::WavetableMorph) {
            const float wv = wavetable_.process(static_cast<float>(tunedHz), target_.wtBankIndex, target_.wtPos, target_.wtScanSpeed);
            left = (wv + nSample) * amp;
            right = (wv + nSample) * amp;
        } else if (target_.synthMode == SynthEngineMode::LoFiSampler) {
            float lv = 0.0f, rv = 0.0f;
            sampler_.processStereo(lv, rv, static_cast<float>(tunedHz), target_.samplerRootMidi, target_.samplerBits);
            left = (lv + nSample) * amp;
            right = (rv + nSample) * amp;
        } else {
            const OscOutput oscOut = osc_.process(
                target_, modPitchHz, fineTune, waveBlend, pulseWidth, oscPhase, subOsc, detune, oscMix
            );
            left = (oscOut.left + nSample) * amp;
            right = (oscOut.right + nSample) * amp;
            ringFreq = oscOut.ringFreqHz;
        }

        const float cutoffHz = mod_.computeFilterCutoffHz(t, baseCutoff, filterEnvAmt, filterSweepTime);
        filter_.process(left, right, cutoffHz, resonance, bitDepth, srReduction);

        const float ringCarrier = mod_.nextRingCarrier(ringFreq * 0.5f + 220.0f);
        effects_.process(
            left, right, ringCarrier,
            distortion, bitCrusher, ringMod,
            stereoWidth, pan, delayMix, reverbMix,
            outputGain, masterDynamics
        );

        outInterleaved[i * 2] = left;
        outInterleaved[i * 2 + 1] = right;
    }
}

void SynthVoice::renderOffline(
    const SynthParams& params,
    double sampleRate,
    int channels,
    std::vector<float>& outInterleaved,
    const std::function<void(float)>& progressCb
) {
    if (channels <= 0 || sampleRate <= 0.0) return;
    const double sr = std::max(8000.0, sampleRate);
    const int ch = (channels == 1) ? 1 : 2;
    const double dur = std::clamp(static_cast<double>(params.get(ParamId::SoundDuration)), 0.01, 60.0);
    const size_t totalFrames = std::max<size_t>(1, static_cast<size_t>(std::llround(dur * sr)));

    auto voice = std::make_unique<SynthVoice>();
    voice->prepare(sr);
    voice->trigger(params, true);

    outInterleaved.resize(totalFrames * static_cast<size_t>(ch));

    constexpr size_t kChunk = 1024;
    std::array<float, kChunk * 2> stereoBuf{};
    size_t done = 0;

    while (done < totalFrames) {
        const size_t n = std::min(kChunk, totalFrames - done);
        voice->renderStereo(stereoBuf.data(), n, false);
        if (ch == 2) {
            std::memcpy(outInterleaved.data() + done * 2, stereoBuf.data(), n * 2 * sizeof(float));
        } else {
            for (size_t i = 0; i < n; ++i) {
                outInterleaved[done + i] = 0.5f * (stereoBuf[i * 2] + stereoBuf[i * 2 + 1]);
            }
        }
        done += n;
        if (progressCb) {
            progressCb(static_cast<float>(done) / static_cast<float>(totalFrames));
        }
    }
}

// ============================================================================
// AudioEngine (miniaudio real-time backend)
// ============================================================================

AudioEngine::AudioEngine() {
    scopeRing_.fill(0.0f);
    paramBridge_.write(audioParams_);
    for (auto& pv : polyVoices_) {
        pv = std::make_unique<SynthVoice>();
    }
    trackerAuditionVoice_ = std::make_unique<SynthVoice>();
    retiredMidiSongs_.reserve(16);
    // Pre-populate a fun retro 16-step beat + bass pattern
    for (int s = 0; s < 16; ++s) {
        seqGrid_[0][static_cast<size_t>(s)].store((s % 4 == 0) ? 1 : 0, std::memory_order_relaxed); // Kick
        seqGrid_[1][static_cast<size_t>(s)].store((s % 8 == 4) ? 1 : 0, std::memory_order_relaxed); // Snare
        seqGrid_[2][static_cast<size_t>(s)].store((s % 2 == 0) ? 1 : 0, std::memory_order_relaxed); // Hi-Hat
        seqGrid_[3][static_cast<size_t>(s)].store((s % 2 == 0) ? 1 : 0, std::memory_order_relaxed); // Bass
        static constexpr int kDefaultBass[16] = {36, 36, 48, 36, 39, 39, 51, 39, 41, 41, 53, 41, 43, 43, 46, 43};
        seqBassNotes_[static_cast<size_t>(s)].store(kDefaultBass[s], std::memory_order_relaxed);
    }
    // Initialize 10-track Polymorph Song Sequencer
    for (int t = 0; t < kSongTracks; ++t) {
        songTracks_[static_cast<size_t>(t)].engineMode.store((t == 1 || t == 2) ? 1 : (t == 3 ? 2 : 0), std::memory_order_relaxed);
        songTracks_[static_cast<size_t>(t)].instrumentIdx.store(t == 1 ? 38 : (t == 2 ? 128 : (t == 3 ? 10 : 1)), std::memory_order_relaxed);
        songTracks_[static_cast<size_t>(t)].volumePct.store(85, std::memory_order_relaxed);
        songTracks_[static_cast<size_t>(t)].muted.store(false, std::memory_order_relaxed);
        songLastOplNotes_[static_cast<size_t>(t)] = -1;
        for (int s = 0; s < kSongMaxSteps; ++s) {
            songTracks_[static_cast<size_t>(t)].notes[static_cast<size_t>(s)].store(-1, std::memory_order_relaxed);
        }
    }
    // Starter 16-step Polymorph pattern (Chiptune Arp + AdLib Bass + AdLib Kick)
    static constexpr int kLeadDemo[16] = {60, -1, 64, -1, 67, -1, 72, -1, 65, -1, 69, -1, 67, -1, 62, -1};
    static constexpr int kBassDemo[16] = {36, -1, 36, -1, 43, -1, 36, -1, 41, -1, 41, -1, 43, -1, 38, -1};
    for (int s = 0; s < 16; ++s) {
        songTracks_[0].notes[static_cast<size_t>(s)].store(kLeadDemo[s], std::memory_order_relaxed);
        songTracks_[1].notes[static_cast<size_t>(s)].store(kBassDemo[s], std::memory_order_relaxed);
        songTracks_[2].notes[static_cast<size_t>(s)].store((s % 4 == 0) ? 36 : -1, std::memory_order_relaxed);
    }
}

AudioEngine::~AudioEngine() {
    shutdown();
}

void AudioEngine::refreshDevices() {
    devices_.clear();
    deviceIds_.clear();

    if (!contextInitialized_) {
        if (ma_context_init(nullptr, 0, nullptr, &context_) != MA_SUCCESS) {
            lastError_ = "Failed to initialize miniaudio context.";
            return;
        }
        contextInitialized_ = true;
    }

    ma_device_info* pPlaybackInfos = nullptr;
    ma_uint32 playbackCount = 0;
    if (ma_context_get_devices(&context_, &pPlaybackInfos, &playbackCount, nullptr, nullptr) != MA_SUCCESS) {
        lastError_ = "Failed to enumerate audio playback devices.";
        return;
    }

    for (ma_uint32 i = 0; i < playbackCount; ++i) {
        AudioDeviceInfo info;
        info.name = pPlaybackInfos[i].name;
        info.index = static_cast<int>(i);
        info.isDefault = (pPlaybackInfos[i].isDefault != 0);
        devices_.push_back(info);
        deviceIds_.push_back(pPlaybackInfos[i].id);
    }
}

bool AudioEngine::initialize(int sampleRate, int deviceIndex) {
    shutdown();
    lastError_.clear();

    sampleRate_ = (sampleRate == 44100 || sampleRate == 48000 || sampleRate == 96000) ? sampleRate : 48000;
    refreshDevices();

    if (!contextInitialized_) {
        return false;
    }
    if (devices_.empty()) {
        lastError_ = "No audio playback devices detected. Offline editing and export remain available.";
        return false;
    }

    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 2;
    cfg.sampleRate = static_cast<ma_uint32>(sampleRate_);
    cfg.dataCallback = &AudioEngine::dataCallback;
    cfg.pUserData = this;
    cfg.periodSizeInFrames = 256;

    if (deviceIndex >= 0 && deviceIndex < static_cast<int>(deviceIds_.size())) {
        cfg.playback.pDeviceID = &deviceIds_[static_cast<size_t>(deviceIndex)];
        currentDeviceIndex_ = deviceIndex;
    } else {
        currentDeviceIndex_ = -1;
        for (const auto& d : devices_) {
            if (d.isDefault) {
                currentDeviceIndex_ = d.index;
                break;
            }
        }
    }

    voice_.prepare(static_cast<double>(sampleRate_));
    soundLab_.prepare(static_cast<double>(sampleRate_));
    slScratch_.assign(4096 * 2, 0.0f);
    for (auto& pv : polyVoices_) {
        pv->prepare(static_cast<double>(sampleRate_));
    }
    if (trackerAuditionVoice_) {
        trackerAuditionVoice_->prepare(static_cast<double>(sampleRate_));
    }
    micRobot_.setSampleRate(static_cast<double>(sampleRate_));
    micRobot_.reset();
    micFilter_.setSampleRate(static_cast<double>(sampleRate_));
    micFilter_.reset();
    micEffects_.setSampleRate(static_cast<double>(sampleRate_));
    micEffects_.reset();
    midiOpl_.setSampleRate(static_cast<double>(sampleRate_));
    midiOpl_.reset();
    recBuffer_.assign(static_cast<size_t>(sampleRate_) * 10u * 2u, 0.0f);
    recActive_.store(false, std::memory_order_release);
    recFinished_.store(false, std::memory_order_release);

    ma_result res = ma_device_init(&context_, &cfg, &device_);
    if (res != MA_SUCCESS) {
        lastError_ = std::string("Audio device open failed: ") + ma_result_description(res);
        return false;
    }

    deviceInitialized_ = true;
    res = ma_device_start(&device_);
    if (res != MA_SUCCESS) {
        lastError_ = std::string("Audio device start failed: ") + ma_result_description(res);
        ma_device_uninit(&device_);
        deviceInitialized_ = false;
        return false;
    }
    return true;
}

void AudioEngine::shutdown() {
    trackerPlaying_.store(false, std::memory_order_release);
    setMicVocoderEnabled(false);
    if (deviceInitialized_) {
        ma_device_uninit(&device_);
        deviceInitialized_ = false;
    }
    if (contextInitialized_) {
        ma_context_uninit(&context_);
        contextInitialized_ = false;
    }
    {
        std::lock_guard<std::mutex> lk(midiSongMutex_);
        pendingMidiSong_.reset();
        activeMidiSong_.reset();
        retiredMidiSongs_.clear();
    }
    isPlaying_.store(false, std::memory_order_relaxed);
    isPaused_.store(false, std::memory_order_relaxed);
}

void AudioEngine::updateParams(const SynthParams& params) {
    paramBridge_.write(params);
}

void AudioEngine::play() { cmdQueue_.push({CmdType::Play, 0.0}); }
void AudioEngine::stop() { cmdQueue_.push({CmdType::Stop, 0.0}); }
void AudioEngine::pause() { cmdQueue_.push({CmdType::Pause, 0.0}); }
void AudioEngine::restart() { cmdQueue_.push({CmdType::Restart, 0.0}); }
void AudioEngine::preview() { cmdQueue_.push({CmdType::Preview, 0.0}); }
void AudioEngine::seek(double timeSec) { cmdQueue_.push({CmdType::Seek, timeSec}); }
void AudioEngine::setLoop(bool enabled) { loopEnabled_.store(enabled, std::memory_order_relaxed); }
void AudioEngine::playTestTone() { cmdQueue_.push({CmdType::TestTone, 0.0}); }

void AudioEngine::loadMidiSong(const MidiSong& song) {
    auto nextSong = std::make_shared<MidiSong>(song);
    {
        std::lock_guard<std::mutex> lk(midiSongMutex_);
        retiredMidiSongs_.clear(); // Free any retired songs safely on UI thread
        pendingMidiSong_ = std::move(nextSong);
    }
    midiDurationSec_.store(song.durationSec, std::memory_order_relaxed);
    cmdQueue_.push({CmdType::MidiLoad, 0.0});
}

void AudioEngine::midiPlay() { cmdQueue_.push({CmdType::MidiPlay, 0.0}); }
void AudioEngine::midiStop() { cmdQueue_.push({CmdType::MidiStop, 0.0}); }
void AudioEngine::midiPause() { cmdQueue_.push({CmdType::MidiPause, 0.0}); }
void AudioEngine::midiSetMode(MidiPlayMode mode) { cmdQueue_.push({CmdType::MidiSetMode, static_cast<double>(static_cast<int>(mode))}); }
void AudioEngine::midiSetSpeed(double speed) { cmdQueue_.push({CmdType::MidiSetSpeed, speed}); }
void AudioEngine::midiSeek(double timeSec) { cmdQueue_.push({CmdType::MidiSeek, timeSec}); }
void AudioEngine::midiSetUseSelectedInstrument(bool useSelected) { cmdQueue_.push({CmdType::MidiSetVoiceOverride, useSelected ? 1.0 : 0.0}); }
void AudioEngine::triggerLivePianoNote(int midiNote) { cmdQueue_.push({CmdType::LiveNote, static_cast<double>(midiNote)}); }
void AudioEngine::setLearnKeyState(int midiNote, bool down) {
    const int m = std::clamp(midiNote, 0, 127);
    cmdQueue_.push({CmdType::LearnKeyState, static_cast<double>(m + (down ? 1000 : 0))});
}

void AudioEngine::startRecording(double durationSec) {
    if (recActive_.load(std::memory_order_acquire)) return;
    const size_t maxFrames = recBuffer_.size() / 2u;
    const size_t wantFrames = static_cast<size_t>(std::llround(std::clamp(durationSec, 0.5, 10.0) * static_cast<double>(sampleRate_)));
    recTargetFrames_ = std::min(maxFrames, std::max<size_t>(1, wantFrames));
    recWriteFrames_ = 0;
    recFinished_.store(false, std::memory_order_release);
    recRemainingSec_.store(static_cast<double>(recTargetFrames_) / static_cast<double>(sampleRate_), std::memory_order_relaxed);
    recActive_.store(true, std::memory_order_release);
}

void AudioEngine::stopRecording() {
    if (!recActive_.load(std::memory_order_acquire)) return;
    recActive_.store(false, std::memory_order_release);
    recRemainingSec_.store(0.0, std::memory_order_relaxed);
    if (recWriteFrames_ > 0) {
        recFinished_.store(true, std::memory_order_release);
    }
}

std::vector<float> AudioEngine::takeRecordedBuffer() {
    recFinished_.store(false, std::memory_order_release);
    const size_t n = std::min(recWriteFrames_ * 2u, recBuffer_.size());
    return std::vector<float>(recBuffer_.begin(), recBuffer_.begin() + static_cast<std::ptrdiff_t>(n));
}

void AudioEngine::setSequencerPlaying(bool playing) {
    seqPlaying_.store(playing, std::memory_order_relaxed);
    if (playing) {
        seqStepIdx_ = 0;
        seqStepAccum_ = 10.0; // Fire step 0 immediately on first audio callback
        seqCurrentStep_.store(0, std::memory_order_relaxed);
    } else {
        seqStepAccum_ = 0.0;
        seqStepIdx_ = 0;
        seqCurrentStep_.store(0, std::memory_order_relaxed);
    }
}

void AudioEngine::setSequencerBpm(float bpm) {
    seqBpm_.store(std::clamp(bpm, 60.0f, 220.0f), std::memory_order_relaxed);
}

void AudioEngine::setSequencerStep(int track, int step, bool active) {
    if (track < 0 || track >= 4 || step < 0 || step >= 16) return;
    seqGrid_[static_cast<size_t>(track)][static_cast<size_t>(step)].store(active ? 1 : 0, std::memory_order_relaxed);
}

bool AudioEngine::sequencerStepActive(int track, int step) const {
    if (track < 0 || track >= 4 || step < 0 || step >= 16) return false;
    return seqGrid_[static_cast<size_t>(track)][static_cast<size_t>(step)].load(std::memory_order_relaxed) != 0;
}

void AudioEngine::setSequencerBassNote(int step, int midiNote) {
    if (step < 0 || step >= 16) return;
    seqBassNotes_[static_cast<size_t>(step)].store(std::clamp(midiNote, 24, 72), std::memory_order_relaxed);
}

int AudioEngine::sequencerBassNote(int step) const {
    if (step < 0 || step >= 16) return 36;
    return seqBassNotes_[static_cast<size_t>(step)].load(std::memory_order_relaxed);
}

void AudioEngine::setSongSeqPlaying(bool playing) {
    songSeqPlaying_.store(playing, std::memory_order_relaxed);
    if (playing) {
        songSeqIdx_ = 0;
        songSeqAccum_ = 10.0; // Fire step 0 immediately
        songSeqCurrentStep_.store(0, std::memory_order_relaxed);
    } else {
        songSeqAccum_ = 0.0;
        songSeqIdx_ = 0;
        songSeqCurrentStep_.store(0, std::memory_order_relaxed);
        for (int t = 0; t < kSongTracks; ++t) {
            if (songLastOplNotes_[static_cast<size_t>(t)] >= 0) {
                midiOpl_.noteOff(t, songLastOplNotes_[static_cast<size_t>(t)]);
                songLastOplNotes_[static_cast<size_t>(t)] = -1;
            }
        }
    }
}

void AudioEngine::setSongSeqBpm(float bpm) {
    songSeqBpm_.store(std::clamp(bpm, 60.0f, 220.0f), std::memory_order_relaxed);
}

void AudioEngine::setSongSeqLength(int steps) {
    songSeqLength_.store(std::clamp(steps, 4, kSongMaxSteps), std::memory_order_relaxed);
}

void AudioEngine::setSongTrackConfig(int track, int engineMode, int instrumentIdx, int volumePct, bool muted) {
    if (track < 0 || track >= kSongTracks) return;
    auto& tr = songTracks_[static_cast<size_t>(track)];
    tr.engineMode.store(std::clamp(engineMode, 0, 8), std::memory_order_relaxed);
    tr.instrumentIdx.store(std::max(0, instrumentIdx), std::memory_order_relaxed);
    tr.volumePct.store(std::clamp(volumePct, 0, 100), std::memory_order_relaxed);
    tr.muted.store(muted, std::memory_order_relaxed);
}

void AudioEngine::setSongTrackSample(int track, std::shared_ptr<const SamplerBuffer> buf) {
    if (track < 0 || track >= kSongTracks) return;
    std::lock_guard<std::mutex> lock(songSampleMutex_);
    songTrackSamples_[static_cast<size_t>(track)] = std::move(buf);
}

void AudioEngine::getSongTrackConfig(int track, int& engineMode, int& instrumentIdx, int& volumePct, bool& muted) const {
    if (track < 0 || track >= kSongTracks) return;
    const auto& tr = songTracks_[static_cast<size_t>(track)];
    engineMode = tr.engineMode.load(std::memory_order_relaxed);
    instrumentIdx = tr.instrumentIdx.load(std::memory_order_relaxed);
    volumePct = tr.volumePct.load(std::memory_order_relaxed);
    muted = tr.muted.load(std::memory_order_relaxed);
}

void AudioEngine::setSongStepNote(int track, int step, int midiNote) {
    if (track < 0 || track >= kSongTracks || step < 0 || step >= kSongMaxSteps) return;
    songTracks_[static_cast<size_t>(track)].notes[static_cast<size_t>(step)].store(
        (midiNote < 0) ? -1 : std::clamp(midiNote, 12, 108),
        std::memory_order_relaxed
    );
}

int AudioEngine::songStepNote(int track, int step) const {
    if (track < 0 || track >= kSongTracks || step < 0 || step >= kSongMaxSteps) return -1;
    return songTracks_[static_cast<size_t>(track)].notes[static_cast<size_t>(step)].load(std::memory_order_relaxed);
}

void AudioEngine::captureCallback(ma_device* pDevice, void* /*pOutput*/, const void* pInput, ma_uint32 frameCount) {
    auto* self = static_cast<AudioEngine*>(pDevice->pUserData);
    const auto* in = static_cast<const float*>(pInput);
    if (!self || !in) return;
    for (ma_uint32 i = 0; i < frameCount; ++i) {
        self->micRing_.push(in[i]);
    }
}

bool AudioEngine::setMicVocoderEnabled(bool enable) {
    if (enable == micEnabled_.load(std::memory_order_relaxed)) return true;
    if (!enable) {
        micEnabled_.store(false, std::memory_order_release);
        if (captureInitialized_) {
            ma_device_uninit(&captureDevice_);
            captureInitialized_ = false;
        }
        return true;
    }

    if (!contextInitialized_) {
        refreshDevices();
        if (!contextInitialized_) return false;
    }

    ma_device_config cfg = ma_device_config_init(ma_device_type_capture);
    cfg.capture.format = ma_format_f32;
    cfg.capture.channels = 1;
    cfg.sampleRate = static_cast<ma_uint32>(sampleRate_);
    cfg.dataCallback = &AudioEngine::captureCallback;
    cfg.pUserData = this;
    cfg.periodSizeInFrames = 256;

    if (ma_device_init(&context_, &cfg, &captureDevice_) != MA_SUCCESS) {
        lastError_ = "No microphone capture device available.";
        return false;
    }
    captureInitialized_ = true;
    if (ma_device_start(&captureDevice_) != MA_SUCCESS) {
        ma_device_uninit(&captureDevice_);
        captureInitialized_ = false;
        lastError_ = "Failed to start microphone capture device.";
        return false;
    }
    micEnabled_.store(true, std::memory_order_release);
    return true;
}

void AudioEngine::triggerPolyNote(const SynthParams& params, std::shared_ptr<const SamplerBuffer> customSample) {
    size_t chosen = 0;
    uint32_t oldest = UINT32_MAX;
    for (size_t i = 0; i < kPolyVoiceCount; ++i) {
        if (!polyVoices_[i]->isActive()) {
            chosen = i;
            break;
        }
        if (polyAges_[i] < oldest) {
            oldest = polyAges_[i];
            chosen = i;
        }
    }
    polyAges_[chosen] = ++polyAgeCounter_;
    polyVoices_[chosen]->trigger(params, true);
    if (customSample && params.synthMode == SynthEngineMode::LoFiSampler) {
        polyVoices_[chosen]->setCustomSampleBuffer(std::move(customSample));
    }
}

void AudioEngine::updateNoteBitmasks() {
    uint64_t aLo = 0, aHi = 0;
    uint64_t bLo = 0, bHi = 0;
    uint64_t tLo = 0, tHi = 0;
    uint64_t hLo = 0, hHi = 0;
    for (int i = 0; i < 64; ++i) {
        if (midiActiveCount_[static_cast<size_t>(i)] > 0) aLo |= (1ULL << i);
        if (midiBassCount_[static_cast<size_t>(i)] > 0)   bLo |= (1ULL << i);
        if (targetNotes_[static_cast<size_t>(i)])          tLo |= (1ULL << i);
        if (heldLearnNotes_[static_cast<size_t>(i)])       hLo |= (1ULL << i);
    }
    for (int i = 64; i < 128; ++i) {
        const int bit = i - 64;
        if (midiActiveCount_[static_cast<size_t>(i)] > 0) aHi |= (1ULL << bit);
        if (midiBassCount_[static_cast<size_t>(i)] > 0)   bHi |= (1ULL << bit);
        if (targetNotes_[static_cast<size_t>(i)])          tHi |= (1ULL << bit);
        if (heldLearnNotes_[static_cast<size_t>(i)])       hHi |= (1ULL << bit);
    }
    if (trackerPlaying_.load(std::memory_order_relaxed)) {
        for (int c = 0; c < kMaxTrackerChannels; ++c) {
            const auto& tc = trackerState_.ch[static_cast<size_t>(c)];
            if (tc.active && tc.activeMidi >= 0 && tc.activeMidi < 128) {
                if (tc.activeMidi < 64) aLo |= (1ULL << tc.activeMidi);
                else aHi |= (1ULL << (tc.activeMidi - 64));
            }
        }
    }
    activeNotesLo_.store(aLo, std::memory_order_relaxed);
    activeNotesHi_.store(aHi, std::memory_order_relaxed);
    bassNotesLo_.store(bLo, std::memory_order_relaxed);
    bassNotesHi_.store(bHi, std::memory_order_relaxed);
    targetNotesLo_.store(tLo, std::memory_order_relaxed);
    targetNotesHi_.store(tHi, std::memory_order_relaxed);
    heldLearnLo_.store(hLo, std::memory_order_relaxed);
    heldLearnHi_.store(hHi, std::memory_order_relaxed);
}

void AudioEngine::advanceMidiEvents(double dtSec) {
    if (!midiPlaying_ || midiPaused_ || !activeMidiSong_ || activeMidiSong_->events.empty()) {
        return;
    }

    if (midiWaitingForUser_) {
        targetWaitSec_ += dtSec;
        return;
    }

    const auto& evs = activeMidiSong_->events;
    midiTimeSec_ += dtSec * midiSpeed_;

    while (midiCursor_ < evs.size() && evs[midiCursor_].timeSec <= midiTimeSec_) {
        const auto& ev = evs[midiCursor_];
        if (ev.type == 0xC0u) {
            midiPrograms_[ev.channel & 0x0Fu] = ev.data1 & 0x7Fu;
            ++midiCursor_;
        } else if (ev.type == 0x80u) {
            midiOpl_.noteOff(ev.channel, ev.data1);
            auto& arr = (ev.channel == 1 || ev.channel == 9 || ev.data1 < 55) ? midiBassCount_ : midiActiveCount_;
            if (arr[ev.data1] > 0) --arr[ev.data1];
            ++midiCursor_;
        } else if (ev.type == 0x90u) {
            if (midiMode_ == MidiPlayMode::LearnWait && ev.channel != 9) {
                // Group all simultaneous melodic NoteOn events (within 25ms) as the exact chord target
                const double groupTime = ev.timeSec;
                targetNotes_.fill(false);
                targetChordCount_ = 0;
                int maxNote = -1;
                while (midiCursor_ < evs.size() && evs[midiCursor_].timeSec <= groupTime + 0.025) {
                    const auto& gev = evs[midiCursor_];
                    if (gev.type == 0x90u && gev.channel != 9) {
                        if (targetChordCount_ < targetChordEvents_.size()) {
                            targetChordEvents_[targetChordCount_++] = gev;
                        }
                        maxNote = std::max(maxNote, static_cast<int>(gev.data1 & 0x7Fu));
                    } else if (gev.type == 0xC0u) {
                        midiPrograms_[gev.channel & 0x0Fu] = gev.data1 & 0x7Fu;
                    } else if (gev.type == 0x80u) {
                        midiOpl_.noteOff(gev.channel, gev.data1);
                        auto& arr = (ev.channel == 1 || ev.channel == 9 || gev.data1 < 55) ? midiBassCount_ : midiActiveCount_;
                        if (arr[gev.data1] > 0) --arr[gev.data1];
                    }
                    ++midiCursor_;
                }
                // Keep target keys within 15 semitones of the top note so chords are always playable on QWERTY
                for (size_t k = 0; k < targetChordCount_; ++k) {
                    const int n = static_cast<int>(targetChordEvents_[k].data1 & 0x7Fu);
                    if (maxNote < 0 || n >= maxNote - 15) {
                        targetNotes_[static_cast<size_t>(n)] = true;
                        midiLastNote_.store(n, std::memory_order_relaxed);
                    }
                }
                midiWaitingForUser_ = true;
                targetWaitSec_ = 0.0;
                midiTimeSec_ = groupTime;
                break;
            }

            int patch = midiPrograms_[ev.channel & 0x0Fu];
            bool playOnOpl = true;
            if (midiUseSelected_) {
                if (audioParams_.synthMode == SynthEngineMode::AdLibOPL2) {
                    if (audioParams_.oplPatchIndex >= 128) {
                        // User selected a Drum patch -> override Channel 10 drums, keep melody
                        if (ev.channel == 9) {
                            patch = audioParams_.oplPatchIndex;
                        }
                    } else if (ev.channel != 9) {
                        // User selected a melodic AdLib patch -> override melody, keep Channel 10 drums
                        patch = audioParams_.oplPatchIndex;
                    }
                } else if (ev.channel != 9) {
                    // User selected Chiptune or Robot Voice -> play melody on SynthVoice with FX
                    playOnOpl = false;
                    const float noteHz = 440.0f * std::pow(2.0f, static_cast<float>(static_cast<int>(ev.data1) - 69) / 12.0f);
                    const float prevF = std::max(20.0f, audioParams_.get(ParamId::Frequency));
                    const float ratio = noteHz / prevF;
                    SynthParams noteParams = audioParams_;
                    noteParams.set(ParamId::Frequency, noteHz);
                    if (std::abs(noteParams.get(ParamId::PitchSweep)) >= 1.0f) {
                        noteParams.set(ParamId::PitchStart, std::clamp(noteParams.get(ParamId::PitchStart) * ratio, 20.0f, 20000.0f));
                        noteParams.set(ParamId::PitchEnd, std::clamp(noteParams.get(ParamId::PitchEnd) * ratio, 20.0f, 20000.0f));
                    } else {
                        noteParams.set(ParamId::PitchStart, noteHz);
                        noteParams.set(ParamId::PitchEnd, noteHz);
                    }
                    triggerPolyNote(noteParams);
                }
            }
            if (playOnOpl) {
                midiOpl_.noteOn(ev.channel, patch, ev.data1, ev.data2);
            }
            auto& arr = (ev.channel == 1 || ev.channel == 9 || ev.data1 < 55) ? midiBassCount_ : midiActiveCount_;
            if (arr[ev.data1] < 250) ++arr[ev.data1];
            if (ev.channel != 9) {
                midiLastNote_.store(ev.data1, std::memory_order_relaxed);
            }
            ++midiCursor_;
        } else {
            ++midiCursor_;
        }
    }

    if (!midiWaitingForUser_ && midiCursor_ >= evs.size()) {
        if (loopEnabled_.load(std::memory_order_relaxed)) {
            midiOpl_.allNotesOff();
            midiActiveCount_.fill(0);
            midiBassCount_.fill(0);
            midiTimeSec_ = 0.0;
            midiCursor_ = 0;
        } else {
            midiPlaying_ = false;
            midiOpl_.allNotesOff();
            midiActiveCount_.fill(0);
            midiBassCount_.fill(0);
        }
    }
}

void AudioEngine::copyScopeSamples(float* dest, size_t count) const {
    const size_t n = std::min(count, kScopeSize);
    const uint32_t wp = scopeWritePos_.load(std::memory_order_relaxed);
    const size_t start = (static_cast<size_t>(wp) + kScopeSize - n) % kScopeSize;
    for (size_t i = 0; i < n; ++i) {
        dest[i] = scopeRing_[(start + i) % kScopeSize];
    }
}

void AudioEngine::copyScopeStereo(float* destL, float* destR, size_t count) const {
    const size_t n = std::min(count, kScopeSize);
    const uint32_t wp = scopeWritePos_.load(std::memory_order_relaxed);
    const size_t start = (static_cast<size_t>(wp) + kScopeSize - n) % kScopeSize;
    for (size_t i = 0; i < n; ++i) {
        const size_t idx = (start + i) % kScopeSize;
        destL[i] = scopeRingL_[idx];
        destR[i] = scopeRingR_[idx];
    }
}

void AudioEngine::dataCallback(ma_device* pDevice, void* pOutput, const void* /*pInput*/, ma_uint32 frameCount) {
    auto* self = static_cast<AudioEngine*>(pDevice->pUserData);
    auto* out = static_cast<float*>(pOutput);
    if (!self || !out) return;
    self->processAudioCallback(out, frameCount);
}

// STRICTLY REAL-TIME SAFE: zero allocations, zero locks, zero I/O, zero UI calls
void AudioEngine::processAudioCallback(float* outInterleaved, uint32_t frames) {
    // 1. Consume latest lock-free parameter snapshot
    if (paramBridge_.consume(audioParams_)) {
        voice_.updateTargetParams(audioParams_);
    }
    if (masterRackBridge_.consume(masterRack_)) {
        const double sr = static_cast<double>(std::max(8000, sampleRate_));
        masterEq_[0].setShelfLow(sr, 100.0, masterRack_.eqLowDb);
        masterEq_[1].setPeak(sr, 500.0, 1.0, masterRack_.eqLowMidDb);
        masterEq_[2].setPeak(sr, 2500.0, 1.0, masterRack_.eqHighMidDb);
        masterEq_[3].setShelfHigh(sr, 8000.0, masterRack_.eqHighDb);
    }

    auto triggerDualLayerIfEnabled = [&](const SynthParams& base) {
        if (!base.dualLayerEnabled) return;
        SynthParams lb = base;
        lb.synthMode = static_cast<SynthEngineMode>(std::clamp(base.dualEngine, 0, static_cast<int>(SynthEngineMode::Count) - 1));
        lb.oplPatchIndex = std::clamp(base.dualSubPatch, 0, kAdLibPatchCount - 1);
        lb.robotPresetType = std::clamp(base.dualSubPatch, 0, kRobotPresetCount - 1);
        lb.ymPatchIndex = std::clamp(base.dualSubPatch, 0, kYm2612PatchCount - 1);
        lb.wtBankIndex = std::clamp(base.dualSubPatch, 0, kWavetableBankCount - 1);
        lb.sidWaveform = std::clamp(base.dualSubPatch, 0, 6);
        lb.primaryWaveform = static_cast<WaveformType>(std::clamp(base.dualSubPatch, 0, static_cast<int>(WaveformType::Count) - 1));
        const float ratio = std::pow(2.0f, static_cast<float>(base.dualDetuneSemis) / 12.0f);
        lb.set(ParamId::Frequency, std::clamp(base.get(ParamId::Frequency) * ratio, 20.0f, 20000.0f));
        lb.set(ParamId::PitchStart, std::clamp(base.get(ParamId::PitchStart) * ratio, 20.0f, 20000.0f));
        lb.set(ParamId::PitchEnd, std::clamp(base.get(ParamId::PitchEnd) * ratio, 20.0f, 20000.0f));
        lb.set(ParamId::MasterVolume, std::clamp(base.get(ParamId::MasterVolume) * (base.dualMixPct * 0.01f), 0.0f, 100.0f));
        triggerPolyNote(lb);
    };

    {
        CustomNoteReq customReq;
        while (customNoteQueue_.pop(customReq)) {
            triggerPolyNote(customReq.params);
            if (customReq.sampleBuf) {
                // Apply custom sample buffer to the voice that was just triggered
                for (size_t i = 0; i < kPolyVoiceCount; ++i) {
                    if (polyAges_[i] == polyAgeCounter_ && polyVoices_[i]) {
                        polyVoices_[i]->setCustomSampleBuffer(customReq.sampleBuf);
                        break;
                    }
                }
            }
        }
    }

    // 2. Drain lock-free command queue
    AudioCmd cmd{};
    while (cmdQueue_.pop(cmd)) {
        switch (cmd.type) {
            case CmdType::Play:
                if (rtPaused_ && voice_.isActive()) {
                    rtPaused_ = false;
                    rtPlaying_ = true;
                } else {
                    voice_.trigger(audioParams_, true);
                    triggerDualLayerIfEnabled(audioParams_);
                    rtPlaying_ = true;
                    rtPaused_ = false;
                }
                break;
            case CmdType::Restart:
            case CmdType::Preview:
                voice_.trigger(audioParams_, true);
                triggerDualLayerIfEnabled(audioParams_);
                rtPlaying_ = true;
                rtPaused_ = false;
                break;
            case CmdType::Pause:
                if (rtPlaying_) {
                    rtPaused_ = !rtPaused_;
                }
                break;
            case CmdType::Stop:
                voice_.stop();
                rtPlaying_ = false;
                rtPaused_ = false;
                break;
            case CmdType::Seek:
                if (!voice_.isActive()) {
                    voice_.trigger(audioParams_, true);
                }
                voice_.seek(cmd.value);
                break;
            case CmdType::TestTone:
                testToneRemaining_ = static_cast<uint32_t>(sampleRate_ * 0.45);
                testTonePhase_ = 0.0;
                break;
            case CmdType::MidiLoad: {
                std::shared_ptr<const MidiSong> nextSong;
                {
                    std::unique_lock<std::mutex> lk(midiSongMutex_, std::try_to_lock);
                    if (lk.owns_lock() && pendingMidiSong_) {
                        nextSong = std::move(pendingMidiSong_);
                        if (activeMidiSong_ && retiredMidiSongs_.size() < retiredMidiSongs_.capacity()) {
                            retiredMidiSongs_.push_back(std::move(activeMidiSong_));
                        }
                    }
                }
                if (nextSong) {
                    activeMidiSong_ = std::move(nextSong);
                    midiPlaying_ = false;
                    midiPaused_ = false;
                    midiWaitingForUser_ = false;
                    midiUseSelected_ = false;
                    midiUseSelectedAtomic_.store(false, std::memory_order_relaxed);
                    midiTimeSec_ = 0.0;
                    midiCursor_ = 0;
                    midiPrograms_.fill(0);
                    midiActiveCount_.fill(0);
                    midiBassCount_.fill(0);
                    targetNotes_.fill(false);
                    heldLearnNotes_.fill(false);
                    targetChordCount_ = 0;
                    midiOpl_.allNotesOff();
                    learnHits_.store(0, std::memory_order_relaxed);
                    learnMisses_.store(0, std::memory_order_relaxed);
                    learnStreak_.store(0, std::memory_order_relaxed);
                    learnLastTimingMs_.store(0, std::memory_order_relaxed);
                }
                break;
            }
            case CmdType::MidiPlay:
                if (activeMidiSong_ && !activeMidiSong_->events.empty()) {
                    if (midiPaused_) {
                        midiPaused_ = false;
                        midiPlaying_ = true;
                    } else {
                        midiOpl_.reset();
                        midiPrograms_.fill(0);
                        midiActiveCount_.fill(0);
                        midiBassCount_.fill(0);
                        targetNotes_.fill(false);
                        heldLearnNotes_.fill(false);
                        targetChordCount_ = 0;
                        midiTimeSec_ = 0.0;
                        midiCursor_ = 0;
                        midiWaitingForUser_ = false;
                        midiPlaying_ = true;
                        midiPaused_ = false;
                        learnHits_.store(0, std::memory_order_relaxed);
                        learnMisses_.store(0, std::memory_order_relaxed);
                        learnStreak_.store(0, std::memory_order_relaxed);
                    }
                }
                break;
            case CmdType::MidiStop:
                midiPlaying_ = false;
                midiPaused_ = false;
                midiWaitingForUser_ = false;
                midiTimeSec_ = 0.0;
                midiCursor_ = 0;
                midiActiveCount_.fill(0);
                midiBassCount_.fill(0);
                targetNotes_.fill(false);
                heldLearnNotes_.fill(false);
                targetChordCount_ = 0;
                midiOpl_.allNotesOff();
                break;
            case CmdType::MidiPause:
                if (midiPlaying_) midiPaused_ = !midiPaused_;
                break;
            case CmdType::MidiSetMode:
                midiMode_ = (static_cast<int>(cmd.value) == 1) ? MidiPlayMode::LearnWait : MidiPlayMode::AutoPlay;
                midiModeAtomic_.store(static_cast<int>(midiMode_), std::memory_order_relaxed);
                if (midiMode_ == MidiPlayMode::AutoPlay) {
                    midiWaitingForUser_ = false;
                    targetNotes_.fill(false);
                }
                break;
            case CmdType::MidiSetSpeed:
                midiSpeed_ = std::clamp(cmd.value, 0.25, 2.0);
                break;
            case CmdType::MidiSeek:
                if (activeMidiSong_ && !activeMidiSong_->events.empty()) {
                    midiOpl_.allNotesOff();
                    midiActiveCount_.fill(0);
                    midiBassCount_.fill(0);
                    targetNotes_.fill(false);
                    heldLearnNotes_.fill(false);
                    targetChordCount_ = 0;
                    midiWaitingForUser_ = false;
                    midiPrograms_.fill(0);
                    midiTimeSec_ = std::clamp(cmd.value, 0.0, activeMidiSong_->durationSec);
                    midiCursor_ = 0;
                    const auto& evs = activeMidiSong_->events;
                    while (midiCursor_ < evs.size() && evs[midiCursor_].timeSec < midiTimeSec_) {
                        if (evs[midiCursor_].type == 0xC0u) {
                            midiPrograms_[evs[midiCursor_].channel & 0x0Fu] = evs[midiCursor_].data1 & 0x7Fu;
                        }
                        ++midiCursor_;
                    }
                }
                break;
            case CmdType::MidiSetVoiceOverride:
                midiUseSelected_ = (cmd.value > 0.5);
                midiUseSelectedAtomic_.store(midiUseSelected_, std::memory_order_relaxed);
                break;
            case CmdType::LiveNote: {
                // Polyphonic live chord/note playback on Chiptune, Robot Voice, or AdLib
                const int note = std::clamp(static_cast<int>(std::llround(cmd.value)), 12, 108);
                const float noteHz = 440.0f * std::pow(2.0f, static_cast<float>(note - 69) / 12.0f);
                const float prevF = std::max(20.0f, audioParams_.get(ParamId::Frequency));
                const float ratio = noteHz / prevF;
                SynthParams np = audioParams_;
                np.set(ParamId::Frequency, noteHz);
                if (std::abs(np.get(ParamId::PitchSweep)) >= 1.0f) {
                    np.set(ParamId::PitchStart, std::clamp(np.get(ParamId::PitchStart) * ratio, 20.0f, 20000.0f));
                    np.set(ParamId::PitchEnd, std::clamp(np.get(ParamId::PitchEnd) * ratio, 20.0f, 20000.0f));
                } else {
                    np.set(ParamId::PitchStart, noteHz);
                    np.set(ParamId::PitchEnd, noteHz);
                }
                triggerPolyNote(np);
                triggerDualLayerIfEnabled(np);
                break;
            }
            case CmdType::LearnKeyState: {
                const int raw = static_cast<int>(std::llround(cmd.value));
                const bool down = (raw >= 1000);
                const int note = std::clamp(down ? (raw - 1000) : raw, 0, 127);
                heldLearnNotes_[static_cast<size_t>(note)] = down;

                if (down && midiPlaying_ && midiMode_ == MidiPlayMode::LearnWait && midiWaitingForUser_) {
                    if (!targetNotes_[static_cast<size_t>(note)]) {
                        // Wrong key pressed: no sound output, do not advance
                        learnMisses_.fetch_add(1, std::memory_order_relaxed);
                        learnStreak_.store(0, std::memory_order_relaxed);
                        break;
                    }

                    // Check if heldLearnNotes_ exactly matches targetNotes_ (all target keys held together, no extras)
                    bool exactMatch = true;
                    for (int m = 0; m < 128; ++m) {
                        if (heldLearnNotes_[static_cast<size_t>(m)] != targetNotes_[static_cast<size_t>(m)]) {
                            exactMatch = false;
                            break;
                        }
                    }

                    if (exactMatch) {
                        for (size_t k = 0; k < targetChordCount_; ++k) {
                            const auto& cev = targetChordEvents_[k];
                            int patch = midiPrograms_[cev.channel & 0x0Fu];
                            bool playOnOpl = true;
                            if (midiUseSelected_) {
                                if (audioParams_.synthMode == SynthEngineMode::AdLibOPL2) {
                                    if (audioParams_.oplPatchIndex < 128) patch = audioParams_.oplPatchIndex;
                                } else {
                                    playOnOpl = false;
                                    const float noteHz = 440.0f * std::pow(2.0f, static_cast<float>(static_cast<int>(cev.data1) - 69) / 12.0f);
                                    const float prevF = std::max(20.0f, audioParams_.get(ParamId::Frequency));
                                    const float ratio = noteHz / prevF;
                                    SynthParams np = audioParams_;
                                    np.set(ParamId::Frequency, noteHz);
                                    if (std::abs(np.get(ParamId::PitchSweep)) >= 1.0f) {
                                        np.set(ParamId::PitchStart, std::clamp(np.get(ParamId::PitchStart) * ratio, 20.0f, 20000.0f));
                                        np.set(ParamId::PitchEnd, std::clamp(np.get(ParamId::PitchEnd) * ratio, 20.0f, 20000.0f));
                                    } else {
                                        np.set(ParamId::PitchStart, noteHz);
                                        np.set(ParamId::PitchEnd, noteHz);
                                    }
                                    triggerPolyNote(np);
                                }
                            }
                            if (playOnOpl) {
                                midiOpl_.noteOn(cev.channel, patch, cev.data1, cev.data2);
                            }
                            auto& arr = (cev.channel == 1 || cev.data1 < 55) ? midiBassCount_ : midiActiveCount_;
                            if (arr[cev.data1] < 250) ++arr[cev.data1];
                        }

                        learnHits_.fetch_add(1, std::memory_order_relaxed);
                        learnStreak_.fetch_add(1, std::memory_order_relaxed);
                        learnLastTimingMs_.store(static_cast<int>(std::llround(targetWaitSec_ * 1000.0)), std::memory_order_relaxed);
                        targetNotes_.fill(false);
                        targetChordCount_ = 0;
                        midiWaitingForUser_ = false;
                    }
                }
                break;
            }
        }
    }

    // 3. Render active voice or silence
    const bool loop = loopEnabled_.load(std::memory_order_relaxed);
    if (rtPlaying_ && !rtPaused_) {
        voice_.renderStereo(outInterleaved, frames, loop);
        if (!voice_.isActive()) {
            rtPlaying_ = false;
        }
    } else {
        std::memset(outInterleaved, 0, static_cast<size_t>(frames) * 2 * sizeof(float));
    }

    // 3b. Mix 8-voice polyphonic pool (for live chords + Chiptune/Robot MIDI)
    {
        size_t offset = 0;
        while (offset < frames) {
            const size_t n = std::min<size_t>(512, frames - offset);
            for (size_t v = 0; v < kPolyVoiceCount; ++v) {
                if (polyVoices_[v]->isActive()) {
                    polyVoices_[v]->renderStereo(polyScratch_.data(), n, false);
                    for (size_t i = 0; i < n; ++i) {
                        outInterleaved[(offset + i) * 2] = std::clamp(outInterleaved[(offset + i) * 2] + polyScratch_[i * 2] * 0.70f, -0.988f, 0.988f);
                        outInterleaved[(offset + i) * 2 + 1] = std::clamp(outInterleaved[(offset + i) * 2 + 1] + polyScratch_[i * 2 + 1] * 0.70f, -0.988f, 0.988f);
                    }
                }
            }
            offset += n;
        }
    }

    // 3c. Advance 16-Step Chiptune Sequencer (8-bit Chiptune Drums + Bass via polyVoices_)
    const bool seqActive = seqPlaying_.load(std::memory_order_relaxed);
    if (seqActive) {
        const double sr = static_cast<double>(std::max(8000, sampleRate_));
        const double bpm = static_cast<double>(seqBpm_.load(std::memory_order_relaxed));
        const double stepSec = 60.0 / (bpm * 4.0); // 16th note
        seqStepAccum_ += static_cast<double>(frames) / sr;
        if (seqStepAccum_ >= stepSec) {
            if (seqStepAccum_ > stepSec * 2.0) seqStepAccum_ = 0.0;
            else seqStepAccum_ -= stepSec;

            const int step = seqStepIdx_;
            seqCurrentStep_.store(step, std::memory_order_relaxed);

            if (seqGrid_[0][static_cast<size_t>(step)].load(std::memory_order_relaxed)) {
                SynthParams kp;
                kp.primaryWaveform = WaveformType::Triangle;
                kp.secondaryWaveform = WaveformType::Square;
                kp.set(ParamId::WaveformBlend, 25.0f);
                kp.set(ParamId::Frequency, 55.0f);
                kp.set(ParamId::PitchStart, 220.0f);
                kp.set(ParamId::PitchEnd, 42.0f);
                kp.set(ParamId::PitchSweep, 100.0f);
                kp.set(ParamId::PitchSweepTime, 75.0f);
                kp.set(ParamId::Attack, 1.0f);
                kp.set(ParamId::Decay, 120.0f);
                kp.set(ParamId::Sustain, 10.0f);
                kp.set(ParamId::Release, 60.0f);
                kp.set(ParamId::SoundDuration, 0.19f);
                kp.set(ParamId::MasterVolume, 92.0f);
                triggerPolyNote(kp);
            }
            if (seqGrid_[1][static_cast<size_t>(step)].load(std::memory_order_relaxed)) {
                SynthParams sp;
                sp.primaryWaveform = WaveformType::WhiteNoise;
                sp.secondaryWaveform = WaveformType::Triangle;
                sp.set(ParamId::WaveformBlend, 20.0f);
                sp.set(ParamId::Frequency, 200.0f);
                sp.set(ParamId::NoiseLevel, 85.0f);
                sp.set(ParamId::NoiseFrequency, 3400.0f);
                sp.set(ParamId::Attack, 1.0f);
                sp.set(ParamId::Decay, 100.0f);
                sp.set(ParamId::Sustain, 5.0f);
                sp.set(ParamId::Release, 60.0f);
                sp.set(ParamId::SoundDuration, 0.16f);
                sp.set(ParamId::BitDepth, 8.0f);
                sp.set(ParamId::MasterVolume, 82.0f);
                triggerPolyNote(sp);
            }
            if (seqGrid_[2][static_cast<size_t>(step)].load(std::memory_order_relaxed)) {
                SynthParams hp;
                hp.primaryWaveform = WaveformType::MetallicNoise;
                hp.set(ParamId::Frequency, 1400.0f);
                hp.set(ParamId::NoiseLevel, 90.0f);
                hp.set(ParamId::NoiseFrequency, 9000.0f);
                hp.set(ParamId::Attack, 1.0f);
                hp.set(ParamId::Decay, 35.0f);
                hp.set(ParamId::Sustain, 0.0f);
                hp.set(ParamId::Release, 25.0f);
                hp.set(ParamId::SoundDuration, 0.06f);
                hp.set(ParamId::MasterVolume, 68.0f);
                triggerPolyNote(hp);
            }
            if (seqGrid_[3][static_cast<size_t>(step)].load(std::memory_order_relaxed)) {
                const int bassMidi = seqBassNotes_[static_cast<size_t>(step)].load(std::memory_order_relaxed);
                const float bassHz = 440.0f * std::pow(2.0f, static_cast<float>(bassMidi - 69) / 12.0f);
                SynthParams bp;
                bp.primaryWaveform = WaveformType::Pulse;
                bp.secondaryWaveform = WaveformType::Sawtooth;
                bp.set(ParamId::WaveformBlend, 30.0f);
                bp.set(ParamId::PulseWidth, 25.0f);
                bp.set(ParamId::Frequency, bassHz);
                bp.set(ParamId::Attack, 2.0f);
                bp.set(ParamId::Decay, 110.0f);
                bp.set(ParamId::Sustain, 20.0f);
                bp.set(ParamId::Release, 55.0f);
                bp.set(ParamId::SoundDuration, 0.17f);
                bp.set(ParamId::FilterCutoff, 3200.0f);
                bp.set(ParamId::Resonance, 22.0f);
                bp.set(ParamId::MasterVolume, 85.0f);
                triggerPolyNote(bp);
            }
            seqStepIdx_ = (seqStepIdx_ + 1) % 16;
        }
    }

    // 3c2. Advance 10-Track Polymorph Song Sequencer
    const bool songActive = songSeqPlaying_.load(std::memory_order_relaxed);
    if (songActive) {
        const double sr = static_cast<double>(std::max(8000, sampleRate_));
        const double bpm = static_cast<double>(songSeqBpm_.load(std::memory_order_relaxed));
        const double stepSec = 60.0 / (bpm * 4.0);
        const int len = std::clamp(songSeqLength_.load(std::memory_order_relaxed), 4, kSongMaxSteps);
        songSeqAccum_ += static_cast<double>(frames) / sr;
        if (songSeqAccum_ >= stepSec) {
            if (songSeqAccum_ > stepSec * 2.0) songSeqAccum_ = 0.0;
            else songSeqAccum_ -= stepSec;

            const int st = songSeqIdx_ % len;
            songSeqCurrentStep_.store(st, std::memory_order_relaxed);

            for (int t = 0; t < kSongTracks; ++t) {
                const auto& tr = songTracks_[static_cast<size_t>(t)];
                const int prevNote = songLastOplNotes_[static_cast<size_t>(t)];
                if (prevNote >= 0) {
                    midiOpl_.noteOff((tr.instrumentIdx.load(std::memory_order_relaxed) >= 128) ? 9 : t, prevNote);
                    songLastOplNotes_[static_cast<size_t>(t)] = -1;
                }
                if (tr.muted.load(std::memory_order_relaxed)) continue;
                const int note = tr.notes[static_cast<size_t>(st)].load(std::memory_order_relaxed);
                if (note < 0) continue;

                const int eng = tr.engineMode.load(std::memory_order_relaxed);
                const int inst = tr.instrumentIdx.load(std::memory_order_relaxed);
                const int vol = tr.volumePct.load(std::memory_order_relaxed);
                const float noteHz = 440.0f * std::pow(2.0f, static_cast<float>(note - 69) / 12.0f);

                if (eng == 1) {
                    // AdLib OPL2 (channel 9 for drum patches 128..132, else dedicated channel t)
                    const int ch = (inst >= 128) ? 9 : t;
                    const int vel = std::clamp(vol * 127 / 100, 1, 127);
                    midiOpl_.noteOn(ch, std::clamp(inst, 0, kAdLibPatchCount - 1), note, vel);
                    songLastOplNotes_[static_cast<size_t>(t)] = note;
                } else {
                    SynthParams sp;
                    sp.resetDefaults();
                    if (eng == 2) {
                        sp.synthMode = SynthEngineMode::RobotVoice;
                        sp.robotPresetType = std::clamp(inst, 0, kRobotPresetCount - 1);
                    } else if (eng == 3) {
                        sp.synthMode = SynthEngineMode::SamTTS;
                    } else if (eng == 4) {
                        sp.synthMode = SynthEngineMode::GenesisYM2612;
                        sp.ymPatchIndex = std::clamp(inst, 0, kYm2612PatchCount - 1);
                    } else if (eng == 5) {
                        sp.synthMode = SynthEngineMode::C64SID;
                        sp.sidWaveform = std::clamp(inst, 0, 6);
                    } else if (eng == 6) {
                        sp.synthMode = SynthEngineMode::KarplusString;
                    } else if (eng == 7) {
                        sp.synthMode = SynthEngineMode::WavetableMorph;
                        sp.wtBankIndex = std::clamp(inst, 0, kWavetableBankCount - 1);
                    } else if (eng == 8) {
                        sp.synthMode = SynthEngineMode::LoFiSampler;
                    } else {
                        sp.synthMode = SynthEngineMode::Chiptune;
                        sp.primaryWaveform = static_cast<WaveformType>(std::clamp(inst, 0, static_cast<int>(WaveformType::Count) - 1));
                        sp.set(ParamId::PulseWidth, 25.0f);
                    }
                    sp.set(ParamId::Frequency, noteHz);
                    sp.set(ParamId::PitchStart, noteHz);
                    sp.set(ParamId::PitchEnd, noteHz);
                    sp.set(ParamId::Attack, 2.0f);
                    sp.set(ParamId::Decay, 120.0f);
                    sp.set(ParamId::Sustain, 35.0f);
                    sp.set(ParamId::Release, 75.0f);
                    sp.set(ParamId::SoundDuration, static_cast<float>(std::clamp(stepSec * 1.15, 0.08, 0.8)));
                    sp.set(ParamId::MasterVolume, static_cast<float>(vol));
                    std::shared_ptr<const SamplerBuffer> trkSample;
                    if (eng == 8) {
                        {
                            std::unique_lock<std::mutex> sl(songSampleMutex_, std::try_to_lock);
                            if (sl.owns_lock()) trkSample = songTrackSamples_[static_cast<size_t>(t)];
                        }
                        if (!trkSample) trkSample = getGlobalSamplerBuffer();
                        if (trkSample) {
                            sp.samplerRootMidi = trkSample->rootMidi;
                            sp.samplerBits = static_cast<float>(trkSample->nativeBits);
                            sp.set(ParamId::Attack, 1.0f);
                            sp.set(ParamId::Sustain, 100.0f);
                            sp.set(ParamId::FilterCutoff, 20000.0f);
                            sp.set(ParamId::Resonance, 0.0f);
                            const float smpDur = static_cast<float>(trkSample->monoSamples.size()) / static_cast<float>(std::max(8000, trkSample->sampleRate));
                            sp.set(ParamId::SoundDuration, std::clamp(smpDur, static_cast<float>(stepSec * 1.15), 3.0f));
                        }
                    }
                    triggerPolyNote(sp, trkSample);
                }
            }
            songSeqIdx_ = (st + 1) % len;
        }
    }

    // 3d. Advance MIDI sequencer & mix 18-channel OPL3 MIDI/Sequencer output
    if (midiPlaying_ && !midiPaused_) {
        const double dt = static_cast<double>(frames) / static_cast<double>(std::max(8000, sampleRate_));
        advanceMidiEvents(dt);
    }
    if ((midiPlaying_ && !midiPaused_) || songActive) {
        for (uint32_t i = 0; i < frames; ++i) {
            float ml = 0.0f, mr = 0.0f;
            midiOpl_.renderSample(ml, mr);
            outInterleaved[i * 2] = std::clamp(outInterleaved[i * 2] + ml * 0.85f, -0.988f, 0.988f);
            outInterleaved[i * 2 + 1] = std::clamp(outInterleaved[i * 2 + 1] + mr * 0.85f, -0.988f, 0.988f);
        }
    }
    // 3d-2. 16-Channel Tracker Song Playback & Exact Tracker Instrument Audition
    {
        TrackerAuditionReq req{};
        while (trackerAuditionQueue_.pop(req)) {
            if (!trackerAuditionVoice_) continue;
            if (req.stopOnly) {
                trackerAuditionVoice_->stop();
            } else {
                std::unique_lock<std::mutex> lk(trackerMutex_, std::try_to_lock);
                if (lk.owns_lock()) {
                    const int slot = std::clamp(req.instIdx, 1, kMaxTrackerInstruments);
                    const auto& ti = trackerSong_.instruments[static_cast<size_t>(slot)];
                    if (ti.engine == SynthEngineMode::LoFiSampler && (!ti.sampleBuf || ti.sampleBuf->monoSamples.empty())) {
                        trackerAuditionVoice_->stop();
                    } else {
                        const double sr = static_cast<double>(std::max(8000, sampleRate_));
                        if (std::abs(trackerAuditionVoice_->sampleRate() - sr) > 1.0) {
                            trackerAuditionVoice_->prepare(sr);
                        }
                        const float useVol = (req.vol01 >= 0.0f) ? req.vol01 : ti.defaultVolume;
                        const SynthParams sp = buildTrackerVoiceParams(ti, req.midiNote, useVol, std::clamp(req.maxDurSec, 0.1f, 3.0f));
                        trackerAuditionVoice_->trigger(sp, true);
                        if (ti.engine == SynthEngineMode::LoFiSampler && ti.sampleBuf) {
                            trackerAuditionVoice_->setCustomSampleBuffer(ti.sampleBuf);
                        }
                    }
                }
            }
        }
        if (trackerAuditionVoice_ && trackerAuditionVoice_->isActive()) {
            size_t offset = 0;
            while (offset < frames) {
                const size_t n = std::min<size_t>(512, frames - offset);
                trackerAuditionVoice_->renderStereo(polyScratch_.data(), n, false);
                for (size_t i = 0; i < n; ++i) {
                    outInterleaved[(offset + i) * 2] = std::clamp(outInterleaved[(offset + i) * 2] + polyScratch_[i * 2] * 0.85f, -0.988f, 0.988f);
                    outInterleaved[(offset + i) * 2 + 1] = std::clamp(outInterleaved[(offset + i) * 2 + 1] + polyScratch_[i * 2 + 1] * 0.85f, -0.988f, 0.988f);
                }
                offset += n;
            }
        }
    }
    if (trackerPlaying_.load(std::memory_order_acquire)) {
        std::unique_lock<std::mutex> lk(trackerMutex_, std::try_to_lock);
        if (lk.owns_lock()) {
            trackerState_.loopPattern = trackerLoopPattern_.load(std::memory_order_relaxed);
            trackerState_.renderFrames(trackerSong_, outInterleaved, frames, static_cast<double>(std::max(8000, sampleRate_)), false, &trackerChPeaks_);
            trackerOrderAtomic_.store(trackerState_.orderIdx, std::memory_order_relaxed);
            trackerRowAtomic_.store(trackerState_.rowIdx, std::memory_order_relaxed);
        }
    } else {
        for (auto& pk : trackerChPeaks_) pk.store(0.0f, std::memory_order_relaxed);
    }
    // 3d-3. Sound Lab Modular Engine (auditions cleanly alongside Tracker)
    if (slPatchDirty_.load(std::memory_order_acquire)) {
        std::unique_lock<std::mutex> lk(slPatchMutex_, std::try_to_lock);
        if (lk.owns_lock()) {
            soundLab_.setPatch(slPendingPatch_);
            slPatchDirty_.store(false, std::memory_order_release);
        }
    }
    {
        SoundLabCmd sc{};
        while (slCmdQueue_.pop(sc)) {
            if (sc.type == SoundLabCmdType::Play) {
                soundLab_.trigger(sc.arg, 0.85f);
            } else if (sc.type == SoundLabCmdType::Stop) {
                soundLab_.stop();
            } else if (sc.type == SoundLabCmdType::Pause) {
                soundLab_.setPaused(!soundLab_.isPaused());
            } else if (sc.type == SoundLabCmdType::Loop) {
                soundLab_.setLoop(sc.arg != 0);
            }
        }
    }
    if (soundLab_.isPlaying() && !soundLab_.isPaused()) {
        const size_t need = static_cast<size_t>(frames) * 2u;
        if (slScratch_.size() >= need) {
            soundLab_.renderStereo(slScratch_.data(), frames);
            for (size_t i = 0; i < need; ++i) {
                outInterleaved[i] = std::clamp(outInterleaved[i] + slScratch_[i], -0.988f, 0.988f);
            }
        }
    }
    slPlaying_.store(soundLab_.isPlaying(), std::memory_order_relaxed);
    slPaused_.store(soundLab_.isPaused(), std::memory_order_relaxed);
    slLoop_.store(soundLab_.isLooping(), std::memory_order_relaxed);
    slPosSec_.store(soundLab_.positionSec(), std::memory_order_relaxed);

    updateNoteBitmasks();

    // 3e. Live Microphone -> Robot / Dalek Vocoder
    if (micEnabled_.load(std::memory_order_acquire)) {
        const float cutoff = audioParams_.get(ParamId::FilterCutoff);
        const float res = audioParams_.get(ParamId::Resonance);
        const float bits = audioParams_.get(ParamId::BitDepth);
        const float srRed = audioParams_.get(ParamId::SampleRateReduction);
        const float dist = audioParams_.get(ParamId::Distortion);
        const float crush = audioParams_.get(ParamId::BitCrusher);
        const float ring = audioParams_.get(ParamId::RingModulation);
        const float width = audioParams_.get(ParamId::StereoWidth);
        const float pan = audioParams_.get(ParamId::Pan);
        const float delay = audioParams_.get(ParamId::DelayMix);
        const float reverb = audioParams_.get(ParamId::ReverbMix);
        const float gain = audioParams_.get(ParamId::OutputGain);
        const float dyn = audioParams_.get(ParamId::MasterDynamics);

        for (uint32_t i = 0; i < frames; ++i) {
            float micIn = 0.0f;
            if (micRing_.pop(micIn)) {
                float rv = micRobot_.processMicSample(
                    micIn,
                    audioParams_.robotPresetType,
                    audioParams_.robotFormantShift,
                    audioParams_.robotBuzz,
                    audioParams_.robotRingMod
                );
                float ml = rv, mr = rv;
                micFilter_.process(ml, mr, cutoff, res, bits, srRed);
                micEffects_.process(ml, mr, 0.0f, dist, crush, ring, width, pan, delay, reverb, gain, dyn);
                outInterleaved[i * 2] = std::clamp(outInterleaved[i * 2] + ml * 0.85f, -0.988f, 0.988f);
                outInterleaved[i * 2 + 1] = std::clamp(outInterleaved[i * 2 + 1] + mr * 0.85f, -0.988f, 0.988f);
            }
        }
    }

    // 4. Optional Audio Device Test Tone (440 Hz clean sine ping with envelope)
    if (testToneRemaining_ > 0) {
        const double inc = 440.0 / static_cast<double>(sampleRate_);
        for (uint32_t i = 0; i < frames && testToneRemaining_ > 0; ++i, --testToneRemaining_) {
            const float env = std::min(1.0f, static_cast<float>(testToneRemaining_) / (sampleRate_ * 0.08f));
            const float s = static_cast<float>(std::sin(kTwoPi * testTonePhase_)) * 0.28f * env;
            testTonePhase_ += inc;
            if (testTonePhase_ >= 1.0) testTonePhase_ -= 1.0;
            outInterleaved[i * 2] = std::clamp(outInterleaved[i * 2] + s, -0.988f, 0.988f);
            outInterleaved[i * 2 + 1] = std::clamp(outInterleaved[i * 2 + 1] + s, -0.988f, 0.988f);
        }
    }

    // 4b-pre. Master Studio Rack (4-Band EQ + Compressor + Tone Switch)
    if (masterRack_.enabled) {
        const float threshLin = std::pow(10.0f, masterRack_.compThreshDb / 20.0f);
        const float driveLin = std::pow(10.0f, masterRack_.compDriveDb / 20.0f);
        float maxGr = 0.0f;
        for (uint32_t i = 0; i < frames; ++i) {
            float l = outInterleaved[i * 2] * driveLin;
            float r = outInterleaved[i * 2 + 1] * driveLin;
            for (auto& eq : masterEq_) eq.tick(l, r);

            if (masterRack_.toneMode == 1) { // Warm Tape
                l = std::tanh(l * 1.35f) * 0.88f;
                r = std::tanh(r * 1.35f) * 0.88f;
            } else if (masterRack_.toneMode == 2) { // GameBoy Speaker
                gbPrevL_ = gbPrevL_ * 0.68f + l * 0.32f;
                gbPrevR_ = gbPrevR_ * 0.68f + r * 0.32f;
                l = std::round(std::clamp(gbPrevL_, -1.0f, 1.0f) * 32.0f) / 32.0f;
                r = std::round(std::clamp(gbPrevR_, -1.0f, 1.0f) * 32.0f) / 32.0f;
            } else if (masterRack_.toneMode == 3) { // Arcade Cabinet
                l = std::tanh(l * 1.6f) * 0.85f;
                r = std::tanh(r * 1.6f) * 0.85f;
            }

            const float pk = std::max(std::abs(l), std::abs(r));
            compEnv_ = (pk > compEnv_) ? (compEnv_ * 0.85f + pk * 0.15f) : (compEnv_ * 0.998f + pk * 0.002f);
            float gain = 1.0f;
            if (compEnv_ > threshLin && compEnv_ > 1e-5f) {
                const float over = compEnv_ / threshLin;
                const float target = threshLin * std::pow(over, 0.25f);
                gain = target / compEnv_;
                maxGr = std::max(maxGr, -20.0f * std::log10(std::max(0.05f, gain)));
            }
            outInterleaved[i * 2] = std::clamp(l * gain, -0.988f, 0.988f);
            outInterleaved[i * 2 + 1] = std::clamp(r * gain, -0.988f, 0.988f);
        }
        masterGrDb_.store(maxGr, std::memory_order_relaxed);
    } else {
        masterGrDb_.store(0.0f, std::memory_order_relaxed);
    }

    // 4b. Live 10-second audio capture (zero allocations)
    if (recActive_.load(std::memory_order_acquire)) {
        const size_t avail = (recTargetFrames_ > recWriteFrames_) ? (recTargetFrames_ - recWriteFrames_) : 0;
        const size_t toCopy = std::min<size_t>(frames, avail);
        if (toCopy > 0) {
            std::memcpy(recBuffer_.data() + recWriteFrames_ * 2u, outInterleaved, toCopy * 2u * sizeof(float));
            recWriteFrames_ += toCopy;
        }
        const size_t rem = (recTargetFrames_ > recWriteFrames_) ? (recTargetFrames_ - recWriteFrames_) : 0;
        recRemainingSec_.store(static_cast<double>(rem) / static_cast<double>(std::max(8000, sampleRate_)), std::memory_order_relaxed);
        if (rem == 0) {
            recActive_.store(false, std::memory_order_release);
            recFinished_.store(true, std::memory_order_release);
        }
    }

    // 5. Update lock-free telemetry meters & oscilloscope ring
    float pkL = 0.0f, pkR = 0.0f;
    float sumSqL = 0.0f, sumSqR = 0.0f;
    uint32_t wp = scopeWritePos_.load(std::memory_order_relaxed);

    for (uint32_t i = 0; i < frames; ++i) {
        const float l = outInterleaved[i * 2];
        const float r = outInterleaved[i * 2 + 1];
        pkL = std::max(pkL, std::abs(l));
        pkR = std::max(pkR, std::abs(r));
        sumSqL += l * l;
        sumSqR += r * r;
        scopeRing_[wp] = 0.5f * (l + r);
        scopeRingL_[wp] = l;
        scopeRingR_[wp] = r;
        wp = (wp + 1u) % static_cast<uint32_t>(kScopeSize);
    }

    scopeWritePos_.store(wp, std::memory_order_relaxed);
    const float invN = (frames > 0) ? (1.0f / static_cast<float>(frames)) : 0.0f;
    peakL_.store(pkL, std::memory_order_relaxed);
    peakR_.store(pkR, std::memory_order_relaxed);
    rmsL_.store(std::sqrt(sumSqL * invN), std::memory_order_relaxed);
    rmsR_.store(std::sqrt(sumSqR * invN), std::memory_order_relaxed);
    isPlaying_.store(rtPlaying_, std::memory_order_relaxed);
    isPaused_.store(rtPaused_, std::memory_order_relaxed);
    playbackPositionSec_.store(voice_.positionSec(), std::memory_order_relaxed);
    midiIsPlaying_.store(midiPlaying_, std::memory_order_relaxed);
    midiIsPaused_.store(midiPaused_, std::memory_order_relaxed);
    midiWaiting_.store(midiWaitingForUser_, std::memory_order_relaxed);
    midiPositionSec_.store(midiTimeSec_, std::memory_order_relaxed);
}

// ============================================================================
// 16-Channel Tracker Song Engine (fused with all 9 synth engines)
// ============================================================================
void AudioEngine::TrackerEngineState::initVoices(double sampleRate) {
    for (int i = 0; i < kMaxTrackerChannels; ++i) {
        if (!voices[static_cast<size_t>(i)]) {
            voices[static_cast<size_t>(i)] = std::make_unique<SynthVoice>();
        }
        voices[static_cast<size_t>(i)]->prepare(sampleRate);
        voices[static_cast<size_t>(i)]->stop();
        ch[static_cast<size_t>(i)] = TrackerChannelState{};
    }
}

void AudioEngine::TrackerEngineState::processRow(const TrackerSong& song, double sampleRate) {
    if (song.orderList.empty() || song.patterns.empty()) {
        finished = true;
        return;
    }
    if (orderIdx >= static_cast<int>(song.orderList.size())) {
        orderIdx = 0;
        if (!loopPattern) { /* loop song cleanly */ }
    }
    const int patIdx = std::clamp(song.orderList[static_cast<size_t>(orderIdx)], 0, static_cast<int>(song.patterns.size()) - 1);
    const auto& pat = song.patterns[static_cast<size_t>(patIdx)];
    if (rowIdx >= pat.rows) rowIdx = 0;

    bool anySolo = false;
    for (int c = 0; c < song.numChannels && c < kMaxTrackerChannels; ++c) {
        if (song.channelSolo[static_cast<size_t>(c)]) { anySolo = true; break; }
    }

    int jumpOrder = -1;
    int breakRow = -1;

    for (int c = 0; c < song.numChannels && c < kMaxTrackerChannels; ++c) {
        auto& cs = ch[static_cast<size_t>(c)];
        auto& v = voices[static_cast<size_t>(c)];
        if (!v) continue;

        const TrackerCell& cell = (c < pat.channels) ? pat.at(rowIdx, c) : TrackerCell{};
        cs.fxCmd = cell.fxCmd;
        cs.fxParam = cell.fxParam;

        const bool muted = song.channelMuted[static_cast<size_t>(c)] || (anySolo && !song.channelSolo[static_cast<size_t>(c)]);

        if (cell.inst >= 1 && cell.inst <= kMaxTrackerInstruments) {
            cs.instIdx = cell.inst;
            cs.vol01 = song.instruments[static_cast<size_t>(cs.instIdx)].defaultVolume;
        }
        if (cell.vol <= 64) {
            cs.vol01 = static_cast<float>(cell.vol) / 64.0f;
        }

        if (cell.note == kTrackerNoteOff) {
            cs.active = false;
            cs.activeMidi = -1;
            v->stop();
        } else if (cell.note >= 1 && cell.note <= 96) {
            const int midi = trackerNoteToMidi(cell.note);
            const auto& ti = song.instruments[static_cast<size_t>(std::clamp(cs.instIdx, 1, kMaxTrackerInstruments))];
            const double noteHz = 440.0 * std::pow(2.0, (static_cast<double>(midi) + static_cast<double>(ti.fineTuneSemis) - 69.0) / 12.0);
            cs.targetFreqHz = noteHz;

            if (cell.fxCmd == 0x03 && cs.active) {
                // Tone portamento: glide toward new target without retriggering
            } else {
                cs.activeMidi = midi;
                cs.baseFreqHz = noteHz;
                cs.curFreqHz = noteHz;
                cs.vibPhase = 0.0;
                cs.active = !muted;

                if (!muted) {
                    const float maxDur = (ti.engine == SynthEngineMode::SamTTS) ? 2.5f : 12.0f;
                    const SynthParams sp = buildTrackerVoiceParams(ti, midi, cs.vol01, maxDur);
                    if (std::abs(v->sampleRate() - sampleRate) > 1.0) {
                        v->prepare(sampleRate);
                    }
                    if (ti.engine == SynthEngineMode::LoFiSampler && !ti.sampleBuf) {
                        cs.active = false;
                    } else {
                        v->trigger(sp, true);
                        if (ti.engine == SynthEngineMode::LoFiSampler && ti.sampleBuf) {
                            v->setCustomSampleBuffer(ti.sampleBuf);
                        }
                    }
                }
            }
        }

        // Row-level flow & volume effects
        if (cell.fxCmd == 0x0C) {
            cs.vol01 = static_cast<float>(std::min<uint8_t>(64, cell.fxParam)) / 64.0f;
        } else if (cell.fxCmd == 0x0F && cell.fxParam > 0) {
            if (cell.fxParam < 32) speed = cell.fxParam;
            else bpm = cell.fxParam;
        } else if (cell.fxCmd == 0x0B) {
            jumpOrder = cell.fxParam;
        } else if (cell.fxCmd == 0x0D) {
            breakRow = ((cell.fxParam >> 4) * 10) + (cell.fxParam & 0x0F);
        }
    }

    if (jumpOrder >= 0) {
        orderIdx = jumpOrder % static_cast<int>(song.orderList.size());
        rowIdx = 0;
        if (orderIdx == 0) finished = true;
    } else if (breakRow >= 0) {
        rowIdx = breakRow;
        if (!loopPattern) {
            ++orderIdx;
            if (orderIdx >= static_cast<int>(song.orderList.size())) {
                orderIdx = 0;
                finished = true;
            }
        }
    }
}

void AudioEngine::TrackerEngineState::processTick(const TrackerSong& song, double /*sampleRate*/) {
    for (int c = 0; c < song.numChannels && c < kMaxTrackerChannels; ++c) {
        auto& cs = ch[static_cast<size_t>(c)];
        auto& v = voices[static_cast<size_t>(c)];
        if (!cs.active || !v) continue;

        double freq = cs.curFreqHz;
        if (cs.fxCmd == 0x00 && cs.fxParam != 0) {
            // Arpeggio 0xy
            const int step = tickIdx % 3;
            const int semi = (step == 1) ? (cs.fxParam >> 4) : ((step == 2) ? (cs.fxParam & 0x0F) : 0);
            freq = cs.baseFreqHz * std::pow(2.0, static_cast<double>(semi) / 12.0);
        } else if (cs.fxCmd == 0x01 && tickIdx > 0) {
            cs.curFreqHz = std::min(8000.0, cs.curFreqHz * std::pow(2.0, static_cast<double>(cs.fxParam) / 384.0));
            freq = cs.curFreqHz;
        } else if (cs.fxCmd == 0x02 && tickIdx > 0) {
            cs.curFreqHz = std::max(27.5, cs.curFreqHz / std::pow(2.0, static_cast<double>(cs.fxParam) / 384.0));
            freq = cs.curFreqHz;
        } else if (cs.fxCmd == 0x03 && tickIdx > 0) {
            const double rate = std::pow(2.0, static_cast<double>(std::max<uint8_t>(1, cs.fxParam)) / 384.0);
            if (cs.curFreqHz < cs.targetFreqHz) cs.curFreqHz = std::min(cs.targetFreqHz, cs.curFreqHz * rate);
            else if (cs.curFreqHz > cs.targetFreqHz) cs.curFreqHz = std::max(cs.targetFreqHz, cs.curFreqHz / rate);
            freq = cs.curFreqHz;
        } else if (cs.fxCmd == 0x04) {
            const double spd = static_cast<double>((cs.fxParam >> 4) & 0x0F);
            const double dep = static_cast<double>(cs.fxParam & 0x0F);
            cs.vibPhase += spd / 64.0;
            freq = cs.curFreqHz * std::pow(2.0, (std::sin(kTwoPi * cs.vibPhase) * dep) / 96.0);
        } else if (cs.fxCmd == 0x0A && tickIdx > 0) {
            const float up = static_cast<float>(cs.fxParam >> 4) / 64.0f;
            const float dn = static_cast<float>(cs.fxParam & 0x0F) / 64.0f;
            cs.vol01 = std::clamp(cs.vol01 + up - dn, 0.0f, 1.0f);
        }

        SynthParams tmp = v->target();
        tmp.set(ParamId::Frequency, static_cast<float>(freq));
        tmp.set(ParamId::PitchStart, static_cast<float>(freq));
        tmp.set(ParamId::PitchEnd, static_cast<float>(freq));
        tmp.set(ParamId::MasterVolume, std::clamp(cs.vol01 * 72.0f, 0.0f, 100.0f));
        v->updateTargetParams(tmp);
    }
}

void AudioEngine::TrackerEngineState::renderFrames(const TrackerSong& song, float* outInterleaved, uint32_t frames, double sampleRate, bool stopAtEnd,
                                                   std::array<std::atomic<float>, kMaxTrackerChannels>* peaksOut) {
    if (song.orderList.empty() || song.patterns.empty()) return;
    const double sr = std::max(8000.0, sampleRate);
    const double samplesPerTick = (sr * 2.5) / static_cast<double>(std::max(32, bpm));
    std::array<float, kMaxTrackerChannels> blockPeaks{};

    for (uint32_t i = 0; i < frames; ++i) {
        if (stopAtEnd && finished) break;

        if (sampleAccum <= 0.0) {
            if (tickIdx == 0) {
                processRow(song, sr);
                if (stopAtEnd && finished) break;
            }
            processTick(song, sr);

            ++tickIdx;
            if (tickIdx >= std::max(1, speed)) {
                tickIdx = 0;
                const int patIdx = std::clamp(song.orderList[static_cast<size_t>(orderIdx)], 0, static_cast<int>(song.patterns.size()) - 1);
                const int patRows = std::max(1, song.patterns[static_cast<size_t>(patIdx)].rows);
                ++rowIdx;
                if (rowIdx >= patRows) {
                    rowIdx = 0;
                    if (!loopPattern) {
                        ++orderIdx;
                        if (orderIdx >= static_cast<int>(song.orderList.size())) {
                            orderIdx = 0;
                            if (stopAtEnd) finished = true;
                        }
                    }
                }
            }
            sampleAccum += samplesPerTick;
        }
        sampleAccum -= 1.0;

        float mixL = 0.0f, mixR = 0.0f;
        for (int c = 0; c < song.numChannels && c < kMaxTrackerChannels; ++c) {
            auto& v = voices[static_cast<size_t>(c)];
            if (v && ch[static_cast<size_t>(c)].active) {
                float stereo[2]{};
                v->renderStereo(stereo, 1, false);
                mixL += stereo[0];
                mixR += stereo[1];
                blockPeaks[static_cast<size_t>(c)] = std::max(blockPeaks[static_cast<size_t>(c)], 0.5f * (std::abs(stereo[0]) + std::abs(stereo[1])));
            }
        }
        const float norm = 0.65f / std::sqrt(static_cast<float>(std::max(1, song.numChannels)) * 0.5f);
        outInterleaved[i * 2] = std::clamp(outInterleaved[i * 2] + mixL * norm, -0.988f, 0.988f);
        outInterleaved[i * 2 + 1] = std::clamp(outInterleaved[i * 2 + 1] + mixR * norm, -0.988f, 0.988f);
    }
    if (peaksOut) {
        for (int c = 0; c < kMaxTrackerChannels; ++c) {
            (*peaksOut)[static_cast<size_t>(c)].store(blockPeaks[static_cast<size_t>(c)], std::memory_order_relaxed);
        }
    }
}

SynthParams AudioEngine::buildTrackerVoiceParams(const TrackerInstrument& ti, int midiNote, float vol01, float maxDurSec) {
    const int midi = std::clamp(midiNote, 12, 108);
    const double noteHz = 440.0 * std::pow(2.0, (static_cast<double>(midi) + static_cast<double>(ti.fineTuneSemis) - 69.0) / 12.0);
    SynthParams sp;
    sp.resetDefaults();
    sp.synthMode = ti.engine;
    sp.oplPatchIndex = std::clamp(ti.subPatch, 0, kAdLibPatchCount - 1);
    sp.robotPresetType = std::clamp(ti.subPatch, 0, kRobotPresetCount - 1);
    sp.ymPatchIndex = std::clamp(ti.subPatch, 0, kYm2612PatchCount - 1);
    sp.wtBankIndex = std::clamp(ti.subPatch, 0, kWavetableBankCount - 1);
    sp.sidWaveform = std::clamp(ti.waveform, 0, 6);
    sp.primaryWaveform = static_cast<WaveformType>(std::clamp(ti.waveform, 0, static_cast<int>(WaveformType::Count) - 1));
    sp.samplerRootMidi = ti.sampleRootMidi;
    sp.samplerBits = static_cast<float>(ti.sampleBits);
    const size_t tLen = std::min(ti.samText.size(), sp.samText.size() - 1);
    std::memcpy(sp.samText.data(), ti.samText.data(), tLen);
    sp.samText[tLen] = '\0';

    sp.set(ParamId::Frequency, static_cast<float>(noteHz));
    sp.set(ParamId::PitchStart, static_cast<float>(noteHz));
    sp.set(ParamId::PitchEnd, static_cast<float>(noteHz));
    sp.set(ParamId::FineTune, 0.0f); // fineTuneSemis already applied to noteHz (no double-finetune!)
    sp.set(ParamId::Attack, std::max(1.0f, ti.attackSec * 1000.0f));
    sp.set(ParamId::Decay, std::max(10.0f, ti.decaySec * 1000.0f));
    sp.set(ParamId::Sustain, ti.sustainLvl * 100.0f);
    sp.set(ParamId::Release, std::max(10.0f, ti.releaseSec * 1000.0f));
    sp.set(ParamId::SoundDuration, std::clamp(maxDurSec, 0.1f, 12.0f));
    sp.set(ParamId::MasterVolume, std::clamp(vol01 * 72.0f, 0.0f, 100.0f));
    sp.set(ParamId::OscillatorDetune, ti.fxChorus * 0.35f);
    sp.set(ParamId::StereoWidth, 25.0f + ti.fxChorus * 0.65f);
    sp.set(ParamId::DelayMix, ti.fxDelay * 0.5f);
    sp.set(ParamId::ReverbMix, ti.fxReverb * 0.5f);
    sp.set(ParamId::BitCrusher, ti.fxCrush * 0.8f);
    if (ti.engine == SynthEngineMode::LoFiSampler) {
        sp.set(ParamId::FilterCutoff, 20000.0f);
        sp.set(ParamId::Resonance, 0.0f);
        sp.set(ParamId::MasterDynamics, 0.0f);
    }
    return sp;
}

void AudioEngine::auditionTrackerInstrument(int instIdx, int midiNote, float vol01, float maxDurSec) {
    trackerAuditionQueue_.push(TrackerAuditionReq{
        std::clamp(instIdx, 1, kMaxTrackerInstruments),
        std::clamp(midiNote, 12, 108),
        vol01,
        std::clamp(maxDurSec, 0.1f, 3.0f),
        false
    });
}

void AudioEngine::stopTrackerAudition() {
    trackerAuditionQueue_.push(TrackerAuditionReq{1, 60, -1.0f, 0.1f, true});
}

void AudioEngine::setTrackerSong(const TrackerSong& song) {
    std::lock_guard<std::mutex> lk(trackerMutex_);
    trackerSong_ = song;
}

void AudioEngine::trackerPlay(bool loopPattern, int startOrder, int startRow) {
    std::lock_guard<std::mutex> lk(trackerMutex_);
    trackerState_.initVoices(static_cast<double>(std::max(8000, sampleRate_)));
    trackerState_.speed = std::max(1, trackerSong_.initialSpeed);
    trackerState_.bpm = std::max(32, trackerSong_.initialBpm);
    trackerState_.orderIdx = std::clamp(startOrder, 0, std::max(0, static_cast<int>(trackerSong_.orderList.size()) - 1));
    trackerState_.rowIdx = std::max(0, startRow);
    trackerState_.tickIdx = 0;
    trackerState_.sampleAccum = 0.0;
    trackerState_.finished = false;
    trackerState_.loopPattern = loopPattern;
    trackerLoopPattern_.store(loopPattern, std::memory_order_relaxed);
    trackerOrderAtomic_.store(trackerState_.orderIdx, std::memory_order_relaxed);
    trackerRowAtomic_.store(trackerState_.rowIdx, std::memory_order_relaxed);
    trackerPlaying_.store(true, std::memory_order_release);
}

void AudioEngine::trackerStop() {
    trackerPlaying_.store(false, std::memory_order_release);
    std::lock_guard<std::mutex> lk(trackerMutex_);
    for (auto& v : trackerState_.voices) {
        if (v) v->stop();
    }
    for (auto& cs : trackerState_.ch) cs.active = false;
}

void AudioEngine::renderTrackerSongOffline(const TrackerSong& song, std::vector<float>& outInterleaved, int sampleRate) {
    outInterleaved.clear();
    if (song.orderList.empty() || song.patterns.empty()) return;

    TrackerEngineState st;
    st.initVoices(static_cast<double>(sampleRate));
    st.speed = std::max(1, song.initialSpeed);
    st.bpm = std::max(32, song.initialBpm);
    st.orderIdx = 0;
    st.rowIdx = 0;
    st.tickIdx = 0;
    st.sampleAccum = 0.0;
    st.loopPattern = false;
    st.finished = false;

    const size_t maxFrames = static_cast<size_t>(sampleRate) * 600u; // 10 min safety cap
    constexpr uint32_t kChunk = 1024;
    std::vector<float> chunk(kChunk * 2, 0.0f);
    while (!st.finished && outInterleaved.size() / 2 < maxFrames) {
        std::fill(chunk.begin(), chunk.end(), 0.0f);
        st.renderFrames(song, chunk.data(), kChunk, static_cast<double>(sampleRate), true);
        outInterleaved.insert(outInterleaved.end(), chunk.begin(), chunk.end());
    }
}

void AudioEngine::setMasterRack(const MasterRackSettings& rack) {
    masterRackBridge_.write(rack);
}

void AudioEngine::triggerCustomPolyNote(const SynthParams& params, std::shared_ptr<const SamplerBuffer> customSample) {
    customNoteQueue_.push(CustomNoteReq{params, std::move(customSample)});
}

void AudioEngine::setSoundLabPatch(const SoundLabPatch& patch) {
    std::lock_guard<std::mutex> lk(slPatchMutex_);
    slPendingPatch_ = patch;
    slPatchDirty_.store(true, std::memory_order_release);
}

void AudioEngine::soundLabPlay(int midiNote) {
    slCmdQueue_.push({SoundLabCmdType::Play, midiNote});
}

void AudioEngine::soundLabStop() {
    slCmdQueue_.push({SoundLabCmdType::Stop, 0});
}

void AudioEngine::soundLabPause() {
    slCmdQueue_.push({SoundLabCmdType::Pause, 0});
}

void AudioEngine::soundLabSetLoop(bool loop) {
    slCmdQueue_.push({SoundLabCmdType::Loop, loop ? 1 : 0});
}

void AudioEngine::MasterBiquad::setShelfLow(double sr, double freq, double db) {
    const double A = std::pow(10.0, db / 40.0);
    const double w0 = kTwoPi * std::clamp(freq, 20.0, sr * 0.4) / sr;
    const double cs = std::cos(w0), sn = std::sin(w0);
    const double alpha = sn / std::sqrt(2.0);
    const double sqA2 = 2.0 * std::sqrt(A) * alpha;
    const double a0 = (A + 1.0) + (A - 1.0) * cs + sqA2;
    b0 = (A * ((A + 1.0) - (A - 1.0) * cs + sqA2)) / a0;
    b1 = (2.0 * A * ((A - 1.0) - (A + 1.0) * cs)) / a0;
    b2 = (A * ((A + 1.0) - (A - 1.0) * cs - sqA2)) / a0;
    a1 = (-2.0 * ((A - 1.0) + (A + 1.0) * cs)) / a0;
    a2 = ((A + 1.0) + (A - 1.0) * cs - sqA2) / a0;
}

void AudioEngine::MasterBiquad::setShelfHigh(double sr, double freq, double db) {
    const double A = std::pow(10.0, db / 40.0);
    const double w0 = kTwoPi * std::clamp(freq, 20.0, sr * 0.4) / sr;
    const double cs = std::cos(w0), sn = std::sin(w0);
    const double alpha = sn / std::sqrt(2.0);
    const double sqA2 = 2.0 * std::sqrt(A) * alpha;
    const double a0 = (A + 1.0) - (A - 1.0) * cs + sqA2;
    b0 = (A * ((A + 1.0) + (A - 1.0) * cs + sqA2)) / a0;
    b1 = (-2.0 * A * ((A - 1.0) + (A + 1.0) * cs)) / a0;
    b2 = (A * ((A + 1.0) + (A - 1.0) * cs - sqA2)) / a0;
    a1 = (2.0 * ((A - 1.0) - (A + 1.0) * cs)) / a0;
    a2 = ((A + 1.0) - (A - 1.0) * cs - sqA2) / a0;
}

void AudioEngine::MasterBiquad::setPeak(double sr, double freq, double q, double db) {
    const double A = std::pow(10.0, db / 40.0);
    const double w0 = kTwoPi * std::clamp(freq, 20.0, sr * 0.4) / sr;
    const double cs = std::cos(w0), sn = std::sin(w0);
    const double alpha = sn / (2.0 * std::max(0.2, q));
    const double a0 = 1.0 + alpha / A;
    b0 = (1.0 + alpha * A) / a0;
    b1 = (-2.0 * cs) / a0;
    b2 = (1.0 - alpha * A) / a0;
    a1 = (-2.0 * cs) / a0;
    a2 = (1.0 - alpha / A) / a0;
}

void AudioEngine::MasterBiquad::tick(float& l, float& r) {
    const double outL = b0 * l + b1 * x1L + b2 * x2L - a1 * y1L - a2 * y2L;
    x2L = x1L; x1L = l; y2L = y1L; y1L = outL; l = static_cast<float>(outL);
    const double outR = b0 * r + b1 * x1R + b2 * x2R - a1 * y1R - a2 * y2R;
    x2R = x1R; x1R = r; y2R = y1R; y1R = outR; r = static_cast<float>(outR);
}

} // namespace pw