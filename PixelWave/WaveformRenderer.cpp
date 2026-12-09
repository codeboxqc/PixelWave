#include "WaveformRenderer.hpp"
#include "Envelope.hpp"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <random>

namespace pw {

namespace {

// Iterative radix-2 Cooley-Tukey FFT
void fftRadix2(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -kTwoPi / static_cast<double>(len);
        const std::complex<double> wlen(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0, 0.0);
            for (size_t j = 0; j < len / 2; ++j) {
                const auto u = a[i + j];
                const auto v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

float linearToDb(float v) {
    return (v > 1e-5f) ? (20.0f * std::log10(v)) : -96.0f;
}

void drawWaveformTrace(
    ImDrawList* dl,
    const std::vector<float>& stereo,
    double viewStartFrac,
    double visibleFrac,
    ImVec2 p0,
    float canvasW,
    float canvasH,
    ImU32 fillCol,
    ImU32 lineCol
) {
    const size_t totalFrames = stereo.size() / 2;
    if (totalFrames == 0) return;

    const float midY = p0.y + canvasH * 0.5f;
    const float halfH = canvasH * 0.45f;
    const size_t startFrame = static_cast<size_t>(std::clamp(viewStartFrac, 0.0, 1.0) * static_cast<double>(totalFrames));
    const size_t visFrames = std::max<size_t>(1, static_cast<size_t>(std::clamp(visibleFrac, 0.0001, 1.0) * static_cast<double>(totalFrames)));
    const size_t endFrame = std::min(totalFrames, startFrame + visFrames);
    const size_t span = std::max<size_t>(1, endFrame - startFrame);

    const int cols = std::max(1, static_cast<int>(canvasW));
    if (span <= static_cast<size_t>(cols) * 2) {
        // High-zoom direct polyline sample trace
        float prevX = p0.x;
        float prevY = midY;
        for (size_t f = startFrame; f < endFrame; ++f) {
            const float mono = 0.5f * (stereo[f * 2] + stereo[f * 2 + 1]);
            const float x = p0.x + static_cast<float>(f - startFrame) / static_cast<float>(std::max<size_t>(1, span - 1)) * canvasW;
            const float y = midY - std::clamp(mono, -1.0f, 1.0f) * halfH;
            if (f > startFrame) {
                dl->AddLine(ImVec2(prevX, prevY), ImVec2(x, y), lineCol, 1.6f);
            }
            prevX = x;
            prevY = y;
        }
    } else {
        // Min/Max peak envelope bars per pixel column
        for (int px = 0; px < cols; ++px) {
            const size_t f0 = startFrame + (static_cast<size_t>(px) * span) / static_cast<size_t>(cols);
            const size_t f1 = std::min(endFrame, startFrame + (static_cast<size_t>(px + 1) * span) / static_cast<size_t>(cols));
            float mn = 1.0f, mx = -1.0f;
            const size_t step = std::max<size_t>(1, (f1 - f0) / 64);
            for (size_t f = f0; f < std::max(f0 + 1, f1); f += step) {
                const float s = 0.5f * (stereo[f * 2] + stereo[f * 2 + 1]);
                mn = std::min(mn, s);
                mx = std::max(mx, s);
            }
            const float x = p0.x + static_cast<float>(px);
            const float yTop = midY - std::clamp(mx, -1.0f, 1.0f) * halfH;
            const float yBot = midY - std::clamp(mn, -1.0f, 1.0f) * halfH;
            dl->AddLine(ImVec2(x, yTop), ImVec2(x, std::max(yTop + 1.0f, yBot)), fillCol, 1.0f);
            dl->AddRectFilled(ImVec2(x, yTop - 0.5f), ImVec2(x + 1.0f, yTop + 1.0f), lineCol);
            dl->AddRectFilled(ImVec2(x, yBot - 0.5f), ImVec2(x + 1.0f, yBot + 1.0f), lineCol);
        }
    }
}

void drawVuBar(ImDrawList* dl, ImVec2 pos, ImVec2 size, float peakLin, float rmsLin, const char* label) {
    dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), IM_COL32(18, 22, 32, 255), 3.0f);
    const float peakNorm = std::clamp((linearToDb(peakLin) + 60.0f) / 60.0f, 0.0f, 1.0f);
    const float rmsNorm = std::clamp((linearToDb(rmsLin) + 60.0f) / 60.0f, 0.0f, 1.0f);

    if (rmsNorm > 0.005f) {
        dl->AddRectFilled(pos, ImVec2(pos.x + size.x * rmsNorm, pos.y + size.y), IM_COL32(0, 190, 230, 180), 3.0f);
    }
    if (peakNorm > 0.005f) {
        const ImU32 pkCol = (peakLin >= 0.985f) ? IM_COL32(255, 65, 95, 255) : IM_COL32(0, 235, 255, 255);
        const float px = pos.x + size.x * peakNorm;
        dl->AddRectFilled(ImVec2(std::max(pos.x, px - 2.5f), pos.y), ImVec2(px, pos.y + size.y), pkCol, 1.0f);
    }
    dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), IM_COL32(45, 55, 78, 255), 3.0f);
    char txt[48];
    std::snprintf(txt, sizeof(txt), "%s  %.1f dB", label, linearToDb(peakLin));
    dl->AddText(ImVec2(pos.x + 6.0f, pos.y + 1.0f), IM_COL32(230, 240, 255, 230), txt);
}

} // namespace

