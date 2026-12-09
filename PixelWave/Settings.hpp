#pragma once

#include <string>

namespace pw {

struct AppSettings {
    int audioSampleRate = 48000;
    int audioDeviceIndex = -1;
    bool simpleMode = false;
    bool autoPreviewOnChange = false;
    std::string lastProjectDir = ".";
    std::string lastExportDir = ".";
    std::string userPresetsPath = "presets/user_presets.json";

    bool load(const std::string& path = "pixelwave_settings.json");
    bool save(const std::string& path = "pixelwave_settings.json") const;
};

} // namespace pw