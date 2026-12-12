#pragma once

#include "SynthParams.hpp"
#include "ExtraSynths.hpp"
#include <memory>
#include <string>
#include <vector>

namespace pw {

class UndoRedoStack {
public:
    explicit UndoRedoStack(size_t maxDepth = 100);

    void reset(const SynthParams& initial);
    void push(const SynthParams& state);
    bool canUndo() const;
    bool canRedo() const;
    bool undo(SynthParams& outState);
    bool redo(SynthParams& outState);

private:
    size_t maxDepth_;
    std::vector<SynthParams> history_;
    size_t cursor_ = 0;
};

class ProjectManager {
public:
    static std::string synthParamsToJsonString(const SynthParams& params);
    static bool synthParamsFromJsonString(const std::string& jsonText, SynthParams& outParams, std::string* errOut = nullptr);

    static bool saveProject(const ProjectData& project, const std::string& filePath, std::string* errOut = nullptr);
    static bool loadProject(const std::string& filePath, ProjectData& outProject, std::string* errOut = nullptr);
    static bool validateProjectJson(const std::string& jsonText, std::string* errOut = nullptr);

    // Executable directory & writable subdirectories (auto-fallback to XDG/Home if exe dir is read-only on Linux)
    static std::string getExeDir();
    static std::string getWritableAppSubdir(const char* subdir);
    static std::string getExeInstrumentDir();
    static std::string getExeWavDir();
    static std::string getExeRecDir();
    static bool saveCustomInstrument(const std::string& name, const SynthParams& params, std::string* errOut = nullptr, std::shared_ptr<const SamplerBuffer> sampleBuf = nullptr);
    static bool saveCustomInstrumentToPath(const std::string& filePath, const std::string& displayName, const SynthParams& params, std::string* errOut = nullptr, std::shared_ptr<const SamplerBuffer> sampleBuf = nullptr);
    static std::vector<Preset> loadCustomInstrumentsFromDir();
};

} // namespace pw