cmake_minimum_required(VERSION 3.20)
project(PixelWaveStudio VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)

option(PIXELWAVE_BUILD_TESTS "Build automated DSP, export, and project tests" ON)
option(PIXELWAVE_PREFER_LAME "Prefer system libmp3lame over fetched libshine for MP3 export" ON)

include(FetchContent)
find_package(Threads REQUIRED)
find_package(OpenGL REQUIRED)

# 1. miniaudio (Audio I/O + built-in WAV/MP3 decoder for export verification)
FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.26
    GIT_SHALLOW TRUE
)
FetchContent_GetProperties(miniaudio)
if(NOT miniaudio_POPULATED)
    FetchContent_Populate(miniaudio)
endif()

# 1b. Nuked-OPL3 (Authentic Yamaha YMF262 / OPL3 & OPL2 AdLib emulator)
FetchContent_Declare(
    nuked_opl3
    GIT_REPOSITORY https://github.com/nukeykt/Nuked-OPL3.git
    GIT_TAG master
    GIT_SHALLOW TRUE
)
FetchContent_GetProperties(nuked_opl3)
if(NOT nuked_opl3_POPULATED)
    FetchContent_Populate(nuked_opl3)
endif()

# 1c. Nuked-OPL3 static library
add_library(nuked_opl3_lib STATIC
    ${nuked_opl3_SOURCE_DIR}/opl3.c
)
target_include_directories(nuked_opl3_lib PUBLIC ${nuked_opl3_SOURCE_DIR})
if(MSVC)
    target_compile_definitions(nuked_opl3_lib PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(nuked_opl3_lib PRIVATE /W0)
else()
    target_compile_options(nuked_opl3_lib PRIVATE -w)
endif()

# 2. nlohmann/json (Project & preset serialization)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
    GIT_SHALLOW TRUE
)
set(JSON_BuildTests OFF CACHE INTERNAL "")
FetchContent_MakeAvailable(nlohmann_json)

# 3. GLFW (Cross-platform windowing & OpenGL context)
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.5.1
    GIT_SHALLOW TRUE
)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glfw)

# 4. Dear ImGui (UI + built-in OpenGL3 loader)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.5
    GIT_SHALLOW TRUE
)
FetchContent_GetProperties(imgui)
if(NOT imgui_POPULATED)
    FetchContent_Populate(imgui)
endif()

