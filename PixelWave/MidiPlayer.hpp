#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace pw {

enum class MidiPlayMode : int {
    AutoPlay = 0,     // Plays song automatically, user can jam live on top
    LearnWait = 1     // Teaching mode: highlights target note(s) and waits for user
};

struct MidiEvent {
    double timeSec = 0.0;
    uint8_t type = 0;      // 0x90 = NoteOn, 0x80 = NoteOff, 0xC0 = ProgramChange
    uint8_t channel = 0;
    uint8_t data1 = 0;     // note (0..127) or program (0..127)
    uint8_t data2 = 0;     // velocity (0..127)
};

struct MidiSong {
    std::string title;
    double durationSec = 0.0;
    std::vector<MidiEvent> events;
    bool valid() const { return !events.empty(); }
};

class MidiParser {
public:
    static bool loadFromFile(const std::string& path, MidiSong& outSong, std::string* errOut = nullptr);
    static MidiSong createBuiltInDemo();
};

// Note name + Solfege helper (Do, Re, Mi, Fa, Sol, La, Si)
std::string formatMidiNoteWithSolfege(int midiNote);

} // namespace pw
