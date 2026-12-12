#include "TrackerModule.hpp"
#include "AdLibSynth.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace pw {

namespace {

uint16_t rdU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}
uint32_t rdU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}
uint16_t rdU16BE(const uint8_t* p) {
    return (static_cast<uint16_t>(p[0]) << 8) | static_cast<uint16_t>(p[1]);
}

std::string readFixedStr(const uint8_t* p, size_t maxLen) {
    size_t len = 0;
    while (len < maxLen && p[len] != '\0') ++len;
    while (len > 0 && p[len - 1] == ' ') --len;
    std::string s;
    s.reserve(len);
    for (size_t i = 0; i < len; ++i) {
        const unsigned char c = p[i];
        s.push_back((c >= 32 && c < 127) ? static_cast<char>(c) : ' ');
    }
    return s;
}

bool readFileBytes(const std::string& path, std::vector<uint8_t>& out, std::string& errOut) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec) || ec) {
        errOut = "Selected path is not a readable file: " + path;
        return false;
    }
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        errOut = "Cannot open file: " + path;
        return false;
    }
    const auto sz = in.tellg();
    if (sz <= 0 || sz > 128 * 1024 * 1024) {
        errOut = "Invalid file size.";
        return false;
    }
    out.resize(static_cast<size_t>(sz));
    in.seekg(0, std::ios::beg);
    in.read(reinterpret_cast<char*>(out.data()), sz);
    if (!in) {
        errOut = "Failed reading file.";
        return false;
    }
    return true;
}

std::string toLowerExt(const std::string& path) {
    const auto dot = path.find_last_of('.');
    if (dot == std::string::npos) return {};
    std::string ext = path.substr(dot);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}

// Standard Amiga ProTracker period table (C-1..B-3, 36 notes, finetune 0)
const uint16_t kModPeriods[36] = {
    856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453,
    428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
    214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113
};

uint8_t modPeriodToTrackerNote(uint16_t period) {
    if (period == 0) return kTrackerNoteNone;
    // Period -> MIDI note: Amiga C-2 (period 428) = MIDI 48 (tracker note 37)
    // Exact formula: midi = 60 + 12 * log2(214.0 / period) -> C-3 (period 214) = MIDI 60 (C-4 in modern tracker)
    const double midiD = 60.0 + 12.0 * std::log2(214.0 / static_cast<double>(period));
    const int midi = static_cast<int>(std::lround(midiD));
    return midiToTrackerNote(std::clamp(midi, 12, 107));
}

// Base64 helpers for lossless .pwtrk sample embedding
const char kB64Chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
std::string base64Encode(const uint8_t* data, size_t len) {
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3) {
        const uint32_t b0 = data[i];
        const uint32_t b1 = (i + 1 < len) ? data[i + 1] : 0;
        const uint32_t b2 = (i + 2 < len) ? data[i + 2] : 0;
        const uint32_t tri = (b0 << 16) | (b1 << 8) | b2;
        out.push_back(kB64Chars[(tri >> 18) & 63]);
        out.push_back(kB64Chars[(tri >> 12) & 63]);
        out.push_back((i + 1 < len) ? kB64Chars[(tri >> 6) & 63] : '=');
        out.push_back((i + 2 < len) ? kB64Chars[tri & 63] : '=');
    }
    return out;
}

