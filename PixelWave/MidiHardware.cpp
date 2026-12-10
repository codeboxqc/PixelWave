#include "MidiHardware.hpp"

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#endif

namespace pw {

#ifdef _WIN32
static void CALLBACK midiInProc(HMIDIIN /*hMidiIn*/, UINT wMsg, DWORD_PTR dwInstance, DWORD_PTR dwParam1, DWORD_PTR /*dwParam2*/) {
    if (wMsg != MIM_DATA || dwInstance == 0) return;
    auto* hw = reinterpret_cast<MidiHardware*>(dwInstance);
    const uint32_t msg = static_cast<uint32_t>(dwParam1);
    const uint8_t status = static_cast<uint8_t>(msg & 0xFFu);
    const uint8_t cmd = status & 0xF0u;
    const uint8_t ch = status & 0x0Fu;
    const uint8_t d1 = static_cast<uint8_t>((msg >> 8) & 0x7Fu);
    const uint8_t d2 = static_cast<uint8_t>((msg >> 16) & 0x7Fu);

    if (cmd == 0x90u && d2 > 0) {
        hw->pushIncomingFromCallback(true, ch, d1, d2);
    } else if (cmd == 0x80u || (cmd == 0x90u && d2 == 0)) {
        hw->pushIncomingFromCallback(false, ch, d1, 0);
    }
}
#endif

MidiHardware::MidiHardware() {
    refreshDevices();
    if (!inNames_.empty()) openInput(0);
    if (!outNames_.empty()) openOutput(0);
}

MidiHardware::~MidiHardware() {
    closeInput();
    closeOutput();
}

void MidiHardware::refreshDevices() {
    inNames_.clear();
    outNames_.clear();
#ifdef _WIN32
    const UINT nIn = midiInGetNumDevs();
    for (UINT i = 0; i < nIn; ++i) {
        MIDIINCAPSA caps{};
        if (midiInGetDevCapsA(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            inNames_.emplace_back(caps.szPname);
        }
    }
    const UINT nOut = midiOutGetNumDevs();
    for (UINT i = 0; i < nOut; ++i) {
        MIDIOUTCAPSA caps{};
        if (midiOutGetDevCapsA(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            outNames_.emplace_back(caps.szPname);
        }
    }
#endif
}

bool MidiHardware::openInput(int index) {
    closeInput();
#ifdef _WIN32
    if (index < 0 || index >= static_cast<int>(inNames_.size())) return false;
    HMIDIIN hIn = nullptr;
    if (midiInOpen(&hIn, static_cast<UINT>(index), reinterpret_cast<DWORD_PTR>(&midiInProc),
                   reinterpret_cast<DWORD_PTR>(this), CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
        return false;
    }
    midiInStart(hIn);
    inHandle_ = hIn;
    activeIn_ = index;
    return true;
#else
    (void)index;
    return false;
#endif
}

void MidiHardware::closeInput() {
#ifdef _WIN32
    if (inHandle_) {
        HMIDIIN hIn = reinterpret_cast<HMIDIIN>(inHandle_);
        midiInStop(hIn);
        midiInReset(hIn);
        midiInClose(hIn);
        inHandle_ = nullptr;
    }
#endif
    activeIn_ = -1;
}

bool MidiHardware::openOutput(int index) {
    closeOutput();
#ifdef _WIN32
    if (index < 0 || index >= static_cast<int>(outNames_.size())) return false;
    HMIDIOUT hOut = nullptr;
    if (midiOutOpen(&hOut, static_cast<UINT>(index), 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        return false;
    }
    outHandle_ = hOut;
    activeOut_ = index;
    return true;
#else
    (void)index;
    return false;
#endif
}

void MidiHardware::closeOutput() {
#ifdef _WIN32
    if (outHandle_) {
        HMIDIOUT hOut = reinterpret_cast<HMIDIOUT>(outHandle_);
        midiOutReset(hOut);
        midiOutClose(hOut);
        outHandle_ = nullptr;
    }
#endif
    activeOut_ = -1;
}

void MidiHardware::pushIncomingFromCallback(bool noteOn, uint8_t ch, uint8_t note, uint8_t vel) {
    const size_t h = head_.load(std::memory_order_relaxed);
    const size_t next = (h + 1) % kCap;
    if (next == tail_.load(std::memory_order_acquire)) return;
    ring_[h] = MidiHwEvent{noteOn, ch, note, vel};
    head_.store(next, std::memory_order_release);
}

bool MidiHardware::pollEvent(MidiHwEvent& outEv) {
    const size_t t = tail_.load(std::memory_order_relaxed);
    if (t == head_.load(std::memory_order_acquire)) return false;
    outEv = ring_[t];
    tail_.store((t + 1) % kCap, std::memory_order_release);
    return true;
}

void MidiHardware::sendNoteOn(uint8_t channel, uint8_t note, uint8_t velocity) {
#ifdef _WIN32
    if (!outHandle_) return;
    const DWORD msg = static_cast<DWORD>(0x90u | (channel & 0x0Fu)) |
                      (static_cast<DWORD>(note & 0x7Fu) << 8) |
                      (static_cast<DWORD>(velocity & 0x7Fu) << 16);
    midiOutShortMsg(reinterpret_cast<HMIDIOUT>(outHandle_), msg);
#else
    (void)channel; (void)note; (void)velocity;
#endif
}

void MidiHardware::sendNoteOff(uint8_t channel, uint8_t note) {
#ifdef _WIN32
    if (!outHandle_) return;
    const DWORD msg = static_cast<DWORD>(0x80u | (channel & 0x0Fu)) |
                      (static_cast<DWORD>(note & 0x7Fu) << 8);
    midiOutShortMsg(reinterpret_cast<HMIDIOUT>(outHandle_), msg);
#else
    (void)channel; (void)note;
#endif
}

} // namespace pw
