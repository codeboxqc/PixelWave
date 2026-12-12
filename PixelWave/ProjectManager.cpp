#include "ProjectManager.hpp"
#include "AudioExporter.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#ifdef _WIN32
#include <windows.h>
#endif

namespace pw {

using json = nlohmann::json;

UndoRedoStack::UndoRedoStack(size_t maxDepth) : maxDepth_(std::max<size_t>(2, maxDepth)) {}

void UndoRedoStack::reset(const SynthParams& initial) {
    history_.clear();
    history_.push_back(initial);
    cursor_ = 0;
}

void UndoRedoStack::push(const SynthParams& state) {
    if (!history_.empty() && history_[cursor_] == state) return;
    if (cursor_ + 1 < history_.size()) {
        history_.erase(history_.begin() + static_cast<std::ptrdiff_t>(cursor_ + 1), history_.end());
    }
    history_.push_back(state);
    if (history_.size() > maxDepth_) {
        history_.erase(history_.begin());
    }
    cursor_ = history_.size() - 1;
}

bool UndoRedoStack::canUndo() const {
    return cursor_ > 0 && cursor_ < history_.size();
}

bool UndoRedoStack::canRedo() const {
    return !history_.empty() && cursor_ + 1 < history_.size();
}

bool UndoRedoStack::undo(SynthParams& outState) {
    if (!canUndo()) return false;
    --cursor_;
    outState = history_[cursor_];
    return true;
}

bool UndoRedoStack::redo(SynthParams& outState) {
    if (!canRedo()) return false;
    ++cursor_;
    outState = history_[cursor_];
    return true;
}

static json paramsToJson(const SynthParams& params) {
    json j;
    j["synth_mode"] = static_cast<int>(params.synthMode);
    j["opl_patch_index"] = params.oplPatchIndex;
    j["robot_preset_type"] = params.robotPresetType;
    j["robot_formant_shift"] = params.robotFormantShift;
    j["robot_buzz"] = params.robotBuzz;
    j["robot_ring_mod"] = params.robotRingMod;
    j["arp_mode"] = params.arpMode;
    j["arp_rate_hz"] = params.arpRateHz;
    j["sam_text"] = std::string(params.samText.data());
    j["sam_speed"] = params.samSpeed;
    j["sam_mouth"] = params.samMouth;
    j["sam_throat"] = params.samThroat;
    j["ym_patch_index"] = params.ymPatchIndex;
    j["sid_waveform"] = params.sidWaveform;
    j["sid_filter_mode"] = params.sidFilterMode;
    j["sid_ring_mod"] = params.sidRingMod;
    j["karplus_damping"] = params.karplusDamping;
    j["karplus_bright"] = params.karplusBright;
    j["wt_bank_index"] = params.wtBankIndex;
    j["wt_pos"] = params.wtPos;
    j["wt_scan_speed"] = params.wtScanSpeed;
    j["sampler_bits"] = params.samplerBits;
    j["sampler_root_midi"] = params.samplerRootMidi;
    j["primary_waveform"] = static_cast<int>(params.primaryWaveform);
    j["secondary_waveform"] = static_cast<int>(params.secondaryWaveform);
    j["osc_hard_sync"] = params.oscHardSync;
    j["fm_index"] = params.fmIndex;
    j["harmonic_boost"] = params.harmonicBoost;

    json pObj = json::object();
    const auto& table = getParamMetaTable();
    for (int i = 0; i < kParamCount; ++i) {
        pObj[table[static_cast<size_t>(i)].key] = params.values[static_cast<size_t>(i)];
    }
    j["modulation"] = std::move(pObj);

    json cw = json::array();
    for (float s : params.customWave) cw.push_back(s);
    j["custom_wave"] = std::move(cw);
    return j;
}

static bool paramsFromJson(const json& j, SynthParams& out, std::string* errOut) {
    if (!j.is_object()) {
        if (errOut) *errOut = "Parameter block must be a JSON object.";
        return false;
    }
    if (!j.contains("modulation") || !j["modulation"].is_object()) {
        if (errOut) *errOut = "Missing or invalid 'modulation' object.";
        return false;
    }

    SynthParams loaded;
    loaded.resetDefaults();

    if (j.contains("synth_mode") && j["synth_mode"].is_number_integer()) {
        int sm = j["synth_mode"].get<int>();
        if (sm >= 0 && sm < static_cast<int>(SynthEngineMode::Count)) {
            loaded.synthMode = static_cast<SynthEngineMode>(sm);
        }
    }
    if (j.contains("opl_patch_index") && j["opl_patch_index"].is_number_integer()) {
        loaded.oplPatchIndex = j["opl_patch_index"].get<int>();
    }
    if (j.contains("robot_preset_type") && j["robot_preset_type"].is_number_integer()) {
        loaded.robotPresetType = j["robot_preset_type"].get<int>();
    }
    if (j.contains("robot_formant_shift") && j["robot_formant_shift"].is_number()) {
        loaded.robotFormantShift = j["robot_formant_shift"].get<float>();
    }
    if (j.contains("robot_buzz") && j["robot_buzz"].is_number()) {
        loaded.robotBuzz = j["robot_buzz"].get<float>();
    }
    if (j.contains("robot_ring_mod") && j["robot_ring_mod"].is_number()) {
        loaded.robotRingMod = j["robot_ring_mod"].get<float>();
    }
    if (j.contains("arp_mode") && j["arp_mode"].is_number_integer()) {
        loaded.arpMode = j["arp_mode"].get<int>();
    }
    if (j.contains("arp_rate_hz") && j["arp_rate_hz"].is_number()) {
        loaded.arpRateHz = j["arp_rate_hz"].get<float>();
    }
    if (j.contains("sam_text") && j["sam_text"].is_string()) {
        const std::string st = j["sam_text"].get<std::string>();
        loaded.samText.fill('\0');
        for (size_t i = 0; i < st.size() && i < 127; ++i) loaded.samText[i] = st[i];
    }
    if (j.contains("sam_speed") && j["sam_speed"].is_number()) loaded.samSpeed = j["sam_speed"].get<float>();
    if (j.contains("sam_mouth") && j["sam_mouth"].is_number()) loaded.samMouth = j["sam_mouth"].get<float>();
    if (j.contains("sam_throat") && j["sam_throat"].is_number()) loaded.samThroat = j["sam_throat"].get<float>();
    if (j.contains("ym_patch_index") && j["ym_patch_index"].is_number_integer()) loaded.ymPatchIndex = j["ym_patch_index"].get<int>();
    if (j.contains("sid_waveform") && j["sid_waveform"].is_number_integer()) loaded.sidWaveform = j["sid_waveform"].get<int>();
    if (j.contains("sid_filter_mode") && j["sid_filter_mode"].is_number_integer()) loaded.sidFilterMode = j["sid_filter_mode"].get<int>();
    if (j.contains("sid_ring_mod") && j["sid_ring_mod"].is_boolean()) loaded.sidRingMod = j["sid_ring_mod"].get<bool>();
    if (j.contains("karplus_damping") && j["karplus_damping"].is_number()) loaded.karplusDamping = j["karplus_damping"].get<float>();
    if (j.contains("karplus_bright") && j["karplus_bright"].is_number()) loaded.karplusBright = j["karplus_bright"].get<float>();
    if (j.contains("wt_bank_index") && j["wt_bank_index"].is_number_integer()) loaded.wtBankIndex = j["wt_bank_index"].get<int>();
    if (j.contains("wt_pos") && j["wt_pos"].is_number()) loaded.wtPos = j["wt_pos"].get<float>();
    if (j.contains("wt_scan_speed") && j["wt_scan_speed"].is_number()) loaded.wtScanSpeed = j["wt_scan_speed"].get<float>();
    if (j.contains("sampler_bits") && j["sampler_bits"].is_number()) loaded.samplerBits = j["sampler_bits"].get<float>();
    if (j.contains("sampler_root_midi") && j["sampler_root_midi"].is_number_integer()) loaded.samplerRootMidi = j["sampler_root_midi"].get<int>();

    if (j.contains("primary_waveform")) {
        if (!j["primary_waveform"].is_number_integer()) {
            if (errOut) *errOut = "'primary_waveform' must be an integer.";
            return false;
        }
        int w = j["primary_waveform"].get<int>();
        if (w < 0 || w >= static_cast<int>(WaveformType::Count)) {
            if (errOut) *errOut = "'primary_waveform' out of valid waveform range.";
            return false;
        }
        loaded.primaryWaveform = static_cast<WaveformType>(w);
    }

    if (j.contains("secondary_waveform")) {
        if (!j["secondary_waveform"].is_number_integer()) {
            if (errOut) *errOut = "'secondary_waveform' must be an integer.";
            return false;
        }
        int w = j["secondary_waveform"].get<int>();
        if (w < 0 || w >= static_cast<int>(WaveformType::Count)) {
            if (errOut) *errOut = "'secondary_waveform' out of valid waveform range.";
            return false;
        }
        loaded.secondaryWaveform = static_cast<WaveformType>(w);
    }

    if (j.contains("osc_hard_sync")) {
        if (!j["osc_hard_sync"].is_boolean()) {
            if (errOut) *errOut = "'osc_hard_sync' must be boolean.";
            return false;
        }
        loaded.oscHardSync = j["osc_hard_sync"].get<bool>();
    }
    if (j.contains("fm_index") && j["fm_index"].is_number()) {
        loaded.fmIndex = j["fm_index"].get<float>();
    }
    if (j.contains("harmonic_boost") && j["harmonic_boost"].is_number()) {
        loaded.harmonicBoost = j["harmonic_boost"].get<float>();
    }

    const auto& mod = j["modulation"];
    const auto& table = getParamMetaTable();
    for (int i = 0; i < kParamCount; ++i) {
        const auto& m = table[static_cast<size_t>(i)];
        if (mod.contains(m.key)) {
            if (!mod[m.key].is_number()) {
                if (errOut) *errOut = std::string("Parameter '") + m.key + "' must be numeric.";
                return false;
            }
            const float val = mod[m.key].get<float>();
            if (!std::isfinite(val)) {
                if (errOut) *errOut = std::string("Parameter '") + m.key + "' is non-finite.";
                return false;
            }
            loaded.set(m.id, val);
        }
    }

    if (j.contains("custom_wave")) {
        if (!j["custom_wave"].is_array() || j["custom_wave"].size() != static_cast<size_t>(kCustomWaveSize)) {
            if (errOut) *errOut = "'custom_wave' must be an array of 64 floats.";
            return false;
        }
        for (size_t i = 0; i < static_cast<size_t>(kCustomWaveSize); ++i) {
            if (!j["custom_wave"][i].is_number()) {
                if (errOut) *errOut = "'custom_wave' contains non-numeric entry.";
                return false;
            }
            loaded.customWave[i] = j["custom_wave"][i].get<float>();
        }
    }

    loaded.clampAll();
    out = loaded;
    return true;
}

std::string ProjectManager::synthParamsToJsonString(const SynthParams& params) {
    return paramsToJson(params).dump(2);
}

bool ProjectManager::synthParamsFromJsonString(const std::string& jsonText, SynthParams& outParams, std::string* errOut) {
    try {
        json j = json::parse(jsonText);
        return paramsFromJson(j, outParams, errOut);
    } catch (const std::exception& e) {
        if (errOut) *errOut = e.what();
        return false;
    }
}

bool ProjectManager::validateProjectJson(const std::string& jsonText, std::string* errOut) {
    try {
        json root = json::parse(jsonText);
        if (!root.is_object()) {
            if (errOut) *errOut = "Project JSON root is not an object.";
            return false;
        }
        if (root.value("application", "") != "PixelWave Studio") {
            if (errOut) *errOut = "File is not a valid PixelWave Studio project (missing 'application' header).";
            return false;
        }
        if (!root.contains("schema_version") || !root["schema_version"].is_number_integer()) {
            if (errOut) *errOut = "Missing valid integer 'schema_version'.";
            return false;
        }
        if (!root.contains("synth") || !root["synth"].is_object()) {
            if (errOut) *errOut = "Missing 'synth' configuration section.";
            return false;
        }
        SynthParams dummy;
        return paramsFromJson(root["synth"], dummy, errOut);
    } catch (const std::exception& e) {
        if (errOut) *errOut = std::string("JSON parse error: ") + e.what();
        return false;
    }
}

bool ProjectManager::saveProject(const ProjectData& project, const std::string& filePath, std::string* errOut) {
    try {
        json root;
        root["application"] = "PixelWave Studio";
        root["schema_version"] = 1;
        root["project_name"] = project.name;
        root["active_preset"] = project.activePresetName;
        root["synth"] = paramsToJson(project.params);

        json exp;
        exp["output_dir"] = project.exportSettings.outputDir;
        exp["filename"] = project.exportSettings.filename;
        exp["format"] = (project.exportSettings.format == ExportFormat::MP3) ? "mp3" : "wav";
        exp["sample_rate"] = project.exportSettings.sampleRate;
        exp["bit_depth"] = static_cast<int>(project.exportSettings.bitDepth);
        exp["mp3_bitrate"] = project.exportSettings.mp3Bitrate;
        exp["channels"] = project.exportSettings.channels;
        root["export"] = std::move(exp);

        const std::filesystem::path p(filePath);
        if (p.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(p.parent_path(), ec);
        }

        std::ofstream ofs(filePath);
        if (!ofs) {
            if (errOut) *errOut = "Cannot open file for writing: " + filePath;
            return false;
        }
        ofs << root.dump(2);
        if (!ofs.good()) {
            if (errOut) *errOut = "Write failed for project file: " + filePath;
            return false;
        }
        return true;
    } catch (const std::exception& e) {
        if (errOut) *errOut = e.what();
        return false;
    }
}

bool ProjectManager::loadProject(const std::string& filePath, ProjectData& outProject, std::string* errOut) {
    try {
        std::error_code ec;
        if (!std::filesystem::exists(filePath, ec) || ec) {
            if (errOut) *errOut = "Project file does not exist: " + filePath;
            return false;
        }
        if (std::filesystem::is_directory(filePath, ec)) {
            if (errOut) *errOut = "Selected path is a folder, not a project file: " + filePath;
            return false;
        }
        std::ifstream ifs(filePath);
        if (!ifs) {
            if (errOut) *errOut = "Failed to open project file: " + filePath;
            return false;
        }
        const std::string content((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        if (!validateProjectJson(content, errOut)) {
            return false;
        }

        json root = json::parse(content);
        ProjectData loaded;
        loaded.filePath = filePath;
        loaded.name = root.value("project_name", "Loaded Project");
        loaded.activePresetName = root.value("active_preset", "");

        if (!paramsFromJson(root["synth"], loaded.params, errOut)) {
            return false;
        }

        if (root.contains("export") && root["export"].is_object()) {
            const auto& exp = root["export"];
            loaded.exportSettings.outputDir = exp.value("output_dir", ".");
            loaded.exportSettings.filename = exp.value("filename", "pixelwave_sfx");
            loaded.exportSettings.format = (exp.value("format", "wav") == "mp3") ? ExportFormat::MP3 : ExportFormat::WAV;
            int sr = exp.value("sample_rate", 48000);
            loaded.exportSettings.sampleRate = (sr == 44100 || sr == 48000 || sr == 96000) ? sr : 48000;
            int bd = exp.value("bit_depth", 16);
            loaded.exportSettings.bitDepth = (bd == 24) ? WavBitDepth::PCM24 : ((bd == 32) ? WavBitDepth::Float32 : WavBitDepth::PCM16);
            int br = exp.value("mp3_bitrate", 192);
            loaded.exportSettings.mp3Bitrate = (br == 128 || br == 192 || br == 256 || br == 320) ? br : 192;
            loaded.exportSettings.channels = (exp.value("channels", 2) == 1) ? 1 : 2;
        }

        outProject = std::move(loaded);
        return true;
    } catch (const std::exception& e) {
        if (errOut) *errOut = std::string("Project load failed: ") + e.what();
        return false;
    }
}

static std::string getEnvSafe(const char* name) {
#ifdef _WIN32
    char buf[1024] = "";
    const DWORD n = GetEnvironmentVariableA(name, buf, static_cast<DWORD>(sizeof(buf)));
    if (n > 0 && n < sizeof(buf)) return std::string(buf, n);
    return {};
#else
    const char* v = std::getenv(name);
    return (v && v[0]) ? std::string(v) : std::string();
#endif
}

std::string ProjectManager::getExeDir() {
    std::filesystem::path dir;
#ifdef _WIN32
    char exePath[MAX_PATH] = "";
    if (GetModuleFileNameA(nullptr, exePath, MAX_PATH) > 0) {
        dir = std::filesystem::path(exePath).parent_path();
    }
#elif defined(__linux__)
    std::error_code ec;
    auto exePath = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (!ec && !exePath.empty()) {
        dir = exePath.parent_path();
    }
#endif
    if (dir.empty()) {
        std::error_code ec;
        dir = std::filesystem::current_path(ec);
    }
    if (dir.empty()) {
        const std::string home = getEnvSafe("HOME");
        dir = home.empty() ? std::filesystem::path(".") : std::filesystem::path(home);
    }
    return dir.string();
}

static bool canWriteToDirectory(const std::filesystem::path& dir) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec || !std::filesystem::is_directory(dir, ec)) return false;
    const std::filesystem::path probe = dir / ".pw_write_probe.tmp";
    {
        std::ofstream ofs(probe, std::ios::binary | std::ios::trunc);
        if (!ofs) return false;
    }
    std::filesystem::remove(probe, ec);
    return true;
}

std::string ProjectManager::getWritableAppSubdir(const char* subdir) {
    const char* sub = (subdir && subdir[0]) ? subdir : "data";
    const std::filesystem::path exeCandidate = std::filesystem::path(getExeDir()) / sub;
    if (canWriteToDirectory(exeCandidate)) {
        return exeCandidate.string();
    }

    // Fallback when executable directory is read-only (e.g. /usr/bin, /opt, AppImage on Linux)
    std::filesystem::path fallbackBase;
#ifdef _WIN32
    const std::string localApp = getEnvSafe("LOCALAPPDATA");
    if (!localApp.empty()) fallbackBase = std::filesystem::path(localApp) / "PixelWave";
#else
    const std::string xdg = getEnvSafe("XDG_DATA_HOME");
    if (!xdg.empty()) {
        fallbackBase = std::filesystem::path(xdg) / "PixelWave";
    } else {
        const std::string home = getEnvSafe("HOME");
        if (!home.empty()) fallbackBase = std::filesystem::path(home) / ".local" / "share" / "PixelWave";
    }
#endif
    if (!fallbackBase.empty()) {
        const std::filesystem::path fb = fallbackBase / sub;
        std::error_code ec;
        std::filesystem::create_directories(fb, ec);
        if (!ec) return fb.string();
    }
    return exeCandidate.string();
}

std::string ProjectManager::getExeInstrumentDir() { return getWritableAppSubdir("instrument"); }
std::string ProjectManager::getExeWavDir() { return getWritableAppSubdir("wav"); }
std::string ProjectManager::getExeRecDir() { return getWritableAppSubdir("rec"); }

bool ProjectManager::saveCustomInstrument(const std::string& name, const SynthParams& params, std::string* errOut, std::shared_ptr<const SamplerBuffer> sampleBuf) {
    try {
        const std::string cleanName = name.empty() ? "Custom Instrument" : name;
        std::string slug;
        slug.reserve(cleanName.size());
        for (unsigned char c : cleanName) {
            if (std::isalnum(c) || c == '_' || c == '-') slug.push_back(static_cast<char>(c));
            else if (c == ' ') slug.push_back('_');
        }
        if (slug.empty()) slug = "custom_instrument";

        const std::filesystem::path dir(getExeInstrumentDir());
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        const std::filesystem::path file = dir / (slug + ".pwinst.json");
        return saveCustomInstrumentToPath(file.string(), cleanName, params, errOut, std::move(sampleBuf));
    } catch (const std::exception& e) {
        if (errOut) *errOut = e.what();
        return false;
    }
}

bool ProjectManager::saveCustomInstrumentToPath(const std::string& filePath, const std::string& displayName, const SynthParams& params, std::string* errOut, std::shared_ptr<const SamplerBuffer> sampleBuf) {
    try {
        const std::filesystem::path p(filePath);
        if (p.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(p.parent_path(), ec);
        }
        json root;
        root["application"] = "PixelWave Studio";
        root["type"] = "custom_instrument";
        root["name"] = displayName.empty() ? p.stem().string() : displayName;
        root["synth"] = paramsToJson(params);

        if (sampleBuf && !sampleBuf->monoSamples.empty()) {
            std::string baseName = p.filename().string();
            const std::string ext = ".pwinst.json";
            if (baseName.size() > ext.size() && baseName.compare(baseName.size() - ext.size(), ext.size(), ext) == 0) {
                baseName.resize(baseName.size() - ext.size());
            } else {
                baseName = p.stem().string();
            }
            const std::string wavName = baseName + ".wav";
            const std::filesystem::path wavPath = p.parent_path() / wavName;
            std::string wavErr;
            bool wavOk = false;
            if (sampleBuf->rightSamples.size() == sampleBuf->monoSamples.size()) {
                std::vector<float> interleaved(sampleBuf->monoSamples.size() * 2u);
                for (size_t i = 0; i < sampleBuf->monoSamples.size(); ++i) {
                    interleaved[i * 2u] = sampleBuf->monoSamples[i];
                    interleaved[i * 2u + 1u] = sampleBuf->rightSamples[i];
                }
                wavOk = AudioExporter::writeWavFile(wavPath.string(), interleaved, std::max(8000, sampleBuf->sampleRate), 2, WavBitDepth::PCM16, wavErr);
            } else {
                wavOk = AudioExporter::writeWavFile(wavPath.string(), sampleBuf->monoSamples, std::max(8000, sampleBuf->sampleRate), 1, WavBitDepth::PCM16, wavErr);
            }
            if (wavOk) {
                root["samplerWav"] = wavName;
                root["samplerLoop"] = sampleBuf->loopEnabled;
                root["samplerLoopStart"] = sampleBuf->loopStart;
                root["samplerLoopEnd"] = sampleBuf->loopEnd;
                root["samplerOrigRate"] = std::max(8000, sampleBuf->sampleRate);
            }
        }

        std::ofstream ofs(p);
        if (!ofs) {
            if (errOut) *errOut = "Cannot write instrument file: " + p.string();
            return false;
        }
        ofs << root.dump(2);
        return ofs.good();
    } catch (const std::exception& e) {
        if (errOut) *errOut = e.what();
        return false;
    }
}

std::vector<Preset> ProjectManager::loadCustomInstrumentsFromDir() {
    std::vector<Preset> out;
    try {
        std::error_code ec;
        const std::filesystem::path dir(getExeInstrumentDir());
        if (!std::filesystem::exists(dir, ec) || ec || !std::filesystem::is_directory(dir, ec)) return out;

        std::vector<std::filesystem::path> files;
        std::filesystem::directory_iterator it(dir, std::filesystem::directory_options::skip_permission_denied, ec);
        std::filesystem::directory_iterator end;
        for (; !ec && it != end; it.increment(ec)) {
            std::error_code entryEc;
            if (!it->is_regular_file(entryEc) || entryEc) continue;
            const std::string fn = it->path().filename().string();
            if (fn.size() > 12 && fn.compare(fn.size() - 12, 12, ".pwinst.json") == 0) {
                files.push_back(it->path());
            }
        }
        std::sort(files.begin(), files.end());

    for (const auto& f : files) {
        try {
            std::ifstream ifs(f);
            if (!ifs) continue;
            json root = json::parse(ifs);
            if (!root.is_object() || !root.contains("synth")) continue;
            Preset p;
            p.id = "cinst_" + f.stem().string();
            p.name = root.value("name", f.stem().string());
            p.category = "Custom Instruments";
            p.builtIn = false;
            p.favorite = false;
            if (paramsFromJson(root["synth"], p.params, nullptr)) {
                if (root.contains("samplerWav") && root["samplerWav"].is_string()) {
                    const std::string wavRel = root["samplerWav"].get<std::string>();
                    if (!wavRel.empty()) {
                        const std::filesystem::path wavPath = f.parent_path() / wavRel;
                        if (std::filesystem::exists(wavPath, ec)) {
                            p.customSamplePath = wavPath.string();
                            p.customSampleLoop = root.value("samplerLoop", false);
                            p.customSampleLoopStart = root.value("samplerLoopStart", 0u);
                            p.customSampleLoopEnd = root.value("samplerLoopEnd", 0u);
                            p.customSampleOrigRate = root.value("samplerOrigRate", 48000);
                        }
                    }
                }
                out.push_back(std::move(p));
            }
        } catch (...) {
        }
    }
    } catch (...) {
    }
    return out;
}

} // namespace pw