
#include "AudioExporter.hpp"
#include "AudioEngine.hpp"

#include "miniaudio.h"

#if defined(PIXELWAVE_USE_LAME)
#include <lame/lame.h>
#elif defined(PIXELWAVE_USE_SHINE)
extern "C" {
#include "layer3.h"
}
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace pw {

namespace {

void writeLe16(std::ostream& os, uint16_t v) {
    const uint8_t b[2] = {static_cast<uint8_t>(v & 0xFFu), static_cast<uint8_t>((v >> 8) & 0xFFu)};
    os.write(reinterpret_cast<const char*>(b), 2);
}

void writeLe32(std::ostream& os, uint32_t v) {
    const uint8_t b[4] = {
        static_cast<uint8_t>(v & 0xFFu),
        static_cast<uint8_t>((v >> 8) & 0xFFu),
        static_cast<uint8_t>((v >> 16) & 0xFFu),
        static_cast<uint8_t>((v >> 24) & 0xFFu)
    };
    os.write(reinterpret_cast<const char*>(b), 4);
}

// High-quality 2:1 windowed-sinc decimation for 96 kHz -> 48 kHz MPEG-1 Layer III compliance
std::vector<float> downsample2x(const std::vector<float>& in, int channels) {
    const size_t inFrames = in.size() / static_cast<size_t>(channels);
    const size_t outFrames = std::max<size_t>(1, inFrames / 2);
    std::vector<float> out(outFrames * static_cast<size_t>(channels), 0.0f);

    // 15-tap Hann-windowed half-band sinc kernel (cutoff = 0.45 * Nyquist)
    constexpr int kHalf = 7;
    std::array<double, 2 * kHalf + 1> kernel{};
    double sum = 0.0;
    for (int i = -kHalf; i <= kHalf; ++i) {
        const double w = 0.5 * (1.0 + std::cos(kPi * static_cast<double>(i) / static_cast<double>(kHalf + 1)));
        const double x = 0.45 * static_cast<double>(i);
        const double sinc = (i == 0) ? 1.0 : (std::sin(kPi * x) / (kPi * x));
        kernel[static_cast<size_t>(i + kHalf)] = w * sinc;
        sum += w * sinc;
    }
    for (double& k : kernel) k /= sum;

    for (size_t f = 0; f < outFrames; ++f) {
        const int center = static_cast<int>(f * 2);
        for (int c = 0; c < channels; ++c) {
            double acc = 0.0;
            for (int k = -kHalf; k <= kHalf; ++k) {
                const int idx = std::clamp(center + k, 0, static_cast<int>(inFrames) - 1);
                acc += static_cast<double>(in[static_cast<size_t>(idx) * channels + c]) * kernel[static_cast<size_t>(k + kHalf)];
            }
            out[f * channels + c] = static_cast<float>(std::clamp(acc, -0.999, 0.999));
        }
    }
    return out;
}

std::string buildOutputPath(const ExportSettings& settings) {
    std::filesystem::path dir = settings.outputDir.empty() ? std::filesystem::path(".") : std::filesystem::path(settings.outputDir);
    std::string base = settings.filename.empty() ? "pixelwave_sfx" : settings.filename;
    const std::string ext = (settings.format == ExportFormat::MP3) ? ".mp3" : ".wav";

    // Ensure proper extension without doubling
    std::filesystem::path p = dir / base;
    std::string curExt = p.extension().string();
    std::transform(curExt.begin(), curExt.end(), curExt.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (curExt != ext) {
        p += ext;
    }
    return p.string();
}

} // namespace

AudioExporter::~AudioExporter() {
    if (worker_.joinable()) {
        worker_.join();
    }
}

std::string AudioExporter::mp3BackendName() {
#if defined(PIXELWAVE_USE_LAME)
    return "LAME (libmp3lame)";
#elif defined(PIXELWAVE_USE_SHINE)
    return "Shine (MPEG-1 Layer III)";
#else
    return "Unavailable";
#endif
}

bool AudioExporter::writeWavFile(
    const std::string& path,
    const std::vector<float>& interleaved,
    int sampleRate,
    int channels,
    WavBitDepth bitDepth,
    std::string& errOut
) {
    const size_t totalSamples = interleaved.size();
    const size_t numFrames = totalSamples / static_cast<size_t>(channels);
    const uint16_t bitsPerSample = static_cast<uint16_t>(bitDepth);
    const uint16_t bytesPerSample = bitsPerSample / 8u;
    const uint16_t audioFormat = (bitDepth == WavBitDepth::Float32) ? 3u : 1u; // 1=PCM, 3=IEEE Float
    const uint16_t blockAlign = static_cast<uint16_t>(channels) * bytesPerSample;
    const uint32_t byteRate = static_cast<uint32_t>(sampleRate) * blockAlign;
    const uint64_t dataBytes64 = static_cast<uint64_t>(numFrames) * blockAlign;

    if (dataBytes64 > 0xEFFFFFFFull) {
        errOut = "Export exceeds 4 GB standard RIFF WAV limit.";
        return false;
    }

    const uint32_t dataBytes = static_cast<uint32_t>(dataBytes64);
    const bool writeFactChunk = (bitDepth == WavBitDepth::Float32);
    const uint32_t fmtChunkSize = writeFactChunk ? 18u : 16u;
    const uint32_t riffChunkSize = 4u + (8u + fmtChunkSize) + (writeFactChunk ? 12u : 0u) + (8u + dataBytes);

    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        errOut = "Cannot open output WAV file for writing: " + path;
        return false;
    }

    // RIFF header
    ofs.write("RIFF", 4);
    writeLe32(ofs, riffChunkSize);
    ofs.write("WAVE", 4);

    // fmt chunk
    ofs.write("fmt ", 4);
    writeLe32(ofs, fmtChunkSize);
    writeLe16(ofs, audioFormat);
    writeLe16(ofs, static_cast<uint16_t>(channels));
    writeLe32(ofs, static_cast<uint32_t>(sampleRate));
    writeLe32(ofs, byteRate);
    writeLe16(ofs, blockAlign);
    writeLe16(ofs, bitsPerSample);
    if (writeFactChunk) {
        writeLe16(ofs, 0u); // cbSize = 0
        // fact chunk (required by WAVE spec for non-PCM IEEE float)
        ofs.write("fact", 4);
        writeLe32(ofs, 4u);
        writeLe32(ofs, static_cast<uint32_t>(numFrames));
    }

    // data chunk
    ofs.write("data", 4);
    writeLe32(ofs, dataBytes);

    if (bitDepth == WavBitDepth::PCM16) {
        std::vector<int16_t> buf(totalSamples);
        for (size_t i = 0; i < totalSamples; ++i) {
            const float x = std::clamp(interleaved[i], -1.0f, 1.0f);
            const long v = std::lround(static_cast<double>(x) * 32767.0);
            buf[i] = static_cast<int16_t>(std::clamp<long>(v, -32768L, 32767L));
        }
        ofs.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size() * sizeof(int16_t)));
    } else if (bitDepth == WavBitDepth::PCM24) {
        std::vector<uint8_t> buf(totalSamples * 3);
        for (size_t i = 0; i < totalSamples; ++i) {
            const float x = std::clamp(interleaved[i], -1.0f, 1.0f);
            const int32_t v = std::clamp<int32_t>(static_cast<int32_t>(std::llround(static_cast<double>(x) * 8388607.0)), -8388608, 8388607);
            buf[i * 3 + 0] = static_cast<uint8_t>(v & 0xFF);
            buf[i * 3 + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
            buf[i * 3 + 2] = static_cast<uint8_t>((v >> 16) & 0xFF);
        }
        ofs.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    } else {
        std::vector<float> buf(totalSamples);
        for (size_t i = 0; i < totalSamples; ++i) {
            buf[i] = std::clamp(interleaved[i], -1.0f, 1.0f);
        }
        ofs.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size() * sizeof(float)));
    }

    ofs.flush();
    if (!ofs.good()) {
        errOut = "I/O error occurred while writing WAV samples.";
        return false;
    }
    return true;
}

