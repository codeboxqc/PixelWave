#pragma once

#include <array>
#include <cstdint>
#include <memory>

struct _opl3_chip;

namespace pw {

struct Opl2Patch {
    const char* id;
    const char* name;
    uint8_t modChar;    // 0x20: AM/VIB/EGT/KSR/MULT
    uint8_t carChar;    // 0x23
    uint8_t modScale;   // 0x40: KSL/TL
    uint8_t carScale;   // 0x43
    uint8_t modAttack;  // 0x60: AR/DR
    uint8_t carAttack;  // 0x63
    uint8_t modSustain; // 0x80: SL/RR
    uint8_t carSustain; // 0x83
    uint8_t modWave;    // 0xE0: Waveform (0..3 for OPL2)
    uint8_t carWave;    // 0xE3
    uint8_t feedConn;   // 0xC0: Feedback (bits 1-3) | Connection (bit 0)
    float defaultFreqHz;
};

constexpr int kAdLibPatchCount = 133; // 128 GM melodic + 5 AdLib percussion

const Opl2Patch& getAdLibPatch(int index);

class AdLibSynth {
public:
    AdLibSynth();
    ~AdLibSynth();

    AdLibSynth(const AdLibSynth&) = delete;
    AdLibSynth& operator=(const AdLibSynth&) = delete;

    void setSampleRate(double sampleRate);
    void reset();
    void trigger(int patchIndex, float freqHz);
    void triggerCustom(const Opl2Patch& patch, float freqHz);
    void setFrequency(float freqHz);
    void releaseKey();

    // 18-channel polyphonic MIDI interface
    void noteOn(int midiChannel, int patchIndex, int midiNote, int velocity);
    void noteOff(int midiChannel, int midiNote);
    void allNotesOff();

    void renderSample(float& outLeft, float& outRight);

private:
    struct ChipDeleter {
        void operator()(_opl3_chip* p) const;
    };

    struct PolyVoice {
        bool active = false;
        int midiChannel = -1;
        int midiNote = -1;
        int patchIndex = -1;
        uint32_t age = 0;
        uint8_t lastB0 = 0;
    };

    std::unique_ptr<_opl3_chip, ChipDeleter> chip_;
    double sampleRate_ = 48000.0;
    int currentPatch_ = 0;
    bool keyOn_ = false;
    uint8_t lastB0_ = 0;
    std::array<PolyVoice, 18> voices_{};
    uint32_t voiceAge_ = 0;

    void writeChannelPatch(int oplCh, const Opl2Patch& patch, int velocity = 127);
    void updateFreqRegisters(int oplCh, float freqHz, bool keyOn);
};

} // namespace pw