void WaveformRenderer::computeMagnitudeSpectrum(
    const float* monoSamples,
    size_t sampleCount,
    double sampleRate,
    std::vector<float>& outDbBins,
    float& outDominantFreqHz
) {
    constexpr size_t kFftSize = 2048;
    std::vector<std::complex<double>> buf(kFftSize, {0.0, 0.0});

    if (monoSamples && sampleCount > 0) {
        size_t peakIdx = 0;
        float peakVal = 0.0f;
        for (size_t i = 0; i < sampleCount; ++i) {
            const float a = std::abs(monoSamples[i]);
            if (a > peakVal) {
                peakVal = a;
                peakIdx = i;
            }
        }
        const size_t start = (peakIdx > kFftSize / 2)
            ? std::min(peakIdx - kFftSize / 2, (sampleCount > kFftSize) ? (sampleCount - kFftSize) : 0)
            : 0;
        const size_t count = std::min(kFftSize, sampleCount - start);
        for (size_t i = 0; i < count; ++i) {
            const double hann = 0.5 * (1.0 - std::cos(kTwoPi * static_cast<double>(i) / static_cast<double>(kFftSize - 1)));
            buf[i] = {static_cast<double>(monoSamples[start + i]) * hann, 0.0};
        }
    }

    fftRadix2(buf);

    const size_t half = kFftSize / 2;
    outDbBins.resize(half);
    double maxMag = 0.0;
    size_t maxBin = 0;

    for (size_t k = 0; k < half; ++k) {
        const double mag = std::abs(buf[k]) / (static_cast<double>(kFftSize) * 0.25);
        if (k >= 1 && mag > maxMag) {
            maxMag = mag;
            maxBin = k;
        }
        outDbBins[k] = static_cast<float>(std::clamp(20.0 * std::log10(mag + 1e-6), -96.0, 0.0));
    }

    outDominantFreqHz = static_cast<float>(static_cast<double>(maxBin) * sampleRate / static_cast<double>(kFftSize));
}

AudioMetrics WaveformRenderer::analyzeStereoBuffer(const std::vector<float>& stereo, double sampleRate) {
    AudioMetrics m;
    const size_t frames = stereo.size() / 2;
    if (frames == 0 || sampleRate <= 0.0) return m;

    m.durationSec = static_cast<double>(frames) / sampleRate;

    double sumSq = 0.0;
    double sumVal = 0.0;
    size_t clipped = 0;
    std::vector<float> mono(frames);

    for (size_t i = 0; i < frames; ++i) {
        const float l = stereo[i * 2];
        const float r = stereo[i * 2 + 1];
        const float mid = 0.5f * (l + r);
        mono[i] = mid;
        const float ap = std::max(std::abs(l), std::abs(r));
        if (ap > m.peakLinear) m.peakLinear = ap;
        if (ap >= 0.999f) ++clipped;
        sumSq += 0.5 * (static_cast<double>(l) * l + static_cast<double>(r) * r);
        sumVal += static_cast<double>(mid);
    }

    m.rmsLinear = static_cast<float>(std::sqrt(sumSq / static_cast<double>(frames)));
    m.peakDb = linearToDb(m.peakLinear);
    m.rmsDb = linearToDb(m.rmsLinear);
    m.dcOffset = static_cast<float>(sumVal / static_cast<double>(frames));
    m.clippingPct = 100.0f * static_cast<float>(clipped) / static_cast<float>(frames);

    std::vector<float> bins;
    computeMagnitudeSpectrum(mono.data(), mono.size(), sampleRate, bins, m.dominantFreqHz);
    return m;
}

