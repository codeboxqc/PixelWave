#pragma once

#include "AudioEngine.hpp"
#include "PresetManager.hpp"
#include "Settings.hpp"
#include "UI.hpp"

#include <memory>

struct GLFWwindow;

namespace pw {

struct Dx11State;

class Application {
public:
    Application();
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    bool initialize();
    int run();
    void shutdown();

private:
    GLFWwindow* window_ = nullptr;
    AppSettings settings_;
    AudioEngine audio_;
    PresetManager presets_;
    std::unique_ptr<StudioUI> ui_;
    bool imguiInitialized_ = false;
    bool useDx11_ = false;
    std::unique_ptr<Dx11State> dx11_;
};

} // namespace pw