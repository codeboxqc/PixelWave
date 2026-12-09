
#pragma once

#include "SynthParams.hpp"
#include <vector>

namespace pw {

struct AudioMetrics {
    float peakLinear = 0.0f;
    float peakDb = -96.0f;
    float rmsLinear = 0.0f;
    float rmsDb = -96.0f;
    float dcOffset = 0.0f;
    float clippingPct = 0.0f;
    float dominantFreqHz = 0.0f;
    double durationSec = 0.0;
};

struct WaveformViewState {
    float zoom = 1.0f;
    float scroll = 0.0f; // 0..1 normalized start offset
    bool showComparison = false;
    bool hasSelection = false;
    double selStartSec = 0.0;
    double selEndSec = 0.0;
    bool draggingSelection = false;
    double dragAnchorSec = 0.0;
    int draggingEnvNode = -1; // -1=none, 0=Attack, 1=Decay/Sustain, 2=Release
};

class WaveformRenderer {
public:
    static void computeMagnitudeSpectrum(
        const float* monoSamples,
        size_t sampleCount,
        double sampleRate,
        std::vector<float>& outDbBins,
        float& outDominantFreqHz
    );

    static AudioMetrics analyzeStereoBuffer(const std::vector<float>& stereoInterleaved, double sampleRate);

    // Draws interactive waveform display with zoom, scroll, selection, peaks, playback cursor, before/after comparison
    // Returns true if user clicked to seek/preview (writes seekTimeSec)
    static bool drawWaveformPanel(
        const std::vector<float>& currentStereo,
        const std::vector<float>& beforeStereo,
        double sampleRate,
        double durationSec,
        double playbackPosSec,
        bool isPlaying,
        WaveformViewState& view,
        double& outSeekTimeSec
    );

    // Draws FFT frequency spectrum + live peak/RMS stereo meters + live oscilloscope trace
    static void drawSpectrumAndMeters(
        const std::vector<float>& spectrumDb,
        const AudioMetrics& metrics,
        float livePeakL,
        float livePeakR,
        float liveRmsL,
        float liveRmsR,
        const float* liveScope,
        size_t scopeCount,
        bool isPlaying
    );

    // Draws interactive draggable ADSR envelope graph; returns true if user modified ADSR parameters
    static bool drawEnvelopeEditor(SynthParams& params, WaveformViewState& view, bool& outFinishedDrag);

    // Draws click-and-drag 64-sample custom wavetable editor; returns true on edit
    static bool drawCustomWaveEditor(SynthParams& params);
};

} // namespace pw