bool WaveformRenderer::drawWaveformPanel(
    const std::vector<float>& currentStereo,
    const std::vector<float>& beforeStereo,
    double /*sampleRate*/,
    double durationSec,
    double playbackPosSec,
    bool isPlaying,
    WaveformViewState& view,
    double& outSeekTimeSec
) {
    bool didSeek = false;
    const double safeDur = std::max(0.01, durationSec);

    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "WAVEFORM");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110.0f);
    if (ImGui::SliderFloat("##zoom", &view.zoom, 1.0f, 32.0f, "Zoom %.1fx", ImGuiSliderFlags_Logarithmic)) {
        const float maxScroll = std::max(0.0f, 1.0f - 1.0f / view.zoom);
        view.scroll = std::clamp(view.scroll, 0.0f, maxScroll);
    }
    if (view.zoom > 1.01f) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(100.0f);
        const float maxScroll = std::max(0.0001f, 1.0f - 1.0f / view.zoom);
        ImGui::SliderFloat("##scroll", &view.scroll, 0.0f, maxScroll, "Scroll");
    }
    ImGui::SameLine();
    ImGui::Checkbox("Compare Before/After", &view.showComparison);
    if (view.hasSelection) {
        ImGui::SameLine();
        if (ImGui::SmallButton("Clear Sel")) view.hasSelection = false;
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.25f, 1.0f), "Sel: %.3fs-%.3fs",
                           view.selStartSec, view.selEndSec);
    }

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float canvasW = std::max(200.0f, avail.x);
    const float canvasH = std::clamp(avail.y * 0.42f, 150.0f, 250.0f);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 p1 = ImVec2(p0.x + canvasW, p0.y + canvasH);

    ImGui::InvisibleButton("##WaveformCanvas", ImVec2(canvasW, canvasH),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const bool hovered = ImGui::IsItemHovered();
    const ImGuiIO& io = ImGui::GetIO();

    if (hovered && std::abs(io.MouseWheel) > 0.01f) {
        view.zoom = std::clamp(view.zoom * (io.MouseWheel > 0 ? 1.25f : 0.8f), 1.0f, 32.0f);
        const float maxScroll = std::max(0.0f, 1.0f - 1.0f / view.zoom);
        view.scroll = std::clamp(view.scroll, 0.0f, maxScroll);
    }

    const double visibleFrac = 1.0 / static_cast<double>(std::max(1.0f, view.zoom));
    const double viewStartFrac = std::clamp(static_cast<double>(view.scroll), 0.0, 1.0 - visibleFrac);
    const double viewStartSec = viewStartFrac * safeDur;
    const double viewEndSec = (viewStartFrac + visibleFrac) * safeDur;
    const double viewSpanSec = std::max(1e-6, viewEndSec - viewStartSec);

    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const double relX = std::clamp(static_cast<double>((io.MousePos.x - p0.x) / canvasW), 0.0, 1.0);
        const double clickedSec = viewStartSec + relX * viewSpanSec;
        view.dragAnchorSec = clickedSec;
        view.draggingSelection = true;
        outSeekTimeSec = clickedSec;
        didSeek = true;
    }
    if (view.draggingSelection) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            const double relX = std::clamp(static_cast<double>((io.MousePos.x - p0.x) / canvasW), 0.0, 1.0);
            const double curSec = viewStartSec + relX * viewSpanSec;
            if (std::abs(curSec - view.dragAnchorSec) > viewSpanSec * 0.01) {
                view.hasSelection = true;
                view.selStartSec = std::min(view.dragAnchorSec, curSec);
                view.selEndSec = std::max(view.dragAnchorSec, curSec);
            }
        } else {
            view.draggingSelection = false;
        }
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(p0, p1, true);

    // Background & amplitude grid
    dl->AddRectFilled(p0, p1, IM_COL32(13, 16, 24, 255), 6.0f);
    const float midY = p0.y + canvasH * 0.5f;
    const float halfH = canvasH * 0.45f;
    dl->AddLine(ImVec2(p0.x, midY), ImVec2(p1.x, midY), IM_COL32(55, 70, 98, 200), 1.0f);
    dl->AddLine(ImVec2(p0.x, midY - halfH * 0.5f), ImVec2(p1.x, midY - halfH * 0.5f), IM_COL32(30, 38, 56, 150), 1.0f);
    dl->AddLine(ImVec2(p0.x, midY + halfH * 0.5f), ImVec2(p1.x, midY + halfH * 0.5f), IM_COL32(30, 38, 56, 150), 1.0f);

    // Time axis vertical gridlines + timestamps
    constexpr int kTimeDivs = 6;
    for (int i = 1; i < kTimeDivs; ++i) {
        const float frac = static_cast<float>(i) / static_cast<float>(kTimeDivs);
        const float x = p0.x + frac * canvasW;
        dl->AddLine(ImVec2(x, p0.y), ImVec2(x, p1.y), IM_COL32(28, 36, 52, 170), 1.0f);
        char lbl[24];
        std::snprintf(lbl, sizeof(lbl), "%.2fs", viewStartSec + static_cast<double>(frac) * viewSpanSec);
        dl->AddText(ImVec2(x + 3.0f, p1.y - 16.0f), IM_COL32(130, 150, 180, 190), lbl);
    }

    // Selection highlight region
    if (view.hasSelection) {
        const float sx0 = p0.x + static_cast<float>((view.selStartSec - viewStartSec) / viewSpanSec) * canvasW;
        const float sx1 = p0.x + static_cast<float>((view.selEndSec - viewStartSec) / viewSpanSec) * canvasW;
        dl->AddRectFilled(ImVec2(std::max(p0.x, sx0), p0.y), ImVec2(std::min(p1.x, sx1), p1.y), IM_COL32(255, 190, 60, 42));
        dl->AddLine(ImVec2(sx0, p0.y), ImVec2(sx0, p1.y), IM_COL32(255, 190, 60, 190), 1.2f);
        dl->AddLine(ImVec2(sx1, p0.y), ImVec2(sx1, p1.y), IM_COL32(255, 190, 60, 190), 1.2f);
    }

    // Optional Before snapshot ghost waveform (magenta)
    if (view.showComparison && !beforeStereo.empty()) {
        drawWaveformTrace(dl, beforeStereo, viewStartFrac, visibleFrac, p0, canvasW, canvasH,
                          IM_COL32(255, 61, 142, 75), IM_COL32(255, 61, 142, 185));
    }

    // Active waveform trace (neon cyan)
    drawWaveformTrace(dl, currentStereo, viewStartFrac, visibleFrac, p0, canvasW, canvasH,
                      IM_COL32(0, 210, 255, 120), IM_COL32(0, 238, 255, 255));

    // Playback cursor line
    if (playbackPosSec >= viewStartSec && playbackPosSec <= viewEndSec) {
        const float px = p0.x + static_cast<float>((playbackPosSec - viewStartSec) / viewSpanSec) * canvasW;
        const ImU32 curCol = isPlaying ? IM_COL32(255, 80, 155, 255) : IM_COL32(255, 220, 90, 190);
        dl->AddLine(ImVec2(px, p0.y), ImVec2(px, p1.y), curCol, 2.0f);
    }

    // Corner labels
    dl->AddText(ImVec2(p0.x + 6.0f, p0.y + 4.0f), IM_COL32(140, 165, 200, 200), "+1.0");
    dl->AddText(ImVec2(p0.x + 6.0f, p1.y - 16.0f), IM_COL32(140, 165, 200, 200), "-1.0");
    if (view.showComparison) {
        dl->AddText(ImVec2(p1.x - 165.0f, p0.y + 4.0f), IM_COL32(255, 95, 165, 220), "Pink: Before | Cyan: After");
    }

    dl->AddRect(p0, p1, IM_COL32(45, 58, 84, 255), 6.0f);
    dl->PopClipRect();
    return didSeek;
}

