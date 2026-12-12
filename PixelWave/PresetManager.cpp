
#include "PresetManager.hpp"
#include "AdLibSynth.hpp"
#include "BuiltinPresets.hpp"
#include "ExtraSynths.hpp"
#include "ProjectManager.hpp"
#include "RobotVoiceSynth.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace pw {

using json = nlohmann::json;

PresetManager::PresetManager() {
    loadBuiltInPresets();
}

void PresetManager::loadBuiltInPresets() {
    presets_.erase(
        std::remove_if(presets_.begin(), presets_.end(), [](const Preset& p) { return p.builtIn; }),
        presets_.end()
    );

    auto add = [&](const char* id, const char* name, const char* cat, auto configureFn) {
        Preset p;
        p.id = id;
        p.name = name;
        p.category = cat;
        p.builtIn = true;
        p.params.resetDefaults();
        configureFn(p.params);
        p.params.clampAll();
        presets_.push_back(std::move(p));
    };

    // ===================== ARCADE (9) =====================
    add("arc_coin", "Classic 8-Bit Coin", "Arcade", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Pulse;
        s.set(ParamId::PulseWidth, 50.0f);
        s.set(ParamId::Frequency, 987.77f); // B5
        s.set(ParamId::PitchStart, 987.77f);
        s.set(ParamId::PitchEnd, 1318.51f); // E6
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 65.0f);
        s.set(ParamId::Attack, 2.0f);
        s.set(ParamId::Decay, 80.0f);
        s.set(ParamId::Sustain, 65.0f);
        s.set(ParamId::Release, 210.0f);
        s.set(ParamId::SoundDuration, 0.36f);
        s.set(ParamId::FilterCutoff, 14000.0f);
        s.set(ParamId::BitDepth, 8.0f);
        s.set(ParamId::MasterVolume, 85.0f);
    });

    add("arc_powerup", "Power-Up", "Arcade", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Pulse;
        s.secondaryWaveform = WaveformType::Triangle;
        s.set(ParamId::WaveformBlend, 25.0f);
        s.set(ParamId::PulseWidth, 25.0f);
        s.set(ParamId::Frequency, 330.0f);
        s.set(ParamId::PitchStart, 261.63f);
        s.set(ParamId::PitchEnd, 1567.98f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 520.0f);
        s.set(ParamId::VibratoDepth, 18.0f);
        s.set(ParamId::VibratoSpeed, 14.0f);
        s.set(ParamId::Attack, 5.0f);
        s.set(ParamId::Decay, 120.0f);
        s.set(ParamId::Sustain, 80.0f);
        s.set(ParamId::Release, 160.0f);
        s.set(ParamId::SoundDuration, 0.65f);
        s.set(ParamId::DelayMix, 18.0f);
    });

    add("arc_1up", "Extra Life", "Arcade", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Square;
        s.secondaryWaveform = WaveformType::Pulse;
        s.set(ParamId::PulseWidth, 25.0f);
        s.set(ParamId::OscillatorDetune, 1200.0f);
        s.set(ParamId::OscillatorMix, 30.0f);
        s.set(ParamId::Frequency, 523.25f);
        s.set(ParamId::PitchStart, 523.25f);
        s.set(ParamId::PitchEnd, 2093.0f);
        s.set(ParamId::PitchSweep, 90.0f);
        s.set(ParamId::PitchSweepTime, 620.0f);
        s.set(ParamId::TremoloDepth, 30.0f);
        s.set(ParamId::TremoloSpeed, 12.0f);
        s.set(ParamId::Attack, 4.0f);
        s.set(ParamId::Decay, 150.0f);
        s.set(ParamId::Sustain, 75.0f);
        s.set(ParamId::Release, 220.0f);
        s.set(ParamId::SoundDuration, 0.80f);
        s.set(ParamId::ReverbMix, 15.0f);
    });

    add("arc_gameover", "Game Over", "Arcade", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Sawtooth;
        s.secondaryWaveform = WaveformType::Square;
        s.set(ParamId::WaveformBlend, 40.0f);
        s.set(ParamId::Frequency, 392.0f);
        s.set(ParamId::PitchStart, 440.0f);
        s.set(ParamId::PitchEnd, 92.5f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 1250.0f);
        s.set(ParamId::VibratoDepth, 24.0f);
        s.set(ParamId::VibratoSpeed, 6.5f);
        s.set(ParamId::Attack, 12.0f);
        s.set(ParamId::Decay, 400.0f);
        s.set(ParamId::Sustain, 55.0f);
        s.set(ParamId::Release, 420.0f);
        s.set(ParamId::FilterCutoff, 3200.0f);
        s.set(ParamId::FilterEnvAmount, 45.0f);
        s.set(ParamId::FilterSweepTime, 900.0f);
        s.set(ParamId::SoundDuration, 1.45f);
    });

    add("arc_menu_sel", "Menu Selection", "Arcade", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Pulse;
        s.set(ParamId::PulseWidth, 25.0f);
        s.set(ParamId::Frequency, 660.0f);
        s.set(ParamId::PitchStart, 620.0f);
        s.set(ParamId::PitchEnd, 740.0f);
        s.set(ParamId::PitchSweep, 65.0f);
        s.set(ParamId::PitchSweepTime, 40.0f);
        s.set(ParamId::Attack, 1.0f);
        s.set(ParamId::Decay, 35.0f);
        s.set(ParamId::Sustain, 30.0f);
        s.set(ParamId::Release, 35.0f);
        s.set(ParamId::SoundDuration, 0.09f);
    });

    add("arc_menu_ok", "Menu Confirmation", "Arcade", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Square;
        s.set(ParamId::OscillatorDetune, 700.0f); // Perfect 5th chime
        s.set(ParamId::OscillatorMix, 35.0f);
        s.set(ParamId::Frequency, 587.33f);
        s.set(ParamId::PitchStart, 587.33f);
        s.set(ParamId::PitchEnd, 880.0f);
        s.set(ParamId::PitchSweep, 95.0f);
        s.set(ParamId::PitchSweepTime, 90.0f);
        s.set(ParamId::Attack, 2.0f);
        s.set(ParamId::Decay, 70.0f);
        s.set(ParamId::Sustain, 50.0f);
        s.set(ParamId::Release, 110.0f);
        s.set(ParamId::SoundDuration, 0.24f);
    });

    add("arc_jump", "Retro Jump", "Arcade", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Pulse;
        s.set(ParamId::PulseWidth, 30.0f);
        s.set(ParamId::Frequency, 220.0f);
        s.set(ParamId::PitchStart, 190.0f);
        s.set(ParamId::PitchEnd, 760.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 210.0f);
        s.set(ParamId::Attack, 2.0f);
        s.set(ParamId::Decay, 90.0f);
        s.set(ParamId::Sustain, 45.0f);
        s.set(ParamId::Release, 85.0f);
        s.set(ParamId::SoundDuration, 0.26f);
    });

    add("arc_laser", "Retro Laser", "Arcade", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Sawtooth;
        s.secondaryWaveform = WaveformType::Pulse;
        s.set(ParamId::WaveformBlend, 35.0f);
        s.set(ParamId::PulseWidth, 18.0f);
        s.set(ParamId::Frequency, 1400.0f);
        s.set(ParamId::PitchStart, 1850.0f);
        s.set(ParamId::PitchEnd, 140.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 220.0f);
        s.set(ParamId::FilterCutoff, 5500.0f);
        s.set(ParamId::Resonance, 45.0f);
        s.set(ParamId::FilterEnvAmount, 55.0f);
        s.set(ParamId::FilterSweepTime, 180.0f);
        s.set(ParamId::Attack, 1.0f);
        s.set(ParamId::Decay, 130.0f);
        s.set(ParamId::Sustain, 20.0f);
        s.set(ParamId::Release, 75.0f);
        s.set(ParamId::SoundDuration, 0.25f);
    });

    add("arc_explosion", "Arcade Explosion", "Arcade", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::LfsrNoise;
        s.set(ParamId::Frequency, 140.0f);
        s.set(ParamId::PitchStart, 360.0f);
        s.set(ParamId::PitchEnd, 35.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 650.0f);
        s.set(ParamId::NoiseLevel, 65.0f);
        s.set(ParamId::NoiseFrequency, 2400.0f);
        s.set(ParamId::NoiseColor, 1.0f); // Pink
        s.set(ParamId::FilterCutoff, 1800.0f);
        s.set(ParamId::FilterEnvAmount, 65.0f);
        s.set(ParamId::FilterSweepTime, 600.0f);
        s.set(ParamId::BitDepth, 6.0f);
        s.set(ParamId::SampleRateReduction, 11025.0f);
        s.set(ParamId::Distortion, 45.0f);
        s.set(ParamId::Attack, 3.0f);
        s.set(ParamId::Decay, 420.0f);
        s.set(ParamId::Sustain, 15.0f);
        s.set(ParamId::Release, 320.0f);
        s.set(ParamId::SoundDuration, 0.85f);
    });

    // ===================== ACTION (8) =====================
    add("act_gunshot", "Synthetic Gunshot", "Action", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::WhiteNoise;
        s.set(ParamId::Frequency, 180.0f);
        s.set(ParamId::SubOscLevel, 55.0f);
        s.set(ParamId::PitchStart, 260.0f);
        s.set(ParamId::PitchEnd, 42.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 110.0f);
        s.set(ParamId::NoiseLevel, 80.0f);
        s.set(ParamId::NoiseFrequency, 7500.0f);
        s.set(ParamId::FilterCutoff, 3800.0f);
        s.set(ParamId::FilterEnvAmount, 75.0f);
        s.set(ParamId::FilterSweepTime, 140.0f);
        s.set(ParamId::Distortion, 65.0f);
        s.set(ParamId::Attack, 0.5f);
        s.set(ParamId::Decay, 160.0f);
        s.set(ParamId::Sustain, 5.0f);
        s.set(ParamId::Release, 140.0f);
        s.set(ParamId::MasterDynamics, 75.0f);
        s.set(ParamId::SoundDuration, 0.34f);
    });

    add("act_scifi_wpn", "Sci-Fi Weapon", "Action", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Sawtooth;
        s.secondaryWaveform = WaveformType::Pulse;
        s.oscHardSync = true;
        s.fmIndex = 35.0f;
        s.set(ParamId::OscillatorDetune, 350.0f);
        s.set(ParamId::OscillatorMix, 45.0f);
        s.set(ParamId::PitchStart, 2400.0f);
        s.set(ParamId::PitchEnd, 110.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 310.0f);
        s.set(ParamId::RingModulation, 42.0f);
        s.set(ParamId::FilterCutoff, 4200.0f);
        s.set(ParamId::Resonance, 65.0f);
        s.set(ParamId::Distortion, 30.0f);
        s.set(ParamId::DelayMix, 22.0f);
        s.set(ParamId::Attack, 2.0f);
        s.set(ParamId::Decay, 220.0f);
        s.set(ParamId::Sustain, 15.0f);
        s.set(ParamId::Release, 180.0f);
        s.set(ParamId::SoundDuration, 0.45f);
    });

    add("act_charge", "Energy Charge", "Action", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Sawtooth;
        s.secondaryWaveform = WaveformType::Triangle;
        s.set(ParamId::WaveformBlend, 35.0f);
        s.set(ParamId::OscillatorDetune, 14.0f);
        s.set(ParamId::OscillatorMix, 50.0f);
        s.set(ParamId::PitchStart, 120.0f);
        s.set(ParamId::PitchEnd, 2200.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 1200.0f);
        s.set(ParamId::TremoloDepth, 35.0f);
        s.set(ParamId::TremoloSpeed, 18.0f);
        s.set(ParamId::FilterCutoff, 400.0f);
        s.set(ParamId::Resonance, 60.0f);
        s.set(ParamId::FilterEnvAmount, -85.0f);
        s.set(ParamId::FilterSweepTime, 1200.0f);
        s.set(ParamId::Attack, 700.0f);
        s.set(ParamId::Decay, 100.0f);
        s.set(ParamId::Sustain, 95.0f);
        s.set(ParamId::Release, 250.0f);
        s.set(ParamId::StereoWidth, 160.0f);
        s.set(ParamId::ReverbMix, 28.0f);
        s.set(ParamId::SoundDuration, 1.35f);
    });

    add("act_shock", "Electric Shock", "Action", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::MetallicNoise;
        s.secondaryWaveform = WaveformType::Pulse;
        s.set(ParamId::WaveformBlend, 45.0f);
        s.set(ParamId::Frequency, 180.0f);
        s.set(ParamId::VibratoDepth, 85.0f);
        s.set(ParamId::VibratoSpeed, 29.0f);
        s.set(ParamId::TremoloDepth, 75.0f);
        s.set(ParamId::TremoloSpeed, 26.0f);
        s.set(ParamId::NoiseLevel, 55.0f);
        s.set(ParamId::NoiseColor, 2.0f); // Metallic
        s.set(ParamId::NoiseFrequency, 11000.0f);
        s.set(ParamId::BitCrusher, 52.0f);
        s.set(ParamId::RingModulation, 55.0f);
        s.set(ParamId::Distortion, 50.0f);
        s.set(ParamId::Attack, 2.0f);
        s.set(ParamId::Decay, 280.0f);
        s.set(ParamId::Sustain, 45.0f);
        s.set(ParamId::Release, 160.0f);
        s.set(ParamId::SoundDuration, 0.55f);
    });

    add("act_mech", "Mechanical Impact", "Action", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::MetallicNoise;
        s.set(ParamId::Frequency, 290.0f);
        s.set(ParamId::SubOscLevel, 70.0f);
        s.set(ParamId::PitchStart, 420.0f);
        s.set(ParamId::PitchEnd, 75.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 120.0f);
        s.set(ParamId::RingModulation, 65.0f);
        s.set(ParamId::FilterCutoff, 2600.0f);
        s.set(ParamId::Resonance, 55.0f);
        s.set(ParamId::Distortion, 40.0f);
        s.set(ParamId::ReverbMix, 22.0f);
        s.set(ParamId::Attack, 1.0f);
        s.set(ParamId::Decay, 190.0f);
        s.set(ParamId::Sustain, 10.0f);
        s.set(ParamId::Release, 160.0f);
        s.set(ParamId::SoundDuration, 0.42f);
    });

    add("act_boom", "Explosion", "Action", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::PinkNoise;
        s.set(ParamId::Frequency, 95.0f);
        s.set(ParamId::SubOscLevel, 90.0f);
        s.set(ParamId::PitchStart, 140.0f);
        s.set(ParamId::PitchEnd, 28.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 750.0f);
        s.set(ParamId::NoiseLevel, 90.0f);
        s.set(ParamId::NoiseColor, 1.0f);
        s.set(ParamId::NoiseFrequency, 3200.0f);
        s.set(ParamId::FilterCutoff, 900.0f);
        s.set(ParamId::FilterEnvAmount, 75.0f);
        s.set(ParamId::FilterSweepTime, 900.0f);
        s.set(ParamId::Distortion, 70.0f);
        s.set(ParamId::ReverbMix, 35.0f);
        s.set(ParamId::MasterDynamics, 80.0f);
        s.set(ParamId::Attack, 4.0f);
        s.set(ParamId::Decay, 680.0f);
        s.set(ParamId::Sustain, 18.0f);
        s.set(ParamId::Release, 580.0f);
        s.set(ParamId::SoundDuration, 1.45f);
    });

    add("act_whoosh", "Whoosh", "Action", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::PinkNoise;
        s.set(ParamId::NoiseLevel, 95.0f);
        s.set(ParamId::NoiseColor, 1.0f);
        s.set(ParamId::NoiseFrequency, 6000.0f);
        s.set(ParamId::FilterCutoff, 450.0f);
        s.set(ParamId::Resonance, 52.0f);
        s.set(ParamId::FilterEnvAmount, 75.0f);
        s.set(ParamId::FilterSweepTime, 520.0f);
        s.set(ParamId::StereoWidth, 175.0f);
        s.set(ParamId::ReverbMix, 20.0f);
        s.set(ParamId::Attack, 180.0f);
        s.set(ParamId::Decay, 180.0f);
        s.set(ParamId::Sustain, 20.0f);
        s.set(ParamId::Release, 260.0f);
        s.set(ParamId::SoundDuration, 0.65f);
    });

    add("act_impact", "Impact", "Action", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Triangle;
        s.set(ParamId::Frequency, 120.0f);
        s.set(ParamId::SubOscLevel, 80.0f);
        s.set(ParamId::PitchStart, 220.0f);
        s.set(ParamId::PitchEnd, 36.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 130.0f);
        s.set(ParamId::NoiseLevel, 45.0f);
        s.set(ParamId::NoiseColor, 1.0f);
        s.set(ParamId::NoiseFrequency, 1500.0f);
        s.set(ParamId::FilterCutoff, 1400.0f);
        s.set(ParamId::Distortion, 55.0f);
        s.set(ParamId::MasterDynamics, 80.0f);
        s.set(ParamId::Attack, 1.0f);
        s.set(ParamId::Decay, 170.0f);
        s.set(ParamId::Sustain, 5.0f);
        s.set(ParamId::Release, 110.0f);
        s.set(ParamId::SoundDuration, 0.30f);
    });

    // ===================== MOVEMENT (6) =====================
    add("mov_footsteps", "Footsteps", "Movement", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::PinkNoise;
        s.set(ParamId::Frequency, 110.0f);
        s.set(ParamId::NoiseLevel, 85.0f);
        s.set(ParamId::NoiseColor, 1.0f);
        s.set(ParamId::NoiseFrequency, 1200.0f);
        s.set(ParamId::FilterCutoff, 950.0f);
        s.set(ParamId::Resonance, 22.0f);
        s.set(ParamId::Attack, 2.0f);
        s.set(ParamId::Decay, 55.0f);
        s.set(ParamId::Sustain, 5.0f);
        s.set(ParamId::Release, 45.0f);
        s.set(ParamId::SoundDuration, 0.12f);
    });

    add("mov_jump", "Jump", "Movement", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Triangle;
        s.secondaryWaveform = WaveformType::Pulse;
        s.set(ParamId::WaveformBlend, 30.0f);
        s.set(ParamId::PitchStart, 160.0f);
        s.set(ParamId::PitchEnd, 620.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 190.0f);
        s.set(ParamId::Attack, 3.0f);
        s.set(ParamId::Decay, 110.0f);
        s.set(ParamId::Sustain, 35.0f);
        s.set(ParamId::Release, 90.0f);
        s.set(ParamId::SoundDuration, 0.24f);
    });

    add("mov_landing", "Landing", "Movement", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Triangle;
        s.set(ParamId::SubOscLevel, 65.0f);
        s.set(ParamId::PitchStart, 150.0f);
        s.set(ParamId::PitchEnd, 45.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 90.0f);
        s.set(ParamId::NoiseLevel, 55.0f);
        s.set(ParamId::NoiseColor, 1.0f);
        s.set(ParamId::NoiseFrequency, 1000.0f);
        s.set(ParamId::FilterCutoff, 720.0f);
        s.set(ParamId::Attack, 1.0f);
        s.set(ParamId::Decay, 85.0f);
        s.set(ParamId::Sustain, 0.0f);
        s.set(ParamId::Release, 65.0f);
        s.set(ParamId::SoundDuration, 0.17f);
    });

    add("mov_sliding", "Sliding", "Movement", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::WhiteNoise;
        s.set(ParamId::NoiseLevel, 90.0f);
        s.set(ParamId::NoiseColor, 0.0f);
        s.set(ParamId::NoiseFrequency, 3800.0f);
        s.set(ParamId::FilterCutoff, 1600.0f);
        s.set(ParamId::Resonance, 38.0f);
        s.set(ParamId::FilterEnvAmount, 45.0f);
        s.set(ParamId::FilterSweepTime, 480.0f);
        s.set(ParamId::Attack, 25.0f);
        s.set(ParamId::Decay, 260.0f);
        s.set(ParamId::Sustain, 35.0f);
        s.set(ParamId::Release, 220.0f);
        s.set(ParamId::SoundDuration, 0.58f);
    });

    add("mov_falling", "Falling", "Movement", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Triangle;
        s.secondaryWaveform = WaveformType::Sawtooth;
        s.set(ParamId::WaveformBlend, 25.0f);
        s.set(ParamId::PitchStart, 1150.0f);
        s.set(ParamId::PitchEnd, 110.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 950.0f);
        s.set(ParamId::VibratoDepth, 16.0f);
        s.set(ParamId::VibratoSpeed, 9.0f);
        s.set(ParamId::FilterCutoff, 3600.0f);
        s.set(ParamId::Attack, 15.0f);
        s.set(ParamId::Decay, 400.0f);
        s.set(ParamId::Sustain, 60.0f);
        s.set(ParamId::Release, 320.0f);
        s.set(ParamId::SoundDuration, 1.05f);
    });

    add("mov_running", "Running", "Movement", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::PinkNoise;
        s.set(ParamId::NoiseLevel, 85.0f);
        s.set(ParamId::NoiseColor, 1.0f);
        s.set(ParamId::NoiseFrequency, 1800.0f);
        s.set(ParamId::TremoloDepth, 95.0f);
        s.set(ParamId::TremoloSpeed, 7.5f);
        s.set(ParamId::FilterCutoff, 1100.0f);
        s.set(ParamId::Attack, 20.0f);
        s.set(ParamId::Decay, 100.0f);
        s.set(ParamId::Sustain, 85.0f);
        s.set(ParamId::Release, 120.0f);
        s.set(ParamId::SoundDuration, 1.10f);
    });

    // ===================== SCI-FI (7) =====================
    add("sci_ufo", "UFO", "Sci-Fi", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Triangle;
        s.secondaryWaveform = WaveformType::Sawtooth;
        s.set(ParamId::WaveformBlend, 30.0f);
        s.set(ParamId::Frequency, 520.0f);
        s.set(ParamId::VibratoDepth, 68.0f);
        s.set(ParamId::VibratoSpeed, 5.2f);
        s.set(ParamId::TremoloDepth, 30.0f);
        s.set(ParamId::TremoloSpeed, 5.2f);
        s.set(ParamId::FilterCutoff, 2800.0f);
        s.set(ParamId::Resonance, 55.0f);
        s.set(ParamId::StereoWidth, 180.0f);
        s.set(ParamId::DelayMix, 35.0f);
        s.set(ParamId::ReverbMix, 35.0f);
        s.set(ParamId::Attack, 180.0f);
        s.set(ParamId::Decay, 200.0f);
        s.set(ParamId::Sustain, 80.0f);
        s.set(ParamId::Release, 450.0f);
        s.set(ParamId::SoundDuration, 1.60f);
    });

    add("sci_alien", "Alien Communication", "Sci-Fi", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Pulse;
        s.secondaryWaveform = WaveformType::Custom;
        s.fmIndex = 58.0f;
        s.set(ParamId::OscillatorDetune, 420.0f);
        s.set(ParamId::OscillatorMix, 40.0f);
        s.set(ParamId::Frequency, 760.0f);
        s.set(ParamId::VibratoDepth, 92.0f);
        s.set(ParamId::VibratoSpeed, 19.5f);
        s.set(ParamId::RingModulation, 50.0f);
        s.set(ParamId::FilterCutoff, 4200.0f);
        s.set(ParamId::Resonance, 72.0f);
        s.set(ParamId::DelayMix, 30.0f);
        s.set(ParamId::Attack, 15.0f);
        s.set(ParamId::Decay, 300.0f);
        s.set(ParamId::Sustain, 65.0f);
        s.set(ParamId::Release, 260.0f);
        s.set(ParamId::SoundDuration, 0.95f);
    });

    add("sci_teleport", "Teleport", "Sci-Fi", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Sawtooth;
        s.secondaryWaveform = WaveformType::Triangle;
        s.set(ParamId::WaveformBlend, 50.0f);
        s.set(ParamId::PitchStart, 220.0f);
        s.set(ParamId::PitchEnd, 3200.0f);
        s.set(ParamId::PitchSweep, 100.0f);
        s.set(ParamId::PitchSweepTime, 780.0f);
        s.set(ParamId::VibratoDepth, 45.0f);
        s.set(ParamId::VibratoSpeed, 16.0f);
        s.set(ParamId::RingModulation, 35.0f);
        s.set(ParamId::StereoWidth, 185.0f);
        s.set(ParamId::DelayMix, 42.0f);
        s.set(ParamId::ReverbMix, 45.0f);
        s.set(ParamId::Attack, 120.0f);
        s.set(ParamId::Decay, 250.0f);
        s.set(ParamId::Sustain, 55.0f);
        s.set(ParamId::Release, 380.0f);
        s.set(ParamId::SoundDuration, 1.15f);
    });

    add("sci_engine", "Space Engine", "Sci-Fi", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Sawtooth;
        s.secondaryWaveform = WaveformType::ReverseSawtooth;
        s.set(ParamId::Frequency, 72.0f);
        s.set(ParamId::SubOscLevel, 85.0f);
        s.set(ParamId::OscillatorDetune, 18.0f);
        s.set(ParamId::OscillatorMix, 50.0f);
        s.set(ParamId::NoiseLevel, 32.0f);
        s.set(ParamId::NoiseColor, 1.0f);
        s.set(ParamId::NoiseFrequency, 450.0f);
        s.set(ParamId::FilterCutoff, 380.0f);
        s.set(ParamId::Resonance, 35.0f);
        s.set(ParamId::TremoloDepth, 18.0f);
        s.set(ParamId::TremoloSpeed, 3.2f);
        s.set(ParamId::StereoWidth, 150.0f);
        s.set(ParamId::ReverbMix, 25.0f);
        s.set(ParamId::Attack, 350.0f);
        s.set(ParamId::Decay, 300.0f);
        s.set(ParamId::Sustain, 85.0f);
        s.set(ParamId::Release, 500.0f);
        s.set(ParamId::SoundDuration, 2.20f);
    });

    add("sci_robot", "Robot Voice", "Sci-Fi", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Sawtooth;
        s.set(ParamId::Frequency, 155.0f);
        s.set(ParamId::OscillatorDetune, -500.0f);
        s.set(ParamId::OscillatorMix, 30.0f);
        s.set(ParamId::RingModulation, 78.0f);
        s.set(ParamId::BitCrusher, 40.0f);
        s.set(ParamId::FilterCutoff, 1900.0f);
        s.set(ParamId::Resonance, 68.0f);
        s.set(ParamId::TremoloDepth, 45.0f);
        s.set(ParamId::TremoloSpeed, 14.0f);
        s.set(ParamId::Attack, 15.0f);
        s.set(ParamId::Decay, 150.0f);
        s.set(ParamId::Sustain, 75.0f);
        s.set(ParamId::Release, 180.0f);
        s.set(ParamId::SoundDuration, 0.72f);
    });

    add("sci_glitch", "Electronic Glitch", "Sci-Fi", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::LfsrNoise;
        s.secondaryWaveform = WaveformType::Pulse;
        s.set(ParamId::WaveformBlend, 50.0f);
        s.set(ParamId::Frequency, 620.0f);
        s.set(ParamId::VibratoDepth, 100.0f);
        s.set(ParamId::VibratoSpeed, 30.0f);
        s.set(ParamId::BitDepth, 3.0f);
        s.set(ParamId::SampleRateReduction, 3200.0f);
        s.set(ParamId::BitCrusher, 82.0f);
        s.set(ParamId::RingModulation, 45.0f);
        s.set(ParamId::Distortion, 40.0f);
        s.set(ParamId::Attack, 1.0f);
        s.set(ParamId::Decay, 90.0f);
        s.set(ParamId::Sustain, 55.0f);
        s.set(ParamId::Release, 60.0f);
        s.set(ParamId::SoundDuration, 0.28f);
    });

    add("sci_scanner", "Futuristic Scanner", "Sci-Fi", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Triangle;
        s.harmonicBoost = 40.0f;
        s.set(ParamId::Frequency, 880.0f);
        s.set(ParamId::VibratoDepth, 50.0f);
        s.set(ParamId::VibratoSpeed, 2.2f);
        s.set(ParamId::FilterCutoff, 3500.0f);
        s.set(ParamId::Resonance, 65.0f);
        s.set(ParamId::StereoWidth, 165.0f);
        s.set(ParamId::DelayMix, 38.0f);
        s.set(ParamId::ReverbMix, 40.0f);
        s.set(ParamId::Attack, 80.0f);
        s.set(ParamId::Decay, 200.0f);
        s.set(ParamId::Sustain, 70.0f);
        s.set(ParamId::Release, 420.0f);
        s.set(ParamId::SoundDuration, 1.40f);
    });

    // ===================== MISC (6) =====================
    add("msc_beep", "Digital Beep", "Misc", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Square;
        s.set(ParamId::Frequency, 1000.0f);
        s.set(ParamId::FilterCutoff, 8000.0f);
        s.set(ParamId::Attack, 2.0f);
        s.set(ParamId::Decay, 20.0f);
        s.set(ParamId::Sustain, 90.0f);
        s.set(ParamId::Release, 25.0f);
        s.set(ParamId::SoundDuration, 0.16f);
    });

    add("msc_alarm", "Alarm", "Misc", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Pulse;
        s.set(ParamId::PulseWidth, 35.0f);
        s.set(ParamId::Frequency, 880.0f);
        s.set(ParamId::VibratoDepth, 55.0f);
        s.set(ParamId::VibratoSpeed, 4.0f);
        s.set(ParamId::TremoloDepth, 80.0f);
        s.set(ParamId::TremoloSpeed, 4.0f);
        s.set(ParamId::FilterCutoff, 5200.0f);
        s.set(ParamId::Distortion, 15.0f);
        s.set(ParamId::Attack, 5.0f);
        s.set(ParamId::Decay, 50.0f);
        s.set(ParamId::Sustain, 95.0f);
        s.set(ParamId::Release, 90.0f);
        s.set(ParamId::SoundDuration, 1.25f);
    });

    add("msc_notify", "Notification", "Misc", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Triangle;
        s.secondaryWaveform = WaveformType::Custom;
        s.set(ParamId::WaveformBlend, 40.0f);
        s.set(ParamId::OscillatorDetune, 700.0f);
        s.set(ParamId::OscillatorMix, 28.0f);
        s.set(ParamId::PitchStart, 659.25f);
        s.set(ParamId::PitchEnd, 987.77f);
        s.set(ParamId::PitchSweep, 85.0f);
        s.set(ParamId::PitchSweepTime, 120.0f);
        s.set(ParamId::ReverbMix, 28.0f);
        s.set(ParamId::Attack, 4.0f);
        s.set(ParamId::Decay, 140.0f);
        s.set(ParamId::Sustain, 45.0f);
        s.set(ParamId::Release, 240.0f);
        s.set(ParamId::SoundDuration, 0.48f);
    });

    add("msc_radar", "Radar", "Misc", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Triangle;
        s.set(ParamId::Frequency, 1320.0f);
        s.set(ParamId::FilterCutoff, 4000.0f);
        s.set(ParamId::Resonance, 45.0f);
        s.set(ParamId::DelayMix, 48.0f);
        s.set(ParamId::ReverbMix, 55.0f);
        s.set(ParamId::Attack, 3.0f);
        s.set(ParamId::Decay, 160.0f);
        s.set(ParamId::Sustain, 10.0f);
        s.set(ParamId::Release, 520.0f);
        s.set(ParamId::SoundDuration, 1.10f);
    });

    add("msc_warning", "Warning Signal", "Misc", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Sawtooth;
        s.set(ParamId::Frequency, 440.0f);
        s.set(ParamId::OscillatorDetune, 600.0f); // Tritone urgency
        s.set(ParamId::OscillatorMix, 40.0f);
        s.set(ParamId::TremoloDepth, 88.0f);
        s.set(ParamId::TremoloSpeed, 6.0f);
        s.set(ParamId::FilterCutoff, 3000.0f);
        s.set(ParamId::Distortion, 25.0f);
        s.set(ParamId::Attack, 5.0f);
        s.set(ParamId::Decay, 60.0f);
        s.set(ParamId::Sustain, 90.0f);
        s.set(ParamId::Release, 80.0f);
        s.set(ParamId::SoundDuration, 1.00f);
    });

    add("msc_ambience", "Electronic Ambience", "Misc", [](SynthParams& s) {
        s.primaryWaveform = WaveformType::Triangle;
        s.secondaryWaveform = WaveformType::Sawtooth;
        s.set(ParamId::WaveformBlend, 45.0f);
        s.set(ParamId::Frequency, 164.81f); // E3
        s.set(ParamId::OscillatorDetune, 707.0f); // Detuned 5th pad
        s.set(ParamId::OscillatorMix, 50.0f);
        s.set(ParamId::SubOscLevel, 45.0f);
        s.set(ParamId::VibratoDepth, 12.0f);
        s.set(ParamId::VibratoSpeed, 0.35f);
        s.set(ParamId::NoiseLevel, 15.0f);
        s.set(ParamId::NoiseColor, 1.0f);
        s.set(ParamId::NoiseFrequency, 1200.0f);
        s.set(ParamId::FilterCutoff, 1100.0f);
        s.set(ParamId::Resonance, 25.0f);
        s.set(ParamId::StereoWidth, 190.0f);
        s.set(ParamId::DelayMix, 35.0f);
        s.set(ParamId::ReverbMix, 65.0f);
        s.set(ParamId::Attack, 900.0f);
        s.set(ParamId::Decay, 600.0f);
        s.set(ParamId::Sustain, 75.0f);
        s.set(ParamId::Release, 1200.0f);
        s.set(ParamId::SoundDuration, 3.50f);
    });

    detail::append200BuiltInPresets(presets_);

    // ===================== ADLIB / OPL2 (133: 128 GM + 5 Percussion) =====================
    for (int i = 0; i < kAdLibPatchCount; ++i) {
        const auto& pt = getAdLibPatch(i);
        Preset p;
        p.id = pt.id;
        p.name = pt.name;
        p.category = "AdLib / OPL2";
        p.builtIn = true;
        p.params.resetDefaults();
        p.params.synthMode = SynthEngineMode::AdLibOPL2;
        p.params.oplPatchIndex = i;
        p.params.set(ParamId::Frequency, pt.defaultFreqHz);
        p.params.set(ParamId::Attack, 2.0f);
        p.params.set(ParamId::Decay, 120.0f);
        p.params.set(ParamId::Sustain, 85.0f);
        p.params.set(ParamId::Release, (i >= 128) ? 180.0f : 280.0f);
        p.params.set(ParamId::SoundDuration, (i >= 128) ? 0.38f : 0.85f);
        p.params.set(ParamId::FilterCutoff, 16000.0f);
        p.params.set(ParamId::ReverbMix, 12.0f);
        p.params.clampAll();
        presets_.push_back(std::move(p));
    }

    // ===================== ROBOT VOICE (16) =====================
    struct RobotSpec {
        const char* id;
        const char* name;
        int type;
        float freq;
        float formantShift;
        float buzz;
        float ring;
        float dur;
    };
    static constexpr RobotSpec kRobotSpecs[kRobotPresetCount] = {
        {"rob_ah",        "Robot: Ah Vowel",        0, 125.0f,  -8.0f, 70.0f, 15.0f, 0.65f},
        {"rob_ee",        "Robot: Ee Vowel",        1, 145.0f,   5.0f, 65.0f, 15.0f, 0.65f},
        {"rob_ih",        "Robot: Cylon Ih",        2, 115.0f, -15.0f, 75.0f, 35.0f, 0.75f},
        {"rob_oh",        "Robot: Deep Mech Oh",    3,  92.0f, -25.0f, 80.0f, 20.0f, 0.80f},
        {"rob_oo",        "Robot: Droid Oo",        4, 160.0f,  12.0f, 55.0f, 10.0f, 0.60f},
        {"rob_eh",        "Robot: Speak & Spell",   5, 138.0f,   0.0f, 85.0f, 10.0f, 0.65f},
        {"rob_ae",        "Robot: Cyber Ae",        6, 130.0f,  10.0f, 75.0f, 25.0f, 0.65f},
        {"rob_dalek",     "Robot: Dalek Exterminate",7, 135.0f,-10.0f, 85.0f, 85.0f, 0.90f},
        {"rob_voc_aei",   "Robot: Vocoder A-E-I",   8, 120.0f,   0.0f, 70.0f, 25.0f, 0.95f},
        {"rob_voc_oua",   "Robot: Vocoder O-U-A",   9, 110.0f, -12.0f, 70.0f, 20.0f, 0.95f},
        {"rob_ro_bot",    "Robot: \"RO-BOT\"",     10, 118.0f, -12.0f, 78.0f, 30.0f, 0.85f},
        {"rob_cy_ber",    "Robot: \"CY-BER\"",     11, 132.0f,   5.0f, 75.0f, 35.0f, 0.85f},
        {"rob_radio",     "Robot: Radio Comm",     12, 140.0f,  15.0f, 80.0f, 45.0f, 0.75f},
        {"rob_alien",     "Robot: Alien Speech",   13, 185.0f,  25.0f, 65.0f, 55.0f, 0.80f},
        {"rob_sub_mech",  "Robot: Giant Titan",    14,  72.0f, -40.0f, 90.0f, 35.0f, 1.00f},
        {"rob_glitch",    "Robot: Glitch Speech",  15, 150.0f,  10.0f, 90.0f, 60.0f, 0.75f},
    };
    for (const auto& rs : kRobotSpecs) {
        Preset p;
        p.id = rs.id;
        p.name = rs.name;
        p.category = "Robot Voice";
        p.builtIn = true;
        p.params.resetDefaults();
        p.params.synthMode = SynthEngineMode::RobotVoice;
        p.params.robotPresetType = rs.type;
        p.params.robotFormantShift = rs.formantShift;
        p.params.robotBuzz = rs.buzz;
        p.params.robotRingMod = rs.ring;
        p.params.set(ParamId::Frequency, rs.freq);
        p.params.set(ParamId::Attack, 12.0f);
        p.params.set(ParamId::Decay, 140.0f);
        p.params.set(ParamId::Sustain, 82.0f);
        p.params.set(ParamId::Release, 180.0f);
        p.params.set(ParamId::SoundDuration, rs.dur);
        p.params.set(ParamId::FilterCutoff, 11000.0f);
        p.params.set(ParamId::ReverbMix, 18.0f);
        p.params.set(ParamId::DelayMix, 10.0f);
        p.params.clampAll();
        presets_.push_back(std::move(p));
    }

    // ===================== SAM SPEECH (6) =====================
    struct SamSpec { const char* id; const char* name; const char* text; float freq; float spd; float mouth; float throat; float dur; };
    static constexpr SamSpec kSamSpecs[6] = {
        {"sam_gameover",  "SAM: \"GAME OVER\"",       "GAME OVER",        120.0f, 0.95f, 52.0f, 55.0f, 1.15f},
        {"sam_ready",     "SAM: \"READY PLAYER ONE\"","READY PLAYER ONE", 132.0f, 1.05f, 55.0f, 45.0f, 1.55f},
        {"sam_exterm",    "SAM: \"EXTERMINATE\"",     "EXTERMINATE",      140.0f, 0.95f, 48.0f, 70.0f, 1.35f},
        {"sam_coin",      "SAM: \"INSERT COIN\"",     "INSERT COIN",      125.0f, 1.00f, 50.0f, 50.0f, 1.25f},
        {"sam_alert",     "SAM: \"WARNING ALERT\"",   "WARNING ALERT",    150.0f, 1.10f, 58.0f, 60.0f, 1.30f},
        {"sam_hello",     "SAM: \"HELLO WORLD\"",     "HELLO WORLD",      115.0f, 0.95f, 48.0f, 52.0f, 1.20f},
    };
    for (const auto& ss : kSamSpecs) {
        Preset p;
        p.id = ss.id; p.name = ss.name; p.category = "SAM Speech"; p.builtIn = true;
        p.params.resetDefaults();
        p.params.synthMode = SynthEngineMode::SamTTS;
        p.params.samText.fill('\0');
        for (size_t i = 0; ss.text[i] != '\0' && i < 127; ++i) p.params.samText[i] = ss.text[i];
        p.params.samSpeed = ss.spd; p.params.samMouth = ss.mouth; p.params.samThroat = ss.throat;
        p.params.set(ParamId::Frequency, ss.freq);
        p.params.set(ParamId::Attack, 5.0f); p.params.set(ParamId::Decay, 80.0f);
        p.params.set(ParamId::Sustain, 90.0f); p.params.set(ParamId::Release, 120.0f);
        p.params.set(ParamId::SoundDuration, ss.dur);
        p.params.set(ParamId::ReverbMix, 12.0f);
        p.params.clampAll();
        presets_.push_back(std::move(p));
    }

    // ===================== SEGA YM2612 (16) =====================
    for (int i = 0; i < kYm2612PatchCount; ++i) {
        Preset p;
        p.id = "ym_" + std::to_string(i);
        p.name = std::string("YM2612: ") + ym2612PatchName(i);
        p.category = "Sega YM2612";
        p.builtIn = true;
        p.params.resetDefaults();
        p.params.synthMode = SynthEngineMode::GenesisYM2612;
        p.params.ymPatchIndex = i;
        p.params.set(ParamId::Frequency, (i == 0 || i == 8) ? 65.41f : ((i >= 14) ? 140.0f : 261.63f));
        p.params.set(ParamId::Attack, 2.0f); p.params.set(ParamId::Decay, 180.0f);
        p.params.set(ParamId::Sustain, 75.0f); p.params.set(ParamId::Release, 260.0f);
        p.params.set(ParamId::SoundDuration, (i >= 14) ? 0.35f : 0.85f);
        p.params.set(ParamId::ReverbMix, 14.0f);
        p.params.clampAll();
        presets_.push_back(std::move(p));
    }

    // ===================== C64 SID (5) =====================
    struct SidSpec { const char* id; const char* name; int wf; int fm; bool rm; float freq; float cut; float res; };
    static constexpr SidSpec kSidSpecs[5] = {
        {"sid_trisaw",   "SID 6581: Tri+Saw Lead",    4, 0, false, 440.0f, 3800.0f, 45.0f},
        {"sid_pulsesaw", "SID 6581: Pulse+Saw Bass",  5, 0, false,  98.0f, 1600.0f, 55.0f},
        {"sid_ring",     "SID 6581: Ring-Mod Bell",   2, 1, true,  523.3f, 4500.0f, 65.0f},
        {"sid_acid",     "SID 6581: High-Pass Acid",  0, 2, false, 146.8f, 2200.0f, 75.0f},
        {"sid_triple",   "SID 6581: Tri+Pulse+Saw",   6, 0, false, 329.6f, 5200.0f, 35.0f},
    };
    for (const auto& ss : kSidSpecs) {
        Preset p;
        p.id = ss.id; p.name = ss.name; p.category = "C64 SID"; p.builtIn = true;
        p.params.resetDefaults();
        p.params.synthMode = SynthEngineMode::C64SID;
        p.params.sidWaveform = ss.wf; p.params.sidFilterMode = ss.fm; p.params.sidRingMod = ss.rm;
        p.params.set(ParamId::Frequency, ss.freq);
        p.params.set(ParamId::FilterCutoff, ss.cut);
        p.params.set(ParamId::Resonance, ss.res);
        p.params.set(ParamId::SoundDuration, 0.75f);
        p.params.set(ParamId::DelayMix, 16.0f);
        p.params.clampAll();
        presets_.push_back(std::move(p));
    }

    // ===================== KARPLUS STRING (4) =====================
    struct KpSpec { const char* id; const char* name; float freq; float damp; float bright; float dur; };
    static constexpr KpSpec kKpSpecs[4] = {
        {"kp_guitar", "Karplus: Nylon Guitar",  196.0f, 32.0f, 68.0f, 1.10f},
        {"kp_harp",   "Karplus: Crystal Harp",  440.0f, 18.0f, 88.0f, 1.40f},
        {"kp_sitar",  "Karplus: Buzzing Sitar", 293.7f, 22.0f, 95.0f, 1.25f},
        {"kp_bass",   "Karplus: Plucked Bass",   82.4f, 45.0f, 55.0f, 0.90f},
    };
    for (const auto& ks : kKpSpecs) {
        Preset p;
        p.id = ks.id; p.name = ks.name; p.category = "Karplus String"; p.builtIn = true;
        p.params.resetDefaults();
        p.params.synthMode = SynthEngineMode::KarplusString;
        p.params.karplusDamping = ks.damp; p.params.karplusBright = ks.bright;
        p.params.set(ParamId::Frequency, ks.freq);
        p.params.set(ParamId::Attack, 1.0f); p.params.set(ParamId::Decay, 400.0f);
        p.params.set(ParamId::Sustain, 70.0f); p.params.set(ParamId::Release, 450.0f);
        p.params.set(ParamId::SoundDuration, ks.dur);
        p.params.set(ParamId::ReverbMix, 22.0f);
        p.params.clampAll();
        presets_.push_back(std::move(p));
    }

    // ===================== WAVETABLE (4) =====================
    for (int i = 0; i < 4; ++i) {
        Preset p;
        p.id = "wt_" + std::to_string(i);
        p.name = std::string("Wavetable: ") + wavetableBankName(i * 2);
        p.category = "Wavetable";
        p.builtIn = true;
        p.params.resetDefaults();
        p.params.synthMode = SynthEngineMode::WavetableMorph;
        p.params.wtBankIndex = i * 2;
        p.params.wtPos = 20.0f;
        p.params.wtScanSpeed = 45.0f;
        p.params.set(ParamId::Frequency, 220.0f);
        p.params.set(ParamId::Attack, 45.0f); p.params.set(ParamId::Decay, 280.0f);
        p.params.set(ParamId::Sustain, 78.0f); p.params.set(ParamId::Release, 380.0f);
        p.params.set(ParamId::SoundDuration, 1.20f);
        p.params.set(ParamId::DelayMix, 20.0f); p.params.set(ParamId::ReverbMix, 32.0f);
        p.params.clampAll();
        presets_.push_back(std::move(p));
    }

    // ===================== LO-FI SAMPLER (2) =====================
    {
        Preset p;
        p.id = "smp_4bit"; p.name = "Sampler: 4-Bit Retro Crunch"; p.category = "Lo-Fi Sampler"; p.builtIn = true;
        p.params.resetDefaults(); p.params.synthMode = SynthEngineMode::LoFiSampler; p.params.samplerBits = 4.0f;
        p.params.set(ParamId::Frequency, 261.63f); p.params.set(ParamId::SoundDuration, 0.50f);
        p.params.clampAll(); presets_.push_back(std::move(p));
    }
    {
        Preset p;
        p.id = "smp_8bit"; p.name = "Sampler: 8-Bit DPCM Hit"; p.category = "Lo-Fi Sampler"; p.builtIn = true;
        p.params.resetDefaults(); p.params.synthMode = SynthEngineMode::LoFiSampler; p.params.samplerBits = 8.0f;
        p.params.set(ParamId::Frequency, 261.63f); p.params.set(ParamId::SoundDuration, 0.50f);
        p.params.clampAll(); presets_.push_back(std::move(p));
    }
    reloadCustomInstruments();
}