bool AudioExporter::writeMp3File(
    const std::string& path,
    const std::vector<float>& interleavedIn,
    int sampleRate,
    int channels,
    int bitrateKbps,
    std::atomic<float>* progressOut,
    std::string& errOut
) {
    // MPEG-1 Layer III supports 32000, 44100, and 48000 Hz. Automatically decimate 96 kHz -> 48 kHz cleanly.
    const std::vector<float>* srcPtr = &interleavedIn;
    std::vector<float> resampled;
    int encRate = sampleRate;
    if (sampleRate == 96000) {
        resampled = downsample2x(interleavedIn, channels);
        srcPtr = &resampled;
        encRate = 48000;
    } else if (sampleRate != 44100 && sampleRate != 48000) {
        encRate = 48000;
    }

    const int validBitrate = (bitrateKbps == 128 || bitrateKbps == 192 || bitrateKbps == 256 || bitrateKbps == 320)
        ? bitrateKbps : 192;

    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        errOut = "Cannot open output MP3 file for writing: " + path;
        return false;
    }

    const size_t totalFrames = srcPtr->size() / static_cast<size_t>(channels);

#if defined(PIXELWAVE_USE_LAME)
    lame_t lame = lame_init();
    if (!lame) {
        errOut = "Failed to initialize LAME MP3 encoder.";
        return false;
    }
    lame_set_in_samplerate(lame, encRate);
    lame_set_out_samplerate(lame, encRate);
    lame_set_num_channels(lame, channels);
    lame_set_mode(lame, (channels == 1) ? MONO : JOINT_STEREO);
    lame_set_brate(lame, validBitrate);
    lame_set_quality(lame, 2); // High quality
    lame_set_VBR(lame, vbr_off);

    if (lame_init_params(lame) < 0) {
        lame_close(lame);
        errOut = "LAME rejected MP3 encoding parameters.";
        return false;
    }

    constexpr size_t kBlock = 4096;
    std::vector<int16_t> pcmL(kBlock), pcmR(kBlock);
    std::vector<unsigned char> mp3Buf(kBlock * 2 + 7200);

    size_t done = 0;
    while (done < totalFrames) {
        const size_t n = std::min(kBlock, totalFrames - done);
        for (size_t i = 0; i < n; ++i) {
            if (channels == 1) {
                const float s = std::clamp((*srcPtr)[done + i], -1.0f, 1.0f);
                pcmL[i] = static_cast<int16_t>(std::lround(s * 32767.0f));
            } else {
                const float l = std::clamp((*srcPtr)[(done + i) * 2], -1.0f, 1.0f);
                const float r = std::clamp((*srcPtr)[(done + i) * 2 + 1], -1.0f, 1.0f);
                pcmL[i] = static_cast<int16_t>(std::lround(l * 32767.0f));
                pcmR[i] = static_cast<int16_t>(std::lround(r * 32767.0f));
            }
        }
        const int written = lame_encode_buffer(
            lame,
            pcmL.data(),
            (channels == 1) ? pcmL.data() : pcmR.data(),
            static_cast<int>(n),
            mp3Buf.data(),
            static_cast<int>(mp3Buf.size())
        );
        if (written < 0) {
            lame_close(lame);
            errOut = "LAME encoding error code: " + std::to_string(written);
            return false;
        }
        if (written > 0) {
            ofs.write(reinterpret_cast<const char*>(mp3Buf.data()), written);
        }
        done += n;
        if (progressOut) {
            progressOut->store(0.55f + 0.40f * (static_cast<float>(done) / static_cast<float>(totalFrames)), std::memory_order_relaxed);
        }
    }

    const int flushBytes = lame_encode_flush(lame, mp3Buf.data(), static_cast<int>(mp3Buf.size()));
    if (flushBytes > 0) {
        ofs.write(reinterpret_cast<const char*>(mp3Buf.data()), flushBytes);
    }
    lame_close(lame);
    ofs.flush();
    return ofs.good();