void WaveformRenderer::drawSpectrumAndMeters(
    const std::vector<float>& spectrumDb,
    const AudioMetrics& metrics,
    float livePeakL,
    float livePeakR,
    float liveRmsL,
    float liveRmsR,
    const float* liveScope,
    size_t scopeCount,
    bool isPlaying
) {
    const float availW = std::max(200.0f, ImGui::GetContentRegionAvail().x);
    const float specW = availW * 0.66f;
    const float meterW = std::max(100.0f, availW - specW - 10.0f);
    const float panelH = 108.0f;

    // Left: Frequency Spectrum + Live Oscilloscope overlay when playing
    const ImVec2 sp0 = ImGui::GetCursorScreenPos();
    const ImVec2 sp1 = ImVec2(sp0.x + specW, sp0.y + panelH);
    ImGui::Dummy(ImVec2(specW, panelH));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(sp0, sp1, true);
    dl->AddRectFilled(sp0, sp1, IM_COL32(13, 16, 24, 255), 6.0f);

    if (!spectrumDb.empty()) {
        constexpr int kBars = 64;
        const float barW = specW / static_cast<float>(kBars);
        const size_t nBins = spectrumDb.size();
        for (int b = 0; b < kBars; ++b) {
            // Log-frequency bin mapping across FFT spectrum
            const double t0 = static_cast<double>(b) / static_cast<double>(kBars);
            const double t1 = static_cast<double>(b + 1) / static_cast<double>(kBars);
            const size_t bin0 = std::clamp<size_t>(static_cast<size_t>(std::pow(static_cast<double>(nBins), t0)), 1, nBins - 1);
            const size_t bin1 = std::clamp<size_t>(static_cast<size_t>(std::pow(static_cast<double>(nBins), t1)), bin0, nBins - 1);
            float maxDb = -96.0f;
            for (size_t k = bin0; k <= bin1; ++k) maxDb = std::max(maxDb, spectrumDb[k]);
            const float norm = std::clamp((maxDb + 78.0f) / 78.0f, 0.0f, 1.0f);
            const float bh = norm * (panelH - 22.0f);
            const float x0 = sp0.x + static_cast<float>(b) * barW + 1.0f;
            const float x1 = x0 + std::max(1.5f, barW - 2.0f);
            const ImU32 col = IM_COL32(
                static_cast<int>(0 + 245 * norm),
                static_cast<int>(210 - 135 * norm),
                static_cast<int>(255 - 80 * norm),
                215
            );
            dl->AddRectFilled(ImVec2(x0, sp1.y - 4.0f - bh), ImVec2(x1, sp1.y - 4.0f), col, 1.5f);
        }
    }

    // Live audio scope trace overlaid during playback
    if (isPlaying && liveScope && scopeCount > 4) {
        const float midY = sp0.y + panelH * 0.5f;
        const float ampH = panelH * 0.35f;
        const size_t show = std::min<size_t>(scopeCount, 256);
        for (size_t i = 1; i < show; ++i) {
            const float x0 = sp0.x + static_cast<float>(i - 1) / static_cast<float>(show - 1) * specW;
            const float x1 = sp0.x + static_cast<float>(i) / static_cast<float>(show - 1) * specW;
            const float y0 = midY - std::clamp(liveScope[i - 1], -1.0f, 1.0f) * ampH;
            const float y1 = midY - std::clamp(liveScope[i], -1.0f, 1.0f) * ampH;
            dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(255, 255, 255, 165), 1.2f);
        }
    }

    char specHdr[96];
    std::snprintf(specHdr, sizeof(specHdr), "SPECTRUM (20Hz-20kHz)  Peak Freq: %.0f Hz", metrics.dominantFreqHz);
    dl->AddText(ImVec2(sp0.x + 6.0f, sp0.y + 4.0f), IM_COL32(150, 225, 255, 220), specHdr);
    dl->AddRect(sp0, sp1, IM_COL32(45, 58, 84, 255), 6.0f);
    dl->PopClipRect();

    // Right: Amplitude Meters & Objective DSP Readouts
    ImGui::SameLine(0.0f, 10.0f);
    ImGui::BeginGroup();
    const ImVec2 mp0 = ImGui::GetCursorScreenPos();
    const float showPkL = isPlaying ? livePeakL : metrics.peakLinear;
    const float showPkR = isPlaying ? livePeakR : metrics.peakLinear;
    const float showRmsL = isPlaying ? liveRmsL : metrics.rmsLinear;
    const float showRmsR = isPlaying ? liveRmsR : metrics.rmsLinear;
    drawVuBar(dl, mp0, ImVec2(meterW, 18.0f), showPkL, showRmsL, "L");
    drawVuBar(dl, ImVec2(mp0.x, mp0.y + 22.0f), ImVec2(meterW, 18.0f), showPkR, showRmsR, "R");
    ImGui::Dummy(ImVec2(meterW, 44.0f));

    ImGui::TextColored(ImVec4(0.75f, 0.85f, 0.96f, 1.0f), "Peak: %.1f dB | RMS: %.1f dB", metrics.peakDb, metrics.rmsDb);
    ImGui::TextColored(ImVec4(0.65f, 0.75f, 0.88f, 1.0f), "DC: %+.4f | Clip: %.2f%%", metrics.dcOffset, metrics.clippingPct);
    ImGui::TextColored(ImVec4(0.55f, 0.85f, 0.75f, 1.0f), "Duration: %.3f s", metrics.durationSec);
    ImGui::EndGroup();
}

