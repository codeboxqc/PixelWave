
#include "Settings.hpp"
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace pw {

using json = nlohmann::json;

bool AppSettings::load(const std::string& path) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec) || ec) return true;
    try {
        std::ifstream ifs(path);
        if (!ifs) return false;
        json j = json::parse(ifs);
        int sr = j.value("audio_sample_rate", 48000);
        audioSampleRate = (sr == 44100 || sr == 48000 || sr == 96000) ? sr : 48000;
        audioDeviceIndex = j.value("audio_device_index", -1);
        simpleMode = j.value("simple_mode", false);
        autoPreviewOnChange = j.value("auto_preview_on_change", false);
        lastProjectDir = j.value("last_project_dir", ".");
        lastExportDir = j.value("last_export_dir", ".");
        userPresetsPath = j.value("user_presets_path", "presets/user_presets.json");
        return true;
    } catch (...) {
        return false;
    }
}

bool AppSettings::save(const std::string& path) const {
    try {
        json j;
        j["audio_sample_rate"] = audioSampleRate;
        j["audio_device_index"] = audioDeviceIndex;
        j["simple_mode"] = simpleMode;
        j["auto_preview_on_change"] = autoPreviewOnChange;
        j["last_project_dir"] = lastProjectDir;
        j["last_export_dir"] = lastExportDir;
        j["user_presets_path"] = userPresetsPath;
        std::ofstream ofs(path);
        if (!ofs) return false;
        ofs << j.dump(2);
        return ofs.good();
    } catch (...) {
        return false;
    }
}

} // namespace pw