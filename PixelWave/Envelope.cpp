#include "Envelope.hpp"
#include <algorithm>
#include <cmath>

namespace pw {

EffectiveEnvelope Envelope::computeEffective(
    double attackMs,
    double decayMs,
    double sustainPct,
    double releaseMs,
    double durationSec
) {
    EffectiveEnvelope e;
    e.totalDurationSec = std::clamp(durationSec, 0.01, 60.0);
    e.sustainLevel = std::clamp(sustainPct * 0.01, 0.0, 1.0);

    double a = std::max(0.0, attackMs * 0.001);
    double d = std::max(0.0, decayMs * 0.001);
    double r = std::max(0.0, releaseMs * 0.001);

    const double sumADR = a + d + r;
    if (sumADR > e.totalDurationSec && sumADR > 1e-9) {
        const double scale = e.totalDurationSec / sumADR;
        a *= scale;
        d *= scale;
        r *= scale;
        e.wasScaledToFit = true;
    } else {
        e.wasScaledToFit = false;
    }

    e.attackSec = a;
    e.decaySec = d;
    e.releaseSec = r;
    e.sustainSec = std::max(0.0, e.totalDurationSec - (a + d + r));
    return e;
}

float Envelope::evaluateAt(double t, const EffectiveEnvelope& e) {
    if (t < 0.0 || t >= e.totalDurationSec) return 0.0f;

    const double tEndA = e.attackSec;
    const double tEndD = tEndA + e.decaySec;
    const double tEndS = tEndD + e.sustainSec;

    if (e.attackSec > 1e-9 && t < tEndA) {
        return static_cast<float>(std::clamp(t / e.attackSec, 0.0, 1.0));
    }
    if (e.decaySec > 1e-9 && t < tEndD) {
        const double u = (t - tEndA) / e.decaySec;
        return static_cast<float>(1.0 + (e.sustainLevel - 1.0) * std::clamp(u, 0.0, 1.0));
    }
    if (t < tEndS) {
        return static_cast<float>(e.sustainLevel);
    }
    if (e.releaseSec > 1e-9) {
        const double u = std::clamp((t - tEndS) / e.releaseSec, 0.0, 1.0);
        // Smooth linear-to-zero release; start level is sustainLevel (or 1.0 if decay==0 & sustain==0 & attack>0)
        const double relStart = (e.decaySec <= 1e-9 && e.sustainSec <= 1e-9) ? 1.0 : e.sustainLevel;
        return static_cast<float>(relStart * (1.0 - u));
    }
    return 0.0f;
}

void Envelope::configure(
    double sampleRate,
    double attackMs,
    double decayMs,
    double sustainPct,
    double releaseMs,
    double durationSec
) {
    sampleRate_ = std::max(8000.0, sampleRate);
    eff_ = computeEffective(attackMs, decayMs, sustainPct, releaseMs, durationSec);
    totalSamples_ = std::max<uint64_t>(1, static_cast<uint64_t>(std::llround(eff_.totalDurationSec * sampleRate_)));
}

void Envelope::reset() {
    sampleIndex_ = 0;
}

void Envelope::seek(double timeSec) {
    const double clamped = std::clamp(timeSec, 0.0, eff_.totalDurationSec);
    sampleIndex_ = static_cast<uint64_t>(std::llround(clamped * sampleRate_));
}

float Envelope::nextSample() {
    if (sampleIndex_ >= totalSamples_) return 0.0f;
    const double t = static_cast<double>(sampleIndex_) / sampleRate_;
    ++sampleIndex_;
    float gain = evaluateAt(t, eff_);

    // Micro 1.5 ms anti-click fade-out on final samples when Release == 0 ms
    if (eff_.releaseSec < 0.0015) {
        const uint64_t fadeSamples = std::min<uint64_t>(totalSamples_ / 4, static_cast<uint64_t>(sampleRate_ * 0.0015));
        if (fadeSamples > 1 && sampleIndex_ > totalSamples_ - fadeSamples) {
            const double rem = static_cast<double>(totalSamples_ - sampleIndex_) / static_cast<double>(fadeSamples);
            gain *= static_cast<float>(std::clamp(rem, 0.0, 1.0));
        }
    }
    return gain;
}

bool Envelope::isFinished() const {
    return sampleIndex_ >= totalSamples_;
}

double Envelope::currentTimeSec() const {
    return static_cast<double>(sampleIndex_) / sampleRate_;
}

uint64_t Envelope::totalSamples() const {
    return totalSamples_;
}

uint64_t Envelope::currentSample() const {
    return sampleIndex_;
}

} // namespace pw