#elif defined(PIXELWAVE_USE_SHINE)
    shine_config_t config;
    shine_set_config_mpeg_defaults(&config.mpeg);
    config.wave.channels = (channels == 1) ? PCM_MONO : PCM_STEREO;
    config.wave.samplerate = encRate;
    config.mpeg.mode = (channels == 1) ? MONO : STEREO;
    config.mpeg.bitr = validBitrate;

    if (shine_check_config(config.wave.samplerate, config.mpeg.bitr) < 0) {
        errOut = "Unsupported MP3 sample rate / bitrate combination for Shine encoder.";
        return false;
    }

    shine_t s = shine_initialise(&config);
    if (!s) {
        errOut = "Failed to initialize Shine MP3 encoder.";
        return false;
    }

    const int samplesPerPass = shine_samples_per_pass(s);
    std::vector<int16_t> chunk(static_cast<size_t>(samplesPerPass) * static_cast<size_t>(channels), 0);

    size_t done = 0;
    while (done < totalFrames) {
        const size_t n = std::min<size_t>(static_cast<size_t>(samplesPerPass), totalFrames - done);
        std::fill(chunk.begin(), chunk.end(), int16_t{0});
        for (size_t i = 0; i < n; ++i) {
            for (int c = 0; c < channels; ++c) {
                const float x = std::clamp((*srcPtr)[(done + i) * static_cast<size_t>(channels) + static_cast<size_t>(c)], -1.0f, 1.0f);
                chunk[i * static_cast<size_t>(channels) + static_cast<size_t>(c)] =
                    static_cast<int16_t>(std::lround(x * 32767.0f));
            }
        }
        int written = 0;
        unsigned char* data = shine_encode_buffer_interleaved(s, chunk.data(), &written);
        if (written > 0 && data) {
            ofs.write(reinterpret_cast<const char*>(data), written);
        }
        done += n;
        if (progressOut) {
            progressOut->store(0.55f + 0.40f * (static_cast<float>(done) / static_cast<float>(totalFrames)), std::memory_order_relaxed);
        }
    }

    int flushed = 0;
    unsigned char* tail = shine_flush(s, &flushed);
    if (flushed > 0 && tail) {
        ofs.write(reinterpret_cast<const char*>(tail), flushed);
    }
    shine_close(s);
    ofs.flush();
    return ofs.good();