bool WaveformRenderer::drawEnvelopeEditor(SynthParams& params, WaveformViewState& view, bool& outFinishedDrag) {
    bool changed = false;
    outFinishedDrag = false;

    const double durSec = static_cast<double>(params.get(ParamId::SoundDuration));
    const EffectiveEnvelope eff = Envelope::computeEffective(
        params.get(ParamId::Attack),
        params.get(ParamId::Decay),
        params.get(ParamId::Sustain),
        params.get(ParamId::Release),
        durSec
    );

    ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "ADSR ENVELOPE & DURATION");
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(0.70f, 0.78f, 0.90f, 1.0f), "(Drag points to shape)");
    if (eff.wasScaledToFit) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.20f, 1.0f), "[Scaled proportionally to %.2fs duration]", durSec);
    }

    const float canvasW = std::max(200.0f, ImGui::GetContentRegionAvail().x);
    const float canvasH = 105.0f;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 p1 = ImVec2(p0.x + canvasW, p0.y + canvasH);
    const float padX = 12.0f;
    const float padY = 12.0f;
    const float innerW = std::max(20.0f, canvasW - 2.0f * padX);
    const float innerH = std::max(20.0f, canvasH - 2.0f * padY);

    auto timeToX = [&](double t) -> float {
        return p0.x + padX + static_cast<float>(std::clamp(t / std::max(0.01, eff.totalDurationSec), 0.0, 1.0)) * innerW;
    };
    auto lvlToY = [&](double lvl) -> float {
        return p0.y + padY + static_cast<float>(1.0 - std::clamp(lvl, 0.0, 1.0)) * innerH;
    };

    const ImVec2 ptStart(timeToX(0.0), lvlToY(0.0));
    const ImVec2 ptAtk(timeToX(eff.attackSec), lvlToY(1.0));
    const ImVec2 ptDec(timeToX(eff.attackSec + eff.decaySec), lvlToY(eff.sustainLevel));
    const ImVec2 ptRel(timeToX(eff.attackSec + eff.decaySec + eff.sustainSec), lvlToY(eff.sustainLevel));
    const ImVec2 ptEnd(timeToX(eff.totalDurationSec), lvlToY(0.0));

    ImGui::InvisibleButton("##EnvCanvas", ImVec2(canvasW, canvasH));
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 mp = ImGui::GetIO().MousePos;

    auto distSq = [](ImVec2 a, ImVec2 b) {
        const float dx = a.x - b.x, dy = a.y - b.y;
        return dx * dx + dy * dy;
    };

    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const float r2 = 14.0f * 14.0f;
        if (distSq(mp, ptAtk) <= r2) view.draggingEnvNode = 0;
        else if (distSq(mp, ptDec) <= r2) view.draggingEnvNode = 1;
        else if (distSq(mp, ptRel) <= r2) view.draggingEnvNode = 2;
    }

    if (view.draggingEnvNode >= 0) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            const double tMouse = std::clamp(static_cast<double>((mp.x - (p0.x + padX)) / innerW), 0.0, 1.0) * durSec;
            const double lMouse = std::clamp(1.0 - static_cast<double>((mp.y - (p0.y + padY)) / innerH), 0.0, 1.0);
            if (view.draggingEnvNode == 0) {
                params.set(ParamId::Attack, static_cast<float>(tMouse * 1000.0));
                changed = true;
            } else if (view.draggingEnvNode == 1) {
                const double atkSec = params.get(ParamId::Attack) * 0.001;
                params.set(ParamId::Decay, static_cast<float>(std::max(0.0, tMouse - atkSec) * 1000.0));
                params.set(ParamId::Sustain, static_cast<float>(lMouse * 100.0));
                changed = true;
            } else if (view.draggingEnvNode == 2) {
                params.set(ParamId::Release, static_cast<float>(std::max(0.0, durSec - tMouse) * 1000.0));
                params.set(ParamId::Sustain, static_cast<float>(lMouse * 100.0));
                changed = true;
            }
        } else {
            view.draggingEnvNode = -1;
            outFinishedDrag = true;
        }
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(p0, p1, true);
    dl->AddRectFilled(p0, p1, IM_COL32(13, 16, 24, 255), 6.0f);

    // Fill area under envelope
    const ImU32 fillCol = IM_COL32(0, 229, 255, 36);
    dl->AddQuadFilled(ptStart, ptAtk, ImVec2(ptAtk.x, ptEnd.y), ptStart, fillCol);
    dl->AddQuadFilled(ptAtk, ptDec, ImVec2(ptDec.x, ptEnd.y), ImVec2(ptAtk.x, ptEnd.y), fillCol);
    dl->AddQuadFilled(ptDec, ptRel, ImVec2(ptRel.x, ptEnd.y), ImVec2(ptDec.x, ptEnd.y), fillCol);
    dl->AddTriangleFilled(ptRel, ptEnd, ImVec2(ptRel.x, ptEnd.y), fillCol);

    // Envelope outline
    const ImU32 lineCol = IM_COL32(0, 232, 255, 255);
    dl->AddLine(ptStart, ptAtk, lineCol, 2.2f);
    dl->AddLine(ptAtk, ptDec, lineCol, 2.2f);
    dl->AddLine(ptDec, ptRel, lineCol, 2.2f);
    dl->AddLine(ptRel, ptEnd, lineCol, 2.2f);

    // Draggable control nodes
    auto drawNode = [&](ImVec2 pt, int idx, const char* tag) {
        const bool active = (view.draggingEnvNode == idx);
        dl->AddCircleFilled(pt, active ? 6.5f : 5.0f, active ? IM_COL32(255, 61, 142, 255) : IM_COL32(0, 235, 255, 255));
        dl->AddCircle(pt, active ? 7.5f : 6.0f, IM_COL32(255, 255, 255, 220), 16, 1.5f);
        dl->AddText(ImVec2(pt.x + 6.0f, std::max(p0.y + 2.0f, pt.y - 14.0f)), IM_COL32(215, 230, 250, 220), tag);
    };
    drawNode(ptAtk, 0, "A");
    drawNode(ptDec, 1, "D/S");
    drawNode(ptRel, 2, "R");

    dl->AddRect(p0, p1, IM_COL32(45, 58, 84, 255), 6.0f);
    dl->PopClipRect();

    // Exact numeric A / D / S / R quick inputs underneath the graph
    ImGui::PushItemWidth(std::max(55.0f, (canvasW - 140.0f) * 0.25f));
    float atk = params.get(ParamId::Attack);
    float dec = params.get(ParamId::Decay);
    float sus = params.get(ParamId::Sustain);
    float rel = params.get(ParamId::Release);
    if (ImGui::DragFloat("A(ms)", &atk, 1.0f, 0.0f, 10000.0f, "%.1f")) { params.set(ParamId::Attack, atk); changed = true; }
    if (ImGui::IsItemDeactivatedAfterEdit()) outFinishedDrag = true;
    ImGui::SameLine();
    if (ImGui::DragFloat("D(ms)", &dec, 1.0f, 0.0f, 20000.0f, "%.1f")) { params.set(ParamId::Decay, dec); changed = true; }
    if (ImGui::IsItemDeactivatedAfterEdit()) outFinishedDrag = true;
    ImGui::SameLine();
    if (ImGui::DragFloat("S(%)", &sus, 0.5f, 0.0f, 100.0f, "%.0f")) { params.set(ParamId::Sustain, sus); changed = true; }
    if (ImGui::IsItemDeactivatedAfterEdit()) outFinishedDrag = true;
    ImGui::SameLine();
    if (ImGui::DragFloat("R(ms)", &rel, 1.0f, 0.0f, 20000.0f, "%.1f")) { params.set(ParamId::Release, rel); changed = true; }
    if (ImGui::IsItemDeactivatedAfterEdit()) outFinishedDrag = true;
    ImGui::PopItemWidth();

    return changed;
}

