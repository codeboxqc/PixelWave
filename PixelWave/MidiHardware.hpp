#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace pw {

struct MidiHwEvent {
    bool isNoteOn = false;
    uint8_t channel = 0;
    uint8_t note = 60;
    uint8_t velocity = 100;
};

class MidiHardware {
public:
    MidiHardware();
    ~MidiHardware();

    MidiHardware(const MidiHardware&) = delete;
    MidiHardware& operator=(const MidiHardware&) = delete;

    void refreshDevices();
    const std::vector<std::string>& inputDeviceNames() const { return inNames_; }
    const std::vector<std::string>& outputDeviceNames() const { return outNames_; }

    bool openInput(int index);
    void closeInput();
    int activeInputIndex() const { return activeIn_; }

    bool openOutput(int index);
    void closeOutput();
    int activeOutputIndex() const { return activeOut_; }

    // Poll incoming MIDI events from lock-free ring buffer (call from UI thread)
    bool pollEvent(MidiHwEvent& outEv);

    // Send MIDI NoteOn / NoteOff to connected hardware MIDI Output
    void sendNoteOn(uint8_t channel, uint8_t note, uint8_t velocity);
    void sendNoteOff(uint8_t channel, uint8_t note);

    void pushIncomingFromCallback(bool noteOn, uint8_t ch, uint8_t note, uint8_t vel);

private:
    std::vector<std::string> inNames_;
    std::vector<std::string> outNames_;
    int activeIn_ = -1;
    int activeOut_ = -1;
    void* inHandle_ = nullptr;
    void* outHandle_ = nullptr;

    static constexpr size_t kCap = 256;
    std::array<MidiHwEvent, kCap> ring_{};
    std::atomic<size_t> head_{0};
    std::atomic<size_t> tail_{0};
};

} // namespace pw