#else
    (void)progressOut;
    errOut = "No MP3 encoder backend compiled into this binary.";
    return false;
#endif
}

bool AudioExporter::verifyExportedFile(const std::string& path, ExportResult& result) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        result.errorMessage = "Verification failed: output file does not exist.";
        return false;
    }
    result.fileSizeBytes = static_cast<size_t>(std::filesystem::file_size(path, ec));
    if (ec || result.fileSizeBytes < 44) {
        result.errorMessage = "Verification failed: exported file is empty or truncated.";
        return false;
    }

    // Decode file back using miniaudio's native WAV & MP3 decoder to prove playability
    ma_decoder_config decCfg = ma_decoder_config_init(ma_format_f32, 0, 0);
    ma_decoder decoder{};
    ma_result mr = ma_decoder_init_file(path.c_str(), &decCfg, &decoder);
    if (mr != MA_SUCCESS) {
        result.errorMessage = std::string("Verification decode failed: ") + ma_result_description(mr);
        return false;
    }

    result.verifiedSampleRate = static_cast<int>(decoder.outputSampleRate);
    result.verifiedChannels = static_cast<int>(decoder.outputChannels);

    constexpr ma_uint64 kChunkFrames = 2048;
    std::vector<float> pcm(kChunkFrames * std::max<ma_uint32>(1, decoder.outputChannels));
    ma_uint64 totalDecodedFrames = 0;
    float peak = 0.0f;

    while (true) {
        ma_uint64 framesRead = 0;
        ma_result rr = ma_decoder_read_pcm_frames(&decoder, pcm.data(), kChunkFrames, &framesRead);
        if (framesRead > 0) {
            totalDecodedFrames += framesRead;
            const size_t n = static_cast<size_t>(framesRead * decoder.outputChannels);
            for (size_t i = 0; i < n; ++i) {
                if (!std::isfinite(pcm[i])) {
                    ma_decoder_uninit(&decoder);
                    result.errorMessage = "Verification failed: non-finite sample decoded.";
                    return false;
                }
                peak = std::max(peak, std::abs(pcm[i]));
            }
        }
        if (rr != MA_SUCCESS || framesRead < kChunkFrames) break;
    }

    ma_decoder_uninit(&decoder);

    if (totalDecodedFrames == 0 || result.verifiedSampleRate <= 0) {
        result.errorMessage = "Verification failed: decoded 0 playable audio frames.";
        return false;
    }

    result.verifiedDurationSec = static_cast<double>(totalDecodedFrames) / static_cast<double>(result.verifiedSampleRate);
    result.verifiedPeak = peak;
    return true;
}

