#include "Application.hpp"
#include <cstdio>
#include <memory>

int main() {
    auto app = std::make_unique<pw::Application>();
    if (!app->initialize()) {
        std::fprintf(stderr, "PixelWave Studio failed to start.\n");
        return 1;
    }
    return app->run();
}