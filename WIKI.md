# PixelWave Studio Wiki

Welcome to the **PixelWave Studio** Wiki! This guide covers all **9 synthesis engines**, the **Red 16-Channel Tracker**, **Super Studio** modules, piano/MIDI learning modes, preset banks, export options, and build targets.

---

## 1. Sound Engines (9 Engines + Dual-Layer)

PixelWave Studio includes **9 selectable synthesis engines** in the left panel (**SYNTH ENGINE & WAVEFORMS**), plus **8-voice polyphony** for chords:

### 1.1 Chiptune / SFX Engine
- **10 Waveforms** (Primary + Secondary blend):
  - `Square`, `Pulse` (variable duty cycle 1%–99%), `Triangle`, `Sawtooth`, `Reverse Sawtooth`
  - `White Noise`, `Pink Noise`, `Metallic Noise` (6-oscillator inharmonic cluster), `LFSR Noise` (15-bit retro shift register)
  - `Custom Waveform` (interactive 64-step drawable wavetable)
- **Oscillator Features**: Hard Sync, FM Modulation (`0–100%`), Harmonic Boost (`0–100%`), Sub-Oscillator (`-1` octave), Detune (`±1200` cents), Oscillator Mix, and **50/60 Hz Classic Chiptune Arpeggiator** (`Major`, `Minor`, `Oct`, `Fifth`, `Sus4`).

### 1.2 AdLib OPL2 (`YM3812`) Engine
- Powered by **Nuked-OPL3** (`opl3.c` / `opl3.h`) running in authentic OPL2 2-operator FM mode.
- **133 Built-In Patches**:
  - `000–127`: Full **128 General MIDI** melodic instruments.
  - `128–132`: Classic **AdLib Percussion Kit** (`Bass Drum`, `Snare Drum`, `Tom-Tom`, `Top Cymbal`, `Hi-Hat`).
- Supports **18-channel polyphony** during MIDI playback.

### 1.3 Robot Voice Synthesizer & Live Mic Vocoder
- Glottal pulse/sawtooth excitation + consonant breath noise routed through **3 parallel vocal-tract resonant bandpass filters** (`F1`, `F2`, `F3`) + **Dalek ring modulator**.
- **16 Voice & Phrase Modes** + **Live Mic Vocoder**: click **`Mic Vocoder`** in the top toolbar to speak into your microphone live through the Robot/Dalek formant filter (recorded by **`REC 10s`**).

### 1.4 SAM Retro Text-to-Speech (C64 / Atari 1982 Style)
- Type any custom word or phrase (e.g. `end world`, `GAME OVER`, `READY PLAYER ONE`) into the **SAM Text-to-Speech** box and press **Enter** or **Speak!** (or play any piano key to pitch-shift the speech).
- **Controls**: `Speed` (`0.4x–2.5x`), `Mouth` (`0–100%`), `Throat` (`0–100%`), plus spoken digits `0–9` and English digraph rules.

### 1.5 Sega Genesis / Mega Drive 4-Op FM (`YM2612`)
- Authentic 4-operator FM synthesis with **8 FM algorithms**, feedback, and 9-bit DAC quantization.
- **16 Classic Genesis Patches** (`00 Sonic Slap Bass` through `15 Techno FM Snare`).

### 1.6 Commodore 64 SID (`6581 / 8580`)
- Combined SID waveforms (`Saw`, `Pulse`, `Tri`, `Noise`, `Tri+Saw`, `Pulse+Saw`, `Tri+Pulse+Saw`), **Ring Mod**, and gritty 3-mode resonant SID filter (**Low-Pass / Band-Pass / High-Pass**).

### 1.7 Karplus-Strong Plucked String
- Physical-modeling delay-line synthesis for guitars, harps, sitars, and metallic plucks with **Damping** and **Pluck Brightness** controls.

### 1.8 Wavetable Morph Synth
- **8 Multi-Frame Wavetable Banks** (`Analog Morph`, `PPG Vocal`, `Digital Bell`, `Acid Sweep`, `Organ Harmonics`, `FM Metal`, `Sub Choir`, `Sci-Fi Growl`) with **Morph Position** and **Auto-Scan LFO**.

### 1.9 Lo-Fi DPCM Sampler
- Load any `.wav` or `.mp3` sample, play it chromatically across the 37-key piano with **2–16-bit DPCM crunch**, root MIDI tuning, and sample looping.

### 1.10 Dual-Layer Super Synth (Magenta Section)
- Enable **Layer B** in the left panel to layer **any second synth engine** on top of Layer A with independent patch, semitone offset (`-24..+24 st`), and mix (`0–100%`).

---