ExportResult AudioExporter::exportAudioSync(
    const SynthParams& params,
    const ExportSettings& settings,
    std::atomic<float>* progressOut
) {
    ExportResult res;
    res.outputPath = buildOutputPath(settings);

    if (progressOut) progressOut->store(0.02f, std::memory_order_relaxed);

    try {
        const std::filesystem::path outPath(res.outputPath);
        if (outPath.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(outPath.parent_path(), ec);
            if (ec) {
                res.errorMessage = "Cannot create output directory: " + outPath.parent_path().string();
                return res;
            }
        }

        const int sr = (settings.sampleRate == 44100 || settings.sampleRate == 48000 || settings.sampleRate == 96000)
            ? settings.sampleRate : 48000;
        const int ch = (settings.channels == 1) ? 1 : 2;

        std::vector<float> audio;
        SynthVoice::renderOffline(params, static_cast<double>(sr), ch, audio, [&](float p) {
            if (progressOut) progressOut->store(0.05f + 0.50f * p, std::memory_order_relaxed);
        });

        bool ok = false;
        if (settings.format == ExportFormat::WAV) {
            ok = writeWavFile(res.outputPath, audio, sr, ch, settings.bitDepth, res.errorMessage);
            if (progressOut) progressOut->store(0.90f, std::memory_order_relaxed);
        } else {
            ok = writeMp3File(res.outputPath, audio, sr, ch, settings.mp3Bitrate, progressOut, res.errorMessage);
        }

        if (!ok) {
            std::error_code ec;
            std::filesystem::remove(res.outputPath, ec); // Never leave corrupt/partial files behind
            return res;
        }

        if (!verifyExportedFile(res.outputPath, res)) {
            return res;
        }

        res.success = true;
        if (progressOut) progressOut->store(1.0f, std::memory_order_relaxed);
        return res;
    } catch (const std::exception& e) {
        res.errorMessage = std::string("Export exception: ") + e.what();
        return res;
    }
}

bool AudioExporter::startExportAsync(const SynthParams& params, const ExportSettings& settings) {
    if (exporting_.load(std::memory_order_acquire)) return false;
    if (worker_.joinable()) worker_.join();

    exporting_.store(true, std::memory_order_release);
    resultReady_.store(false, std::memory_order_release);
    progress_.store(0.0f, std::memory_order_relaxed);

    worker_ = std::thread([this, params, settings]() {
        ExportResult r = exportAudioSync(params, settings, &progress_);
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            lastResult_ = std::move(r);
        }
        resultReady_.store(true, std::memory_order_release);
        exporting_.store(false, std::memory_order_release);
    });
    return true;
}

ExportResult AudioExporter::consumeResult() {
    std::lock_guard<std::mutex> lock(resultMutex_);
    resultReady_.store(false, std::memory_order_relaxed);
    return lastResult_;
}

} // namespace pw