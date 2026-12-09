# PixelWave Studio Wiki

Welcome to the **PixelWave Studio** Wiki! This guide covers every synth engine, piano/MIDI learning mode, preset bank, export option, and build target in the project.

---


 <img width="1920" height="1080" alt="screenshot_009" src="https://github.com/user-attachments/assets/f07e4971-94c4-4593-9c99-753f3303ec62" />



## 1. Sound Engines

PixelWave Studio includes **3 selectable synthesis engines** in the left panel (**SYNTH ENGINE & WAVEFORMS**):

### 1.1 Chiptune / SFX Engine
- **10 Waveforms** (Primary + Secondary blend):
  - `Square`, `Pulse` (variable duty cycle 1%–99%), `Triangle`, `Sawtooth`, `Reverse Sawtooth`
  - `White Noise`, `Pink Noise`, `Metallic Noise` (6-oscillator inharmonic cluster), `LFSR Noise` (15-bit retro shift register)
  - `Custom Waveform` (interactive 64-step drawable wavetable)
- **Oscillator Features**: Hard Sync, FM Modulation (`0–100%`), Harmonic Boost (`0–100%`), Sub-Oscillator (`-1` octave), Detune (`±1200` cents), Oscillator Mix.

### 1.2 AdLib OPL2 (`YM3812`) Engine
- Powered by **Nuked-OPL3** (`opl3.c` / `opl3.h`) running in authentic OPL2 2-operator FM mode.
- **133 Built-In Patches**:
  - `000–127`: Full **128 General MIDI** melodic instruments (Piano, Chromatic Percussion, Organ, Guitar, Bass, Strings, Ensemble, Brass, Reed, Pipe, Synth Lead, Synth Pad, Synth FX, Ethnic, Percussive, Sound FX).
  - `128–132`: Classic **AdLib Percussion Kit** (`128 AdLib Bass Drum`, `129 AdLib Snare Drum`, `130 AdLib Tom-Tom`, `131 AdLib Top Cymbal`, `132 AdLib Hi-Hat`).
- Supports **18-channel polyphony** during MIDI playback.

### 1.3 Robot Voice Synthesizer
- Glottal pulse/sawtooth excitation + consonant breath noise routed through **3 parallel vocal-tract resonant bandpass filters** (`F1`, `F2`, `F3`) + **Dalek ring modulator**.
- **16 Voice & Phrase Modes**:
  - Vowels: `Ah (Robot)`, `Ee (Android)`, `Ih (Cylon)`, `Oh (Mech)`, `Oo (Droid)`, `Eh (Speak & Spell)`, `Ae (Cyber)`
  - Speech / FX: `Dalek Exterminate`, `Vocoder A-E-I`, `Vocoder O-U-A`, `Ro-Bot Syllable`, `Cy-Ber Syllable`, `Radio Comm Bot`, `Alien Talk`, `Sub Bass Mech`, `Glitch Speech`
- **Controls**: `Formant Shift` (`-50%` to `+50%`), `Glottal Buzz` (`0–100%`), `Dalek Ring Mod` (`0–100%`).

---

## 2. Modulation & Effects (40 Parameters)

| Group | Parameters |
| :--- | :--- |
| **A. Oscillator (8)** | Frequency, Fine Tune, Waveform Blend, Pulse Width, Oscillator Phase, Sub-Oscillator Level, Oscillator Detune, Oscillator Mix |
| **B. Pitch Mod (6)** | Pitch Start, Pitch End, Pitch Sweep, Pitch Sweep Time, Vibrato Depth, Vibrato Speed |
| **C. Amp & Envelope (7)** | Attack, Decay, Sustain, Release, Master Volume, Tremolo Depth, Tremolo Speed |
| **D. Filter & Timbre (6)** | Filter Cutoff, Resonance, Filter Env Amount, Filter Sweep Time, Bit Depth, Sample Rate Reduction |
| **E. Noise & Effects (6)** | Noise Level, Noise Frequency, Noise Color, Distortion, BitCrusher, Ring Modulation |
| **F. Stereo & Spatial (4)** | Stereo Width, Pan, Delay Mix, Reverb Mix |
| **G. Duration & Dynamics (3)** | Sound Duration (`0.01s–60s`), Output Gain (`-24 to +12 dB`), Master Dynamics |