set(IMGUI_SOURCES
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)
if(WIN32)
    list(APPEND IMGUI_SOURCES ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
endif()

add_library(imgui_lib STATIC ${IMGUI_SOURCES})
target_include_directories(imgui_lib PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui_lib PUBLIC glfw OpenGL::GL)
if(WIN32)
    target_compile_definitions(imgui_lib PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(imgui_lib PUBLIC d3d11 dxgi)
endif()

# 5. MP3 Encoder: Prefer LAME (libmp3lame) if installed, else fetch & build libshine 3.1.1
set(PIXELWAVE_MP3_TARGET "")
set(PIXELWAVE_MP3_DEF "")

if(PIXELWAVE_PREFER_LAME)
    find_path(MP3LAME_INCLUDE_DIR NAMES lame/lame.h)
    find_library(MP3LAME_LIBRARY NAMES mp3lame libmp3lame)
endif()

if(MP3LAME_INCLUDE_DIR AND MP3LAME_LIBRARY)
    message(STATUS "PixelWave Studio: Using LAME (${MP3LAME_LIBRARY}) for MP3 export")
    add_library(mp3_encoder INTERFACE)
    target_include_directories(mp3_encoder INTERFACE ${MP3LAME_INCLUDE_DIR})
    target_link_libraries(mp3_encoder INTERFACE ${MP3LAME_LIBRARY})
    set(PIXELWAVE_MP3_TARGET mp3_encoder)
    set(PIXELWAVE_MP3_DEF PIXELWAVE_USE_LAME=1)
else()
    message(STATUS "PixelWave Studio: libmp3lame not found; fetching libshine 3.1.1 for MP3 export")
    FetchContent_Declare(
        shine
        URL https://github.com/toots/shine/releases/download/3.1.1/shine-3.1.1.tar.gz
    )
    FetchContent_GetProperties(shine)
    if(NOT shine_POPULATED)
        FetchContent_Populate(shine)
    endif()
    add_library(shine_static STATIC
        ${shine_SOURCE_DIR}/src/lib/bitstream.c
        ${shine_SOURCE_DIR}/src/lib/huffman.c
        ${shine_SOURCE_DIR}/src/lib/l3bitstream.c
        ${shine_SOURCE_DIR}/src/lib/l3loop.c
        ${shine_SOURCE_DIR}/src/lib/l3mdct.c
        ${shine_SOURCE_DIR}/src/lib/l3subband.c
        ${shine_SOURCE_DIR}/src/lib/layer3.c
        ${shine_SOURCE_DIR}/src/lib/reservoir.c
        ${shine_SOURCE_DIR}/src/lib/tables.c
    )
    target_include_directories(shine_static PUBLIC ${shine_SOURCE_DIR}/src/lib)
    if(MSVC)
        file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/shine_msvc_compat.h" "#ifndef __attribute__\n#define __attribute__(x)\n#endif\n")
        target_compile_definitions(shine_static PRIVATE _CRT_SECURE_NO_WARNINGS)
        target_compile_options(shine_static PRIVATE /W0 "/FI${CMAKE_CURRENT_BINARY_DIR}/shine_msvc_compat.h")
    else()
        target_compile_options(shine_static PRIVATE -w)
        target_link_libraries(shine_static PUBLIC m)
    endif()
    set(PIXELWAVE_MP3_TARGET shine_static)
    set(PIXELWAVE_MP3_DEF PIXELWAVE_USE_SHINE=1)
endif()

# Core DSP, Audio Engine, Project/Preset Management, and Export Library (UI-free for clean testing)
add_library(pixelwave_core STATIC
    MiniaudioImpl.cpp
    NoiseGenerator.cpp
    WaveformGenerator.cpp
    Oscillator.cpp
    Envelope.cpp
    Modulation.cpp
    Filter.cpp
    Effects.cpp
    AdLibSynth.cpp
    ExtraSynths.cpp
    MidiHardware.cpp
    SoundLabPatch.cpp
    SoundLabEngine.cpp
    TrackerModule.cpp
    MidiPlayer.cpp
    RobotVoiceSynth.cpp
    AudioEngine.cpp
    PresetManager.cpp
    ProjectManager.cpp
    Settings.cpp
    AudioExporter.cpp
    CreativeLab.cpp
)
target_include_directories(pixelwave_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${miniaudio_SOURCE_DIR}
    ${nuked_opl3_SOURCE_DIR}
)
target_link_libraries(pixelwave_core PUBLIC
    nlohmann_json::nlohmann_json
    nuked_opl3_lib
    ${PIXELWAVE_MP3_TARGET}
    Threads::Threads
)
target_compile_definitions(pixelwave_core PUBLIC ${PIXELWAVE_MP3_DEF})

if(WIN32)
    target_compile_definitions(pixelwave_core PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(pixelwave_core PUBLIC ole32 winmm)
elseif(APPLE)
    target_link_libraries(pixelwave_core PUBLIC
        "-framework CoreAudio"
        "-framework AudioToolbox"
        "-framework CoreFoundation"
    )
else()
    target_link_libraries(pixelwave_core PUBLIC ${CMAKE_DL_LIBS} m)
endif()

if(MSVC)
    target_compile_options(pixelwave_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(pixelwave_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Desktop GUI Application
add_executable(PixelWaveStudio
    FileDialog.cpp
    WaveformRenderer.cpp
    UI.cpp
    SoundLabUI.cpp
    CreativeLabUI.cpp
    Application.cpp
    main.cpp
)
if(WIN32)
    target_sources(PixelWaveStudio PRIVATE PixelWave.rc)
endif()
target_link_libraries(PixelWaveStudio PRIVATE
    pixelwave_core
    imgui_lib
)
if(MSVC)
    target_compile_options(PixelWaveStudio PRIVATE /W4 /permissive-)
else()
    target_compile_options(PixelWaveStudio PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Copy default presets alongside executable if present
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/presets")
    add_custom_command(TARGET PixelWaveStudio POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/presets
            $<TARGET_FILE_DIR:PixelWaveStudio>/presets
    )
endif()

# Automated Test Suite
if(PIXELWAVE_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    enable_testing()

    add_executable(test_dsp tests/test_dsp.cpp)
    target_link_libraries(test_dsp PRIVATE pixelwave_core)
    add_test(NAME PixelWave_DSP_Validation COMMAND test_dsp)

    add_executable(test_export tests/test_export.cpp)
    target_link_libraries(test_export PRIVATE pixelwave_core)
    add_test(NAME PixelWave_AudioExport_Validation COMMAND test_export)

    add_executable(test_project tests/test_project.cpp)
    target_link_libraries(test_project PRIVATE pixelwave_core)
    add_test(NAME PixelWave_ProjectAndRealtime_Validation COMMAND test_project)
endif()