## 2. Sequencers, Red Tracker & Super Studio Windows

| Module | Color Theme | Features |
| :--- | :--- | :--- |
| **Red Tracker** | **Crimson / Red** | 16-channel vertical pattern editor (`Note / Inst / Vol / FX`). Imports **`.MOD`**, **`.S3M`**, **`.XM`**, **`.IT`**, **`.PWTRK`** with embedded song instruments & sample loops. Saves **`.PWTRK`**, exports **`.MOD` / `.WAV` / `.MP3`**. Includes **MIDI ↔ Tracker** converters, per-instrument **FX Pedals** (`Chorus`, `Delay`, `Reverb`, `Crush`), and **Remix Tools** (`Humanize`, `Transpose`, `Arp 047/037`, `Euclid Beat`). |
| **MPC Pads** | **Amber / Gold** | 16 color-coded live performance trigger pads (4×4 grid) with custom labels, MIDI note tuning, and **Assign Current Synth**. |
| **Master Rack** | **Emerald / Teal** | Real-time **4-Band Mastering EQ** (`100Hz`, `500Hz`, `2.5kHz`, `8kHz`), soft-knee **Master Limiter/Compressor** with live Gain Reduction readout, and **Retro Tone** switch (`Clean Studio`, `Warm Tape`, `GameBoy Speaker`, `Arcade Cabinet`). |
| **Piano Roll** | **Electric Violet** | Interactive 32-step × 24-note Piano Roll grid with draggable **Filter Cutoff Automation** lane and **Send → Red Tracker**. |
| **SFX Pack** | **Coral / Orange** | Batch Game Dev SFX Generator: exports 3–30 randomized variations (*Coins, Lasers, Explosions, Powerups, Jumps, Karplus Plucks*) directly to **WAV** or **MP3**. |
| **Song Studio (10-Trk)** | **Pink** | 10-track polymorph step sequencer supporting all 9 engines with keyboard/piano step recording. |
| **16-Step Seq** | **Blue** | Classic 16-step chiptune drum & bass loop sequencer with preset save/load. |

---

## 3. Retro Visualizers & Interactive Piano

### 3.1 Center Panel Visualizers (Cyan Selector)
Switch between 4 real-time visualizers:
- **Spectrum**: Classic magnitude spectrum + stereo RMS/peak meters.
- **2D Lissajous**: X-Y stereo vector oscilloscope.
- **32-LED Bars**: 32-band segmented retro LED analyzer with falling peak-hold caps.
- **16-Ch Tracker VU**: Real-time bouncing VU meters for all 16 tracker channels.

### 3.2 37-Key Piano & Falling Notes ("Synthesia")
- **3-Row PC Keyboard Mapping** covering all 37 keys (with blue key labels on every piano key):
  - Row 1: `` ` `` `1` `2` `3` `4` `5` `6` `7` `8` `9` `0` `-` `=`
  - Row 2: `Q` `W` `E` `R` `T` `Y` `U` `I` `O` `P` `[` `]` `\`
  - Row 3: `A` `S` `D` `F` `G` `H` `J` `K` `L` `;` `'`
  - Octave Shift: `Z` / `X`
- **Falling Notes & MIDI Modes**:
  - **Mode 1: Auto Play (Jam)** — scrolls color-coded falling notes down to the piano keys while you jam live.
  - **Mode 2: Learn (Wait Key)** — pauses at each note or chord and waits for the exact simultaneous key combination (**Gold** = target, **Green** = held match, **Red** = mismatch).
- **Red `REC 10s` Button**: Flashing live audio recorder that saves incremented `.wav` files into the `wax/` folder next to the executable.

---

## 4. Presets, Modulation & Audio Export

- **40 Modulation Parameters**: Oscillator, Pitch Mod, Amp/Envelope, Filter & Timbre, Noise & Effects, Stereo & Spatial, Duration & Dynamics.
- **420+ Built-In Presets** across `Arcade`, `Action`, `Movement`, `Sci-Fi`, `AdLib / OPL2`, `Robot Voice`, `SAM Speech`, `Sega YM2612`, `C64 SID`, `Karplus String`, `Wavetable`, `Lo-Fi Sampler`, `UI & Menu`, `Percussion`, `Chiptune Leads`, `Chiptune Bass`, `Ambient & Pads`, `Horror & Boss`, `Misc`.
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
- **Visual Studio Build**:
  ```powershell
  MSBuild.exe PixelWave.sln /p:Configuration=Release /p:Platform=x64
  ```
- **GitHub Actions**: `.github/workflows/build.yml` automatically builds `PixelWaveStudio.exe` on every push to `main` and uploads it as **`PixelWaveStudio-Windows-x64`**.