bool WaveformRenderer::drawCustomWaveEditor(SynthParams& params) {
    bool changed = false;
    ImGui::TextColored(ImVec4(1.0f, 0.42f, 0.72f, 1.0f), "Custom Wavetable (Click & Drag)");

    if (ImGui::SmallButton("Sine")) {
        for (int i = 0; i < kCustomWaveSize; ++i)
            params.customWave[static_cast<size_t>(i)] = static_cast<float>(std::sin(kTwoPi * i / kCustomWaveSize));
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Chip Organ")) {
        for (int i = 0; i < kCustomWaveSize; ++i) {
            double p = static_cast<double>(i) / kCustomWaveSize;
            params.customWave[static_cast<size_t>(i)] = static_cast<float>(
                0.55 * std::sin(kTwoPi * p) + 0.30 * std::sin(2.0 * kTwoPi * p) + 0.15 * std::sin(4.0 * kTwoPi * p));
        }
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Step")) {
        for (int i = 0; i < kCustomWaveSize; ++i) {
            double p = static_cast<double>(i) / kCustomWaveSize;
            params.customWave[static_cast<size_t>(i)] = static_cast<float>(std::round(std::sin(kTwoPi * p) * 4.0) / 4.0);
        }
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Rand")) {
        static std::mt19937 rng(0xC0FFEEu);
        std::uniform_real_distribution<float> dist(-0.9f, 0.9f);
        for (float& s : params.customWave) s = dist(rng);
        changed = true;
    }

    const float w = std::max(140.0f, ImGui::GetContentRegionAvail().x);
    const float h = 72.0f;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 p1 = ImVec2(p0.x + w, p0.y + h);
    ImGui::InvisibleButton("##CustomWaveDraw", ImVec2(w, h));
    if (ImGui::IsItemActive() || (ImGui::IsItemHovered() && ImGui::IsMouseDown(ImGuiMouseButton_Left))) {
        const ImVec2 mp = ImGui::GetIO().MousePos;
        const int idx = std::clamp(static_cast<int>(((mp.x - p0.x) / w) * kCustomWaveSize), 0, kCustomWaveSize - 1);
        const float val = std::clamp(1.0f - 2.0f * ((mp.y - p0.y) / h), -1.0f, 1.0f);
        params.customWave[static_cast<size_t>(idx)] = val;
        changed = true;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p0, p1, IM_COL32(14, 17, 26, 255), 4.0f);
    const float midY = p0.y + h * 0.5f;
    dl->AddLine(ImVec2(p0.x, midY), ImVec2(p1.x, midY), IM_COL32(50, 62, 85, 180), 1.0f);
    for (int i = 1; i < kCustomWaveSize; ++i) {
        const float x0 = p0.x + static_cast<float>(i - 1) / static_cast<float>(kCustomWaveSize - 1) * w;
        const float x1 = p0.x + static_cast<float>(i) / static_cast<float>(kCustomWaveSize - 1) * w;
        const float y0 = midY - params.customWave[static_cast<size_t>(i - 1)] * (h * 0.45f);
        const float y1 = midY - params.customWave[static_cast<size_t>(i)] * (h * 0.45f);
        dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(255, 72, 152, 255), 2.0f);
    }
    dl->AddRect(p0, p1, IM_COL32(55, 68, 95, 255), 4.0f);
    return changed;
}

} // namespace pw