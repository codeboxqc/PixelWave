#include "MidiPlayer.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace pw {

namespace {

uint16_t readBE16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | static_cast<uint16_t>(p[1]));
}

uint32_t readBE32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

bool readVLQ(const uint8_t* data, size_t len, size_t& pos, uint32_t& out) {
    out = 0;
    for (int i = 0; i < 4; ++i) {
        if (pos >= len) return false;
        const uint8_t b = data[pos++];
        out = (out << 7) | (b & 0x7Fu);
        if ((b & 0x80u) == 0u) return true;
    }
    return false;
}

struct RawTickEvent {
    uint64_t tick = 0;
    uint32_t order = 0;
    uint8_t type = 0;      // 0x80, 0x90, 0xC0, 0xFF (tempo)
    uint8_t channel = 0;
    uint8_t d1 = 0;
    uint8_t d2 = 0;
    uint32_t tempoUs = 500000;
};

} // namespace

std::string formatMidiNoteWithSolfege(int midiNote) {
    static constexpr const char* kNotes[12] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    static constexpr const char* kSolfege[12] = {
        "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si"
    };
    const int m = std::clamp(midiNote, 0, 127);
    const int semi = m % 12;
    const int oct = (m / 12) - 1;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%s%d (%s)", kNotes[semi], oct, kSolfege[semi]);
    return std::string(buf);
}

bool MidiParser::loadFromFile(const std::string& path, MidiSong& outSong, std::string* errOut) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec) || ec) {
        if (errOut) *errOut = "Selected path is not a readable MIDI file: " + path;
        return false;
    }
    const auto fsz = std::filesystem::file_size(path, ec);
    if (ec || fsz < 14 || fsz > 32u * 1024u * 1024u) {
        if (errOut) *errOut = "Invalid or oversized MIDI file: " + path;
        return false;
    }
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        if (errOut) *errOut = "Cannot open MIDI file: " + path;
        return false;
    }
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    if (bytes.size() < 14 || bytes[0] != 'M' || bytes[1] != 'T' || bytes[2] != 'h' || bytes[3] != 'd') {
        if (errOut) *errOut = "Invalid MIDI header (expected MThd).";
        return false;
    }

    const uint32_t hdrLen = readBE32(&bytes[4]);
    if (hdrLen < 6 || 8 + hdrLen > bytes.size()) {
        if (errOut) *errOut = "Corrupt MIDI header length.";
        return false;
    }

    const uint16_t numTracks = readBE16(&bytes[10]);
    const uint16_t division = readBE16(&bytes[12]);
    if (division == 0 || (division & 0x8000u) != 0u) {
        if (errOut) *errOut = "SMPTE timecode MIDI files are not supported (expected ticks/quarter-note).";
        return false;
    }
    const double ppqn = static_cast<double>(division);

    std::vector<RawTickEvent> rawEvents;
    uint32_t orderCounter = 0;
    size_t pos = 8 + hdrLen;

    for (uint16_t trk = 0; trk < numTracks && pos + 8 <= bytes.size(); ++trk) {
        if (bytes[pos] != 'M' || bytes[pos + 1] != 'T' || bytes[pos + 2] != 'r' || bytes[pos + 3] != 'k') {
            break;
        }
        const uint32_t trkLen = readBE32(&bytes[pos + 4]);
        pos += 8;
        const size_t trkEnd = std::min(bytes.size(), pos + static_cast<size_t>(trkLen));

        uint64_t absTick = 0;
        uint8_t runningStatus = 0;

        while (pos < trkEnd) {
            uint32_t delta = 0;
            if (!readVLQ(bytes.data(), trkEnd, pos, delta)) break;
            absTick += delta;
            if (pos >= trkEnd) break;

            uint8_t status = bytes[pos];
            if (status < 0x80u) {
                if (runningStatus == 0) break;
                status = runningStatus;
            } else {
                ++pos;
                if (status < 0xF0u) {
                    runningStatus = status;
                }
            }

            if (status == 0xFFu) {
                if (pos >= trkEnd) break;
                const uint8_t metaType = bytes[pos++];
                uint32_t metaLen = 0;
                if (!readVLQ(bytes.data(), trkEnd, pos, metaLen)) break;
                if (pos + metaLen > trkEnd) break;
                if (metaType == 0x51u && metaLen == 3) {
                    const uint32_t us = (static_cast<uint32_t>(bytes[pos]) << 16) |
                                        (static_cast<uint32_t>(bytes[pos + 1]) << 8) |
                                        static_cast<uint32_t>(bytes[pos + 2]);
                    if (us > 0) {
                        RawTickEvent ev;
                        ev.tick = absTick;
                        ev.order = orderCounter++;
                        ev.type = 0xFFu;
                        ev.tempoUs = us;
                        rawEvents.push_back(ev);
                    }
                }
                pos += metaLen;
            } else if (status == 0xF0u || status == 0xF7u) {
                uint32_t sysLen = 0;
                if (!readVLQ(bytes.data(), trkEnd, pos, sysLen)) break;
                pos = std::min(trkEnd, pos + static_cast<size_t>(sysLen));
            } else {
                const uint8_t msg = status & 0xF0u;
                const uint8_t ch = status & 0x0Fu;
                if (msg == 0xC0u || msg == 0xD0u) {
                    if (pos >= trkEnd) break;
                    const uint8_t d1 = bytes[pos++];
                    if (msg == 0xC0u) {
                        RawTickEvent ev;
                        ev.tick = absTick;
                        ev.order = orderCounter++;
                        ev.type = 0xC0u;
                        ev.channel = ch;
                        ev.d1 = d1;
                        rawEvents.push_back(ev);
                    }
                } else {
                    if (pos + 1 >= trkEnd) break;
                    const uint8_t d1 = bytes[pos++];
                    const uint8_t d2 = bytes[pos++];
                    if (msg == 0x90u || msg == 0x80u) {
                        RawTickEvent ev;
                        ev.tick = absTick;
                        ev.order = orderCounter++;
                        ev.type = (msg == 0x90u && d2 == 0) ? 0x80u : msg;
                        ev.channel = ch;
                        ev.d1 = d1 & 0x7Fu;
                        ev.d2 = d2 & 0x7Fu;
                        rawEvents.push_back(ev);
                    }
                }
            }
        }
        pos = trkEnd;
    }

    if (rawEvents.empty()) {
        if (errOut) *errOut = "No playable MIDI note events found in file.";
        return false;
    }

    std::sort(rawEvents.begin(), rawEvents.end(), [](const RawTickEvent& a, const RawTickEvent& b) {
        if (a.tick != b.tick) return a.tick < b.tick;
        return a.order < b.order;
    });

    outSong = MidiSong{};
    outSong.title = std::filesystem::path(path).stem().string();

    double curSec = 0.0;
    uint64_t lastTick = 0;
    double usPerQuarter = 500000.0; // 120 BPM default

    for (const auto& re : rawEvents) {
        const uint64_t dt = re.tick - lastTick;
        if (dt > 0) {
            curSec += (static_cast<double>(dt) / ppqn) * (usPerQuarter * 1e-6);
            lastTick = re.tick;
        }
        if (re.type == 0xFFu) {
            usPerQuarter = static_cast<double>(re.tempoUs);
        } else {
            MidiEvent me;
            me.timeSec = curSec;
            me.type = re.type;
            me.channel = re.channel;
            me.data1 = re.d1;
            me.data2 = re.d2;
            outSong.events.push_back(me);
        }
    }

    outSong.durationSec = outSong.events.empty() ? 0.0 : (outSong.events.back().timeSec + 0.5);
    return !outSong.events.empty();
}

