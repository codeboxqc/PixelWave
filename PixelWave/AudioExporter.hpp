
#pragma once

#include "SynthParams.hpp"
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace pw {

struct ExportResult {
    bool success = false;
    std::string outputPath;
    std::string errorMessage;
    size_t fileSizeBytes = 0;
    double verifiedDurationSec = 0.0;
    float verifiedPeak = 0.0f;
    int verifiedSampleRate = 0;
    int verifiedChannels = 0;
};

class AudioExporter {
public:
    AudioExporter() = default;
    ~AudioExporter();

    static std::string mp3BackendName();

    static ExportResult exportAudioSync(
        const SynthParams& params,
        const ExportSettings& settings,
        std::atomic<float>* progressOut = nullptr
    );

    static bool verifyExportedFile(const std::string& path, ExportResult& result);

    static bool writeWavFile(
        const std::string& path,
        const std::vector<float>& interleaved,
        int sampleRate,
        int channels,
        WavBitDepth bitDepth,
        std::string& errOut
    );

    static bool writeMp3File(
        const std::string& path,
        const std::vector<float>& interleaved,
        int sampleRate,
        int channels,
        int bitrateKbps,
        std::atomic<float>* progressOut,
        std::string& errOut
    );

    // Non-blocking background export so UI stays responsive with live progress bar
    bool startExportAsync(const SynthParams& params, const ExportSettings& settings);
    bool isExporting() const { return exporting_.load(std::memory_order_acquire); }
    float progress() const { return progress_.load(std::memory_order_relaxed); }
    bool hasFinishedResult() const { return resultReady_.load(std::memory_order_acquire); }
    ExportResult consumeResult();

private:

    std::thread worker_;
    std::atomic<bool> exporting_{false};
    std::atomic<bool> resultReady_{false};
    std::atomic<float> progress_{0.0f};
    mutable std::mutex resultMutex_;
    ExportResult lastResult_{};
};

} // namespace pw