---

## 3. Interactive Piano & MIDI Modes

### 3.1 Ergonomic QWERTY Piano Layout
Your computer keyboard maps to a natural staggered piano layout:
- **White Keys (Home Row)**: `A` (C) · `S` (D) · `D` (E) · `F` (F) · `G` (G) · `H` (A) · `J` (B) · `K` (C+1) · `L` (D+1) · `;` (E+1) · `'` (F+1)
- **Black Keys (Top Row)**: `W` (C#) · `E` (D#) · `T` (F#) · `Y` (G#) · `U` (A#) · `O` (C#+1) · `P` (D#+1) · `]` (F#+1)
- **Octave Shift**: `Z` (Down) / `X` (Up) or `-` / `=`
- **Mouse**: Click or drag across the 3-octave UI piano keys.

### 3.2 MIDI Player (`Load .MID` / `Demo Song`)
- **Song Scrubber**: Drag the `0:00 / 0:00` progress slider or click `<< -5s` / `+5s >>` to jump anywhere in the song.
- **Voice Mode (`Voice: GM Auto` / `Voice: Selected`)**:
  - Defaults to **`GM Auto`** (uses the MIDI file's own GM instruments, with Channel 10 on AdLib drums).
  - Selecting a new AdLib patch, Chiptune waveform, Robot Voice, or Preset automatically switches MIDI to **`Voice: Selected`** (melodic patches override melody; drum patches `128–132` override Channel 10 drums). Click the button anytime to switch back to `GM Auto`.

### 3.3 Mode 1 vs Mode 2
- **Mode 1: Auto Play (Jam)**:
  - Plays the MIDI song automatically and lights up keys in real time (**Cyan** = melody/chords, **Magenta** = bass/drums) with live **Solfège** (`Do Re Mi Fa Sol La Si`).
  - You can jam live on top of the song using the piano or QWERTY keyboard.
- **Mode 2: Learn (Wait Key)**:
  - Pauses at each note or chord and highlights the target key(s) in **Gold** with `PRESS: <Note> (<Solfege>)`.
  - **Simultaneous Chord Detection**: Held matching keys turn **Green**; wrong keys turn **Red** (with no audio output and no advance until the exact chord/note is held).
  - Tracks **Hits**, **Misses**, **Streak**, and **Timing (ms)**.

---

## 4. Presets & Audio Export

- **385 Built-In Presets**: `Arcade`, `Action`, `Movement`, `Sci-Fi`, `AdLib / OPL2`, `Robot Voice`, `UI & Menu`, `Percussion`, `Chiptune Leads`, `Chiptune Bass`, `Ambient & Pads`, `Horror & Boss`, `Misc`.
- **User Presets**: Save, rename, favorite, and delete custom presets (stored in JSON).
- **Export (`Ctrl+E`)**:
  - **WAV**: 16-bit PCM, 24-bit PCM, or 32-bit Float (`44.1 / 48 / 96 kHz`, Mono/Stereo).
  - **MP3**: Encoded via `libshine` (or system `libmp3lame`) and verified after export.

---

## 5. Building & Graphics Fallback

- **Windows Sandbox / VMs / RDP**: If OpenGL 3.0+ is unavailable (`GLFW Error 65542`), `Application.cpp` automatically falls back to **DirectX 11** (`Hardware` → `WARP` software rasterizer) via `imgui_impl_dx11`.
- **CMake Build**:
  ```powershell
  cmake -S PixelWave -B PixelWave/build
  cmake --build PixelWave/build --config Release --target PixelWaveStudio
  ```
- **GitHub Actions**: `.github/workflows/build.yml` automatically builds `PixelWaveStudio.exe` on every push to `main` and uploads it as **`PixelWaveStudio-Windows-x64`**.
