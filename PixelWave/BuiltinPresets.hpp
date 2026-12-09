#pragma once

#include "SynthParams.hpp"
#include <vector>

namespace pw {

namespace detail {

struct PresetSpec {
    const char* id;
    const char* name;
    const char* category;
    WaveformType pw;
    WaveformType sw;
    float blend;        // 0..100
    float pulseW;       // 1..99
    float freq;         // 20..20000
    float pStart;       // 20..20000
    float pEnd;         // 20..20000
    float pSweep;       // -100..100
    float pSweepMs;     // 1..10000
    float vibDepth;     // 0..100
    float vibHz;        // 0.1..30
    float atkMs;        // 0..2000
    float decMs;        // 0..5000
    float susPct;       // 0..100
    float relMs;        // 0..5000
    float durSec;       // 0.02..10
    float cutoff;       // 40..20000
    float res;          // 0..100
    float fEnv;         // -100..100
    float bitDepth;     // 2..16
    float srRed;        // 500..48000
    float noiseLvl;     // 0..100
    float noiseFreq;    // 50..16000
    NoiseColor nColor;
    float dist;         // 0..100
    float crush;        // 0..100
    float ring;         // 0..100
    float delay;        // 0..100
    float reverb;       // 0..100
    float detune;       // -1200..1200
    float oscMix;       // 0..100
    float subOsc;       // 0..100
    float fmIdx;        // 0..100
    float harmBoost;    // 0..100
    bool hardSync;
};

inline void append200BuiltInPresets(std::vector<Preset>& presets) {
    using W = WaveformType;
    using N = NoiseColor;

    static constexpr PresetSpec kSpecs[] = {
        // ===================== ARCADE (20) =====================
        {"arc2_gold_coin",     "Gold Coin",            "Arcade", W::Pulse,     W::Triangle, 15, 50, 1046.5f, 1046.5f, 1568.0f,  95,  55,  0,  5,  1,  70, 55, 190, 0.34f, 15000,  5,   0,  8, 44100,  0, 1000, N::White,    0,  0,  0,  8, 10,    0,  0,  0,  0,  0, false},
        {"arc2_silver_coin",   "Silver Coin",          "Arcade", W::Square,    W::Pulse,    20, 25, 1174.7f, 1174.7f, 1760.0f, 100,  45,  0,  5,  1,  60, 50, 160, 0.28f, 16000,  8,   0,  8, 44100,  0, 1000, N::White,    0,  0,  0, 10,  8,    0,  0,  0,  0,  0, false},
        {"arc2_ruby_gem",      "Ruby Gem Pickup",      "Arcade", W::Triangle,  W::Square,   35, 50,  880.0f,  880.0f, 2637.0f,  85,  90, 12, 16,  2,  95, 65, 220, 0.42f, 14500, 18,  25, 12, 44100,  0, 1000, N::White,    0,  0,  0, 18, 22,  700, 25,  0,  0, 15, false},
        {"arc2_emerald_ring",  "Emerald Ring",         "Arcade", W::Pulse,     W::Sawtooth, 10, 12.5f, 1318.5f, 1318.5f, 2093.0f, 90, 75, 18, 22, 1, 110, 60, 260, 0.48f, 18000, 12,  15,  8, 32000,  0, 1000, N::White,    0,  0,  0, 24, 18, 1200, 20,  0,  0,  0, false},
        {"arc2_combo_x2",      "Combo x2 Chime",       "Arcade", W::Square,    W::Triangle, 30, 50,  587.3f,  587.3f, 1174.7f,  80, 110,  0,  6,  2,  80, 70, 150, 0.30f, 13000, 10,  20, 10, 44100,  0, 1000, N::White,    0,  0,  0, 12, 10,  500, 30,  0,  0,  0, false},
        {"arc2_combo_x4",      "Combo x4 Chime",       "Arcade", W::Pulse,     W::Square,   40, 25,  784.0f,  784.0f, 2349.3f,  95, 130, 10, 14,  2,  90, 75, 180, 0.38f, 15000, 14,  30, 10, 44100,  0, 1000, N::White,    0,  0,  0, 20, 14,  700, 35,  0, 10, 10, false},
        {"arc2_combo_max",     "Combo MAX Fanfare",    "Arcade", W::Sawtooth,  W::Pulse,    50, 25,  523.3f,  523.3f, 2093.0f, 100, 320, 22, 18,  3, 140, 80, 280, 0.65f, 17500, 20,  40, 12, 48000,  0, 1000, N::White,    5,  0,  0, 28, 25,  700, 45, 25, 15, 25, false},
        {"arc2_checkpoint",    "Checkpoint Flag",      "Arcade", W::Triangle,  W::Pulse,    45, 33,  440.0f,  440.0f, 1760.0f,  85, 280, 15, 10,  4, 130, 75, 240, 0.58f, 12000, 12,  30, 12, 44100,  0, 1000, N::White,    0,  0,  0, 22, 24,  700, 35, 20,  0,  0, false},
        {"arc2_stage_clear",   "Stage Clear Jingle",   "Arcade", W::Pulse,     W::Sawtooth, 35, 25,  523.3f,  523.3f, 1568.0f,  75, 450, 20, 12,  5, 180, 82, 350, 0.90f, 16000, 15,  25, 12, 48000,  0, 1000, N::White,    0,  0,  0, 25, 30, 1200, 40, 30,  0, 15, false},
        {"arc2_countdown_3",   "Countdown Tick",       "Arcade", W::Square,    W::Square,    0, 50,  440.0f,  440.0f,  440.0f,   0,  50,  0,  5,  1,  55, 20,  60, 0.14f,  9000, 15,   0,  8, 32000,  0, 1000, N::White,    0,  0,  0,  0,  8,    0,  0,  0,  0,  0, false},
        {"arc2_countdown_go",  "Countdown GO!",        "Arcade", W::Pulse,     W::Sawtooth, 40, 25,  880.0f,  880.0f, 1318.5f,  60, 140, 12, 16,  2, 120, 75, 220, 0.48f, 16500, 18,  35, 10, 44100,  0, 1000, N::White,    8,  0,  0, 18, 20,  700, 35, 20,  0, 20, false},
        {"arc2_high_score",    "High Score Fanfare",   "Arcade", W::Sawtooth,  W::Square,   45, 50,  659.3f,  659.3f, 1975.5f,  90, 380, 25, 15,  4, 160, 80, 300, 0.78f, 17000, 16,  30, 12, 48000,  0, 1000, N::White,    0,  0,  0, 30, 26,  500, 40, 25,  0, 20, false},
        {"arc2_continue",      "Insert Coin Continue", "Arcade", W::Pulse,     W::Pulse,     0, 12.5f, 698.5f,  698.5f, 1396.9f,  90, 180,  0,  8,  2,  90, 70, 200, 0.42f, 14000, 10,  15,  8, 32000,  0, 1000, N::White,    0,  0,  0, 15, 12, 1200, 25,  0,  0,  0, false},
        {"arc2_warp_pipe",     "Retro Warp Pipe",      "Arcade", W::Square,    W::Triangle, 25, 50,  330.0f,  493.9f,  164.8f, -85, 260,  0,  5,  2, 180, 50, 120, 0.42f,  6500, 22, -40,  8, 28000,  0, 1000, N::White,   10,  0,  0,  8, 12,    0,  0, 30,  0,  0, false},
        {"arc2_brick_break",   "Brick Smash",          "Arcade", W::WhiteNoise,W::Square,   35, 50,  220.0f,  280.0f,   75.0f, -90,  95,  0,  5,  1,  85, 15,  70, 0.19f,  4800, 18, -50,  6, 18000, 65, 2400, N::White,   30, 25,  0,  0, 10,    0,  0,  0,  0, 10, false},
        {"arc2_block_bump",    "Block Bump",           "Arcade", W::Triangle,  W::Square,   30, 50,  180.0f,  240.0f,  110.0f, -65,  55,  0,  5,  1,  65, 10,  50, 0.12f,  3200, 12, -20,  8, 24000, 12,  800, N::Pink,    10,  0,  0,  0,  6,    0,  0, 25,  0,  0, false},
        {"arc2_star_invinc",   "Star Power Chime",     "Arcade", W::Pulse,     W::Triangle, 30, 25,  784.0f,  523.3f, 2093.0f,  90, 240, 35, 24,  2, 140, 80, 220, 0.55f, 16500, 15,  30,  8, 44100,  0, 1000, N::White,    0,  0,  0, 24, 18,  700, 40,  0, 12, 15, false},
        {"arc2_bonus_chest",   "Treasure Chest Open",  "Arcade", W::Sawtooth,  W::Triangle, 40, 50,  392.0f,  392.0f, 1568.0f,  95, 480, 16, 11,  6, 190, 78, 320, 0.85f, 14000, 14,  45, 12, 48000,  0, 1000, N::White,    0,  0,  0, 22, 32,  700, 35, 25,  0, 10, false},
        {"arc2_time_warn",     "Hurry Up Warning",     "Arcade", W::Pulse,     W::Square,   50, 15,  880.0f,  880.0f, 1174.7f,  70, 120, 45, 22,  1, 100, 75, 120, 0.34f, 12000, 25,  20,  8, 32000,  0, 1000, N::White,   15,  0,  0, 10,  8,   12, 20,  0,  0,  0, false},
        {"arc2_puzzle_solve",  "Puzzle Solved",        "Arcade", W::Triangle,  W::Pulse,    35, 35,  523.3f,  523.3f, 1046.5f,  75, 260, 14,  9,  4, 150, 80, 280, 0.68f, 13500, 10,  25, 12, 48000,  0, 1000, N::White,    0,  0,  0, 26, 28,  700, 30,  0,  0,  0, false},

        // ===================== ACTION (20) =====================
        {"act2_blaster_light", "Light Blaster",        "Action", W::Pulse,     W::Sawtooth, 30, 25,  660.0f, 1200.0f,  220.0f, -90,  95,  0,  5,  1,  75, 20,  60, 0.16f, 11000, 22, -45,  8, 32000, 10, 4000, N::White,   18,  0,  0,  5,  8,    0,  0,  0,  0,  0, false},
        {"act2_blaster_heavy", "Heavy Plasma Cannon",  "Action", W::Sawtooth,  W::Square,   50, 50,  180.0f,  520.0f,   55.0f, -95, 260, 10, 18,  2, 220, 35, 140, 0.44f,  6000, 35, -60,  8, 24000, 35, 1800, N::Pink,    45, 15, 10, 12, 18,  -12, 30, 50, 20, 30, false},
        {"act2_railgun",       "Railgun Discharge",    "Action", W::Sawtooth,  W::WhiteNoise,40,50,  320.0f, 1800.0f,   65.0f,-100, 220,  0,  5,  1, 190, 25, 180, 0.42f, 14000, 42, -70, 10, 44100, 40, 6500, N::Metallic,55, 20, 25, 18, 22,   18, 35, 35, 35, 40, true},
        {"act2_shotgun",       "Retro Shotgun Blast",  "Action", W::WhiteNoise,W::Sawtooth, 20, 50,  120.0f,  280.0f,   45.0f, -85, 140,  0,  5,  1, 150, 15, 120, 0.30f,  5200, 18, -55,  6, 16000, 85, 3200, N::White,   50, 30,  0,  5, 16,    0,  0, 30,  0, 20, false},
        {"act2_sniper",        "Sniper Crack",         "Action", W::Pulse,     W::WhiteNoise,45, 10,  900.0f, 2200.0f,  140.0f,-100,  85,  0,  5,  1,  90, 10, 110, 0.22f, 15000, 25, -60, 10, 44100, 50, 7000, N::White,   40,  0,  0, 14, 20,    0,  0,  0,  0, 25, false},
        {"act2_sword_slash",   "Sword Slash",          "Action", W::MetallicNoise,W::Sawtooth,30,50, 420.0f, 1100.0f,  220.0f, -80, 110,  0,  5,  2,  95, 15,  80, 0.20f,  9500, 30, -50, 12, 44100, 65, 5500, N::Metallic,20,  0, 15,  5, 14,    0,  0,  0, 15,  0, false},
        {"act2_parry_clang",   "Steel Parry Clang",    "Action", W::MetallicNoise,W::Pulse,   45, 20,  880.0f, 1480.0f,  840.0f, -45,  80,  8, 25,  1, 180, 25, 240, 0.45f, 13000, 55, -25, 12, 48000, 45, 4800, N::Metallic,25,  0, 45, 12, 24,  312, 40,  0, 45, 20, false},
        {"act2_shield_bash",   "Shield Bash",          "Action", W::Square,    W::PinkNoise, 45, 50,  150.0f,  320.0f,   65.0f, -80,  90,  0,  5,  1, 110, 15,  90, 0.22f,  3500, 20, -45,  8, 24000, 45, 1200, N::Pink,    35, 15,  0,  0, 12,    0,  0, 40,  0, 15, false},
        {"act2_arrow_loose",   "Bow Arrow Loose",      "Action", W::Triangle,  W::WhiteNoise,40, 50,  340.0f,  680.0f,  190.0f, -75,  85, 12, 20,  1,  80, 15,  70, 0.17f,  7500, 18, -35, 12, 44100, 40, 4200, N::White,   10,  0,  0,  4, 10,    0,  0,  0,  0,  0, false},
        {"act2_fireball",      "Fireball Cast",        "Action", W::PinkNoise, W::Sawtooth,  35, 50,  220.0f,  140.0f,  480.0f,  65, 240, 18, 16, 15, 180, 55, 220, 0.52f,  5800, 28,  45, 10, 32000, 60, 2600, N::Pink,    35,  0,  0, 16, 26,   15, 30, 25, 20, 20, false},
        {"act2_ice_shard",     "Ice Shard Shatter",    "Action", W::Pulse,     W::MetallicNoise,45,15,1600.0f,2400.0f, 900.0f, -70, 150, 20, 28,  1, 140, 25, 200, 0.38f, 16000, 48, -30, 12, 48000, 45, 8000, N::Metallic,10,  0, 30, 22, 30,  700, 35,  0, 30,  0, false},
        {"act2_lightning",     "Lightning Bolt",       "Action", W::LfsrNoise, W::Sawtooth,  40, 50,  750.0f, 2600.0f,  180.0f, -95, 190, 40, 30,  1, 160, 30, 180, 0.40f, 14500, 35, -50,  8, 36000, 65, 6800, N::White,   45, 20, 25, 18, 24,  -24, 30,  0, 40, 30, true},
        {"act2_bomb_fuse",     "Bomb Fuse Hiss",       "Action", W::WhiteNoise,W::Pulse,     15, 20,  900.0f,  700.0f, 1400.0f,  45, 650, 25, 24, 10, 200, 70, 150, 0.75f,  9500, 32,  35,  8, 28000, 80, 6200, N::White,   15, 10,  0,  5, 12,    0,  0,  0,  0,  0, false},
        {"act2_big_explosion", "Mega Explosion",       "Action", W::PinkNoise, W::Square,    25, 50,   85.0f,  180.0f,   32.0f, -95, 520,  0,  5,  2, 450, 35, 420, 1.15f,  2400, 25, -75,  6, 14000, 90, 1100, N::Pink,    65, 35, 15, 18, 36,  -15, 25, 70, 25, 40, false},
        {"act2_punch_hit",     "Heavy Punch Impact",   "Action", W::Triangle,  W::WhiteNoise,35, 50,  140.0f,  260.0f,   50.0f, -90,  75,  0,  5,  1,  75, 10,  55, 0.14f,  3200, 15, -50,  8, 22000, 45, 1400, N::Pink,    40, 10,  0,  0,  8,    0,  0, 40,  0, 20, false},
        {"act2_kick_thud",     "Kung Fu Kick",         "Action", W::Square,    W::PinkNoise, 40, 50,  165.0f,  340.0f,   60.0f, -85,  85,  0,  5,  1,  85, 12,  65, 0.16f,  4000, 18, -55,  8, 24000, 50, 1800, N::White,   35, 15,  0,  0, 10,    0,  0, 30,  0, 15, false},
        {"act2_hitmarker",     "Crisp Hitmarker",      "Action", W::Pulse,     W::WhiteNoise,35, 15, 1400.0f, 1800.0f,  850.0f, -75,  30,  0,  5,  1,  35,  0,  25, 0.06f, 12000, 15, -20, 12, 48000, 35, 7500, N::White,   15,  0,  0,  0,  5,    0,  0,  0,  0,  0, false},
        {"act2_armor_break",   "Armor Shatter",        "Action", W::MetallicNoise,W::Square, 35, 50,  310.0f,  620.0f,   90.0f, -90, 180, 15, 22,  1, 180, 25, 180, 0.42f,  7500, 38, -55,  8, 24000, 65, 4200, N::Metallic,45, 25, 30, 10, 20,  210, 35, 20, 30, 25, false},
        {"act2_crit_hit",      "Critical Hit Burst",   "Action", W::Sawtooth,  W::Pulse,    50, 25,  640.0f, 1600.0f,  240.0f, -90, 140, 20, 25,  1, 120, 30, 140, 0.30f, 14000, 30, -45, 10, 44100, 30, 5000, N::White,   40,  0, 20, 12, 16,  700, 40, 25, 25, 30, true},
        {"act2_boss_roar",     "Boss Battle Roar",     "Action", W::Sawtooth,  W::LfsrNoise,45, 50,   92.0f,  150.0f,   58.0f, -75, 480, 28, 19, 12, 320, 65, 340, 0.95f,  2800, 36, -40,  6, 16000, 45,  900, N::Pink,    65, 25, 20, 15, 30,  -18, 45, 60, 40, 45, false},

        // ===================== MOVEMENT (20) =====================
        {"mov2_double_jump",   "Double Jump",          "Movement", W::Pulse,   W::Triangle, 25, 30,  440.0f,  380.0f, 1180.0f,  90, 135,  0,  5,  1,  90, 40,  80, 0.21f, 12500, 14,  25,  8, 44100,  0, 1000, N::White,    0,  0,  0,  8, 10,    0,  0,  0,  0,  0, false},
        {"mov2_wall_jump",     "Wall Kick Jump",       "Movement", W::Square,  W::WhiteNoise,20,50,  360.0f,  280.0f,  920.0f,  85, 110,  0,  5,  1,  75, 30,  65, 0.17f,  9500, 16,  20,  8, 36000, 15, 2500, N::White,   12,  0,  0,  5,  8,    0,  0,  0,  0,  0, false},
        {"mov2_air_dash",      "Air Dash Whoosh",      "Movement", W::WhiteNoise,W::Triangle,35,50,  320.0f,  680.0f,  160.0f, -85, 140,  0,  5,  3, 120, 20,  90, 0.24f,  6800, 28, -50, 12, 44100, 75, 3800, N::White,   15,  0,  0, 12, 16,    0,  0,  0,  0,  0, false},
        {"mov2_teleport",      "Phase Teleport",       "Movement", W::Triangle,W::Pulse,    45, 20,  520.0f,  260.0f, 2200.0f,  95, 220, 45, 26,  4, 150, 50, 180, 0.42f, 15000, 35,  45, 12, 48000, 15, 5000, N::White,    0,  0, 35, 28, 30,  700, 40,  0, 35,  0, false},
        {"mov2_grapple",       "Grapple Hook Zip",     "Movement", W::Sawtooth,W::MetallicNoise,35,50,380.0f,320.0f,1450.0f,  90, 180,  0,  5,  2, 120, 45, 110, 0.28f,  9500, 26,  30, 10, 44100, 30, 4500, N::Metallic,20,  0, 15,  8, 12,    0,  0,  0, 15,  0, false},
        {"mov2_jetpack",       "Jetpack Thrust",       "Movement", W::PinkNoise,W::Sawtooth, 25, 50,  110.0f,  100.0f,  145.0f,  25, 350, 18, 22, 15, 220, 75, 180, 0.65f,  2600, 24,  20,  6, 16000, 85, 1400, N::Pink,    45, 20,  0,  5, 14,   -8, 20, 45,  0, 20, false},
        {"mov2_hover_hum",     "Anti-Grav Hover",      "Movement", W::Triangle,W::Pulse,    40, 40,  160.0f,  160.0f,  175.0f,  10, 400, 22, 10, 25, 200, 85, 250, 0.75f,  3400, 30,  15, 12, 44100, 12,  900, N::Pink,     5,  0, 12, 18, 25,   10, 40, 35,  0,  0, false},
        {"mov2_power_slide",   "Power Slide",          "Movement", W::PinkNoise,W::Square,  25, 50,  210.0f,  420.0f,  110.0f, -80, 190,  0,  5,  3, 160, 30, 100, 0.30f,  4200, 22, -45,  8, 24000, 70, 2200, N::Pink,    25, 10,  0,  5, 10,    0,  0,  0,  0,  0, false},
        {"mov2_ground_stomp",  "Ground Pound Stomp",   "Movement", W::Square,  W::Triangle, 40, 50,   95.0f,  240.0f,   38.0f, -95, 130,  0,  5,  1, 140, 15, 110, 0.28f,  1800, 24, -60,  8, 22000, 40,  800, N::Pink,    45, 15,  0,  4, 14,    0,  0, 65,  0, 25, false},
        {"mov2_bounce_pad",    "Spring Bounce Pad",    "Movement", W::Pulse,   W::Triangle, 35, 35,  260.0f,  190.0f, 1100.0f,  95, 220, 25, 18,  2, 140, 55, 150, 0.36f, 11000, 22,  35, 10, 44100,  0, 1000, N::White,    0,  0,  0, 15, 16,    0,  0,  0, 10,  0, false},
        {"mov2_swim_stroke",   "Water Swim Stroke",    "Movement", W::PinkNoise,W::Triangle,35, 50,  220.0f,  310.0f,  130.0f, -60, 160, 15, 12,  8, 130, 25, 110, 0.28f,  1900, 42, -35, 12, 44100, 60, 1100, N::Pink,     0,  0,  0, 14, 24,    0,  0,  0,  0,  0, false},
        {"mov2_bubble_pop",    "Underwater Bubble",    "Movement", W::Triangle,W::Pulse,    15, 50,  480.0f,  320.0f,  980.0f,  90,  55,  0,  5,  1,  45, 15,  40, 0.10f,  4200, 48,  30, 12, 44100,  0, 1000, N::White,    0,  0,  0, 12, 18,    0,  0,  0,  0,  0, false},
        {"mov2_step_stone",    "Footstep Stone",       "Movement", W::WhiteNoise,W::Triangle,20,50,  160.0f,  220.0f,   85.0f, -65,  30,  0,  5,  1,  35,  5,  25, 0.07f,  2800, 15, -35,  8, 22000, 75, 1800, N::Pink,    15,  0,  0,  0, 10,    0,  0,  0,  0,  0, false},
        {"mov2_step_wood",     "Footstep Wood",        "Movement", W::Triangle,W::PinkNoise,40, 50,  210.0f,  280.0f,  120.0f, -60,  25,  0,  5,  1,  32,  5,  22, 0.06f,  2200, 24, -25, 10, 28000, 45, 1200, N::Pink,     8,  0,  0,  0,  8,    0,  0,  0,  0,  0, false},
        {"mov2_step_metal",    "Footstep Metal",       "Movement", W::MetallicNoise,W::Square,25,50, 480.0f,  640.0f,  260.0f, -50,  35,  0,  5,  1,  45, 10,  40, 0.09f,  6800, 40, -20, 12, 44100, 60, 4200, N::Metallic,15,  0, 20,  0, 16,    0,  0,  0, 20,  0, false},
        {"mov2_step_snow",     "Footstep Snow Crunch", "Movement", W::WhiteNoise,W::WhiteNoise,0,50, 900.0f, 1200.0f,  600.0f, -45,  55,  0,  5,  4,  55, 15,  45, 0.12f,  6500, 14, -25,  8, 24000, 95, 5200, N::White,   10,  8,  0,  0,  8,    0,  0,  0,  0,  0, false},
        {"mov2_ladder_rung",   "Ladder Rung Step",     "Movement", W::Pulse,   W::MetallicNoise,35,20,320.0f, 450.0f,  220.0f, -55,  30,  0,  5,  1,  35,  5,  25, 0.07f,  5500, 28, -20, 10, 36000, 35, 3200, N::Metallic,10,  0,  0,  0, 10,    0,  0,  0,  0,  0, false},
        {"mov2_skid_brake",    "Tire / Boot Skid",     "Movement", W::Sawtooth,W::WhiteNoise,45,50,  540.0f,  720.0f,  310.0f, -70, 180, 18, 24,  2, 140, 35,  90, 0.26f,  5200, 35, -35,  8, 24000, 55, 3600, N::White,   30, 15, 10,  5, 10,   18, 30,  0,  0,  0, false},
        {"mov2_chute_open",    "Parachute Open",       "Movement", W::PinkNoise,W::Triangle,25, 50,  180.0f,  110.0f,  280.0f,  55, 160,  0,  5,  6, 150, 30, 140, 0.34f,  3800, 20,  30, 12, 44100, 80, 2200, N::Pink,    10,  0,  0,  8, 18,    0,  0,  0,  0,  0, false},
        {"mov2_wing_flap",     "Wing Flap",            "Movement", W::PinkNoise,W::Triangle,35, 50,  140.0f,  210.0f,   95.0f, -50,  85,  0,  5,  4,  75, 15,  60, 0.16f,  2400, 16, -30, 12, 44100, 70, 1400, N::Pink,     5,  0,  0,  6, 14,    0,  0,  0,  0,  0, false},

        // ===================== SCI-FI (20) =====================
        {"sci2_reactor_hum",   "Reactor Core Hum",     "Sci-Fi", W::Sawtooth,  W::Triangle, 45, 50,   65.0f,   65.0f,   72.0f,  10, 600, 12,  4, 40, 300, 85, 350, 1.10f,   950, 38,  15, 12, 44100, 15,  400, N::Pink,    20,  0, 15, 12, 24,   -8, 45, 65, 15, 20, false},
        {"sci2_warp_drive",    "Warp Drive Engage",    "Sci-Fi", W::Sawtooth,  W::Pulse,    50, 25,  140.0f,  110.0f, 1760.0f,  95, 780, 20, 16, 20, 250, 80, 320, 1.05f, 14000, 42,  65, 12, 48000, 20, 3000, N::White,   25,  0, 20, 28, 35,   15, 50, 40, 30, 30, true},
        {"sci2_hyperjump",     "Hyperjump Flash",      "Sci-Fi", W::Pulse,     W::Sawtooth, 40, 15,  880.0f, 2400.0f,   90.0f,-100, 340, 25, 22,  2, 240, 45, 260, 0.62f, 16000, 45, -70, 12, 48000, 35, 5500, N::White,   30,  0, 35, 30, 32,  700, 40, 25, 40, 25, false},
        {"sci2_scanner_sweep", "Bio-Scanner Sweep",    "Sci-Fi", W::Triangle,  W::Pulse,    30, 45,  620.0f,  420.0f, 1420.0f,  75, 420, 18, 12,  8, 180, 75, 200, 0.58f,  9000, 45,  30, 12, 48000,  0, 1000, N::White,    0,  0, 15, 24, 26,    8, 30,  0, 15,  0, false},
        {"sci2_radar_ping",    "Radar Ping",           "Sci-Fi", W::Triangle,  W::Triangle,  0, 50, 1318.5f, 1318.5f, 1318.5f,   0, 100,  0,  5,  1,  90, 25, 380, 0.55f,  8000, 32,   0, 12, 48000,  0, 1000, N::White,    0,  0,  0, 35, 40,    0,  0,  0,  0,  0, false},
        {"sci2_sonar_blip",    "Deep Sonar Blip",      "Sci-Fi", W::Triangle,  W::Pulse,    10, 50,  987.8f,  987.8f,  960.0f, -15, 180,  0,  5,  2, 120, 20, 480, 0.72f,  4500, 40, -15, 12, 48000,  0, 1000, N::White,    0,  0,  0, 40, 45,    0,  0,  0,  0,  0, false},
        {"sci2_telemetry",     "Telemetry Data Stream","Sci-Fi", W::Pulse,     W::LfsrNoise,35, 12.5f,1200.0f,800.0f, 2200.0f,  60, 280, 55, 28,  1, 160, 70, 120, 0.40f, 14000, 30,  20,  8, 28000, 20, 6000, N::White,   10, 15, 25, 20, 12,  500, 35,  0, 25,  0, false},
        {"sci2_hologram",      "Hologram Flicker",     "Sci-Fi", W::Pulse,     W::Triangle, 45, 30,  540.0f,  520.0f,  580.0f,  20, 250, 42, 24,  5, 150, 75, 180, 0.48f,  8500, 38,  25, 10, 36000, 18, 4200, N::White,    5, 12, 30, 22, 24,   12, 35,  0, 20,  0, false},
        {"sci2_forcefield",    "Forcefield Hum",       "Sci-Fi", W::Sawtooth,  W::Pulse,    50, 35,  196.0f,  190.0f,  220.0f,  15, 350, 25, 14, 15, 220, 82, 240, 0.75f,  3800, 45,  25, 12, 44100, 12, 1500, N::Metallic,18,  0, 35, 18, 28,   14, 45, 35, 25, 15, false},
        {"sci2_tractor_beam",  "Tractor Beam Lock",    "Sci-Fi", W::Pulse,     W::Sawtooth, 45, 45,  240.0f,  180.0f,  360.0f,  55, 500, 30, 11, 20, 250, 80, 280, 0.85f,  5200, 52,  35, 12, 48000, 10, 1800, N::Pink,    12,  0, 25, 24, 30,  -12, 45, 40, 30,  0, false},
        {"sci2_alien_chirp",   "Alien Chatter",        "Sci-Fi", W::Pulse,     W::Triangle, 30, 20,  740.0f,  480.0f, 1680.0f,  85, 160, 65, 26,  2, 110, 65, 120, 0.34f, 11000, 55,  40, 10, 44100,  0, 1000, N::White,   10,  0, 40, 18, 16,  312, 30,  0, 45,  0, true},
        {"sci2_droid_talk",    "Astro Droid Beep",     "Sci-Fi", W::Triangle,  W::Pulse,    35, 25,  920.0f,  640.0f, 1950.0f,  90, 120, 48, 22,  1,  85, 60,  90, 0.25f, 13000, 35,  30, 10, 44100,  0, 1000, N::White,    0,  0, 20, 15, 12,  700, 25,  0, 25,  0, false},
        {"sci2_airlock_hiss",  "Airlock Depressurize", "Sci-Fi", W::WhiteNoise,W::PinkNoise,50, 50,  220.0f,  420.0f,  110.0f, -65, 480,  0,  5, 10, 320, 45, 280, 0.85f,  7500, 30, -55, 12, 44100, 90, 5000, N::White,   10,  0,  0, 12, 24,    0,  0,  0,  0,  0, false},
        {"sci2_stasis_field",  "Stasis Freeze",        "Sci-Fi", W::Triangle,  W::Sawtooth, 35, 50,  311.1f,  622.3f,  155.6f, -85, 380, 18,  8, 12, 220, 70, 300, 0.80f,  6500, 50, -45, 12, 48000, 15, 3200, N::Metallic, 0,  0, 30, 30, 36,   10, 40, 30, 20,  0, false},
        {"sci2_emp_pulse",     "EMP Shockwave",        "Sci-Fi", W::Sawtooth,  W::LfsrNoise,45, 50,  160.0f,  960.0f,   42.0f,-100, 320, 25, 20,  1, 280, 30, 240, 0.65f,  9500, 48, -75,  6, 16000, 40, 3600, N::Metallic,45, 35, 40, 22, 28,  -20, 35, 55, 40, 30, false},
        {"sci2_cyber_glitch",  "Cybernetic Glitch",    "Sci-Fi", W::LfsrNoise, W::Pulse,    50, 10,  580.0f, 1400.0f,  210.0f, -80, 140, 60, 30,  1,  90, 40,  70, 0.22f, 12000, 35, -35,  4, 11025, 40, 4800, N::Metallic,35, 55, 35, 16, 10,  420, 40,  0, 35, 20, true},
        {"sci2_uplink",        "Satellite Uplink",     "Sci-Fi", W::Pulse,     W::Triangle, 25, 30,  800.0f,  800.0f, 1600.0f,  80, 260, 32, 18,  3, 140, 75, 220, 0.55f, 14000, 25,  25, 10, 44100,  0, 1000, N::White,    0,  0, 15, 32, 22,  700, 30,  0, 15,  0, false},
        {"sci2_modem_hand",    "Retro Modem Chirp",    "Sci-Fi", W::Square,    W::Pulse,    50, 18, 1200.0f,  980.0f, 2100.0f,  75, 220, 75, 29,  1, 160, 75, 100, 0.42f, 11000, 22,  15,  8, 22050, 10, 4000, N::White,   15, 20, 30, 10,  8,  350, 40,  0, 50,  0, false},
        {"sci2_orbital_strike","Orbital Beam",         "Sci-Fi", W::Sawtooth,  W::PinkNoise,40, 50,  110.0f,  440.0f,   45.0f, -90, 620, 15, 14,  8, 420, 55, 380, 1.15f,  8500, 40, -65, 10, 36000, 55, 2400, N::Pink,    55, 15, 25, 25, 36,  -15, 40, 65, 30, 35, false},
        {"sci2_photon_torp",   "Photon Torpedo",       "Sci-Fi", W::Triangle,  W::Sawtooth, 45, 50,  420.0f, 1150.0f,  120.0f, -95, 280, 22, 18,  2, 200, 40, 200, 0.50f, 12000, 45, -55, 12, 48000, 15, 3000, N::White,   20,  0, 25, 22, 26,   12, 35, 30, 25, 15, false},

        // ===================== UI & MENU (20) =====================
        {"ui2_click_crisp",    "Crisp UI Click",       "UI & Menu", W::Pulse,    W::Triangle, 30, 50, 1200.0f, 1400.0f,  800.0f, -50,  18,  0,  5,  1,  20,  0,  15, 0.04f, 14000, 10,   0, 12, 48000,  0, 1000, N::White,    0,  0,  0,  0,  4,    0,  0,  0,  0,  0, false},
        {"ui2_hover_soft",     "Soft Hover Tick",      "UI & Menu", W::Triangle, W::Triangle,  0, 50,  880.0f,  880.0f,  960.0f,  20,  15,  0,  5,  1,  18,  0,  15, 0.03f,  8000,  8,   0, 12, 48000,  0, 1000, N::White,    0,  0,  0,  0,  4,    0,  0,  0,  0,  0, false},
        {"ui2_confirm_bright", "Confirm Bright",       "UI & Menu", W::Pulse,    W::Triangle, 40, 35,  784.0f,  784.0f, 1174.7f,  80,  65,  0,  5,  1,  65, 45, 110, 0.20f, 15000, 10,  15, 12, 48000,  0, 1000, N::White,    0,  0,  0, 10, 12,  700, 20,  0,  0,  0, false},
        {"ui2_cancel_drop",    "Cancel / Back",        "UI & Menu", W::Triangle, W::Square,   30, 50,  523.3f,  523.3f,  329.6f, -75,  80,  0,  5,  1,  75, 30,  90, 0.19f,  6500, 12, -20, 12, 44100,  0, 1000, N::White,    0,  0,  0,  5,  8,    0,  0,  0,  0,  0, false},
        {"ui2_tab_switch",     "Tab Switch Whoosh",    "UI & Menu", W::Triangle, W::WhiteNoise,25,50,  660.0f,  520.0f,  880.0f,  60,  45,  0,  5,  1,  45, 10,  40, 0.09f,  9000, 15,  15, 12, 48000, 20, 4500, N::White,    0,  0,  0,  4,  8,    0,  0,  0,  0,  0, false},
        {"ui2_slider_tick",    "Micro Slider Tick",    "UI & Menu", W::Pulse,    W::Pulse,     0, 20, 1600.0f, 1600.0f, 1200.0f, -40,  12,  0,  5,  1,  12,  0,  10, 0.025f,12000,  5,   0, 10, 44100,  0, 1000, N::White,    0,  0,  0,  0,  0,    0,  0,  0,  0,  0, false},
        {"ui2_modal_open",     "Modal Window Open",    "UI & Menu", W::Triangle, W::Pulse,    25, 40,  440.0f,  440.0f,  880.0f,  75,  95,  0,  5,  2,  80, 45, 120, 0.24f, 11000, 12,  20, 12, 48000,  0, 1000, N::White,    0,  0,  0, 12, 16,    0,  0,  0,  0,  0, false},
        {"ui2_modal_close",    "Modal Window Close",   "UI & Menu", W::Triangle, W::Pulse,    25, 40,  660.0f,  660.0f,  330.0f, -75,  85,  0,  5,  1,  70, 30,  95, 0.19f,  7500, 12, -20, 12, 48000,  0, 1000, N::White,    0,  0,  0,  8, 12,    0,  0,  0,  0,  0, false},
        {"ui2_notify_ping",    "Notification Bell",    "UI & Menu", W::Triangle, W::Pulse,    20, 50, 1318.5f, 1318.5f, 1318.5f,   0,  50,  8,  8,  1, 140, 30, 260, 0.45f, 14000, 15,   0, 12, 48000,  0, 1000, N::White,    0,  0,  0, 18, 22, 1200, 25,  0,  0,  0, false},
        {"ui2_level_up",       "Level Up Chime",       "UI & Menu", W::Pulse,    W::Triangle, 35, 25,  523.3f,  523.3f, 1568.0f,  90, 340, 14, 10,  3, 150, 75, 280, 0.72f, 16000, 12,  30, 12, 48000,  0, 1000, N::White,    0,  0,  0, 24, 26,  700, 35, 20,  0,  0, false},
        {"ui2_achievement",    "Achievement Unlock",   "UI & Menu", W::Sawtooth, W::Triangle, 45, 50,  659.3f,  659.3f, 1975.5f,  85, 320, 12,  9,  4, 160, 78, 320, 0.78f, 15500, 14,  25, 12, 48000,  0, 1000, N::White,    0,  0,  0, 28, 30,  700, 40, 25,  0, 10, false},
        {"ui2_quest_done",     "Quest Complete",       "UI & Menu", W::Pulse,    W::Sawtooth, 30, 30,  587.3f,  587.3f, 1760.0f,  80, 380, 16, 11,  5, 170, 80, 300, 0.80f, 14500, 12,  30, 12, 48000,  0, 1000, N::White,    0,  0,  0, 22, 28,  500, 35, 20,  0,  0, false},
        {"ui2_error_buzz",     "Error Buzzer",         "UI & Menu", W::Sawtooth, W::Square,   50, 50,  140.0f,  140.0f,  110.0f, -35, 160, 20, 24,  1, 140, 60,  90, 0.28f,  3200, 20, -15,  8, 22050,  0, 1000, N::White,   25, 10,  0,  0,  6,   45, 45,  0,  0, 15, false},
        {"ui2_warn_beep",      "Warning Double Beep",  "UI & Menu", W::Square,   W::Pulse,    35, 25,  880.0f,  880.0f,  880.0f,   0,  80, 35, 18,  1,  90, 70,  80, 0.24f,  9500, 18,   0,  8, 32000,  0, 1000, N::White,   10,  0,  0,  5,  8,    0,  0,  0,  0,  0, false},
        {"ui2_typewriter",     "Typewriter Key",       "UI & Menu", W::WhiteNoise,W::Square,  35, 50,  420.0f,  680.0f,  220.0f, -65,  20,  0,  5,  1,  22,  0,  15, 0.04f,  6800, 20, -25,  8, 24000, 65, 3800, N::White,   15,  0,  0,  0,  6,    0,  0,  0,  0,  0, false},
        {"ui2_card_flip",      "Card Flip Snap",       "UI & Menu", W::WhiteNoise,W::Triangle,30,50,  360.0f,  540.0f,  240.0f, -55,  45,  0,  5,  2,  50, 10,  35, 0.10f,  5800, 16, -25, 12, 44100, 75, 4200, N::White,    5,  0,  0,  0, 10,    0,  0,  0,  0,  0, false},
        {"ui2_dice_roll",      "Dice Clatter",         "UI & Menu", W::MetallicNoise,W::Triangle,25,50,520.0f,780.0f,  340.0f, -45,  90, 45, 28,  1,  85, 20,  60, 0.18f,  7500, 28, -20, 10, 36000, 60, 4600, N::Metallic,10,  0, 15,  8, 12,    0,  0,  0,  0,  0, false},
        {"ui2_save_chime",     "Game Saved Chime",     "UI & Menu", W::Triangle, W::Pulse,    30, 50,  659.3f,  659.3f, 1318.5f,  85, 180,  8,  7,  3, 120, 70, 240, 0.52f, 14000, 10,  20, 12, 48000,  0, 1000, N::White,    0,  0,  0, 20, 24,  700, 30,  0,  0,  0, false},
        {"ui2_pause_in",       "Pause Menu In",        "UI & Menu", W::Square,   W::Triangle, 30, 50,  523.3f,  523.3f,  784.0f,  80,  70,  0,  5,  1,  60, 40,  80, 0.18f, 11000, 10,  15,  8, 36000,  0, 1000, N::White,    0,  0,  0, 10, 10,    0,  0,  0,  0,  0, false},
        {"ui2_pause_out",      "Pause Menu Out",       "UI & Menu", W::Square,   W::Triangle, 30, 50,  784.0f,  784.0f,  523.3f, -80,  70,  0,  5,  1,  60, 40,  80, 0.18f,  9000, 10, -15,  8, 36000,  0, 1000, N::White,    0,  0,  0,  8, 10,    0,  0,  0,  0,  0, false},

        // ===================== PERCUSSION (20) =====================
        {"prc2_kick_sub",      "808 Sub Kick",         "Percussion", W::Triangle, W::Triangle,  0, 50,   52.0f,  160.0f,   38.0f, -95,  95,  0,  5,  1, 220, 15, 140, 0.36f,   900, 18, -45, 12, 44100,  0, 1000, N::White,   15,  0,  0,  0,  4,    0,  0, 45,  0, 20, false},
        {"prc2_kick_punch",    "Punchy Arcade Kick",   "Percussion", W::Square,   W::Triangle, 45, 50,   65.0f,  240.0f,   45.0f, -95,  65,  0,  5,  1, 130, 10,  80, 0.21f,  1800, 22, -60,  8, 28000, 12,  900, N::Pink,    30,  0,  0,  0,  6,    0,  0, 35,  0, 25, false},
        {"prc2_kick_nes",      "NES Triangle Kick",    "Percussion", W::Triangle, W::Triangle,  0, 50,   72.0f,  260.0f,   52.0f, -95,  55,  0,  5,  1,  95,  5,  50, 0.15f,  2400, 12, -40,  4, 22050,  0, 1000, N::White,   10,  0,  0,  0,  0,    0,  0,  0,  0,  0, false},
        {"prc2_kick_lofi",     "Lo-Fi Crunch Kick",    "Percussion", W::Sawtooth, W::Triangle, 50, 50,   58.0f,  190.0f,   42.0f, -90,  80,  0,  5,  1, 140, 10,  90, 0.24f,  1500, 25, -55,  6, 12000, 20,  800, N::Pink,    45, 35,  0,  0,  8,    0,  0, 40,  0, 30, false},
        {"prc2_snare_noise",   "8-Bit Noise Snare",    "Percussion", W::WhiteNoise,W::Triangle,25, 50,  185.0f,  260.0f,  140.0f, -70,  45,  0,  5,  1, 110, 10,  75, 0.19f,  8500, 18, -35,  6, 22050, 85, 3400, N::White,   25, 15,  0,  0, 14,    0,  0,  0,  0, 10, false},
        {"prc2_snare_clap",    "Retro Hand Clap",      "Percussion", W::WhiteNoise,W::PinkNoise,40,50,  320.0f,  420.0f,  280.0f, -40,  55, 45, 29,  1, 130, 15,  95, 0.23f,  7200, 28, -25,  8, 28000, 95, 3800, N::White,   30, 10,  0,  8, 22,    0,  0,  0,  0,  0, false},
        {"prc2_snare_rim",     "Crisp Rimshot",        "Percussion", W::Pulse,    W::MetallicNoise,35,25,440.0f, 680.0f,  320.0f, -65,  22,  0,  5,  1,  35,  5,  25, 0.06f,  9500, 32, -20, 10, 44100, 40, 4200, N::Metallic,20,  0, 15,  0, 10,    0,  0,  0, 15,  0, false},
        {"prc2_snare_metal",   "Industrial Metal Snare","Percussion",W::MetallicNoise,W::Square,30,50, 240.0f,  380.0f,  160.0f, -75,  60,  0,  5,  1, 140, 15, 110, 0.26f,  9000, 42, -35,  8, 24000, 75, 4800, N::Metallic,45, 25, 30,  6, 20,  180, 30,  0, 30, 25, false},
        {"prc2_hat_closed",    "Closed Hi-Hat",        "Percussion", W::MetallicNoise,W::WhiteNoise,40,50,1200.0f,1400.0f,1100.0f,-25, 25,  0,  5,  1,  32,  0,  20, 0.055f,14000, 22, -15,  8, 32000, 95, 9000, N::Metallic,10,  0, 20,  0,  4,    0,  0,  0,  0,  0, false},
        {"prc2_hat_open",      "Open Hi-Hat",          "Percussion", W::MetallicNoise,W::WhiteNoise,45,50,1100.0f,1200.0f,1000.0f,-15, 80,  0,  5,  2, 240, 20, 180, 0.42f, 15000, 28, -15,  8, 36000, 95, 9500, N::Metallic,15,  0, 25,  4, 12,    0,  0,  0,  0,  0, false},
        {"prc2_hat_pedal",     "Pedal Chick Hat",      "Percussion", W::WhiteNoise,W::MetallicNoise,45,50,1400.0f,1600.0f,1200.0f,-30,18, 0,  5,  1,  22,  0,  18, 0.04f, 12000, 18, -10, 10, 44100, 90, 8200, N::White,    5,  0, 10,  0,  4,    0,  0,  0,  0,  0, false},
        {"prc2_tom_high",      "High Tom",             "Percussion", W::Triangle, W::Pulse,    15, 50,  220.0f,  340.0f,  165.0f, -80,  90,  0,  5,  1, 120, 10,  80, 0.21f,  4500, 18, -35, 10, 44100,  5, 1200, N::Pink,    10,  0,  0,  0, 12,    0,  0,  0,  0,  0, false},
        {"prc2_tom_mid",       "Mid Tom",              "Percussion", W::Triangle, W::Pulse,    15, 50,  150.0f,  250.0f,  110.0f, -80, 110,  0,  5,  1, 145, 10,  95, 0.25f,  3400, 18, -40, 10, 44100,  5, 1000, N::Pink,    12,  0,  0,  0, 14,    0,  0,  0,  0,  0, false},
        {"prc2_tom_low",       "Floor Tom",            "Percussion", W::Triangle, W::Square,   20, 50,   98.0f,  175.0f,   72.0f, -85, 130,  0,  5,  1, 180, 15, 120, 0.31f,  2200, 20, -45, 10, 44100,  5,  800, N::Pink,    18,  0,  0,  0, 16,    0,  0, 25,  0,  0, false},
        {"prc2_crash",         "8-Bit Crash Cymbal",   "Percussion", W::MetallicNoise,W::WhiteNoise,50,50,900.0f,1100.0f,850.0f, -20, 150,  0,  5,  2, 480, 25, 420, 0.92f, 15500, 32, -20,  6, 24000, 95, 8800, N::Metallic,25, 15, 30,  6, 20,    0,  0,  0,  0,  0, false},
        {"prc2_ride",          "Chiptune Ride Bell",   "Percussion", W::MetallicNoise,W::Pulse,45, 25, 1480.0f, 1600.0f, 1480.0f, -15,  40,  0,  5,  1, 280, 20, 240, 0.54f, 14500, 45, -15, 10, 44100, 65, 9200, N::Metallic,10,  0, 35,  8, 18,  420, 35,  0, 25,  0, false},
        {"prc2_cowbell",       "TR-808 Cowbell",       "Percussion", W::Square,   W::Pulse,    50, 50,  540.0f,  545.0f,  540.0f,  -5,  30,  0,  5,  1,  90, 15, 120, 0.22f,  6800, 38, -20, 10, 44100,  0, 1000, N::White,   15,  0, 10,  0, 10,  495, 50,  0,  0,  0, false},
        {"prc2_woodblock",     "Retro Woodblock",      "Percussion", W::Triangle, W::Pulse,    25, 35,  784.0f,  840.0f,  760.0f, -20,  22,  0,  5,  1,  45,  5,  35, 0.08f,  5200, 48, -20, 12, 48000,  0, 1000, N::White,    0,  0,  0,  0, 12,    0,  0,  0,  0,  0, false},
        {"prc2_tri_perc",      "Orchestral Triangle",  "Percussion", W::Triangle, W::MetallicNoise,20,50,2093.0f,2120.0f,2093.0f,-5,  30, 12, 22,  1, 220, 25, 340, 0.58f, 17500, 40,   0, 12, 48000, 15, 9500, N::Metallic, 0,  0, 35, 12, 26,  700, 30,  0, 20,  0, false},
        {"prc2_shaker",        "Crisp Shaker",         "Percussion", W::WhiteNoise,W::WhiteNoise,0,50, 1800.0f, 1900.0f, 1700.0f,-10,  30,  0,  5, 12,  45,  5,  25, 0.085f,15000, 25,  10, 10, 44100, 95, 9800, N::White,    0,  0,  0,  0,  6,    0,  0,  0,  0,  0, false},

        // ===================== CHIPTUNE LEADS (20) =====================
        {"ld2_nes_25",         "NES 25% Pulse Lead",   "Chiptune Leads", W::Pulse,    W::Pulse,     0, 25,  440.0f,  440.0f,  440.0f,   0,  50, 14,  6.5f, 3, 140, 75, 180, 0.65f, 14000, 10,   0,  8, 44100,  0, 1000, N::White,    0,  0,  0, 16, 12,    0,  0,  0,  0,  0, false},
        {"ld2_nes_12",         "NES 12.5% Thin Lead",  "Chiptune Leads", W::Pulse,    W::Pulse,     0, 12.5f,523.3f,523.3f,  523.3f,   0,  50, 18,  7.0f, 2, 120, 70, 160, 0.60f, 15000, 12,   0,  8, 44100,  0, 1000, N::White,    0,  0,  0, 20, 15,    0,  0,  0,  0,  0, false},
        {"ld2_c64_sid",        "C64 SID Detuned Lead", "Chiptune Leads", W::Sawtooth, W::Pulse,    45, 30,  440.0f,  440.0f,  440.0f,   0,  50, 20,  6.0f, 5, 180, 80, 220, 0.75f,  9500, 32,  35,  8, 36000,  0, 1000, N::White,   12,  0,  0, 24, 18,   18, 50, 25,  0, 15, false},
        {"ld2_gb_wave",        "GameBoy Stepped Lead", "Chiptune Leads", W::Custom,   W::Pulse,    20, 50,  587.3f,  587.3f,  587.3f,   0,  50, 12,  6.5f, 2, 120, 72, 150, 0.55f, 11000, 15,   0,  4, 22050,  0, 1000, N::White,    0,  0,  0, 14, 10,    0,  0,  0,  0,  0, false},
        {"ld2_fm_bell",        "FM Glass Bell Lead",   "Chiptune Leads", W::Triangle, W::Pulse,    15, 50,  880.0f,  880.0f,  880.0f,   0,  50,  8,  5.5f, 2, 260, 35, 320, 0.70f, 14500, 18,  20, 12, 48000,  0, 1000, N::White,    0,  0, 15, 24, 28, 1200, 30,  0, 55,  0, false},
        {"ld2_detune_saw",     "Supersaw Chip Lead",   "Chiptune Leads", W::Sawtooth, W::Sawtooth,  0, 50,  440.0f,  440.0f,  440.0f,   0,  50, 16,  5.8f, 6, 160, 82, 240, 0.78f, 13000, 22,  25, 12, 48000,  0, 1000, N::White,   10,  0,  0, 25, 22,   24, 55, 20,  0, 20, false},
        {"ld2_hardsync",       "Hard-Sync Screamer",   "Chiptune Leads", W::Sawtooth, W::Pulse,    35, 25,  440.0f,  440.0f,  440.0f,   0,  50, 22,  7.2f, 4, 150, 78, 200, 0.68f, 12000, 35,  45, 10, 44100,  0, 1000, N::White,   25,  0,  0, 18, 16,  420, 45,  0,  0, 30, true},
        {"ld2_arp_pluck",      "Arp Pluck Lead",       "Chiptune Leads", W::Pulse,    W::Sawtooth, 40, 20,  659.3f,  659.3f,  659.3f,   0,  50,  0,  5.0f, 1,  95, 15,  90, 0.24f,  9500, 25, -45, 10, 44100,  0, 1000, N::White,    0,  0,  0, 28, 18,    8, 25,  0, 15,  0, false},
        {"ld2_vib_flute",      "Chiptune Flute",       "Chiptune Leads", W::Triangle, W::Pulse,    15, 50,  784.0f,  740.0f,  784.0f,  35,  45, 22,  5.2f, 28, 120, 80, 180, 0.65f,  5800, 12,  10, 12, 48000,  8, 3200, N::White,    0,  0,  0, 16, 24,    0,  0,  0,  0,  0, false},
        {"ld2_chip_brass",     "Retro Synth Brass",    "Chiptune Leads", W::Sawtooth, W::Square,   30, 50,  349.2f,  330.0f,  349.2f,  25,  35, 12,  5.5f, 22, 180, 75, 200, 0.68f,  7500, 22,  55, 12, 44100,  0, 1000, N::White,   12,  0,  0, 15, 18,   12, 40, 20,  0, 20, false},
        {"ld2_square_oboe",    "Square Wave Oboe",     "Chiptune Leads", W::Pulse,    W::Triangle, 20, 35,  523.3f,  523.3f,  523.3f,   0,  50, 18,  6.2f, 15, 140, 78, 160, 0.60f,  6400, 28,  20, 12, 44100,  0, 1000, N::White,    0,  0,  0, 14, 20,    0,  0,  0,  0,  0, false},
        {"ld2_oct_jump",       "Octave Jump Lead",     "Chiptune Leads", W::Square,   W::Pulse,    40, 25,  440.0f,  440.0f,  880.0f,  90, 120, 15,  6.5f, 2, 130, 75, 180, 0.52f, 13000, 15,  25,  8, 44100,  0, 1000, N::White,    5,  0,  0, 20, 15, 1200, 35,  0,  0,  0, false},
        {"ld2_fifths_lead",    "Power Fifths Lead",    "Chiptune Leads", W::Sawtooth, W::Pulse,    35, 30,  392.0f,  392.0f,  392.0f,   0,  50, 12,  5.5f, 4, 150, 80, 200, 0.68f, 11000, 18,  25, 12, 48000,  0, 1000, N::White,   15,  0,  0, 22, 20,  700, 50,  0,  0, 15, false},
        {"ld2_glide_synth",    "Portamento Glide Lead","Chiptune Leads", W::Sawtooth, W::Triangle, 25, 50,  587.3f,  293.7f,  587.3f,  95, 180, 18,  6.0f, 8, 160, 80, 220, 0.70f, 10500, 24,  30, 12, 48000,  0, 1000, N::White,   10,  0,  0, 24, 22,   10, 30, 20,  0,  0, false},
        {"ld2_harpsichord",    "8-Bit Harpsichord",    "Chiptune Leads", W::Pulse,    W::Sawtooth, 45, 15,  523.3f,  523.3f,  523.3f,   0,  50,  0,  5.0f, 1, 220, 20, 160, 0.44f, 13500, 16, -35, 10, 44100,  0, 1000, N::White,    0,  0,  0, 10, 20, 1200, 25,  0,  0, 10, false},
        {"ld2_retro_organ",    "Retro Drawbar Organ",  "Chiptune Leads", W::Square,   W::Triangle, 40, 50,  440.0f,  440.0f,  440.0f,   0,  50, 12,  6.8f, 3,  80, 90,  90, 0.58f,  8500, 10,   0, 12, 48000,  0, 1000, N::White,   12,  0,  0, 12, 22, 1200, 45, 35,  0, 15, false},
        {"ld2_chip_violin",    "Chiptune Strings Lead","Chiptune Leads", W::Sawtooth, W::Pulse,    35, 35,  659.3f,  659.3f,  659.3f,   0,  50, 24,  6.2f, 45, 150, 82, 240, 0.78f,  9500, 18,  20, 12, 48000,  0, 1000, N::White,    0,  0,  0, 18, 28,   14, 40,  0,  0,  0, false},
        {"ld2_buzzy_clav",     "Buzzy Funk Clav",      "Chiptune Leads", W::Pulse,    W::Sawtooth, 40, 12.5f,329.6f, 329.6f,  329.6f,   0,  50,  0,  5.0f, 1, 140, 25, 110, 0.30f,  8500, 38, -50, 10, 44100,  0, 1000, N::White,   18,  0,  0,  8, 10,    0,  0,  0, 20, 20, false},
        {"ld2_glass_mallet",   "Crystal Mallet",       "Chiptune Leads", W::Triangle, W::Custom,   40, 50, 1046.5f, 1046.5f, 1046.5f,  0,  50,  0,  5.0f, 1, 180, 25, 220, 0.45f, 14000, 20, -25, 12, 48000,  0, 1000, N::White,    0,  0, 10, 22, 26, 1200, 25,  0, 25,  0, false},
        {"ld2_lofi_kalimba",   "Lo-Fi Kalimba",        "Chiptune Leads", W::Triangle, W::Pulse,    15, 45,  587.3f,  610.0f,  587.3f, -20,  22,  0,  5.0f, 1, 160, 20, 180, 0.40f,  4800, 24, -30,  8, 24000,  5, 1200, N::Pink,     5, 10,  0, 20, 22,    0,  0,  0, 10,  0, false},

        // ===================== CHIPTUNE BASS (20) =====================
        {"bs2_sub_pure",       "Pure Sub Bass",        "Chiptune Bass", W::Triangle, W::Triangle,  0, 50,   55.0f,   55.0f,   55.0f,   0,  50,  0,  5.0f, 4, 150, 85, 180, 0.60f,   650, 10,   0, 12, 48000,  0, 1000, N::White,    5,  0,  0,  0,  0,    0,  0, 60,  0,  0, false},
        {"bs2_nes_tri",        "NES Triangle Bass",    "Chiptune Bass", W::Triangle, W::Triangle,  0, 50,   82.4f,   82.4f,   82.4f,   0,  50,  0,  5.0f, 1,  90, 80,  90, 0.42f,  2400,  8,   0,  4, 22050,  0, 1000, N::White,    0,  0,  0,  0,  0,    0,  0,  0,  0,  0, false},
        {"bs2_punch_sq",       "Punchy Square Bass",   "Chiptune Bass", W::Square,   W::Triangle, 30, 50,   98.0f,  150.0f,   98.0f, -60,  35,  0,  5.0f, 1, 120, 65, 110, 0.40f,  2800, 24, -40,  8, 36000,  0, 1000, N::White,   18,  0,  0,  0,  4,    0,  0, 45,  0, 15, false},
        {"bs2_acid_303",       "Acid 303 Squelch",     "Chiptune Bass", W::Sawtooth, W::Square,   20, 50,   73.4f,   73.4f,   73.4f,   0,  50,  0,  5.0f, 2, 180, 35, 120, 0.42f,  3200, 72, -65, 12, 44100,  0, 1000, N::White,   35,  0,  0, 12,  8,    0,  0, 30,  0, 25, false},
        {"bs2_fm_slap",        "FM Slap Bass",         "Chiptune Bass", W::Triangle, W::Square,   25, 50,   82.4f,  110.0f,   82.4f, -40,  28,  0,  5.0f, 1, 140, 35, 110, 0.36f,  5200, 28, -50, 12, 48000,  0, 1000, N::White,   15,  0,  0,  0,  6, 1200, 25, 35, 50, 20, false},
        {"bs2_reese",          "Octave Reese Bass",    "Chiptune Bass", W::Sawtooth, W::Sawtooth,  0, 50,   65.4f,   65.4f,   65.4f,   0,  50,  8,  4.0f, 8, 200, 85, 220, 0.72f,  2200, 28,  20, 12, 48000,  0, 1000, N::White,   28,  0,  0,  8, 12,   22, 55, 55,  0, 30, false},
        {"bs2_crush_wob",      "Bitcrushed Wobble",    "Chiptune Bass", W::Square,   W::Sawtooth, 45, 35,   55.0f,   55.0f,   55.0f,   0,  50, 15,  6.0f, 4, 180, 80, 180, 0.65f,  2600, 45,  45,  5, 11025,  0, 1000, N::White,   40, 45, 15,  8, 10,   14, 40, 50, 25, 25, false},
        {"bs2_pluck",          "Tight Pluck Bass",     "Chiptune Bass", W::Sawtooth, W::Pulse,    35, 25,  110.0f,  110.0f,  110.0f,   0,  50,  0,  5.0f, 1,  95, 15,  75, 0.22f,  3600, 22, -55, 12, 48000,  0, 1000, N::White,   12,  0,  0,  0,  6,    0,  0, 35,  0, 10, false},
        {"bs2_synthwave",      "Synthwave Driving Bass","Chiptune Bass",W::Sawtooth, W::Square,   25, 50,   87.3f,   87.3f,   87.3f,   0,  50,  0,  5.0f, 1, 110, 45,  90, 0.28f,  3800, 20, -45, 12, 48000,  0, 1000, N::White,   20,  0,  0,  6,  8,   12, 45, 45,  0, 20, false},
        {"bs2_growl",          "FM Monster Growl",     "Chiptune Bass", W::Sawtooth, W::Pulse,    50, 20,   61.7f,   55.0f,   75.0f,  35, 320, 25, 14.0f, 6, 220, 75, 180, 0.62f,  3400, 58,  55,  8, 28000, 10, 1200, N::Metallic,55, 20, 35, 10, 14,  -15, 45, 50, 65, 40, true},
        {"bs2_robo_metal",     "Metallic Robo Bass",   "Chiptune Bass", W::Pulse,    W::MetallicNoise,25,15, 73.4f,  73.4f,   73.4f,   0,  50,  0,  5.0f, 2, 140, 70, 140, 0.45f,  4200, 42, -30,  8, 24000, 15, 1800, N::Metallic,30, 20, 35,  6, 10,  210, 35, 40, 40, 20, false},
        {"bs2_pwm_fat",        "Fat PWM Analog Bass",  "Chiptune Bass", W::Pulse,    W::Sawtooth, 35, 28,   65.4f,   65.4f,   65.4f,   0,  50, 10,  3.5f, 4, 180, 80, 180, 0.62f,  2400, 26, -30, 12, 48000,  0, 1000, N::White,   18,  0,  0,  4,  8,   16, 50, 55,  0, 20, false},
        {"bs2_808_drop",       "808 Sub Bass Drop",    "Chiptune Bass", W::Triangle, W::Triangle,  0, 50,   49.0f,  120.0f,   32.0f, -95, 550,  0,  5.0f, 2, 380, 30, 320, 0.85f,   750, 14, -35, 12, 48000,  0, 1000, N::White,   22,  0,  0,  0,  6,    0,  0, 50,  0, 25, false},
        {"bs2_arp_stacc",      "Staccato Arp Bass",    "Chiptune Bass", W::Square,   W::Pulse,    40, 18,  110.0f,  110.0f,  110.0f,   0,  50,  0,  5.0f, 1,  70, 10,  55, 0.15f,  4200, 18, -40,  8, 36000,  0, 1000, N::White,   15,  0,  0,  8,  6,    0,  0, 30,  0, 10, false},
        {"bs2_punk_dist",      "Distorted Punk Bass",  "Chiptune Bass", W::Sawtooth, W::Square,   45, 50,   82.4f,   95.0f,   82.4f, -20,  25,  0,  5.0f, 1, 140, 70, 120, 0.42f,  4800, 24, -25,  8, 32000,  8, 1600, N::White,   60,  0,  0,  0,  6,    8, 35, 40,  0, 45, false},
        {"bs2_hollow_pulse",   "Hollow 50% Pulse Bass","Chiptune Bass", W::Pulse,    W::Triangle, 25, 50,   73.4f,   73.4f,   73.4f,   0,  50,  0,  5.0f, 2, 160, 75, 140, 0.48f,  1800, 22, -25, 10, 44100,  0, 1000, N::White,   10,  0,  0,  0,  8,    0,  0, 45,  0,  0, false},
        {"bs2_rubber_filt",    "Rubbery Filter Bass",  "Chiptune Bass", W::Sawtooth, W::Triangle, 30, 50,   92.5f,   92.5f,   92.5f,   0,  50,  0,  5.0f, 2, 150, 45, 130, 0.42f,  2900, 62, -55, 12, 48000,  0, 1000, N::White,   12,  0,  0,  8, 10,    0,  0, 30, 15,  0, false},
        {"bs2_deep_drone",     "Deep Sub Drone",       "Chiptune Bass", W::Triangle, W::Sawtooth, 35, 50,   43.7f,   43.7f,   45.0f,   5, 800, 10,  2.5f, 35, 300, 88, 350, 1.15f,   850, 30,  15, 12, 48000,  5,  400, N::Pink,    15,  0,  0, 15, 26,   -8, 45, 70,  0, 15, false},
        {"bs2_chip_upright",   "Chiptune Upright",     "Chiptune Bass", W::Triangle, W::Pulse,    20, 35,   98.0f,  112.0f,   98.0f, -25,  22,  0,  5.0f, 2, 160, 20, 140, 0.36f,  1600, 18, -35, 12, 44100,  0, 1000, N::White,    5,  0,  0,  0, 14,    0,  0,  0,  0,  0, false},
        {"bs2_industrial",     "Industrial Grind Bass","Chiptune Bass", W::Square,   W::LfsrNoise,35, 25,   58.3f,   58.3f,   58.3f,   0,  50, 12,  8.0f, 2, 180, 75, 150, 0.52f,  3600, 38, -30,  5, 12000, 25, 1600, N::Metallic,65, 40, 25,  6, 12,  -12, 40, 50, 35, 45, true},

        // ===================== AMBIENT & PADS (20) =====================
        {"amb2_warm_pad",      "Warm Detuned Pad",     "Ambient & Pads", W::Sawtooth, W::Triangle, 40, 50,  220.0f,  220.0f,  220.0f,   0,  50,  8,  3.2f, 220, 350, 80, 650, 1.80f,  2600, 15,  25, 12, 48000,  0, 1000, N::White,    0,  0,  0, 24, 48,   16, 55, 30,  0,  0, false},
        {"amb2_shimmer",       "Shimmer Reverb Pad",   "Ambient & Pads", W::Triangle, W::Pulse,    45, 30,  440.0f,  440.0f,  440.0f,   0,  50, 12,  4.0f, 280, 400, 75, 800, 2.10f,  8500, 22,  30, 12, 48000,  0, 1000, N::White,    0,  0, 10, 38, 65, 1200, 45,  0, 15,  0, false},
        {"amb2_frozen_ice",    "Frozen Crystal Pad",   "Ambient & Pads", W::Pulse,    W::MetallicNoise,20,15,659.3f, 659.3f,  659.3f,   0,  50, 10,  2.5f, 320, 450, 70, 850, 2.20f,  7500, 45,  20, 12, 48000, 12, 7500, N::Metallic, 0,  0, 20, 32, 60,  700, 40,  0, 25,  0, false},
        {"amb2_cave_drone",    "Dark Cavern Drone",    "Ambient & Pads", W::Triangle, W::PinkNoise,40, 50,   73.4f,   73.4f,   71.0f, -10, 900,  6,  1.5f, 350, 500, 82, 750, 2.20f,   950, 32,  15, 10, 32000, 25,  500, N::Pink,     8,  0,  0, 22, 55,  -12, 45, 50,  0,  0, false},
        {"amb2_underwater",    "Underwater Swell",     "Ambient & Pads", W::Triangle, W::PinkNoise,35, 50,  146.8f,  130.0f,  165.0f,  25, 900, 16,  2.2f, 260, 400, 75, 650, 1.85f,  1200, 48,  20, 12, 44100, 30,  700, N::Pink,     0,  0,  0, 28, 52,    8, 35, 25,  0,  0, false},
        {"amb2_space_nebula",  "Space Nebula Wash",    "Ambient & Pads", W::Sawtooth, W::Pulse,    50, 35,  261.6f,  261.6f,  261.6f,   0,  50, 14,  2.8f, 300, 450, 78, 800, 2.15f,  4200, 38,  35, 12, 48000,  8, 2400, N::White,    0,  0, 15, 36, 62,  700, 50, 20, 20,  0, false},
        {"amb2_wind_howl",     "Arctic Wind Howl",     "Ambient & Pads", W::PinkNoise,W::Triangle, 15, 50,  180.0f,  140.0f,  320.0f,  45, 950, 20,  1.8f, 320, 500, 70, 750, 2.10f,  2400, 62,  30, 12, 44100, 90, 1800, N::Pink,     5,  0,  0, 20, 48,    0,  0,  0,  0,  0, false},
        {"amb2_rain_static",   "Lo-Fi Rain Ambience",  "Ambient & Pads", W::WhiteNoise,W::PinkNoise,50,50, 400.0f,  400.0f,  400.0f,   0,  50,  0,  5.0f, 180, 400, 85, 500, 1.75f,  5200, 12,   0,  8, 24000, 95, 4200, N::White,    0, 12,  0, 12, 35,    0,  0,  0,  0,  0, false},
        {"amb2_vinyl_crackle", "Vinyl Warmth Pad",     "Ambient & Pads", W::Triangle, W::Custom,   35, 50,  293.7f,  293.7f,  293.7f,   0,  50, 10,  1.8f, 160, 320, 78, 550, 1.50f,  2200, 16,  10,  9, 22050, 22, 5500, N::White,    8, 15,  0, 15, 32,   12, 35,  0,  0,  0, false},
        {"amb2_haunted_choir", "Haunted Ghost Choir",  "Ambient & Pads", W::Pulse,    W::Triangle, 40, 22,  329.6f,  318.0f,  329.6f,  10, 600, 22,  5.5f, 340, 400, 80, 750, 2.05f,  3200, 35,  25, 12, 48000, 12, 1800, N::Pink,     0,  0, 18, 30, 58,   18, 45,  0,  0,  0, false},
        {"amb2_cosmic_bell",   "Cosmic Bell Pad",      "Ambient & Pads", W::Triangle, W::Pulse,    30, 50,  523.3f,  523.3f,  523.3f,   0,  50, 10,  3.5f,  80, 450, 60, 850, 1.95f,  9000, 24, -20, 12, 48000,  0, 1000, N::White,    0,  0, 20, 35, 55, 1200, 35,  0, 35,  0, false},
        {"amb2_retro_strings", "16-Bit String Ensemble","Ambient & Pads",W::Sawtooth, W::Sawtooth,  0, 50,  392.0f,  392.0f,  392.0f,   0,  50, 16,  5.2f, 240, 350, 82, 600, 1.75f,  6200, 14,  20, 12, 48000,  0, 1000, N::White,    0,  0,  0, 20, 42,   20, 50, 20,  0,  0, false},
        {"amb2_trem_pad",      "Pulsing Tremolo Pad",  "Ambient & Pads", W::Pulse,    W::Sawtooth, 45, 30,  220.0f,  220.0f,  220.0f,   0,  50,  8,  3.0f, 180, 320, 80, 550, 1.65f,  4500, 28,  25, 12, 48000,  0, 1000, N::White,    5,  0,  0, 28, 40,   14, 45, 25,  0,  0, false},
        {"amb2_ethereal_5th",  "Ethereal Fifths",      "Ambient & Pads", W::Triangle, W::Pulse,    35, 40,  293.7f,  293.7f,  293.7f,   0,  50, 10,  2.5f, 280, 420, 78, 800, 2.05f,  5800, 20,  20, 12, 48000,  0, 1000, N::White,    0,  0,  0, 32, 58,  700, 50,  0,  0,  0, false},
        {"amb2_vhs_warble",    "VHS Tape Warble",      "Ambient & Pads", W::Triangle, W::Sawtooth, 30, 50,  246.9f,  246.9f,  246.9f,   0,  50, 28,  2.2f, 160, 350, 75, 580, 1.65f,  2100, 18,  10,  9, 22050, 18, 2200, N::Pink,    10, 12,  0, 22, 38,   18, 40,  0,  0,  0, false},
        {"amb2_torch_fire",    "Dungeon Torch Crack",  "Ambient & Pads", W::PinkNoise,W::WhiteNoise,35,50,  160.0f,  160.0f,  160.0f,   0,  50,  0,  5.0f, 120, 350, 75, 450, 1.50f,  3400, 24,  15, 10, 32000, 90, 2400, N::Pink,    15,  0,  0, 10, 32,    0,  0,  0,  0,  0, false},
        {"amb2_crystal_cave",  "Crystal Cavern Glow",  "Ambient & Pads", W::Triangle, W::Pulse,    25, 25,  587.3f,  587.3f,  587.3f,   0,  50, 14,  4.2f, 200, 420, 70, 820, 2.00f,  9500, 32,  15, 12, 48000,  0, 1000, N::White,    0,  0, 15, 38, 62, 1200, 35,  0, 20,  0, false},
        {"amb2_starlight",     "Starlight Shimmer",    "Ambient & Pads", W::Custom,   W::Triangle, 45, 50,  784.0f,  784.0f,  784.0f,   0,  50, 16,  5.0f, 220, 400, 72, 850, 2.05f, 11000, 26,  20, 12, 48000,  0, 1000, N::White,    0,  0, 12, 40, 65,  700, 40,  0, 15,  0, false},
        {"amb2_time_warp",     "Time Warp Continuum",  "Ambient & Pads", W::Sawtooth, W::Pulse,    45, 20,  196.0f,  180.0f,  220.0f,  25, 950, 24,  3.5f, 280, 450, 75, 780, 2.10f,  4800, 45,  35, 12, 48000, 10, 2800, N::Metallic,10,  0, 28, 36, 56,   15, 45, 30, 25,  0, false},
        {"amb2_solar_wind",    "Solar Wind Sweeper",   "Ambient & Pads", W::PinkNoise,W::Sawtooth, 30, 50,  220.0f,  160.0f,  340.0f,  40, 950, 18,  2.0f, 350, 500, 75, 800, 2.20f,  3600, 55,  40, 12, 48000, 75, 2600, N::Pink,     5,  0, 12, 32, 58,   12, 35,  0,  0,  0, false},

        // ===================== HORROR & BOSS (20) =====================
        {"hor2_boss_laugh",    "Evil Boss Laugh",      "Horror & Boss", W::Sawtooth,  W::Square,   45, 50,  165.0f,  260.0f,  110.0f, -75, 420, 42, 16.0f,  8, 220, 70, 240, 0.72f,  3800, 35, -30,  8, 24000, 10, 1200, N::Pink,    45, 15, 20, 20, 32,   24, 40, 35, 25, 30, false},
        {"hor2_monster_growl", "Deep Monster Growl",   "Horror & Boss", W::Sawtooth,  W::LfsrNoise,35, 50,   68.0f,   85.0f,   48.0f, -65, 520, 30, 22.0f, 18, 320, 72, 340, 0.95f,  1400, 40, -35,  6, 16000, 35,  700, N::Pink,    60, 25, 25, 12, 28,  -15, 45, 65, 35, 40, false},
        {"hor2_zombie_groan",  "Zombie Groan",         "Horror & Boss", W::Pulse,     W::Sawtooth, 45, 22,   98.0f,  115.0f,   76.0f, -55, 600, 24,  7.5f, 35, 340, 68, 360, 0.98f,  1600, 42, -30,  8, 20000, 22,  900, N::Pink,    35, 10, 15, 14, 30,  -10, 40, 40, 20, 15, false},
        {"hor2_ghost_wail",    "Phantom Ghost Wail",   "Horror & Boss", W::Triangle,  W::Pulse,    30, 35,  587.3f,  480.0f,  740.0f,  45, 680, 38,  8.5f, 95, 360, 70, 520, 1.25f,  4500, 45,  25, 12, 44100, 15, 2400, N::White,    0,  0, 20, 34, 58,   16, 40,  0, 15,  0, false},
        {"hor2_banshee",       "Banshee Screech",      "Horror & Boss", W::Sawtooth,  W::MetallicNoise,40,50,980.0f,1450.0f,  680.0f, -75, 420, 55, 25.0f,  6, 260, 65, 320, 0.78f,  9500, 55, -25,  8, 28000, 40, 5800, N::Metallic,45, 15, 40, 24, 38,  210, 45,  0, 45, 30, true},
        {"hor2_heartbeat",     "Tense Heartbeat",      "Horror & Boss", W::Triangle,  W::Triangle,  0, 50,   48.0f,   85.0f,   36.0f, -85,  90,  0,  5.0f,  4, 140, 15, 120, 0.30f,   420, 22, -35, 12, 44100,  0, 1000, N::White,   15,  0,  0,  0, 18,    0,  0, 60,  0, 15, false},
        {"hor2_sanity_drain",  "Sanity Drain Drone",   "Horror & Boss", W::Pulse,     W::LfsrNoise,45, 15,  138.6f,  145.0f,  125.0f, -25, 850, 32, 11.0f, 65, 380, 78, 480, 1.30f,  2800, 52,  25,  8, 22050, 25, 2000, N::Metallic,25, 20, 38, 28, 45,  -18, 45, 40, 35,  0, false},
        {"hor2_cursed_chime",  "Cursed Dissonant Bell","Horror & Boss", W::Triangle,  W::Pulse,    40, 25,  622.3f,  622.3f,  610.0f, -15, 450, 18,  6.5f,  2, 380, 35, 580, 1.15f,  7500, 38, -20, 12, 48000,  0, 1000, N::White,   10,  0, 42, 30, 52,  610, 45,  0, 35,  0, false},
        {"hor2_glitch_scream", "Corrupted Glitch Scream","Horror & Boss",W::LfsrNoise,W::Sawtooth, 50, 50,  440.0f, 1200.0f,  180.0f, -85, 320, 65, 30.0f,  1, 220, 55, 180, 0.52f,  9500, 40, -35,  3,  8000, 55, 4500, N::Metallic,60, 65, 45, 18, 22,  350, 45,  0, 55, 35, true},
        {"hor2_bone_crack",    "Bone Snap Crunch",     "Horror & Boss", W::WhiteNoise,W::Square,   30, 50,  260.0f,  480.0f,  110.0f, -85,  45,  0,  5.0f,  1,  55,  5,  45, 0.11f,  5800, 28, -45,  8, 22050, 80, 3800, N::White,   45, 25,  0,  0, 12,    0,  0,  0,  0, 20, false},
        {"hor2_chains",        "Dungeon Chains Rattle","Horror & Boss", W::MetallicNoise,W::Pulse,35, 15,  780.0f,  920.0f,  640.0f, -35, 260, 45, 26.0f,  4, 220, 30, 220, 0.54f, 11000, 48, -20, 10, 36000, 75, 6800, N::Metallic,20,  0, 35, 16, 36,  420, 35,  0, 25,  0, false},
        {"hor2_demon_roar",    "Abyssal Demon Roar",   "Horror & Boss", W::Sawtooth,  W::PinkNoise,40, 50,   58.0f,  110.0f,   38.0f, -85, 650, 22, 18.0f, 12, 420, 65, 420, 1.15f,  1800, 38, -50,  6, 14000, 55,  900, N::Pink,    70, 30, 25, 16, 38,  -20, 45, 70, 40, 45, false},
        {"hor2_static_burst",  "Radio Static Scare",   "Horror & Boss", W::WhiteNoise,W::LfsrNoise,50, 50,  600.0f,  900.0f,  300.0f, -50, 160,  0,  5.0f,  1, 140, 40,  90, 0.28f,  9500, 25, -20,  4, 12000, 95, 6500, N::White,   50, 45, 20,  8, 16,    0,  0,  0,  0, 25, false},
        {"hor2_klaxon",        "Containment Klaxon",   "Horror & Boss", W::Sawtooth,  W::Square,   50, 50,  311.1f,  311.1f,  293.7f, -20, 280, 15, 12.0f,  4, 200, 80, 180, 0.55f,  4200, 32,  15,  8, 28000,  0, 1000, N::White,   45,  0, 15, 18, 28,   35, 50, 35,  0, 30, false},
        {"hor2_doom_horn",     "War Horn of Doom",     "Horror & Boss", W::Sawtooth,  W::Pulse,    40, 40,   73.4f,   68.0f,   73.4f,  20, 280, 10,  4.5f, 35, 380, 82, 480, 1.20f,  1900, 28,  45, 10, 36000, 10,  800, N::Pink,    35,  0,  0, 22, 44,  -12, 50, 60,  0, 30, false},
        {"hor2_music_box",     "Creepy Music Box",     "Horror & Boss", W::Triangle,  W::Pulse,    20, 40, 1046.5f, 1046.5f, 1038.0f, -10, 240, 12,  4.0f,  1, 240, 25, 360, 0.70f,  6800, 22, -25, 10, 32000,  5, 2500, N::White,    0, 10, 12, 26, 48,   18, 30,  0, 15,  0, false},
        {"hor2_tension_rise",  "Horror Tension Riser", "Horror & Boss", W::Sawtooth,  W::MetallicNoise,35,50,140.0f, 110.0f,  880.0f,  95, 950, 28, 16.0f, 95, 450, 85, 320, 1.35f,  8500, 55,  65, 10, 44100, 35, 4200, N::Metallic,25,  0, 25, 28, 45,   22, 45, 30, 30, 20, false},
        {"hor2_jumpscare",     "Jump Scare Sting",     "Horror & Boss", W::Sawtooth,  W::MetallicNoise,45,50,554.4f,1108.7f,  277.2f, -80, 220, 45, 28.0f,  1, 240, 55, 260, 0.62f, 12000, 48, -30,  8, 28000, 60, 6200, N::Metallic,60, 25, 45, 20, 38,  610, 55, 35, 50, 40, true},
        {"hor2_void_portal",   "Void Portal Open",     "Horror & Boss", W::Pulse,     W::PinkNoise,40, 25,  110.0f,   82.4f,  220.0f,  65, 780, 22,  9.0f, 45, 380, 75, 480, 1.35f,  3200, 50,  45, 10, 36000, 40, 1600, N::Pink,    25,  0, 30, 32, 54,  -14, 45, 55, 30, 15, false},
        {"hor2_abyss_rumble",  "Abyssal Sub Rumble",   "Horror & Boss", W::Triangle,  W::PinkNoise,45, 50,   38.0f,   45.0f,   32.0f, -45, 850, 12,  3.0f, 40, 450, 78, 520, 1.40f,   480, 28, -25,  8, 20000, 55,  350, N::Pink,    35, 15,  0, 18, 42,   -8, 40, 75,  0, 25, false},
    };

    for (const auto& sp : kSpecs) {
        Preset p;
        p.id = sp.id;
        p.name = sp.name;
        p.category = sp.category;
        p.builtIn = true;
        p.params.resetDefaults();
        auto& s = p.params;
        s.primaryWaveform = sp.pw;
        s.secondaryWaveform = sp.sw;
        s.set(ParamId::WaveformBlend, sp.blend);
        s.set(ParamId::PulseWidth, sp.pulseW);
        s.set(ParamId::Frequency, sp.freq);
        s.set(ParamId::PitchStart, sp.pStart);
        s.set(ParamId::PitchEnd, sp.pEnd);
        s.set(ParamId::PitchSweep, sp.pSweep);
        s.set(ParamId::PitchSweepTime, sp.pSweepMs);
        s.set(ParamId::VibratoDepth, sp.vibDepth);
        s.set(ParamId::VibratoSpeed, sp.vibHz);
        s.set(ParamId::Attack, sp.atkMs);
        s.set(ParamId::Decay, sp.decMs);
        s.set(ParamId::Sustain, sp.susPct);
        s.set(ParamId::Release, sp.relMs);
        s.set(ParamId::SoundDuration, sp.durSec);
        s.set(ParamId::FilterCutoff, sp.cutoff);
        s.set(ParamId::Resonance, sp.res);
        s.set(ParamId::FilterEnvAmount, sp.fEnv);
        s.set(ParamId::BitDepth, sp.bitDepth);
        s.set(ParamId::SampleRateReduction, sp.srRed);
        s.set(ParamId::NoiseLevel, sp.noiseLvl);
        s.set(ParamId::NoiseFrequency, sp.noiseFreq);
        s.set(ParamId::NoiseColor, static_cast<float>(sp.nColor));
        s.set(ParamId::Distortion, sp.dist);
        s.set(ParamId::BitCrusher, sp.crush);
        s.set(ParamId::RingModulation, sp.ring);
        s.set(ParamId::DelayMix, sp.delay);
        s.set(ParamId::ReverbMix, sp.reverb);
        s.set(ParamId::OscillatorDetune, sp.detune);
        s.set(ParamId::OscillatorMix, sp.oscMix);
        s.set(ParamId::SubOscLevel, sp.subOsc);
        s.fmIndex = sp.fmIdx;
        s.harmonicBoost = sp.harmBoost;
        s.oscHardSync = sp.hardSync;
        p.params.clampAll();
        presets.push_back(std::move(p));
    }
}

} // namespace detail

} // namespace pw
