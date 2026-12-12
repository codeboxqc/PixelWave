#include "Application.hpp"
#include "FileDialog.hpp"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#include "imgui_impl_dx11.h"
#include "resource.h"
#include <d3d11.h>
#endif

#include <GLFW/glfw3.h>
#ifdef _WIN32
#include <GLFW/glfw3native.h>
#endif

#include <cstdio>

namespace pw {

struct Dx11State {
#ifdef _WIN32
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    IDXGISwapChain* swapChain = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    int width = 0;
    int height = 0;

    void createRenderTarget() {
        if (!swapChain || !device) return;
        ID3D11Texture2D* backBuffer = nullptr;
        if (SUCCEEDED(swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer))) && backBuffer) {
            device->CreateRenderTargetView(backBuffer, nullptr, &rtv);
            backBuffer->Release();
        }
    }

    void cleanupRenderTarget() {
        if (rtv) {
            rtv->Release();
            rtv = nullptr;
        }
    }

    void cleanup() {
        cleanupRenderTarget();
        if (swapChain) { swapChain->Release(); swapChain = nullptr; }
        if (context) { context->Release(); context = nullptr; }
        if (device) { device->Release(); device = nullptr; }
    }

    bool init(HWND hwnd) {
        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferCount = 2;
        sd.BufferDesc.Width = 0;
        sd.BufferDesc.Height = 0;
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferDesc.RefreshRate.Numerator = 60;
        sd.BufferDesc.RefreshRate.Denominator = 1;
        sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hwnd;
        sd.SampleDesc.Count = 1;
        sd.SampleDesc.Quality = 0;
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        const D3D_FEATURE_LEVEL featureLevels[2] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
        D3D_FEATURE_LEVEL outLevel{};
        HRESULT hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            featureLevels, 2, D3D11_SDK_VERSION,
            &sd, &swapChain, &device, &outLevel, &context
        );
        if (hr == DXGI_ERROR_UNSUPPORTED || FAILED(hr)) {
            // Software WARP fallback for Windows Sandbox / VMs / RDP
            hr = D3D11CreateDeviceAndSwapChain(
                nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
                featureLevels, 2, D3D11_SDK_VERSION,
                &sd, &swapChain, &device, &outLevel, &context
            );
        }
        if (FAILED(hr)) return false;
        createRenderTarget();
        return rtv != nullptr;
    }
#endif
};

namespace {
void glfwErrorCallback(int error, const char* description) {
    std::fprintf(stderr, "GLFW Error %d: %s\n", error, description ? description : "(unknown)");
}
} // namespace

Application::Application() = default;

Application::~Application() {
    shutdown();
}

bool Application::initialize() {
    settings_.load();
    presets_.loadBuiltInPresets();
    presets_.loadUserPresets(settings_.userPresetsPath);

    // Initialize real-time audio engine (gracefully continues offline if no audio device exists)
    audio_.initialize(settings_.audioSampleRate, settings_.audioDeviceIndex);

    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) {
        std::fprintf(stderr, "Failed to initialize GLFW.\n");
        return false;
    }

    const char* title = "PixelWave Studio — Retro Chiptune Synthesizer & SFX Editor";
#if defined(__APPLE__)
    const char* glslVersion = "#version 150";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#else
    const char* glslVersion = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#endif

    window_ = glfwCreateWindow(1440, 880, title, nullptr, nullptr);
    useDx11_ = false;

#ifdef _WIN32
    if (!window_) {
        std::fprintf(stderr, "OpenGL 3.0 unavailable; falling back to DirectX 11 (Hardware/WARP)...\n");
        glfwDefaultWindowHints();
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        window_ = glfwCreateWindow(1440, 880, title, nullptr, nullptr);
        if (window_) {
            dx11_ = std::make_unique<Dx11State>();
            if (dx11_->init(glfwGetWin32Window(window_))) {
                useDx11_ = true;
            } else {
                dx11_.reset();
                glfwDestroyWindow(window_);
                window_ = nullptr;
            }
        }
    }