MidiSong MidiParser::createBuiltInDemo() {
    MidiSong song;
    song.title = "Demo: Ode to Joy + Bass";

    // Simple 2-track demo: Melody (ch 0) + Bass (ch 1)
    const int melody[] = {
        64, 64, 65, 67, 67, 65, 64, 62, 60, 60, 62, 64, 64, 62, 62,
        64, 64, 65, 67, 67, 65, 64, 62, 60, 60, 62, 64, 62, 60, 60
    };
    const double durs[] = {
        0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.52, 0.18, 0.70,
        0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.35, 0.52, 0.18, 0.70
    };
    const int bass[] = {
        48, 43, 48, 43, 48, 43, 48, 43,
        48, 43, 48, 43, 43, 48, 48
    };

    song.events.push_back({0.0, 0xC0, 0, 80, 0}); // Square Lead
    song.events.push_back({0.0, 0xC0, 1, 38, 0}); // Synth Bass 1

    double t = 0.0;
    for (size_t i = 0; i < sizeof(melody) / sizeof(melody[0]); ++i) {
        const uint8_t n = static_cast<uint8_t>(melody[i]);
        song.events.push_back({t, 0x90, 0, n, 110});
        song.events.push_back({t + durs[i] * 0.88, 0x80, 0, n, 0});
        // Add a 2-key harmony chord on phrase starts (i == 0, 4, 8, 15, 19, 23)
        if (i == 0 || i == 4 || i == 8 || i == 15 || i == 19 || i == 23) {
            const uint8_t harm = static_cast<uint8_t>(n - 4); // Major/minor 3rd below
            song.events.push_back({t, 0x90, 0, harm, 95});
            song.events.push_back({t + durs[i] * 0.88, 0x80, 0, harm, 0});
        }
        t += durs[i];
    }

    double bt = 0.0;
    for (size_t i = 0; i < sizeof(bass) / sizeof(bass[0]); ++i) {
        song.events.push_back({bt, 0x90, 1, static_cast<uint8_t>(bass[i]), 90});
        song.events.push_back({bt + 0.62, 0x80, 1, static_cast<uint8_t>(bass[i]), 0});
        bt += 0.70;
    }

    std::sort(song.events.begin(), song.events.end(), [](const MidiEvent& a, const MidiEvent& b) {
        return a.timeSec < b.timeSec;
    });
    song.durationSec = t + 0.5;
    return song;
}

} // namespace pw
