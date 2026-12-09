#pragma once

namespace pw {

class FilterStage {
public:
    void reset();
    void setSampleRate(double sampleRate);

    void process(
        float& left,
        float& right,
        float cutoffHz,
        float resonancePct,
        float bitDepth,
        float sampleRateReductionHz
    );

private:
    double sampleRate_ = 48000.0;
    // Cytomic ZDF State Variable Filter states (L & R)
    double ic1L_ = 0.0, ic2L_ = 0.0;
    double ic1R_ = 0.0, ic2R_ = 0.0;
    // Sample-and-hold decimator state
    double holdAccum_ = 0.0;
    float heldL_ = 0.0f;
    float heldR_ = 0.0f;
};

} // namespace pw