#endif

    if (!window_) {
        std::fprintf(stderr, "Failed to create GLFW window (OpenGL and DX11 fallback both failed).\n");
        glfwTerminate();
        return false;
    }

#ifdef _WIN32
    if (HWND hwnd = glfwGetWin32Window(window_)) {
        if (HICON hIcon = LoadIconA(GetModuleHandleA(nullptr), MAKEINTRESOURCEA(IDI_ICON1))) {
            SendMessageA(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hIcon));
            SendMessageA(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hIcon));
        }
    }
#endif

    glfwSetWindowSizeLimits(window_, 1024, 680, GLFW_DONT_CARE, GLFW_DONT_CARE);
    if (!useDx11_) {
        glfwMakeContextCurrent(window_);
        glfwSwapInterval(1); // VSync
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr; // Clean deterministic studio layout

    StudioUI::applyStudioTheme();

#ifdef _WIN32
    if (useDx11_) {
        ImGui_ImplGlfw_InitForOther(window_, true);
        ImGui_ImplDX11_Init(dx11_->device, dx11_->context);
    } else
#endif
    {
        ImGui_ImplGlfw_InitForOpenGL(window_, true);
        ImGui_ImplOpenGL3_Init(glslVersion);
    }
    imguiInitialized_ = true;

    ui_ = std::make_unique<StudioUI>(audio_, presets_, settings_);
    ui_->initialize();
    return true;
}

int Application::run() {
    while (window_ && !glfwWindowShouldClose(window_)) {
        glfwPollEvents();

        int fbW = 0, fbH = 0;
        glfwGetFramebufferSize(window_, &fbW, &fbH);

#ifdef _WIN32
        if (useDx11_) {
            if (fbW > 0 && fbH > 0 && (fbW != dx11_->width || fbH != dx11_->height)) {
                dx11_->cleanupRenderTarget();
                dx11_->swapChain->ResizeBuffers(0, static_cast<UINT>(fbW), static_cast<UINT>(fbH), DXGI_FORMAT_UNKNOWN, 0);
                dx11_->createRenderTarget();
                dx11_->width = fbW;
                dx11_->height = fbH;
            }
            ImGui_ImplDX11_NewFrame();
        } else
#endif
        {
            ImGui_ImplOpenGL3_NewFrame();
        }

        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        int winW = 1440, winH = 880;
        glfwGetWindowSize(window_, &winW, &winH);
        ui_->renderFrame(winW, winH);

        ImGui::Render();

#ifdef _WIN32
        if (useDx11_) {
            const float clearColor[4] = {0.06f, 0.07f, 0.10f, 1.0f};
            if (dx11_->rtv) {
                dx11_->context->OMSetRenderTargets(1, &dx11_->rtv, nullptr);
                dx11_->context->ClearRenderTargetView(dx11_->rtv, clearColor);
            }
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            dx11_->swapChain->Present(1, 0);
        } else
#endif
        {
            glViewport(0, 0, fbW, fbH);
            glClearColor(0.06f, 0.07f, 0.10f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            glfwSwapBuffers(window_);
        }
    }
    return 0;
}

void Application::shutdown() {
    cancelInAppFileDialog();
    settings_.save();
    presets_.saveUserPresets(settings_.userPresetsPath);
    audio_.shutdown();
    ui_.reset();

    if (imguiInitialized_) {
#ifdef _WIN32
        if (useDx11_) {
            ImGui_ImplDX11_Shutdown();
        } else
#endif
        {
            ImGui_ImplOpenGL3_Shutdown();
        }
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        imguiInitialized_ = false;
    }
#ifdef _WIN32
    if (dx11_) {
        dx11_->cleanup();
        dx11_.reset();
    }
#endif
    if (window_) {
        glfwDestroyWindow(window_);
        window_ = nullptr;
        glfwTerminate();
    }
}

} // namespace pw
