#pragma once

#include <cstdint>

namespace pw {

struct EffectiveEnvelope {
    double attackSec = 0.005;
    double decaySec = 0.120;
    double sustainSec = 0.225;
    double releaseSec = 0.150;
    double sustainLevel = 0.70;
    double totalDurationSec = 0.50;
    bool wasScaledToFit = false;
};

class Envelope {
public:
    static EffectiveEnvelope computeEffective(
        double attackMs,
        double decayMs,
        double sustainPct,
        double releaseMs,
        double durationSec
    );

    static float evaluateAt(double timeSec, const EffectiveEnvelope& env);

    void configure(
        double sampleRate,
        double attackMs,
        double decayMs,
        double sustainPct,
        double releaseMs,
        double durationSec
    );

    void reset();
    void seek(double timeSec);

    float nextSample();
    bool isFinished() const;
    double currentTimeSec() const;
    uint64_t totalSamples() const;
    uint64_t currentSample() const;
    const EffectiveEnvelope& effective() const { return eff_; }

private:
    double sampleRate_ = 48000.0;
    uint64_t sampleIndex_ = 0;
    uint64_t totalSamples_ = 24000;
    EffectiveEnvelope eff_{};
};

} // namespace pw