#pragma once

#include "SynthParams.hpp"
#include <string>
#include <vector>

namespace pw {

class PresetManager {
public:
    PresetManager();

    void loadBuiltInPresets();
    void reloadCustomInstruments();
    bool loadUserPresets(const std::string& filePath, std::string* errOut = nullptr);
    bool saveUserPresets(const std::string& filePath, std::string* errOut = nullptr) const;
    bool exportDefaultPresetsJson(const std::string& filePath) const;

    const std::vector<Preset>& presets() const { return presets_; }
    std::vector<std::string> categories() const;
    const Preset* findById(const std::string& id) const;
    const Preset* findByName(const std::string& name) const;

    std::string saveUserPreset(const std::string& name, const std::string& category, const SynthParams& params);
    bool renameUserPreset(const std::string& id, const std::string& newName);
    bool deleteUserPreset(const std::string& id);
    bool toggleFavorite(const std::string& id);

private:
    std::vector<Preset> presets_;
    int nextUserId_ = 1;
};

} // namespace pw