void PresetManager::reloadCustomInstruments() {
    presets_.erase(
        std::remove_if(presets_.begin(), presets_.end(), [](const Preset& p) {
            return p.category == "Custom Instruments";
        }),
        presets_.end()
    );
    auto loaded = ProjectManager::loadCustomInstrumentsFromDir();
    for (auto& ci : loaded) {
        presets_.push_back(std::move(ci));
    }
}

std::vector<std::string> PresetManager::categories() const {
    return {
        "Arcade", "Action", "Movement", "Sci-Fi",
        "AdLib / OPL2", "Robot Voice", "SAM Speech",
        "Sega YM2612", "C64 SID", "Karplus String",
        "Wavetable", "Lo-Fi Sampler",
        "UI & Menu", "Percussion", "Chiptune Leads",
        "Chiptune Bass", "Ambient & Pads", "Horror & Boss",
        "Misc", "Custom Instruments", "User"
    };
}

const Preset* PresetManager::findById(const std::string& id) const {
    for (const auto& p : presets_) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

const Preset* PresetManager::findByName(const std::string& name) const {
    for (const auto& p : presets_) {
        if (p.name == name) return &p;
    }
    return nullptr;
}

std::string PresetManager::saveUserPreset(const std::string& name, const std::string& category, const SynthParams& params) {
    Preset p;
    p.id = "usr_" + std::to_string(nextUserId_++);
    p.name = name.empty() ? ("Custom Preset " + std::to_string(nextUserId_)) : name;
    p.category = category.empty() ? "User" : category;
    p.builtIn = false;
    p.favorite = false;
    p.params = params;
    p.params.clampAll();
    presets_.push_back(p);
    return p.id;
}

bool PresetManager::renameUserPreset(const std::string& id, const std::string& newName) {
    if (newName.empty()) return false;
    for (auto& p : presets_) {
        if (p.id == id && !p.builtIn) {
            p.name = newName;
            return true;
        }
    }
    return false;
}

bool PresetManager::deleteUserPreset(const std::string& id) {
    auto it = std::find_if(presets_.begin(), presets_.end(), [&](const Preset& p) {
        return p.id == id && !p.builtIn;
    });
    if (it == presets_.end()) return false;
    presets_.erase(it);
    return true;
}

bool PresetManager::toggleFavorite(const std::string& id) {
    for (auto& p : presets_) {
        if (p.id == id) {
            p.favorite = !p.favorite;
            return true;
        }
    }
    return false;
}

bool PresetManager::saveUserPresets(const std::string& filePath, std::string* errOut) const {
    try {
        json root;
        root["schema_version"] = 1;
        root["favorites"] = json::array();
        root["user_presets"] = json::array();

        for (const auto& p : presets_) {
            if (p.favorite) root["favorites"].push_back(p.id);
            if (!p.builtIn) {
                json jp;
                jp["id"] = p.id;
                jp["name"] = p.name;
                jp["category"] = p.category;
                jp["favorite"] = p.favorite;
                jp["params"] = ProjectManager::synthParamsToJsonString(p.params);
                // Store structured JSON directly
                jp["params"] = json::parse(ProjectManager::synthParamsToJsonString(p.params));
                root["user_presets"].push_back(std::move(jp));
            }
        }

        const std::filesystem::path p(filePath);
        if (p.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(p.parent_path(), ec);
        }
        std::ofstream ofs(filePath);
        if (!ofs) {
            if (errOut) *errOut = "Unable to open preset file for writing: " + filePath;
            return false;
        }
        ofs << root.dump(2);
        return ofs.good();
    } catch (const std::exception& e) {
        if (errOut) *errOut = e.what();
        return false;
    }
}

bool PresetManager::loadUserPresets(const std::string& filePath, std::string* errOut) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(filePath, ec) || ec) return true; // Fresh install
    try {
        std::ifstream ifs(filePath);
        if (!ifs) {
            if (errOut) *errOut = "Cannot open user presets file: " + filePath;
            return false;
        }
        json root = json::parse(ifs);
        if (!root.is_object()) {
            if (errOut) *errOut = "Preset file root is not a JSON object.";
            return false;
        }

        // Remove previously loaded user presets before reloading
        presets_.erase(
            std::remove_if(presets_.begin(), presets_.end(), [](const Preset& p) { return !p.builtIn; }),
            presets_.end()
        );

        if (root.contains("user_presets") && root["user_presets"].is_array()) {
            for (const auto& jp : root["user_presets"]) {
                if (!jp.is_object() || !jp.contains("name") || !jp.contains("params")) continue;
                Preset p;
                p.id = jp.value("id", "usr_" + std::to_string(nextUserId_++));
                p.name = jp.value("name", "User Preset");
                p.category = jp.value("category", "User");
                p.builtIn = false;
                p.favorite = jp.value("favorite", false);
                std::string pErr;
                if (ProjectManager::synthParamsFromJsonString(jp["params"].dump(), p.params, &pErr)) {
                    presets_.push_back(std::move(p));
                    ++nextUserId_;
                }
            }
        }

        if (root.contains("favorites") && root["favorites"].is_array()) {
            for (const auto& favId : root["favorites"]) {
                if (!favId.is_string()) continue;
                const std::string idStr = favId.get<std::string>();
                for (auto& p : presets_) {
                    if (p.id == idStr) p.favorite = true;
                }
            }
        }
        return true;
    } catch (const std::exception& e) {
        if (errOut) *errOut = std::string("Invalid user preset JSON: ") + e.what();
        return false;
    }
}

bool PresetManager::exportDefaultPresetsJson(const std::string& filePath) const {
    try {
        json root;
        root["application"] = "PixelWave Studio";
        root["schema_version"] = 1;
        root["presets"] = json::array();
        for (const auto& p : presets_) {
            if (!p.builtIn) continue;
            json jp;
            jp["id"] = p.id;
            jp["name"] = p.name;
            jp["category"] = p.category;
            jp["params"] = json::parse(ProjectManager::synthParamsToJsonString(p.params));
            root["presets"].push_back(std::move(jp));
        }
        std::ofstream ofs(filePath);
        if (!ofs) return false;
        ofs << root.dump(2);
        return ofs.good();
    } catch (...) {
        return false;
    }
}

} // namespace pw