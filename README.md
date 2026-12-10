<div align="center">

# 🎹 PixelWave Studio

### Retro Chiptune Synthesizer, AdLib OPL2, Robot Voice & Interactive MIDI Piano Studio






[![Build PixelWave](https://github.com/codeboxqc/PixelWave/actions/workflows/build.yml/badge.svg)](https://github.com/codeboxqc/PixelWave/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-00d9ff.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-ff4794.svg)](#build-from-source)
[![Platform](https://img.shields.io/badge/Platform-Win%20x64%2FARM64%20%7C%20Linux%20x64%2FARM64-7c4dff.svg)](#download)
[![Presets: 420+](https://img.shields.io/badge/Built--In%20Presets-420%2B-22c55e.svg)](#385-built-in-presets)

*A fast, zero-bloat C++20 retro sound synthesizer, 16-channel Tracker (`.MOD`/`.S3M`/`.XM`/`.IT`), 9 synth engines, game SFX designer, and interactive piano trainer.*

<img width="1920" height="1080" alt="screenshot_009" src="https://github.com/user-attachments/assets/f07e4971-94c4-4593-9c99-753f3303ec62" />

</div>

---


<img width="2720" height="1530" alt="55629281-84d4-423a-a419-f8d2f94ffab7" src="https://github.com/user-attachments/assets/4b7f2c27-8588-42b9-aad9-1b1f8dd409a8" />

## ✨ Key Features

### 🎛️ 3 Sound Engines in One Studio
| Engine | Description | Highlights |
| :--- | :--- | :--- |
| **🎮 Chiptune / SFX** | Classic 8-bit/16-bit synth & SFX generator | 10 waveforms (Square, Pulse PWM, Triangle, Saw, Rev Saw, White/Pink/Metallic/LFSR Noise, Custom 64-step wave), Hard Sync, FM, Sub-Osc, Harmonic Boost |
| **💾 AdLib OPL2 (YM3812)** | Authentic **Nuked-OPL3** FM chip emulation | All **128 General MIDI instruments + 5 AdLib Percussion voices** (133 patches) with 18-channel polyphony |
| **🤖 Robot Voice Synth** | Formant-filtered speech & vocoder synth | 3 parallel vocal-tract resonators (`F1/F2/F3`), glottal buzz, consonant noise, **Dalek ring modulation**, 16 voice/syllable modes |

### 🎹 Interactive Piano & MIDI Learning Studio
- **3-Octave Real-Time Piano UI** with clickable/draggable keys and **Auto-Scroll Octave**
- **Ergonomic QWERTY Piano** (natural staggered layout):
  - **White Keys (Home Row)**: `A` `S` `D` `F` `G` `H` `J` `K` `L` `;` `'`
  - **Black Keys (Top Row)**: `W` `E` · `T` `Y` `U` · `O` `P` · `]`
  - **Octave Shift**: `Z` (Down) / `X` (Up)
- **Standard MIDI (`.mid`) Player** (`Load .MID` or built-in `Demo Song`) with **Progress Scrubber** (`<< -5s` / `+5s >>`):
  - **Mode 1 — Auto Play (Jam)**: Lights up melody (**Cyan**) and bass/drums (**Magenta**) in real time with live **Solfège** (`Do Re Mi Fa Sol La Si`), while you jam live on top. Defaults to **GM Auto** and automatically switches to your newly selected instrument/preset if you change voices mid-song.
  - **Mode 2 — Learn (Wait Key)**: Highlights target notes/chords in **Gold**, turns held matched keys **Green** (and mismatches **Red**), requires exact simultaneous chord presses before advancing, and tracks **Hits, Misses, Streak & Timing (ms)**.

### 🔊 Master DSP, Presets & Export
- **40 Modulation Parameters** across 7 groups (Oscillator, Pitch Mod, ADSR Envelope, Cytomic ZDF Filter, Noise & Effects, Stereo & Spatial, Duration & Dynamics)
- **385 Built-In Presets** across 12 categories (`Arcade`, `Action`, `Movement`, `Sci-Fi`, `AdLib / OPL2`, `Robot Voice`, `UI & Menu`, `Percussion`, `Chiptune Leads`, `Chiptune Bass`, `Ambient & Pads`, `Horror & Boss`, `Misc`) + custom User presets
- **WAV & MP3 Export**: Export 16-bit, 24-bit, or 32-bit float WAV, or MP3 via `libshine` / `libmp3lame`
- **Runs Everywhere on Windows**: OpenGL 3.0 with automatic **DirectX 11 (Hardware → WARP)** fallback for Windows Sandbox, VMs, and RDP

---

## 📥 Download

Pre-built Windows x64 binaries are compiled automatically on every commit:
1. Open the [**Actions**](https://github.com/codeboxqc/PixelWave/actions) tab
2. Click the latest green **Build PixelWave** run
3. Download **`PixelWaveStudio-Windows-x64`** under **Artifacts**

---

## 🛠️ Build from Source

### CMake (Recommended)
CMake automatically fetches all dependencies (`miniaudio`, `nuked_opl3`, `nlohmann/json`, `glfw`, `imgui`, `libshine`):

```powershell
git clone https://github.com/codeboxqc/PixelWave.git
cd PixelWave
cmake -S PixelWave -B PixelWave/build
cmake --build PixelWave/build --config Release --target PixelWaveStudio
```
Executable: `PixelWave/build/Release/PixelWaveStudio.exe`

### Visual Studio (`PixelWave.sln`)
Run CMake once to fetch/build the static dependencies, then build `PixelWave.sln` (`Release | x64`):

```powershell
cmake -S PixelWave -B PixelWave/build
cmake --build PixelWave/build --config Release --target imgui_lib glfw nuked_opl3_lib shine_static
msbuild PixelWave.sln /p:Configuration=Release /p:Platform=x64 /m
```
Executable: `x64/Release/PixelWave.exe`

---

## 📖 Mini-Wiki: Architecture & Controls

| File | Role |
| :--- | :--- |
| `AudioEngine.hpp / .cpp` | Lock-free triple-buffered `SynthVoice`, 18-ch MIDI sequencer, Learn Mode matcher & real-time `miniaudio` callback |
| `AdLibSynth.hpp / .cpp` | `Nuked-OPL3` wrapper + 128 General MIDI & 5 AdLib Percussion OPL2 register patches |
| `RobotVoiceSynth.hpp / .cpp` | 3-bandpass formant vocal tract synthesizer + glottal pulse/saw + Dalek ring mod |
| `MidiPlayer.hpp / .cpp` | Standard MIDI (Format 0/1) parser, solfège formatter & built-in demo song |
| `PresetManager.cpp` / `BuiltinPresets.hpp` | 385 built-in presets + JSON user preset save/load |
| `UI.hpp / .cpp` | Dear ImGui studio layout, 3-octave piano visualizer, MIDI scrubber & transport |
| `Application.hpp / .cpp` | GLFW windowing with OpenGL 3.0 + DirectX 11 (Hardware/WARP) fallback |
| `AudioExporter.hpp / .cpp` | Offline rendering & WAV/MP3 export with decode verification |

### Keyboard Shortcuts
- `Space`: Play / Stop current sound
- `A .. '` / `W, E, T, Y, U, O, P, ]`: Ergonomic Piano keys
- `Z` / `X`: Octave Down / Up
- `Ctrl+Z` / `Ctrl+Y`: Undo / Redo
- `Ctrl+S` / `Ctrl+O` / `Ctrl+E`: Save Project / Open Project / Export WAV or MP3

---

## 📄 License

Released under the free & permissive [**MIT License**](LICENSE).