std::vector<uint8_t> base64Decode(const std::string& s) {
    int T[256];
    std::fill(std::begin(T), std::end(T), -1);
    for (int i = 0; i < 64; ++i) T[static_cast<unsigned char>(kB64Chars[i])] = i;
    std::vector<uint8_t> out;
    uint32_t val = 0;
    int valb = -8;
    for (unsigned char c : s) {
        if (T[c] == -1) continue;
        val = (val << 6) + static_cast<uint32_t>(T[c]);
        valb += 6;
        if (valb >= 0) {
            out.push_back(static_cast<uint8_t>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return out;
}

// ============================================================================
// .MOD Loader
// ============================================================================
bool loadModBytes(const std::vector<uint8_t>& buf, TrackerSong& song, std::string& errOut) {
    if (buf.size() < 1084) {
        errOut = "File too small for .MOD.";
        return false;
    }
    const char tag[5] = {
        static_cast<char>(buf[1080]), static_cast<char>(buf[1081]),
        static_cast<char>(buf[1082]), static_cast<char>(buf[1083]), '\0'
    };
    int channels = 4;
    if (std::strcmp(tag, "M.K.") == 0 || std::strcmp(tag, "M!K!") == 0 ||
        std::strcmp(tag, "FLT4") == 0 || std::strcmp(tag, "4CHN") == 0) {
        channels = 4;
    } else if (std::strcmp(tag, "6CHN") == 0) {
        channels = 6;
    } else if (std::strcmp(tag, "8CHN") == 0 || std::strcmp(tag, "FLT8") == 0 ||
               std::strcmp(tag, "OCTA") == 0 || std::strcmp(tag, "CD81") == 0) {
        channels = 8;
    } else if (tag[1] == 'C' && tag[2] == 'H' && tag[3] == 'N' && tag[0] >= '1' && tag[0] <= '9') {
        channels = tag[0] - '0';
    } else if (tag[2] == 'C' && tag[3] == 'H' && std::isdigit(static_cast<unsigned char>(tag[0])) && std::isdigit(static_cast<unsigned char>(tag[1]))) {
        channels = std::clamp((tag[0] - '0') * 10 + (tag[1] - '0'), 1, kMaxTrackerChannels);
    } else {
        errOut = std::string("Unsupported .MOD tag: ") + tag;
        return false;
    }

    song = TrackerSong{};
    song.sourceFormat = "MOD";
    song.title = readFixedStr(buf.data(), 20);
    if (song.title.empty()) song.title = "Imported MOD";
    song.numChannels = std::clamp(channels, 1, kMaxTrackerChannels);
    song.initialSpeed = 6;
    song.initialBpm = 125;

    struct ModSampleMeta {
        uint32_t lenBytes = 0;
        uint32_t loopStart = 0;
        uint32_t loopLen = 0;
        uint8_t vol = 64;
        int8_t finetune = 0;
        std::string name;
    };
    std::array<ModSampleMeta, 32> smpMeta{};
    size_t off = 20;
    for (int i = 1; i <= 31; ++i) {
        smpMeta[i].name = readFixedStr(buf.data() + off, 22);
        smpMeta[i].lenBytes = static_cast<uint32_t>(rdU16BE(buf.data() + off + 22)) * 2u;
        const uint8_t ftRaw = buf[off + 24] & 0x0F;
        smpMeta[i].finetune = (ftRaw >= 8) ? static_cast<int8_t>(ftRaw - 16) : static_cast<int8_t>(ftRaw);
        smpMeta[i].vol = std::min<uint8_t>(64, buf[off + 25]);
        smpMeta[i].loopStart = static_cast<uint32_t>(rdU16BE(buf.data() + off + 26)) * 2u;
        smpMeta[i].loopLen = static_cast<uint32_t>(rdU16BE(buf.data() + off + 28)) * 2u;
        off += 30;
    }

    const int songLen = std::clamp<int>(buf[950], 1, 128);
    song.orderList.clear();
    int maxPat = 0;
    for (int i = 0; i < 128; ++i) {
        const int p = buf[952 + i];
        if (i < songLen) song.orderList.push_back(p);
        maxPat = std::max(maxPat, p);
    }
    const int numPatterns = maxPat + 1;

    off = 1084;
    const size_t patBytes = static_cast<size_t>(64) * static_cast<size_t>(channels) * 4u;
    song.patterns.resize(static_cast<size_t>(std::max(1, numPatterns)));
    for (auto& pat : song.patterns) pat.resize(64, song.numChannels);

    for (int p = 0; p < numPatterns; ++p) {
        if (off + patBytes > buf.size()) break;
        for (int r = 0; r < 64; ++r) {
            for (int c = 0; c < channels; ++c) {
                const uint8_t* cell = buf.data() + off;
                off += 4;
                if (c >= song.numChannels) continue;
                const uint8_t inst = static_cast<uint8_t>((cell[0] & 0xF0) | (cell[2] >> 4));
                const uint16_t period = static_cast<uint16_t>(((cell[0] & 0x0F) << 8) | cell[1]);
                const uint8_t fxCmd = cell[2] & 0x0F;
                const uint8_t fxParam = cell[3];

                TrackerCell tc;
                tc.note = modPeriodToTrackerNote(period);
                tc.inst = (inst <= kMaxTrackerInstruments) ? inst : 0;
                tc.fxCmd = fxCmd;
                tc.fxParam = fxParam;
                song.patterns[p].at(r, c) = tc;
            }
        }
    }

    // Read 8-bit signed PCM samples
    for (int i = 1; i <= 31; ++i) {
        auto& ti = song.instruments[static_cast<size_t>(i)];
        ti.name = smpMeta[i].name.empty() ? ("Sample " + std::to_string(i)) : smpMeta[i].name;
        ti.defaultVolume = static_cast<float>(smpMeta[i].vol) / 64.0f;
        ti.fineTuneSemis = static_cast<float>(smpMeta[i].finetune) / 8.0f;
        ti.sampleRootMidi = 60;
        ti.sampleBits = 8;
        if (smpMeta[i].lenBytes > 2 && off < buf.size()) {
            const size_t avail = std::min<size_t>(smpMeta[i].lenBytes, buf.size() - off);
            auto sb = std::make_shared<SamplerBuffer>();
            sb->sampleRate = 16726; // Matches modPeriodToTrackerNote (period 214 = MIDI 60)
            sb->fileName = ti.name;
sb->rootMidi = ti.sampleRootMidi;
sb->nativeBits = ti.sampleBits;
            sb->monoSamples.resize(avail);
            for (size_t s = 0; s < avail; ++s) {
                sb->monoSamples[s] = static_cast<float>(static_cast<int8_t>(buf[off + s])) / 128.0f;
            }
            off += avail;
            ti.engine = SynthEngineMode::LoFiSampler;
            ti.loopSample = (smpMeta[i].loopLen > 2);
            ti.loopStart = smpMeta[i].loopStart;
            ti.loopEnd = std::min<uint32_t>(static_cast<uint32_t>(sb->monoSamples.size()), smpMeta[i].loopStart + smpMeta[i].loopLen);
            sb->loopEnabled = ti.loopSample;
            sb->loopStart = ti.loopStart;
            sb->loopEnd = ti.loopEnd;
            ti.sampleBuf = sb;
            ti.sustainLvl = 1.0f;
            ti.releaseSec = 0.04f;
        } else {
            ti.engine = SynthEngineMode::LoFiSampler;
            ti.sampleBuf.reset();
            if (smpMeta[i].name.empty()) ti.name = "Empty " + std::to_string(i);
        }
    }
    return true;
}

// ============================================================================
// .S3M Loader (Scream Tracker 3)
// ============================================================================
bool loadS3mBytes(const std::vector<uint8_t>& buf, TrackerSong& song, std::string& errOut) {
    if (buf.size() < 96 || std::memcmp(buf.data() + 44, "SCRM", 4) != 0) {
        errOut = "Not a valid .S3M file.";
        return false;
    }
    song = TrackerSong{};
    song.sourceFormat = "S3M";
    song.title = readFixedStr(buf.data(), 28);
    if (song.title.empty()) song.title = "Imported S3M";

    const int ordNum = rdU16LE(buf.data() + 32);
    const int insNum = rdU16LE(buf.data() + 34);
    const int patNum = rdU16LE(buf.data() + 36);
    const int ffi = rdU16LE(buf.data() + 42); // 1 = signed, 2 = unsigned
    song.initialSpeed = std::max(1, static_cast<int>(buf[49]));
    song.initialBpm = std::max(32, static_cast<int>(buf[50]));

    // Map active S3M channels (0..31) -> 0..15
    std::array<int, 32> chMap{};
    chMap.fill(-1);
    int activeCh = 0;
    for (int c = 0; c < 32; ++c) {
        const uint8_t cs = buf[64 + c];
        if (cs < 16 && activeCh < kMaxTrackerChannels) {
            chMap[c] = activeCh++;
        }
    }
    song.numChannels = std::max(4, activeCh);

    size_t off = 96;
    if (off + static_cast<size_t>(ordNum) + static_cast<size_t>(insNum + patNum) * 2 > buf.size()) {
        errOut = "Truncated .S3M header.";
        return false;
    }
    song.orderList.clear();
    for (int i = 0; i < ordNum; ++i) {
        const uint8_t o = buf[off + i];
        if (o == 255) break;
        if (o < 254 && o < patNum) song.orderList.push_back(o);
    }
    if (song.orderList.empty()) song.orderList.push_back(0);
    off += static_cast<size_t>(ordNum);

    std::vector<uint32_t> insPtrs(insNum), patPtrs(patNum);
    for (int i = 0; i < insNum; ++i) {
        insPtrs[i] = static_cast<uint32_t>(rdU16LE(buf.data() + off)) * 16u;
        off += 2;
    }
    for (int i = 0; i < patNum; ++i) {
        patPtrs[i] = static_cast<uint32_t>(rdU16LE(buf.data() + off)) * 16u;
        off += 2;
    }

    // Instruments
    const int maxIns = std::min(insNum, kMaxTrackerInstruments);
    for (int i = 0; i < maxIns; ++i) {
        const size_t ioff = insPtrs[i];
        if (ioff + 80 > buf.size()) continue;
        auto& ti = song.instruments[static_cast<size_t>(i + 1)];
        const uint8_t type = buf[ioff];
        ti.name = readFixedStr(buf.data() + ioff + 48, 28);
        if (ti.name.empty()) ti.name = "S3M Inst " + std::to_string(i + 1);
        if (type == 1) {
            const uint32_t memSeg = (static_cast<uint32_t>(buf[ioff + 13]) << 16) | rdU16LE(buf.data() + ioff + 14);
            const size_t dataOff = static_cast<size_t>(memSeg) * 16u;
            const uint32_t length = rdU32LE(buf.data() + ioff + 16);
            const uint32_t loopBeg = rdU32LE(buf.data() + ioff + 20);
            const uint32_t loopEnd = rdU32LE(buf.data() + ioff + 24);
            const uint8_t vol = std::min<uint8_t>(64, buf[ioff + 28]);
            const uint8_t flags = buf[ioff + 31];
            const bool is16 = (flags & 4) != 0;
            const uint32_t c2spd = std::max<uint32_t>(2000, rdU32LE(buf.data() + ioff + 32));
            ti.defaultVolume = static_cast<float>(vol) / 64.0f;
            ti.sampleRootMidi = 60;
            ti.sampleBits = is16 ? 16 : 8;
            if (length > 0 && dataOff < buf.size()) {
                auto sb = std::make_shared<SamplerBuffer>();
                sb->sampleRate = static_cast<int>(c2spd);
                sb->fileName = ti.name;
sb->rootMidi = ti.sampleRootMidi;
sb->nativeBits = ti.sampleBits;
                const size_t maxSamples = std::min<size_t>(length, (buf.size() - dataOff) / (is16 ? 2u : 1u));
                sb->monoSamples.resize(maxSamples);
                for (size_t s = 0; s < maxSamples; ++s) {
                    if (is16) {
                        const uint16_t u = rdU16LE(buf.data() + dataOff + s * 2);
                        const int16_t sv = (ffi == 1) ? static_cast<int16_t>(u) : static_cast<int16_t>(static_cast<int32_t>(u) - 32768);
                        sb->monoSamples[s] = static_cast<float>(sv) / 32768.0f;
                    } else {
                        const uint8_t u = buf[dataOff + s];
                        const int8_t sv = (ffi == 1) ? static_cast<int8_t>(u) : static_cast<int8_t>(static_cast<int>(u) - 128);
                        sb->monoSamples[s] = static_cast<float>(sv) / 128.0f;
                    }
                }
                ti.engine = SynthEngineMode::LoFiSampler;
                ti.loopSample = (flags & 1) != 0 && loopEnd > loopBeg;
                ti.loopStart = loopBeg;
                ti.loopEnd = std::min<uint32_t>(static_cast<uint32_t>(sb->monoSamples.size()), loopEnd);
                sb->loopEnabled = ti.loopSample;
                sb->loopStart = ti.loopStart;
                sb->loopEnd = ti.loopEnd;
                ti.sampleBuf = sb;
                ti.sustainLvl = 1.0f;
                ti.releaseSec = 0.04f;
            }
        } else if (type >= 2) {
            ti.engine = SynthEngineMode::AdLibOPL2;
            ti.subPatch = (i % kAdLibPatchCount);
        }
    }

    // Patterns
    song.patterns.resize(static_cast<size_t>(patNum));
    for (int p = 0; p < patNum; ++p) {
        song.patterns[p].resize(64, song.numChannels);
        const size_t poff = patPtrs[p];
        if (poff == 0 || poff + 2 > buf.size()) continue;
        const size_t packedLen = rdU16LE(buf.data() + poff);
        size_t cur = poff + 2;
        const size_t end = std::min(buf.size(), poff + 2 + packedLen);
        int row = 0;
        while (cur < end && row < 64) {
            const uint8_t what = buf[cur++];
            if (what == 0) {
                ++row;
                continue;
            }
            const int rawCh = what & 31;
            const int dstCh = chMap[rawCh];
            TrackerCell tc;
            if (what & 32) {
                if (cur + 2 > end) break;
                const uint8_t noteByte = buf[cur++];
                const uint8_t instByte = buf[cur++];
                if (noteByte == 254) tc.note = kTrackerNoteOff;
                else if (noteByte < 254) {
                    const int oct = noteByte >> 4;
                    const int semi = noteByte & 0x0F;
                    tc.note = midiToTrackerNote((oct + 1) * 12 + semi);
                }
                tc.inst = (instByte <= kMaxTrackerInstruments) ? instByte : 0;
            }
            if (what & 64) {
                if (cur >= end) break;
                tc.vol = std::min<uint8_t>(64, buf[cur++]);
            }
            if (what & 128) {
                if (cur + 2 > end) break;
                const uint8_t cmd = buf[cur++];
                const uint8_t param = buf[cur++];
                // Map common S3M commands (A=speed, B=jump, C=break, D=volslide, E/F=pitch, G=porta, H=vibrato, J=arp, T=BPM)
                if (cmd == 1) { tc.fxCmd = 0x0F; tc.fxParam = std::min<uint8_t>(31, param); }
                else if (cmd == 20) { tc.fxCmd = 0x0F; tc.fxParam = std::max<uint8_t>(32, param); }
                else if (cmd == 2) { tc.fxCmd = 0x0B; tc.fxParam = param; }
                else if (cmd == 3) { tc.fxCmd = 0x0D; tc.fxParam = param; }
                else if (cmd == 4) { tc.fxCmd = 0x0A; tc.fxParam = param; }
                else if (cmd == 5) { tc.fxCmd = 0x02; tc.fxParam = param; }
                else if (cmd == 6) { tc.fxCmd = 0x01; tc.fxParam = param; }
                else if (cmd == 7) { tc.fxCmd = 0x03; tc.fxParam = param; }
                else if (cmd == 8) { tc.fxCmd = 0x04; tc.fxParam = param; }
                else if (cmd == 10) { tc.fxCmd = 0x00; tc.fxParam = param; }
            }
            if (dstCh >= 0 && dstCh < song.numChannels) {
                song.patterns[p].at(row, dstCh) = tc;
            }
        }
    }
    return true;
}

// ============================================================================
// .XM Loader (FastTracker II Extended Module)
// ============================================================================
bool loadXmBytes(const std::vector<uint8_t>& buf, TrackerSong& song, std::string& errOut) {
    if (buf.size() < 80 || std::memcmp(buf.data(), "Extended Module: ", 17) != 0) {
        errOut = "Not a valid .XM file.";
        return false;
    }
    song = TrackerSong{};
    song.sourceFormat = "XM";
    song.title = readFixedStr(buf.data() + 17, 20);
    if (song.title.empty()) song.title = "Imported XM";

    const uint32_t hdrSize = rdU32LE(buf.data() + 60);
    const size_t patStartOff = 60 + hdrSize;
    if (patStartOff > buf.size()) {
        errOut = "Truncated .XM header.";
        return false;
    }
    const int songLen = std::clamp<int>(rdU16LE(buf.data() + 64), 1, 256);
    const int rawCh = std::max<int>(1, rdU16LE(buf.data() + 68));
    song.numChannels = std::min(rawCh, kMaxTrackerChannels);
    const int numPatterns = rdU16LE(buf.data() + 70);
    const int numInstruments = rdU16LE(buf.data() + 72);
    song.initialSpeed = std::max<int>(1, rdU16LE(buf.data() + 76));
    song.initialBpm = std::max<int>(32, rdU16LE(buf.data() + 78));

    song.orderList.clear();
    for (int i = 0; i < songLen && 80 + i < static_cast<int>(buf.size()); ++i) {
        song.orderList.push_back(buf[80 + i]);
    }
    if (song.orderList.empty()) song.orderList.push_back(0);

    size_t off = patStartOff;
    song.patterns.resize(static_cast<size_t>(std::max(1, numPatterns)));
    for (auto& pat : song.patterns) pat.resize(64, song.numChannels);
    for (int p = 0; p < numPatterns; ++p) {
        if (off + 9 > buf.size()) break;
        const uint32_t pHdrLen = rdU32LE(buf.data() + off);
        if (pHdrLen < 9 || off + pHdrLen > buf.size()) break;
        const int rows = std::clamp<int>(rdU16LE(buf.data() + off + 5), 1, 256);
        const uint16_t packedSize = rdU16LE(buf.data() + off + 7);
        off += pHdrLen;
        song.patterns[p].resize(rows, song.numChannels);
        if (packedSize == 0 || off + packedSize > buf.size()) {
            off += packedSize;
            continue;
        }
        const size_t end = off + packedSize;
        for (int r = 0; r < rows && off < end; ++r) {
            for (int c = 0; c < rawCh && off < end; ++c) {
                const uint8_t b = buf[off++];
                TrackerCell tc;
                if (b & 0x80) {
                    if (b & 0x01 && off < end) {
                        const uint8_t n = buf[off++];
                        tc.note = (n == 97) ? kTrackerNoteOff : ((n >= 1 && n <= 96) ? n : kTrackerNoteNone);
                    }
                    if (b & 0x02 && off < end) {
                        const uint8_t ins = buf[off++];
                        tc.inst = (ins <= kMaxTrackerInstruments) ? ins : 0;
                    }
                    if (b & 0x04 && off < end) {
                        const uint8_t v = buf[off++];
                        if (v >= 0x10 && v <= 0x50) tc.vol = static_cast<uint8_t>(v - 0x10);
                    }
                    if (b & 0x08 && off < end) tc.fxCmd = buf[off++];
                    if (b & 0x10 && off < end) tc.fxParam = buf[off++];
                } else {
                    tc.note = (b == 97) ? kTrackerNoteOff : ((b >= 1 && b <= 96) ? b : kTrackerNoteNone);
                    if (off + 4 <= end) {
                        const uint8_t ins = buf[off++];
                        tc.inst = (ins <= kMaxTrackerInstruments) ? ins : 0;
                        const uint8_t v = buf[off++];
                        if (v >= 0x10 && v <= 0x50) tc.vol = static_cast<uint8_t>(v - 0x10);
                        tc.fxCmd = buf[off++];
                        tc.fxParam = buf[off++];
                    }
                }
                if (c < song.numChannels) {
                    song.patterns[p].at(r, c) = tc;
                }
            }
        }
        off = end;
    }

    // Instruments
    for (int i = 0; i < numInstruments && off + 29 <= buf.size(); ++i) {
        const uint32_t iHdrSize = rdU32LE(buf.data() + off);
        const std::string iName = readFixedStr(buf.data() + off + 4, 22);
        const int numSamples = rdU16LE(buf.data() + off + 27);
        if (numSamples > 128 || iHdrSize == 0) break;
        uint32_t smpHdrSize = 40;
        if (numSamples > 0 && off + 33 <= buf.size()) {
            smpHdrSize = std::max<uint32_t>(40, rdU32LE(buf.data() + off + 29));
        }
        off += iHdrSize;
        if (off > buf.size()) break;

        struct XmSmpMeta { uint32_t len, loopStart, loopLen; uint8_t vol, type; int8_t fine, relNote; std::string name; };
        std::vector<XmSmpMeta> metas(static_cast<size_t>(numSamples));
        for (int s = 0; s < numSamples; ++s) {
            if (off + smpHdrSize > buf.size()) break;
            metas[s].len = rdU32LE(buf.data() + off);
            metas[s].loopStart = rdU32LE(buf.data() + off + 4);
            metas[s].loopLen = rdU32LE(buf.data() + off + 8);
            metas[s].vol = std::min<uint8_t>(64, buf[off + 12]);
            metas[s].fine = static_cast<int8_t>(buf[off + 13]);
            metas[s].type = buf[off + 14];
            metas[s].relNote = static_cast<int8_t>(buf[off + 16]);
            metas[s].name = readFixedStr(buf.data() + off + 18, 22);
            off += smpHdrSize;
        }
        for (int s = 0; s < numSamples; ++s) {
            const uint32_t byteLen = metas[s].len;
            const size_t avail = std::min<size_t>(byteLen, buf.size() - std::min(off, buf.size()));
            if (s == 0 && i < kMaxTrackerInstruments) {
                auto& ti = song.instruments[static_cast<size_t>(i + 1)];
                ti.name = !iName.empty() ? iName : (!metas[0].name.empty() ? metas[0].name : ("XM Inst " + std::to_string(i + 1)));
                ti.defaultVolume = static_cast<float>(metas[0].vol) / 64.0f;
                ti.sampleRootMidi = std::clamp(60 - static_cast<int>(metas[0].relNote), 12, 108);
                ti.fineTuneSemis = static_cast<float>(metas[0].fine) / 128.0f;
                const bool is16 = (metas[0].type & 16) != 0;
                ti.sampleBits = is16 ? 16 : 8;
                if (avail > 0) {
                    auto sb = std::make_shared<SamplerBuffer>();
                    sb->sampleRate = 8363;
                    sb->fileName = ti.name;
sb->rootMidi = ti.sampleRootMidi;
sb->nativeBits = ti.sampleBits;
                    if (is16) {
                        const size_t cnt = avail / 2;
                        sb->monoSamples.resize(cnt);
                        int16_t acc = 0;
                        for (size_t k = 0; k < cnt; ++k) {
                            acc = static_cast<int16_t>(acc + static_cast<int16_t>(rdU16LE(buf.data() + off + k * 2)));
                            sb->monoSamples[k] = static_cast<float>(acc) / 32768.0f;
                        }
                        ti.loopStart = metas[0].loopStart / 2;
                        ti.loopEnd = (metas[0].loopStart + metas[0].loopLen) / 2;
                    } else {
                        sb->monoSamples.resize(avail);
                        int8_t acc = 0;
                        for (size_t k = 0; k < avail; ++k) {
                            acc = static_cast<int8_t>(acc + static_cast<int8_t>(buf[off + k]));
                            sb->monoSamples[k] = static_cast<float>(acc) / 128.0f;
                        }
                        ti.loopStart = metas[0].loopStart;
                        ti.loopEnd = metas[0].loopStart + metas[0].loopLen;
                    }
                    ti.engine = SynthEngineMode::LoFiSampler;
                    ti.loopSample = (metas[0].type & 3) != 0 && metas[0].loopLen > 2;
                    ti.loopEnd = std::min<uint32_t>(static_cast<uint32_t>(sb->monoSamples.size()), ti.loopEnd);
                    sb->loopEnabled = ti.loopSample;
                    sb->loopStart = ti.loopStart;
                    sb->loopEnd = ti.loopEnd;
                    ti.sampleBuf = sb;
                    ti.sustainLvl = 1.0f;
                    ti.releaseSec = 0.05f;
                }
            }
            off += avail;
        }
    }
    return true;
}

// ============================================================================
// .IT Loader (Impulse Tracker)
// ============================================================================
bool loadItBytes(const std::vector<uint8_t>& buf, TrackerSong& song, std::string& errOut) {
    if (buf.size() < 192 || std::memcmp(buf.data(), "IMPM", 4) != 0) {
        errOut = "Not a valid .IT file.";
        return false;
    }
    song = TrackerSong{};
    song.sourceFormat = "IT";
    song.title = readFixedStr(buf.data() + 4, 26);
    if (song.title.empty()) song.title = "Imported IT";

    const int ordNum = rdU16LE(buf.data() + 32);
    const int insNum = rdU16LE(buf.data() + 34);
    const int smpNum = rdU16LE(buf.data() + 36);
    const int patNum = rdU16LE(buf.data() + 38);
    song.initialSpeed = std::max<int>(1, buf[50]);
    song.initialBpm = std::max<int>(32, buf[51]);
    song.numChannels = 8;

    size_t off = 192;
    if (off + static_cast<size_t>(ordNum) + static_cast<size_t>(insNum + smpNum + patNum) * 4 > buf.size()) {
        errOut = "Truncated .IT header.";
        return false;
    }
    song.orderList.clear();
    for (int i = 0; i < ordNum; ++i) {
        const uint8_t o = buf[off + i];
        if (o == 255) break;
        if (o < 254 && o < patNum) song.orderList.push_back(o);
    }
    if (song.orderList.empty()) song.orderList.push_back(0);
    off += static_cast<size_t>(ordNum);
    off += static_cast<size_t>(insNum) * 4u; // skip instrument offsets, use sample headers directly

    std::vector<uint32_t> smpPtrs(smpNum), patPtrs(patNum);
    for (int i = 0; i < smpNum; ++i) { smpPtrs[i] = rdU32LE(buf.data() + off); off += 4; }
    for (int i = 0; i < patNum; ++i) { patPtrs[i] = rdU32LE(buf.data() + off); off += 4; }

    // Samples
    for (int i = 0; i < std::min(smpNum, kMaxTrackerInstruments); ++i) {
        const size_t soff = smpPtrs[i];
        if (soff == 0 || soff + 80 > buf.size() || std::memcmp(buf.data() + soff, "IMPS", 4) != 0) continue;
        auto& ti = song.instruments[static_cast<size_t>(i + 1)];
        ti.name = readFixedStr(buf.data() + soff + 20, 26);
        if (ti.name.empty()) ti.name = "IT Sample " + std::to_string(i + 1);
        const uint8_t flags = buf[soff + 18];
        const uint8_t cvt = buf[soff + 46];
        const uint8_t vol = std::min<uint8_t>(64, buf[soff + 19]);
        const uint32_t len = rdU32LE(buf.data() + soff + 48);
        const uint32_t loopBeg = rdU32LE(buf.data() + soff + 52);
        const uint32_t loopEnd = rdU32LE(buf.data() + soff + 56);
        const uint32_t c5spd = std::max<uint32_t>(2000, rdU32LE(buf.data() + soff + 60));
        const uint32_t dataOff = rdU32LE(buf.data() + soff + 72);
        const bool is16 = (flags & 2) != 0;
        const bool compressed = (flags & 8) != 0;
        const bool isSigned = (cvt & 1) != 0;
        ti.defaultVolume = static_cast<float>(vol) / 64.0f;
        ti.sampleRootMidi = 60;
        ti.sampleBits = is16 ? 16 : 8;

        if (!compressed && len > 0 && dataOff < buf.size()) {
            auto sb = std::make_shared<SamplerBuffer>();
            sb->sampleRate = static_cast<int>(c5spd);
            sb->fileName = ti.name;
sb->rootMidi = ti.sampleRootMidi;
sb->nativeBits = ti.sampleBits;
            const size_t cnt = std::min<size_t>(len, (buf.size() - dataOff) / (is16 ? 2u : 1u));
            sb->monoSamples.resize(cnt);
            for (size_t s = 0; s < cnt; ++s) {
                if (is16) {
                    const uint16_t u = rdU16LE(buf.data() + dataOff + s * 2);
                    const int16_t sv = isSigned ? static_cast<int16_t>(u) : static_cast<int16_t>(static_cast<int32_t>(u) - 32768);
                    sb->monoSamples[s] = static_cast<float>(sv) / 32768.0f;
                } else {
                    const uint8_t u = buf[dataOff + s];
                    const int8_t sv = isSigned ? static_cast<int8_t>(u) : static_cast<int8_t>(static_cast<int>(u) - 128);
                    sb->monoSamples[s] = static_cast<float>(sv) / 128.0f;
                }
            }
            ti.engine = SynthEngineMode::LoFiSampler;
            ti.loopSample = (flags & 16) != 0 && loopEnd > loopBeg;
            ti.loopStart = loopBeg;
            ti.loopEnd = std::min<uint32_t>(static_cast<uint32_t>(sb->monoSamples.size()), loopEnd);
            sb->loopEnabled = ti.loopSample;
            sb->loopStart = ti.loopStart;
            sb->loopEnd = ti.loopEnd;
            ti.sampleBuf = sb;
            ti.sustainLvl = 1.0f;
            ti.releaseSec = 0.04f;
        }
    }

    // Patterns
    song.patterns.resize(static_cast<size_t>(std::max(1, patNum)));
    for (auto& pat : song.patterns) pat.resize(64, kMaxTrackerChannels);
    int maxChSeen = 8;
    for (int p = 0; p < patNum; ++p) {
        const size_t poff = patPtrs[p];
        if (poff == 0 || poff + 8 > buf.size()) {
            song.patterns[p].resize(64, song.numChannels);
            continue;
        }
        const uint16_t packedLen = rdU16LE(buf.data() + poff);
        const int rows = std::clamp<int>(rdU16LE(buf.data() + poff + 2), 1, 256);
        song.patterns[p].resize(rows, kMaxTrackerChannels);
        size_t cur = poff + 8;
        const size_t end = std::min(buf.size(), cur + packedLen);
        std::array<uint8_t, 64> lastMask{};
        std::array<TrackerCell, 64> lastCell{};
        int row = 0;
        while (cur < end && row < rows) {
            const uint8_t chVar = buf[cur++];
            if (chVar == 0) {
                ++row;
                continue;
            }
            const int ch = (chVar - 1) & 63;
            if (ch < kMaxTrackerChannels) maxChSeen = std::max(maxChSeen, ch + 1);
            uint8_t mask = (ch < 64) ? lastMask[ch] : 0;
            if (chVar & 128) {
                if (cur >= end) break;
                mask = buf[cur++];
                if (ch < 64) lastMask[ch] = mask;
            }
            TrackerCell tc;
            if (mask & 1) {
                if (cur >= end) break;
                const uint8_t n = buf[cur++];
                tc.note = (n == 254 || n == 255) ? kTrackerNoteOff : midiToTrackerNote(n + 12);
                if (ch < 64) lastCell[ch].note = tc.note;
            } else if (mask & 16 && ch < 64) tc.note = lastCell[ch].note;

            if (mask & 2) {
                if (cur >= end) break;
                const uint8_t ins = buf[cur++];
                tc.inst = (ins <= kMaxTrackerInstruments) ? ins : 0;
                if (ch < 64) lastCell[ch].inst = tc.inst;
            } else if (mask & 32 && ch < 64) tc.inst = lastCell[ch].inst;

            if (mask & 4) {
                if (cur >= end) break;
                const uint8_t v = buf[cur++];
                if (v <= 64) tc.vol = v;
                if (ch < 64) lastCell[ch].vol = tc.vol;
            } else if (mask & 64 && ch < 64) tc.vol = lastCell[ch].vol;

            if (mask & 8) {
                if (cur + 2 > end) break;
                const uint8_t cmd = buf[cur++];
                const uint8_t param = buf[cur++];
                if (cmd == 1) { tc.fxCmd = 0x0F; tc.fxParam = std::min<uint8_t>(31, param); }
                else if (cmd == 20) { tc.fxCmd = 0x0F; tc.fxParam = std::max<uint8_t>(32, param); }
                else if (cmd == 2) { tc.fxCmd = 0x0B; tc.fxParam = param; }
                else if (cmd == 3) { tc.fxCmd = 0x0D; tc.fxParam = param; }
                else if (cmd == 5) { tc.fxCmd = 0x02; tc.fxParam = param; }
                else if (cmd == 6) { tc.fxCmd = 0x01; tc.fxParam = param; }
                else if (cmd == 7) { tc.fxCmd = 0x03; tc.fxParam = param; }
                else if (cmd == 8) { tc.fxCmd = 0x04; tc.fxParam = param; }
                else if (cmd == 10) { tc.fxCmd = 0x00; tc.fxParam = param; }
                if (ch < 64) { lastCell[ch].fxCmd = tc.fxCmd; lastCell[ch].fxParam = tc.fxParam; }
            } else if (mask & 128 && ch < 64) {
                tc.fxCmd = lastCell[ch].fxCmd;
                tc.fxParam = lastCell[ch].fxParam;
            }
            if (ch < kMaxTrackerChannels) song.patterns[p].at(row, ch) = tc;
        }
    }
    song.numChannels = std::clamp(maxChSeen, 4, kMaxTrackerChannels);
    for (auto& pat : song.patterns) {
        TrackerPattern trimmed;
        trimmed.resize(pat.rows, song.numChannels);
        for (int r = 0; r < pat.rows; ++r) {
            for (int c = 0; c < song.numChannels; ++c) {
                trimmed.at(r, c) = pat.at(r, c);
            }
        }
        pat = std::move(trimmed);
    }
    return true;
}

} // namespace

// ============================================================================
// Formatting & Defaults
// ============================================================================
void formatTrackerNote(uint8_t note, char out[4]) {
    if (note == kTrackerNoteNone) {
        std::memcpy(out, "---", 4);
        return;
    }
    if (note == kTrackerNoteOff) {
        std::memcpy(out, "===", 4);
        return;
    }
    static const char* kNames[12] = {"C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"};
    const int n0 = static_cast<int>(note) - 1;
    const int semi = n0 % 12;
    const int oct = std::clamp(n0 / 12, 0, 9);
    out[0] = kNames[semi][0];
    out[1] = kNames[semi][1];
    out[2] = static_cast<char>('0' + oct);
    out[3] = '\0';
}

void formatTrackerFx(uint8_t cmd, uint8_t param, char out[4]) {
    if (cmd == 0 && param == 0) {
        std::memcpy(out, "...", 4);
        return;
    }
    const char c = (cmd < 10) ? static_cast<char>('0' + cmd) : static_cast<char>('A' + std::min<int>(cmd - 10, 25));
    std::snprintf(out, 4, "%c%02X", c, static_cast<unsigned>(param));
}

TrackerSong::TrackerSong() {
    initDefaultSong();
}

void TrackerSong::initDefaultSong() {
    title = "PixelWave Tracker Song";
    sourceFormat = "PWTRK";
    numChannels = 8;
    initialSpeed = 6;
    initialBpm = 125;
    orderList = {0};
    patterns.resize(1);
    patterns[0].resize(64, numChannels);
    channelMuted.fill(false);
    channelSolo.fill(false);

    instruments[1].name = "Chip Pulse Lead";
    instruments[1].engine = SynthEngineMode::Chiptune;
    instruments[1].waveform = static_cast<int>(WaveformType::Square);

    instruments[2].name = "C64 SID Bass";
    instruments[2].engine = SynthEngineMode::C64SID;
    instruments[2].waveform = 4; // Tri+Saw

    instruments[3].name = "Genesis Slap Bass";
    instruments[3].engine = SynthEngineMode::GenesisYM2612;
    instruments[3].subPatch = 0;

    instruments[4].name = "AdLib E-Piano";
    instruments[4].engine = SynthEngineMode::AdLibOPL2;
    instruments[4].subPatch = 4;

    instruments[5].name = "Karplus Plucked";
    instruments[5].engine = SynthEngineMode::KarplusString;

    instruments[6].name = "Wavetable Pad";
    instruments[6].engine = SynthEngineMode::WavetableMorph;
    instruments[6].subPatch = 0;

    instruments[7].name = "SAM Retro Voice";
    instruments[7].engine = SynthEngineMode::SamTTS;
    instruments[7].samText = "PIXELWAVE";

    instruments[8].name = "AdLib Kick/Snare";
    instruments[8].engine = SynthEngineMode::AdLibOPL2;
    instruments[8].subPatch = 128;
}

// ============================================================================
// Unified Loader + PWTRK Save + MOD Export
// ============================================================================
bool loadTrackerFile(const std::string& path, TrackerSong& outSong, std::string& errOut) {
    std::vector<uint8_t> buf;
    if (!readFileBytes(path, buf, errOut)) return false;

    const std::string ext = toLowerExt(path);
    // Magic byte auto-detection first
    if (buf.size() >= 17 && std::memcmp(buf.data(), "Extended Module: ", 17) == 0) {
        return loadXmBytes(buf, outSong, errOut);
    }
    if (buf.size() >= 48 && std::memcmp(buf.data() + 44, "SCRM", 4) == 0) {
        return loadS3mBytes(buf, outSong, errOut);
    }
    if (buf.size() >= 4 && std::memcmp(buf.data(), "IMPM", 4) == 0) {
        return loadItBytes(buf, outSong, errOut);
    }
    if (!buf.empty() && (buf[0] == '{' || ext == ".pwtrk" || ext == ".json")) {
        try {
            const auto j = nlohmann::json::parse(buf.begin(), buf.end());
            TrackerSong s;
            s.sourceFormat = "PWTRK";
            s.title = j.value("title", "PixelWave Tracker Song");
            s.numChannels = std::clamp(j.value("numChannels", 8), 1, kMaxTrackerChannels);
            s.initialSpeed = std::clamp(j.value("initialSpeed", 6), 1, 31);
            s.initialBpm = std::clamp(j.value("initialBpm", 125), 32, 255);
            if (j.contains("orderList") && j["orderList"].is_array() && !j["orderList"].empty()) {
                s.orderList = j["orderList"].get<std::vector<int>>();
            }
            if (j.contains("patterns") && j["patterns"].is_array() && !j["patterns"].empty()) {
                s.patterns.clear();
                for (const auto& pj : j["patterns"]) {
                    TrackerPattern pat;
                    pat.resize(pj.value("rows", 64), s.numChannels);
                    if (pj.contains("cells") && pj["cells"].is_array()) {
                        for (const auto& cj : pj["cells"]) {
                            const int r = cj.value("r", -1);
                            const int c = cj.value("c", -1);
                            if (r >= 0 && r < pat.rows && c >= 0 && c < pat.channels) {
                                auto& cell = pat.at(r, c);
                                cell.note = static_cast<uint8_t>(cj.value("n", 0));
                                cell.inst = static_cast<uint8_t>(cj.value("i", 0));
                                cell.vol = static_cast<uint8_t>(cj.value("v", 255));
                                cell.fxCmd = static_cast<uint8_t>(cj.value("f", 0));
                                cell.fxParam = static_cast<uint8_t>(cj.value("p", 0));
                            }
                        }
                    }
                    s.patterns.push_back(std::move(pat));
                }
            }
            if (j.contains("instruments") && j["instruments"].is_array()) {
                for (const auto& ij : j["instruments"]) {
                    const int slot = ij.value("slot", 0);
                    if (slot < 1 || slot > kMaxTrackerInstruments) continue;
                    auto& ti = s.instruments[static_cast<size_t>(slot)];
                    ti.name = ij.value("name", ti.name);
                    ti.engine = static_cast<SynthEngineMode>(std::clamp(ij.value("engine", 0), 0, static_cast<int>(SynthEngineMode::Count) - 1));
                    ti.subPatch = ij.value("subPatch", 0);
                    ti.waveform = ij.value("waveform", 0);
                    ti.samText = ij.value("samText", std::string("HELLO"));
                    ti.sampleRootMidi = ij.value("sampleRootMidi", 60);
                    ti.sampleBits = ij.value("sampleBits", 8);
                    ti.fineTuneSemis = ij.value("fineTuneSemis", 0.0f);
                    ti.defaultVolume = ij.value("defaultVolume", 1.0f);
                    ti.loopSample = ij.value("loopSample", false);
                    ti.loopStart = ij.value("loopStart", 0u);
                    ti.loopEnd = ij.value("loopEnd", 0u);
                    ti.attackSec = ij.value("attackSec", 0.005f);
                    ti.decaySec = ij.value("decaySec", 0.15f);
                    ti.sustainLvl = ij.value("sustainLvl", 0.7f);
                    ti.releaseSec = ij.value("releaseSec", 0.12f);
                    ti.fxChorus = ij.value("fxChorus", 0.0f);
                    ti.fxDelay = ij.value("fxDelay", 0.0f);
                    ti.fxReverb = ij.value("fxReverb", 0.0f);
                    ti.fxCrush = ij.value("fxCrush", 0.0f);
                    if (ij.contains("pcmB64") && ij["pcmB64"].is_string()) {
                        const auto raw = base64Decode(ij["pcmB64"].get<std::string>());
                        if (raw.size() >= sizeof(int16_t)) {
                            auto sb = std::make_shared<SamplerBuffer>();
                            sb->fileName = ti.name;
sb->rootMidi = ti.sampleRootMidi;
sb->nativeBits = ti.sampleBits;
                            sb->sampleRate = ij.value("sampleRate", 8363);
                            const size_t cnt = raw.size() / sizeof(int16_t);
                            sb->monoSamples.resize(cnt);
                            for (size_t k = 0; k < cnt; ++k) {
                                const int16_t sv = static_cast<int16_t>(rdU16LE(raw.data() + k * 2));
                                sb->monoSamples[k] = static_cast<float>(sv) / 32768.0f;
                            }
                            sb->loopEnabled = ti.loopSample;
                            sb->loopStart = ti.loopStart;
                            sb->loopEnd = ti.loopEnd;
                            ti.sampleBuf = sb;
                        }
                    }
                }
            }
            outSong = std::move(s);
            return true;
        } catch (const std::exception& e) {
            errOut = std::string("Invalid .pwtrk JSON: ") + e.what();
            return false;
        }
    }
    return loadModBytes(buf, outSong, errOut);
}

bool saveTrackerPwtrk(const std::string& path, const TrackerSong& song, std::string& errOut) {
    try {
        nlohmann::json j;
        j["format"] = "PWTRK";
        j["version"] = 1;
        j["title"] = song.title;
        j["numChannels"] = song.numChannels;
        j["initialSpeed"] = song.initialSpeed;
        j["initialBpm"] = song.initialBpm;
        j["orderList"] = song.orderList;

        nlohmann::json pats = nlohmann::json::array();
        for (const auto& pat : song.patterns) {
            nlohmann::json pj;
            pj["rows"] = pat.rows;
            nlohmann::json cells = nlohmann::json::array();
            for (int r = 0; r < pat.rows; ++r) {
                for (int c = 0; c < pat.channels; ++c) {
                    const auto& cell = pat.at(r, c);
                    if (cell.note == 0 && cell.inst == 0 && cell.vol == 255 && cell.fxCmd == 0 && cell.fxParam == 0) continue;
                    cells.push_back({{"r", r}, {"c", c}, {"n", cell.note}, {"i", cell.inst}, {"v", cell.vol}, {"f", cell.fxCmd}, {"p", cell.fxParam}});
                }
            }
            pj["cells"] = std::move(cells);
            pats.push_back(std::move(pj));
        }
        j["patterns"] = std::move(pats);

        nlohmann::json insts = nlohmann::json::array();
        for (int i = 1; i <= kMaxTrackerInstruments; ++i) {
            const auto& ti = song.instruments[static_cast<size_t>(i)];
            nlohmann::json ij;
            ij["slot"] = i;
            ij["name"] = ti.name;
            ij["engine"] = static_cast<int>(ti.engine);
            ij["subPatch"] = ti.subPatch;
            ij["waveform"] = ti.waveform;
            ij["samText"] = ti.samText;
            ij["sampleRootMidi"] = ti.sampleRootMidi;
            ij["sampleBits"] = ti.sampleBits;
            ij["fineTuneSemis"] = ti.fineTuneSemis;
            ij["defaultVolume"] = ti.defaultVolume;
            ij["loopSample"] = ti.loopSample;
            ij["loopStart"] = ti.loopStart;
            ij["loopEnd"] = ti.loopEnd;
            ij["attackSec"] = ti.attackSec;
            ij["decaySec"] = ti.decaySec;
            ij["sustainLvl"] = ti.sustainLvl;
            ij["releaseSec"] = ti.releaseSec;
            ij["fxChorus"] = ti.fxChorus;
            ij["fxDelay"] = ti.fxDelay;
            ij["fxReverb"] = ti.fxReverb;
            ij["fxCrush"] = ti.fxCrush;
            if (ti.sampleBuf && !ti.sampleBuf->monoSamples.empty()) {
                std::vector<uint8_t> pcm16(ti.sampleBuf->monoSamples.size() * 2);
                for (size_t k = 0; k < ti.sampleBuf->monoSamples.size(); ++k) {
                    const int32_t v = std::clamp(static_cast<int32_t>(std::lround(ti.sampleBuf->monoSamples[k] * 32767.0f)), -32768, 32767);
                    const uint16_t u = static_cast<uint16_t>(static_cast<int16_t>(v));
                    pcm16[k * 2] = static_cast<uint8_t>(u & 0xFF);
                    pcm16[k * 2 + 1] = static_cast<uint8_t>((u >> 8) & 0xFF);
                }
                ij["sampleRate"] = ti.sampleBuf->sampleRate;
                ij["pcmB64"] = base64Encode(pcm16.data(), pcm16.size());
            }
            insts.push_back(std::move(ij));
        }
        j["instruments"] = std::move(insts);

        const std::filesystem::path fp(path);
        if (fp.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(fp.parent_path(), ec);
        }
        std::ofstream out(path, std::ios::binary);
        if (!out) {
            errOut = "Cannot write file: " + path;
            return false;
        }
        out << j.dump(2);
        return static_cast<bool>(out);
    } catch (const std::exception& e) {
        errOut = std::string("Save failed: ") + e.what();
        return false;
    }
}

bool exportTrackerMod(const std::string& path, const TrackerSong& song, std::string& errOut) {
    const int ch = (song.numChannels <= 4) ? 4 : 8;
    const std::filesystem::path fp(path);
    if (fp.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(fp.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        errOut = "Cannot write .MOD file: " + path;
        return false;
    }
    auto writeFixed = [&](const std::string& s, size_t len) {
        for (size_t i = 0; i < len; ++i) {
            const char c = (i < s.size()) ? s[i] : '\0';
            out.put(c);
        }
    };
    writeFixed(song.title, 20);

    // 31 sample headers
    for (int i = 1; i <= 31; ++i) {
        const auto& ti = song.instruments[static_cast<size_t>(i)];
        writeFixed(ti.name, 22);
        uint32_t lenWords = 0;
        uint32_t loopBegWords = 0;
        uint32_t loopLenWords = 1;
        if (ti.sampleBuf && !ti.sampleBuf->monoSamples.empty()) {
            lenWords = static_cast<uint32_t>(std::min<size_t>(65535u, ti.sampleBuf->monoSamples.size() / 2));
            if (ti.loopSample && ti.loopEnd > ti.loopStart) {
                loopBegWords = ti.loopStart / 2;
                loopLenWords = std::max<uint32_t>(1, (ti.loopEnd - ti.loopStart) / 2);
            }
        }
        out.put(static_cast<char>((lenWords >> 8) & 0xFF));
        out.put(static_cast<char>(lenWords & 0xFF));
        out.put(0); // finetune
        out.put(static_cast<char>(std::clamp(static_cast<int>(std::lround(ti.defaultVolume * 64.0f)), 0, 64)));
        out.put(static_cast<char>((loopBegWords >> 8) & 0xFF));
        out.put(static_cast<char>(loopBegWords & 0xFF));
        out.put(static_cast<char>((loopLenWords >> 8) & 0xFF));
        out.put(static_cast<char>(loopLenWords & 0xFF));
    }

    const int ordCount = std::clamp(static_cast<int>(song.orderList.size()), 1, 128);
    out.put(static_cast<char>(ordCount));
    out.put(127);
    int maxPat = 0;
    for (int i = 0; i < 128; ++i) {
        const int p = (i < ordCount) ? std::clamp(song.orderList[static_cast<size_t>(i)], 0, 127) : 0;
        out.put(static_cast<char>(p));
        maxPat = std::max(maxPat, p);
    }
    const char* tag = (ch == 4) ? "M.K." : "8CHN";
    out.write(tag, 4);

    const int patCount = std::min(128, std::max(maxPat + 1, static_cast<int>(song.patterns.size())));
    for (int p = 0; p < patCount; ++p) {
        const auto& pat = (p < static_cast<int>(song.patterns.size())) ? song.patterns[static_cast<size_t>(p)] : TrackerPattern{};
        for (int r = 0; r < 64; ++r) {
            for (int c = 0; c < ch; ++c) {
                uint8_t b[4]{0, 0, 0, 0};
                if (r < pat.rows && c < pat.channels) {
                    const auto& cell = pat.at(r, c);
                    uint16_t period = 0;
                    if (cell.note >= 1 && cell.note <= 96) {
                        const int midi = trackerNoteToMidi(cell.note);
                        const int idx = std::clamp(midi - 36, 0, 35); // C-2..B-4
                        period = kModPeriods[idx];
                    }
                    const uint8_t inst = (cell.inst <= 31) ? cell.inst : 0;
                    b[0] = static_cast<uint8_t>((inst & 0xF0) | ((period >> 8) & 0x0F));
                    b[1] = static_cast<uint8_t>(period & 0xFF);
                    b[2] = static_cast<uint8_t>(((inst & 0x0F) << 4) | (cell.fxCmd & 0x0F));
                    b[3] = cell.fxParam;
                }
                out.write(reinterpret_cast<const char*>(b), 4);
            }
        }
    }

    for (int i = 1; i <= 31; ++i) {
        const auto& ti = song.instruments[static_cast<size_t>(i)];
        if (ti.sampleBuf && !ti.sampleBuf->monoSamples.empty()) {
            const size_t nBytes = (std::min<size_t>(65535u, ti.sampleBuf->monoSamples.size() / 2)) * 2;
            for (size_t k = 0; k < nBytes; ++k) {
                const int s = std::clamp(static_cast<int>(std::lround(ti.sampleBuf->monoSamples[k] * 127.0f)), -128, 127);
                out.put(static_cast<char>(static_cast<int8_t>(s)));
            }
        }
    }
    return static_cast<bool>(out);
}

// ============================================================================
// Bidirectional MIDI <-> Tracker Converters
// ============================================================================
bool convertMidiToTracker(const MidiSong& midi, TrackerSong& outSong) {
    if (midi.events.empty()) return false;

    outSong = TrackerSong{};
    outSong.sourceFormat = "MIDI->TRK";
    outSong.title = midi.title.empty() ? "MIDI Converted" : midi.title;
    outSong.initialBpm = 150;
    outSong.initialSpeed = 3; // 20 rows/sec (50 ms per row)
    constexpr double kRowsPerSec = 20.0;
    constexpr int kRowsPerPat = 64;

    const int totalRows = std::max(kRowsPerPat, static_cast<int>(std::ceil(midi.durationSec * kRowsPerSec)) + 4);
    const int numPats = std::min(128, (totalRows + kRowsPerPat - 1) / kRowsPerPat);
    outSong.numChannels = kMaxTrackerChannels; // Full 16 channels to avoid chord drops
    outSong.patterns.resize(static_cast<size_t>(numPats));
    for (auto& pat : outSong.patterns) pat.resize(kRowsPerPat, outSong.numChannels);
    outSong.orderList.clear();
    for (int p = 0; p < numPats; ++p) outSong.orderList.push_back(p);

    // Track per-MIDI-channel program -> instrument slot (1..32)
    std::array<int, 16> chProgram{};
    std::array<int, 134> progToSlot{};
    progToSlot.fill(0);
    int nextSlot = 1;

    auto gmDrumToAdLibPatch = [](uint8_t note) -> int {
        if (note == 35 || note == 36) return 128; // Bass Drum
        if (note == 38 || note == 40) return 129; // Snare Drum
        if (note == 41 || note == 43 || note == 45 || note == 47 || note == 48 || note == 50) return 130; // Tom
        if (note == 49 || note == 51 || note == 52 || note == 55 || note == 57 || note == 59) return 131; // Cymbal
        return 132; // Hi-Hat / Misc Perc
    };

    auto getSlotFor = [&](uint8_t midiCh, uint8_t prog, uint8_t note) -> int {
        const int key = (midiCh == 9) ? gmDrumToAdLibPatch(note) : static_cast<int>(prog & 0x7F);
        if (progToSlot[static_cast<size_t>(key)] > 0) return progToSlot[static_cast<size_t>(key)];
        if (nextSlot > kMaxTrackerInstruments) return 1;
        const int slot = nextSlot++;
        progToSlot[static_cast<size_t>(key)] = slot;
        auto& ti = outSong.instruments[static_cast<size_t>(slot)];
        ti.engine = SynthEngineMode::AdLibOPL2;
        ti.subPatch = std::clamp(key, 0, kAdLibPatchCount - 1);
        ti.name = getAdLibPatch(ti.subPatch).name;
        ti.defaultVolume = 0.92f;
        return slot;
    };

    // Active tracker channel allocation per (midiCh, note) for polyphonic chords
    struct ActiveVoice { bool used = false; uint8_t midiCh = 0; uint8_t note = 0; };
    std::array<ActiveVoice, kMaxTrackerChannels> voices{};

    for (const auto& ev : midi.events) {
        if (ev.type == 0xC0) {
            chProgram[ev.channel & 0x0F] = ev.data1 & 0x7F;
            continue;
        }
        const int globalRow = std::clamp(static_cast<int>(std::lround(ev.timeSec * kRowsPerSec)), 0, numPats * kRowsPerPat - 1);
        const int patIdx = globalRow / kRowsPerPat;
        const int row = globalRow % kRowsPerPat;
        auto& pat = outSong.patterns[static_cast<size_t>(patIdx)];

        if (ev.type == 0x90 && ev.data2 > 0) {
            int chosenCh = -1;
            for (int c = 0; c < outSong.numChannels; ++c) {
                if (!voices[static_cast<size_t>(c)].used && pat.at(row, c).note == kTrackerNoteNone) {
                    chosenCh = c;
                    break;
                }
            }
            if (chosenCh < 0) {
                for (int c = 0; c < outSong.numChannels; ++c) {
                    if (pat.at(row, c).note == kTrackerNoteNone) {
                        chosenCh = c;
                        break;
                    }
                }
            }
            if (chosenCh < 0) chosenCh = ev.channel % outSong.numChannels;

            voices[static_cast<size_t>(chosenCh)] = {true, ev.channel, ev.data1};
            auto& cell = pat.at(row, chosenCh);
            cell.note = midiToTrackerNote(ev.data1);
            cell.inst = static_cast<uint8_t>(getSlotFor(ev.channel, static_cast<uint8_t>(chProgram[ev.channel & 0x0F]), ev.data1));
            cell.vol = static_cast<uint8_t>(std::clamp(static_cast<int>(ev.data2) * 64 / 127, 1, 64));
        } else if (ev.type == 0x80 || (ev.type == 0x90 && ev.data2 == 0)) {
            for (int c = 0; c < outSong.numChannels; ++c) {
                if (voices[static_cast<size_t>(c)].used &&
                    voices[static_cast<size_t>(c)].midiCh == ev.channel &&
                    voices[static_cast<size_t>(c)].note == ev.data1) {
                    voices[static_cast<size_t>(c)].used = false;
                    int offRow = row;
                    int offPat = patIdx;
                    if (outSong.patterns[static_cast<size_t>(offPat)].at(offRow, c).note != kTrackerNoteNone) {
                        ++offRow;
                        if (offRow >= kRowsPerPat) { offRow = 0; ++offPat; }
                    }
                    if (offPat < numPats && outSong.patterns[static_cast<size_t>(offPat)].at(offRow, c).note == kTrackerNoteNone) {
                        outSong.patterns[static_cast<size_t>(offPat)].at(offRow, c).note = kTrackerNoteOff;
                    }
                    break;
                }
            }
        }
    }
    return true;
}

bool convertTrackerToMidi(const TrackerSong& song, MidiSong& outMidi) {
    if (song.orderList.empty() || song.patterns.empty()) return false;

    outMidi = MidiSong{};
    outMidi.title = song.title.empty() ? "Tracker Song" : song.title;

    int speed = std::max(1, song.initialSpeed);
    int bpm = std::max(32, song.initialBpm);
    double timeSec = 0.0;

    std::array<int, kMaxTrackerChannels> activeNotes{};
    activeNotes.fill(-1);
    std::array<uint8_t, kMaxTrackerChannels> activeCh{};
    activeCh.fill(0);
    std::array<int, kMaxTrackerChannels> chInst{};
    chInst.fill(1);
    std::array<int, kMaxTrackerChannels> chProgSent{};
    chProgSent.fill(-1);

    auto mapInstToGm = [&](const TrackerInstrument& ti, int& outProg, bool& outIsDrum, int& outDrumNote) {
        outIsDrum = false;
        outDrumNote = 36;
        std::string low;
        for (unsigned char ch : ti.name) low.push_back(static_cast<char>(std::tolower(ch)));
        auto has = [&](const char* w) { return low.find(w) != std::string::npos; };

        if (ti.engine == SynthEngineMode::AdLibOPL2) {
            if (ti.subPatch >= 128) {
                outIsDrum = true;
                static constexpr int kAdlDrumNotes[5] = {36, 38, 45, 49, 42};
                outDrumNote = kAdlDrumNotes[std::clamp(ti.subPatch - 128, 0, 4)];
                outProg = 0;
                return;
            }
            outProg = std::clamp(ti.subPatch, 0, 127);
            return;
        }
        if (ti.engine == SynthEngineMode::GenesisYM2612) {
            static constexpr int kYmToGm[16] = {36, 62, 4, 81, 98, 16, 30, 89, 38, 6, 48, 114, 12, 52, 45, 38};
            const int idx = std::clamp(ti.subPatch, 0, 15);
            if (idx >= 14) { outIsDrum = true; outDrumNote = kYmToGm[idx]; outProg = 0; return; }
            outProg = kYmToGm[idx];
            return;
        }
        if (ti.engine == SynthEngineMode::LoFiSampler) {
            if (has("kick") || has("bd") || has("bassdr")) { outIsDrum = true; outDrumNote = 36; outProg = 0; return; }
            if (has("snare") || has("sd")) { outIsDrum = true; outDrumNote = 38; outProg = 0; return; }
            if (has("hat") || has("hh")) { outIsDrum = true; outDrumNote = 42; outProg = 0; return; }
            if (has("cym") || has("crash") || has("ride")) { outIsDrum = true; outDrumNote = 49; outProg = 0; return; }
            if (has("tom")) { outIsDrum = true; outDrumNote = 45; outProg = 0; return; }
            if (has("clap") || has("perc")) { outIsDrum = true; outDrumNote = 39; outProg = 0; return; }
            if (has("slap")) { outProg = 36; return; }
            if (has("bass")) { outProg = 38; return; }
            if (has("guit") || has("gtr")) { outProg = 29; return; }
            if (has("str")) { outProg = 48; return; }
            if (has("brass") || has("horn")) { outProg = 62; return; }
            if (has("organ")) { outProg = 16; return; }
            if (has("piano") || has("ep")) { outProg = 4; return; }
            if (has("flute")) { outProg = 73; return; }
            if (has("bell") || has("chime")) { outProg = 14; return; }
            if (has("pad") || has("choir") || has("vox")) { outProg = 89; return; }
            if (has("arp") || has("chord") || has("saw") || has("lead") || has("syn")) { outProg = 81; return; }
            outProg = 80;
            return;
        }
        switch (ti.engine) {
            case SynthEngineMode::C64SID:         outProg = 81; break;
            case SynthEngineMode::KarplusString:  outProg = 24; break;
            case SynthEngineMode::WavetableMorph: outProg = 89; break;
            case SynthEngineMode::SamTTS:
            case SynthEngineMode::RobotVoice:     outProg = 54; break;
            case SynthEngineMode::Chiptune:
            default:                              outProg = 80; break;
        }
    };

    for (size_t ord = 0; ord < song.orderList.size(); ++ord) {
        const int patIdx = std::clamp(song.orderList[ord], 0, static_cast<int>(song.patterns.size()) - 1);
        const auto& pat = song.patterns[static_cast<size_t>(patIdx)];
        bool breakPat = false;

        for (int r = 0; r < pat.rows && !breakPat; ++r) {
            for (int c = 0; c < song.numChannels && c < pat.channels && c < 16; ++c) {
                const auto& cell = pat.at(r, c);
                // Keep channel 9 (0-based) reserved for GM drums
                const uint8_t midiCh = (c >= 9) ? static_cast<uint8_t>((c + 1) & 0x0F) : static_cast<uint8_t>(c);

                if (cell.inst >= 1 && cell.inst <= kMaxTrackerInstruments) {
                    chInst[static_cast<size_t>(c)] = cell.inst;
                }
                if (cell.fxCmd == 0x0F && cell.fxParam > 0) {
                    if (cell.fxParam < 32) speed = cell.fxParam;
                    else bpm = cell.fxParam;
                } else if (cell.fxCmd == 0x0D) {
                    breakPat = true;
                }

                if (cell.note == kTrackerNoteOff || (cell.note >= 1 && cell.note <= 96)) {
                    if (activeNotes[static_cast<size_t>(c)] >= 0) {
                        outMidi.events.push_back(MidiEvent{timeSec, 0x80, activeCh[static_cast<size_t>(c)], static_cast<uint8_t>(activeNotes[static_cast<size_t>(c)]), 0});
                        activeNotes[static_cast<size_t>(c)] = -1;
                    }
                }
                if (cell.note >= 1 && cell.note <= 96) {
                    int midi = std::clamp(trackerNoteToMidi(cell.note), 24, 108);
                    const auto& ti = song.instruments[static_cast<size_t>(std::clamp(chInst[static_cast<size_t>(c)], 1, kMaxTrackerInstruments))];
                    int prog = 80;
                    bool isDrum = false;
                    int drumNote = 36;
                    mapInstToGm(ti, prog, isDrum, drumNote);
                    const uint8_t targetCh = isDrum ? 9 : midiCh;
                    if (isDrum) midi = drumNote;
                    if (targetCh != 9 && chProgSent[static_cast<size_t>(c)] != prog) {
                        outMidi.events.push_back(MidiEvent{timeSec, 0xC0, targetCh, static_cast<uint8_t>(prog), 0});
                        chProgSent[static_cast<size_t>(c)] = prog;
                    }
                    const uint8_t vel = (cell.vol <= 64) ? static_cast<uint8_t>(std::clamp(cell.vol * 127 / 64, 1, 127)) : 100;
                    outMidi.events.push_back(MidiEvent{timeSec, 0x90, targetCh, static_cast<uint8_t>(midi), vel});
                    activeNotes[static_cast<size_t>(c)] = midi;
                    activeCh[static_cast<size_t>(c)] = targetCh;
                }
            }
            const double rowSec = (2.5 * static_cast<double>(speed)) / static_cast<double>(std::max(32, bpm));
            timeSec += rowSec;
        }
    }

    for (int c = 0; c < song.numChannels && c < 16; ++c) {
        if (activeNotes[static_cast<size_t>(c)] >= 0) {
            outMidi.events.push_back(MidiEvent{timeSec, 0x80, activeCh[static_cast<size_t>(c)], static_cast<uint8_t>(activeNotes[static_cast<size_t>(c)]), 0});
        }
    }
    std::stable_sort(outMidi.events.begin(), outMidi.events.end(), [](const MidiEvent& a, const MidiEvent& b) {
        return a.timeSec < b.timeSec;
    });
    outMidi.durationSec = timeSec;
    return !outMidi.events.empty();
}

bool exportTrackerMid(const std::string& path, const TrackerSong& song, std::string& errOut) {
    MidiSong midi;
    if (!convertTrackerToMidi(song, midi)) {
        errOut = "Tracker song has no notes to export to MIDI.";
        return false;
    }
    std::vector<uint8_t> trk;
    auto pushVlq = [&](uint32_t v) {
        uint8_t buf[5]{};
        int n = 0;
        buf[n++] = static_cast<uint8_t>(v & 0x7Fu);
        while (v >>= 7) buf[n++] = static_cast<uint8_t>((v & 0x7Fu) | 0x80u);
        for (int i = n - 1; i >= 0; --i) trk.push_back(buf[i]);
    };
    // Tempo meta event: 500000 us/quarter = 120 BPM (960 ticks/sec @ 480 PPQ)
    pushVlq(0);
    trk.push_back(0xFF); trk.push_back(0x51); trk.push_back(0x03);
    trk.push_back(0x07); trk.push_back(0xA1); trk.push_back(0x20);

    uint64_t lastTick = 0;
    for (const auto& ev : midi.events) {
        const uint64_t tick = static_cast<uint64_t>(std::llround(std::max(0.0, ev.timeSec) * 960.0));
        const uint32_t delta = (tick >= lastTick) ? static_cast<uint32_t>(tick - lastTick) : 0u;
        lastTick = std::max(lastTick, tick);
        pushVlq(delta);
        const uint8_t status = static_cast<uint8_t>((ev.type & 0xF0u) | (ev.channel & 0x0Fu));
        trk.push_back(status);
        trk.push_back(ev.data1 & 0x7Fu);
        if ((ev.type & 0xF0u) != 0xC0u) {
            trk.push_back(ev.data2 & 0x7Fu);
        }
    }
    pushVlq(0);
    trk.push_back(0xFF); trk.push_back(0x2F); trk.push_back(0x00);

    const std::filesystem::path fp(path);
    if (fp.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(fp.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        errOut = "Cannot write .MID file: " + path;
        return false;
    }
    auto wr16 = [&](uint16_t v) { out.put(static_cast<char>((v >> 8) & 0xFF)); out.put(static_cast<char>(v & 0xFF)); };
    auto wr32 = [&](uint32_t v) {
        out.put(static_cast<char>((v >> 24) & 0xFF)); out.put(static_cast<char>((v >> 16) & 0xFF));
        out.put(static_cast<char>((v >> 8) & 0xFF));  out.put(static_cast<char>(v & 0xFF));
    };
    out.write("MThd", 4); wr32(6); wr16(0); wr16(1); wr16(480);
    out.write("MTrk", 4); wr32(static_cast<uint32_t>(trk.size()));
    out.write(reinterpret_cast<const char*>(trk.data()), static_cast<std::streamsize>(trk.size()));
    return static_cast<bool>(out);
}

} // namespace pw
