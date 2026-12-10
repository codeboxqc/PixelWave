#include "UI.hpp"
#include "CreativeLab.hpp"
#include "SoundLabEngine.hpp"
#include "WaveformRenderer.hpp"
#include "imgui.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#endif

namespace pw {

void StudioUI::drawProLabWindow() {
    // Advance live Game of Life & Euclidean sequencer even if switching tabs!
    if (proLab_.lifeEuclid.playing) {
        proLab_.lifeEuclidAccum += ImGui::GetIO().DeltaTime;
        const double stepSec = 60.0 / (std::max(40.0f, proLab_.lifeEuclid.bpm) * 4.0);
        if (proLab_.lifeEuclidAccum >= stepSec) {
            proLab_.lifeEuclidAccum -= stepSec;
            auto& le = proLab_.lifeEuclid;
            if (le.useEuclid) {
                for (int r = 0; r < 4; ++r) {
                    auto& ring = le.rings[static_cast<size_t>(r)];
                    ring.curStep = le.euclidStep % std::max(1, ring.steps);
                    if (ring.isPulseAt(le.euclidStep)) {
                        SynthParams sp;
                        sp.resetDefaults();
                        sp.synthMode = SynthEngineMode::AdLibOPL2;
                        sp.oplPatchIndex = std::clamp(ring.adlibPatch, 0, kAdLibPatchCount - 1);
                        const float hz = 440.0f * std::pow(2.0f, static_cast<float>(ring.midiNote - 69) / 12.0f);
                        sp.set(ParamId::Frequency, hz);
                        sp.set(ParamId::PitchStart, hz);
                        sp.set(ParamId::PitchEnd, hz);
                        sp.set(ParamId::SoundDuration, 0.35f);
                        sp.set(ParamId::MasterVolume, 78.0f);
                        audio_.triggerCustomPolyNote(sp, nullptr);
                    }
                }
            }
            if (le.useLife) {
                const auto notes = le.collectLifeNotes(3);
                for (int midi : notes) {
                    SynthParams sp;
                    sp.resetDefaults();
                    sp.synthMode = SynthEngineMode::WavetableMorph;
                    sp.wtBankIndex = 2;
                    const float hz = 440.0f * std::pow(2.0f, static_cast<float>(midi - 69) / 12.0f);
                    sp.set(ParamId::Frequency, hz);
                    sp.set(ParamId::PitchStart, hz);
                    sp.set(ParamId::PitchEnd, hz);
                    sp.set(ParamId::SoundDuration, static_cast<float>(stepSec * 1.8));
                    sp.set(ParamId::MasterVolume, 58.0f);
                    sp.set(ParamId::ReverbMix, 28.0f);
                    audio_.triggerCustomPolyNote(sp, nullptr);
                }
                if (le.euclidStep % 2 == 1) le.stepLife();
            }
            ++le.euclidStep;
        }
    }

    if (!showProLab_) return;

    if (!proLab_.dnaInit) {
        proLab_.dnaParentA = generateSoundLabPatch("acid bass", 2, nextSoundLabEntropySeed(), 3.0f);
        proLab_.dnaParentB = generateSoundLabPatch("80s neon synth", 5, nextSoundLabEntropySeed(), 3.0f);
        proLab_.dnaInit = true;
    }

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.05f, 0.06f, 0.10f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.08f, 0.09f, 0.15f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.45f, 0.30f, 0.05f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.88f, 0.58f, 0.08f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 0.72f, 0.14f, 0.88f));
    ImGui::PushStyleColor(ImGuiCol_TabActive, ImVec4(0.85f, 0.54f, 0.08f, 1.0f));

    ImGui::SetNextWindowSize(ImVec2(1040.0f, 680.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("PRO LAB — NEXT-GEN CREATIVE TOOLS (8 ENGINES)", &showProLab_)) {
        ImGui::End();
        ImGui::PopStyleColor(6);
        return;
    }

    if (ImGui::BeginTabBar("##ProLabTabs")) {
        // ====================================================================
        // TAB 1: PIXEL-ART -> SOUND & SONG SYNTHESIZER
        // ====================================================================
        if (ImGui::BeginTabItem("1. Pixel-to-Wave")) {
            auto& cv = proLab_.pixelCanvas;
            ImGui::Columns(2, "##P2WCols", true);
            ImGui::SetColumnWidth(0, 390.0f);

            ImGui::TextColored(ImVec4(0.0f, 0.95f, 0.82f, 1.0f), "16x16 PIXEL-ART CANVAS (Left=Paint, Right=Erase)");
            static constexpr ImU32 kPal[6] = {
                IM_COL32(255, 45, 155, 255),  // Neon Pink (FM Bite)
                IM_COL32(0, 235, 255, 255),   // Cyan (Stereo Right)
                IM_COL32(60, 255, 140, 255),  // Matrix Green (Shimmer)
                IM_COL32(255, 215, 40, 255),  // Gold (Warm)
                IM_COL32(175, 80, 255, 255),  // Purple (Space)
                IM_COL32(255, 255, 255, 255)  // Pure White
            };
            static constexpr const char* kPalNames[6] = {"FM Pink", "Wide Cyan", "Shim Green", "Gold", "Purple", "White"};
            for (int c = 0; c < 6; ++c) {
                if (c > 0) ImGui::SameLine(0.0f, 4.0f);
                const ImVec4 col = ImGui::ColorConvertU32ToFloat4(kPal[c]);
                ImGui::PushStyleColor(ImGuiCol_Button, col);
                if (ImGui::SmallButton(kPalNames[c])) proLab_.pixelColorIdx = c;
                ImGui::PopStyleColor();
            }

            const float cellPx = 21.0f;
            const ImVec2 g0 = ImGui::GetCursorScreenPos();
            const ImVec2 g1(g0.x + cellPx * PixelArtCanvas::kSize, g0.y + cellPx * PixelArtCanvas::kSize);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(g0, g1, IM_COL32(10, 12, 20, 255));

            for (int y = 0; y < PixelArtCanvas::kSize; ++y) {
                for (int x = 0; x < PixelArtCanvas::kSize; ++x) {
                    const ImVec2 p0(g0.x + x * cellPx + 1.0f, g0.y + y * cellPx + 1.0f);
                    const ImVec2 p1(p0.x + cellPx - 2.0f, p0.y + cellPx - 2.0f);
                    const uint32_t col = cv.at(x, y);
                    dl->AddRectFilled(p0, p1, ((col >> 24) & 0xFFu) > 16 ? col : IM_COL32(22, 25, 38, 255), 2.0f);
                }
            }
            dl->AddRect(g0, g1, IM_COL32(0, 230, 255, 180), 3.0f);

            ImGui::InvisibleButton("##PixelPaintArea", ImVec2(cellPx * PixelArtCanvas::kSize, cellPx * PixelArtCanvas::kSize));
            if (ImGui::IsItemHovered()) {
                const ImVec2 mp = ImGui::GetIO().MousePos;
                const int gx = static_cast<int>((mp.x - g0.x) / cellPx);
                const int gy = static_cast<int>((mp.y - g0.y) / cellPx);
                if (gx >= 0 && gx < PixelArtCanvas::kSize && gy >= 0 && gy < PixelArtCanvas::kSize) {
                    if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) cv.at(gx, gy) = kPal[std::clamp(proLab_.pixelColorIdx, 0, 5)];
                    else if (ImGui::IsMouseDown(ImGuiMouseButton_Right)) cv.at(gx, gy) = 0u;
                }
            }

            ImGui::NextColumn();
            ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.22f, 1.0f), "SPRITES, IMAGE IMPORT & SYNTHESIS");
            static constexpr const char* kSprites[6] = {"Invader", "Heart", "Sword", "Star", "Ghost", "NeonWave"};
            for (int s = 0; s < 6; ++s) {
                if (s > 0 && s != 3) ImGui::SameLine();
                if (ImGui::Button(kSprites[s], ImVec2(90.0f, 0.0f))) cv.loadPresetSprite(s);
            }
            if (ImGui::Button("Random Pixel Art", ImVec2(140.0f, 0.0f))) cv.randomize(nextSoundLabEntropySeed());
            ImGui::SameLine();
            if (ImGui::Button("Clear Canvas", ImVec2(110.0f, 0.0f))) cv.clear();
            ImGui::SameLine();
            if (ImGui::Button("Load .BMP/.PPM", ImVec2(125.0f, 0.0f))) {
#ifdef _WIN32
                char fp[MAX_PATH] = "";
                OPENFILENAMEA ofn{};
                ofn.lStructSize = sizeof(ofn);
                ofn.lpstrFilter = "Bitmap / PPM Images (*.bmp;*.ppm)\0*.bmp;*.ppm\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = fp;
                ofn.nMaxFile = MAX_PATH;
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
                if (GetOpenFileNameA(&ofn)) {
                    std::string err;
                    if (loadImageToPixelCanvas(fp, cv, &err)) setStatus(std::string("Loaded image into Pixel-to-Wave: ") + fp);
                    else setStatus(err, true);
                }
#else
                setStatus("Native file dialog is Windows-only; use sprites, paint on the grid, or Random Pixel Art.", true);
#endif
            }

            ImGui::Separator();
            static constexpr const char* kScaleNames[5] = {"Minor", "Pentatonic", "Major", "Phrygian", "Whole-Tone"};
            ImGui::Combo("Musical Scale##P2W", &cv.scaleIdx, kScaleNames, 5);
            ImGui::SliderInt("Base MIDI Note##P2W", &cv.baseMidi, 28, 72);
            ImGui::SliderFloat("Sound Duration##P2W", &cv.durationSec, 0.4f, 6.0f, "%.2f s");
            ImGui::Checkbox("RGB Stereo Spatial Spread", &cv.stereoSpread);

            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.72f, 0.48f, 1.0f));
            if (ImGui::Button("SYNTHESIZE PIXELS -> SOUND & PIANO", ImVec2(-1.0f, 36.0f))) {
                SynthParams sp;
                auto sb = synthesizePixelArtToSample(cv, std::max(8000, audio_.sampleRate()), sp);
                setGlobalSamplerBuffer(sb);
                project_.params = sp;
                project_.activePresetName = "PixelArt Synth";
                lastPianoMidi_ = cv.baseMidi;
                instDraft_ = sp;
                instSampleBuf_ = sb;
                std::snprintf(instNameBuf_, sizeof(instNameBuf_), "%s", "PixelArt Synth");
                slSyncToPiano_ = false;
                audio_.updateParams(project_.params);
                markWaveformDirty(true);
                audio_.triggerCustomPolyNote(sp, sb);
                setStatus("Synthesized 16x16 Pixel-Art into full stereo playable instrument!");
            }
            ImGui::PopStyleColor();
            if (ImGui::Button("CONVERT PIXELS -> RED TRACKER PATTERN", ImVec2(-1.0f, 32.0f))) {
                trackerSong_ = pixelArtToTrackerSong(cv, 128);
                std::snprintf(trackerTitleBuf_, sizeof(trackerTitleBuf_), "%s", trackerSong_.title.c_str());
                trackerOrderCursor_ = trackerRowCursor_ = trackerChanCursor_ = 0;
                audio_.setTrackerSong(trackerSong_);
                audio_.trackerPlay(false, 0, 0);
                showTracker_ = true;
                setStatus("Converted 16x16 Pixel-Art into playable Red Tracker Song!");
            }
            ImGui::Columns(1);
            ImGui::EndTabItem();
        }

        // ====================================================================
        // TAB 2: SOUND DNA BREEDER (EVOLUTIONARY INSTRUMENT CROSSBREEDING)
        // ====================================================================
        if (ImGui::BeginTabItem("2. Sound DNA Breeder")) {
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.75f, 1.0f), "EVOLUTIONARY SOUND BREEDER — CROSS-SPLICE TWO PARENTS INTO 6 CHILDREN");
            ImGui::Columns(2, "##DnaParents", true);

            ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "PARENT A: %s", proLab_.dnaParentA.name.c_str());
            if (ImGui::Button("Play A")) { audio_.setSoundLabPatch(proLab_.dnaParentA); audio_.soundLabPlay(proLab_.dnaParentA.baseMidi); }
            ImGui::SameLine();
            if (ImGui::Button("A <- SoundLab")) proLab_.dnaParentA = slPatch_;
            ImGui::SameLine();
            if (ImGui::Button("Random A")) proLab_.dnaParentA = generateSoundLabPatch("", 7, nextSoundLabEntropySeed(), 3.0f);

            ImGui::NextColumn();
            ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.15f, 1.0f), "PARENT B: %s", proLab_.dnaParentB.name.c_str());
            if (ImGui::Button("Play B")) { audio_.setSoundLabPatch(proLab_.dnaParentB); audio_.soundLabPlay(proLab_.dnaParentB.baseMidi); }
            ImGui::SameLine();
            if (ImGui::Button("B <- SoundLab")) proLab_.dnaParentB = slPatch_;
            ImGui::SameLine();
            if (ImGui::Button("Random B")) proLab_.dnaParentB = generateSoundLabPatch("", 7, nextSoundLabEntropySeed(), 3.0f);

            ImGui::Columns(1);
            ImGui::Separator();
            ImGui::SetNextItemWidth(220.0f);
            ImGui::SliderFloat("Crossover Bias (A <-> B)", &proLab_.dnaBias, 0.0f, 1.0f, "%.2f");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(220.0f);
            ImGui::SliderFloat("Genetic Mutation Rate", &proLab_.dnaMut, 0.0f, 1.0f, "%.2f");
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.88f, 0.16f, 0.56f, 1.0f));
            if (ImGui::Button("BREED 6 CHILDREN", ImVec2(190.0f, 30.0f))) {
                proLab_.dnaChildren = breedSoundLabPatches(proLab_.dnaParentA, proLab_.dnaParentB, proLab_.dnaBias, proLab_.dnaMut, nextSoundLabEntropySeed());
                proLab_.dnaHasChildren = true;
                slApplyAndAudition(proLab_.dnaChildren[0], true);
            }
            ImGui::PopStyleColor();

            ImGui::Separator();
            if (proLab_.dnaHasChildren) {
                ImGui::Columns(3, "##DnaKids", true);
                for (int k = 0; k < 6; ++k) {
                    const auto& kid = proLab_.dnaChildren[static_cast<size_t>(k)];
                    ImGui::PushID(k);
                    ImGui::TextColored(ImVec4(0.55f, 0.95f, 0.65f, 1.0f), "%s", kid.name.c_str());
                    ImGui::TextDisabled("BPM:%.0f MIDI:%d Mod:%zu", kid.tempoBpm, kid.baseMidi, kid.modRoutes.size());
                    if (ImGui::Button("Play", ImVec2(55.0f, 0.0f))) {
                        audio_.setSoundLabPatch(kid);
                        audio_.soundLabPlay(kid.baseMidi);
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("-> A", ImVec2(48.0f, 0.0f))) proLab_.dnaParentA = kid;
                    ImGui::SameLine();
                    if (ImGui::Button("-> B", ImVec2(48.0f, 0.0f))) proLab_.dnaParentB = kid;
                    if (ImGui::Button("Use Everywhere (Piano/Lab)", ImVec2(-1.0f, 0.0f))) {
                        slApplyAndAudition(kid, true);
                        setStatus("Loaded DNA child across Piano, SoundLab & All Modules: " + kid.name);
                    }
                    ImGui::Spacing();
                    ImGui::PopID();
                    ImGui::NextColumn();
                }
                ImGui::Columns(1);
            } else {
                ImGui::TextDisabled("Click 'BREED 6 CHILDREN' to cross-splice Parent A and Parent B!");
            }
            ImGui::EndTabItem();
        }

        // ====================================================================
        // TAB 3: AUDIO / MIC -> 8-BIT TRACKER DEMAKE TRANSCRIBER
        // ====================================================================
        if (ImGui::BeginTabItem("3. Audio -> 8-Bit Demake")) {
            ImGui::TextColored(ImVec4(0.25f, 0.92f, 1.0f, 1.0f), "TRANSCRIBE ANY .WAV/.MP3 MELODY OR RECORDED AUDIO INTO 8-BIT TRACKER NOTES");
            static constexpr const char* kChips[6] = {"NES Pulse Chiptune", "Commodore 64 SID", "AdLib OPL2 Synth", "Sega Genesis YM2612", "Karplus Plucked String", "Wavetable Morph"};
            ImGui::SetNextItemWidth(240.0f);
            ImGui::Combo("Target Retro Chip", &proLab_.demakeChipIdx, kChips, 6);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(130.0f);
            ImGui::SliderInt("Grid BPM", &proLab_.demakeBpm, 60, 210);
            ImGui::SameLine();
            ImGui::Checkbox("Auto Bass & Drums", &proLab_.demakeAddAcc);

            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.62f, 0.85f, 1.0f));
            if (ImGui::Button("Load .WAV / .MP3 & Transcribe -> Red Tracker", ImVec2(360.0f, 36.0f))) {
#ifdef _WIN32
                char fp[MAX_PATH] = "";
                OPENFILENAMEA ofn{};
                ofn.lStructSize = sizeof(ofn);
                ofn.lpstrFilter = "Audio Files (*.wav;*.mp3)\0*.wav;*.mp3\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = fp;
                ofn.nMaxFile = MAX_PATH;
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
                if (GetOpenFileNameA(&ofn)) {
                    SamplerBuffer sb;
                    std::string err;
                    if (loadWavForSampler(fp, sb, &err)) {
                        TrackerSong outS;
                        std::string summary;
                        if (transcribeAudioToTracker(sb.monoSamples, sb.sampleRate, proLab_.demakeChipIdx, proLab_.demakeBpm, proLab_.demakeAddAcc, outS, &summary)) {
                            trackerSong_ = std::move(outS);
                            std::snprintf(trackerTitleBuf_, sizeof(trackerTitleBuf_), "%s", trackerSong_.title.c_str());
                            trackerOrderCursor_ = trackerRowCursor_ = trackerChanCursor_ = 0;
                            audio_.setTrackerSong(trackerSong_);
                            audio_.trackerPlay(false, 0, 0);
                            showTracker_ = true;
                            proLab_.demakeStatus = summary;
                            setStatus(summary);
                        } else {
                            proLab_.demakeStatus = "No pitched melody detected in audio file.";
                            setStatus(proLab_.demakeStatus, true);
                        }
                    } else {
                        proLab_.demakeStatus = err;
                        setStatus(err, true);
                    }
                }
#else
                setStatus("Native file dialog is Windows-only; use 'Transcribe Current Sampler / SoundLab -> Tracker'.", true);
#endif
            }
            ImGui::PopStyleColor();
            ImGui::SameLine();
            if (ImGui::Button("Transcribe Current Sampler / SoundLab -> Tracker", ImVec2(360.0f, 36.0f))) {
                const auto sb = getGlobalSamplerBuffer();
                if (sb && !sb->monoSamples.empty()) {
                    TrackerSong outS;
                    std::string summary;
                    if (transcribeAudioToTracker(sb->monoSamples, sb->sampleRate, proLab_.demakeChipIdx, proLab_.demakeBpm, proLab_.demakeAddAcc, outS, &summary)) {
                        trackerSong_ = std::move(outS);
                        std::snprintf(trackerTitleBuf_, sizeof(trackerTitleBuf_), "%s", trackerSong_.title.c_str());
                        trackerOrderCursor_ = trackerRowCursor_ = trackerChanCursor_ = 0;
                        audio_.setTrackerSong(trackerSong_);
                        audio_.trackerPlay(false, 0, 0);
                        showTracker_ = true;
                        proLab_.demakeStatus = summary;
                        setStatus(summary);
                    } else {
                        proLab_.demakeStatus = "Could not detect pitched melody in current sample.";
                        setStatus(proLab_.demakeStatus, true);
                    }
                } else {
                    setStatus("No sample loaded yet. Load a WAV or generate a SoundLab sound first.", true);
                }
            }
            if (!proLab_.demakeStatus.empty()) {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.45f, 1.0f, 0.65f, 1.0f), "%s", proLab_.demakeStatus.c_str());
            }
            ImGui::TextDisabled("Tip: You can also record your voice/hum with 'Mic Vocoder' + 'REC 10s' (saved in rec/), then load that rec_XXXX.wav here!");
            ImGui::EndTabItem();
        }

        // ====================================================================
        // TAB 4: ONE-CLICK FULL MULTI-PATTERN RETRO SONG COMPOSER
        // ====================================================================
        if (ImGui::BeginTabItem("4. Full Song Composer")) {
            ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.18f, 1.0f), "INSTANT 8-CHANNEL, 4-PATTERN COMPLETE RETRO SONG COMPOSER");
            ImGui::TextDisabled("Composes Intro -> Verse -> Chorus -> Breakdown with Lead, Harmony, Arp, Bass, Pads & Drums!");
            ImGui::Separator();

            for (int g = 0; g < kRetroGenreCount; ++g) {
                if (g > 0 && g != 3) ImGui::SameLine();
                const bool sel = (proLab_.composerGenreIdx == g);
                if (sel) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.92f, 0.52f, 0.10f, 1.0f));
                if (ImGui::Button(retroSongGenreName(g), ImVec2(220.0f, 38.0f))) proLab_.composerGenreIdx = g;
                if (sel) ImGui::PopStyleColor();
            }

            ImGui::Spacing();
            ImGui::SetNextItemWidth(220.0f);
            ImGui::SliderInt("Override BPM (0 = Genre Auto)", &proLab_.composerBpm, 0, 210);
            ImGui::Spacing();

            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.76f, 0.42f, 1.0f));
            if (ImGui::Button("COMPOSE & PLAY FULL 8-CH RETRO SONG!", ImVec2(360.0f, 44.0f))) {
                audio_.trackerStop();
                trackerSong_ = composeFullRetroSong(proLab_.composerGenreIdx, nextSoundLabEntropySeed(), proLab_.composerBpm);
                std::snprintf(trackerTitleBuf_, sizeof(trackerTitleBuf_), "%s", trackerSong_.title.c_str());
                trackerOrderCursor_ = trackerRowCursor_ = trackerChanCursor_ = 0;
                audio_.setTrackerSong(trackerSong_);
                audio_.trackerPlay(false, 0, 0);
                showTracker_ = true;
                setStatus("Composed full 4-pattern song: " + trackerSong_.title);
            }
            ImGui::PopStyleColor();
            ImGui::SameLine();
            if (ImGui::Button("Send Composed Song -> Piano Learn Mode", ImVec2(320.0f, 44.0f))) {
                MidiSong conv;
                if (convertTrackerToMidi(trackerSong_, conv)) {
                    audio_.trackerStop();
                    loadedMidiSong_ = conv;
                    loadedMidiTitle_ = conv.title;
                    rebuildMidiNoteBars(conv);
                    audio_.loadMidiSong(conv);
                    audio_.midiPlay();
                    setStatus("Sent composed song to Piano Falling Notes / Learn Mode!");
                }
            }
            ImGui::EndTabItem();
        }

        // ====================================================================
        // TAB 5: CONWAY'S GAME OF LIFE & EUCLIDEAN POLYRHYTHM LAB
        // ====================================================================
        if (ImGui::BeginTabItem("5. Game of Life & Euclidean")) {
            auto& le = proLab_.lifeEuclid;
            if (ImGui::Button(le.playing ? "STOP LIVE" : "PLAY LIVE", ImVec2(110.0f, 28.0f))) {
                le.playing = !le.playing;
                proLab_.lifeEuclidAccum = 0.0;
            }
            ImGui::SameLine();
            if (ImGui::Button("Step Life")) le.stepLife();
            ImGui::SameLine();
            ImGui::SetNextItemWidth(115.0f);
            ImGui::SliderFloat("BPM##LE", &le.bpm, 60.0f, 210.0f, "%.0f");
            ImGui::SameLine();
            ImGui::Checkbox("Life Synth", &le.useLife);
            ImGui::SameLine();
            ImGui::Checkbox("Euclidean Rings", &le.useEuclid);
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.18f, 0.45f, 1.0f));
            if (ImGui::Button("BAKE 64 ROWS -> RED TRACKER")) {
                trackerSong_ = bakeLifeEuclidToTracker(le, 64);
                std::snprintf(trackerTitleBuf_, sizeof(trackerTitleBuf_), "%s", trackerSong_.title.c_str());
                trackerOrderCursor_ = trackerRowCursor_ = trackerChanCursor_ = 0;
                audio_.setTrackerSong(trackerSong_);
                audio_.trackerPlay(false, 0, 0);
                showTracker_ = true;
                setStatus("Baked Game of Life + Euclidean polyrhythms into Red Tracker!");
            }
            ImGui::PopStyleColor();

            ImGui::Separator();
            ImGui::Columns(2, "##LifeEucCols", true);
            ImGui::SetColumnWidth(0, 390.0f);

            ImGui::TextColored(ImVec4(0.35f, 1.0f, 0.55f, 1.0f), "CONWAY'S GAME OF LIFE (Gen %d, Alive %d)", le.generation, le.liveCount());
            static constexpr const char* kLifePre[5] = {"Gliders", "Pulsar", "Ship", "R-Pent", "Random"};
            for (int p = 0; p < 5; ++p) {
                if (p > 0) ImGui::SameLine();
                if (ImGui::SmallButton(kLifePre[p])) le.loadLifePreset(p);
            }

            const float cpx = 21.0f;
            const ImVec2 l0 = ImGui::GetCursorScreenPos();
            const ImVec2 l1(l0.x + cpx * LifeEuclidState::kGrid, l0.y + cpx * LifeEuclidState::kGrid);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(l0, l1, IM_COL32(8, 14, 18, 255));
            const int activeCol = le.generation % LifeEuclidState::kGrid;
            for (int y = 0; y < LifeEuclidState::kGrid; ++y) {
                for (int x = 0; x < LifeEuclidState::kGrid; ++x) {
                    const bool alive = le.cells[static_cast<size_t>(y * LifeEuclidState::kGrid + x)] != 0;
                    const ImVec2 p0(l0.x + x * cpx + 1.0f, l0.y + y * cpx + 1.0f);
                    const ImVec2 p1(p0.x + cpx - 2.0f, p0.y + cpx - 2.0f);
                    ImU32 col = alive
                        ? ((x == activeCol) ? IM_COL32(255, 235, 60, 255) : IM_COL32(45, 240, 140, 255))
                        : ((x == activeCol) ? IM_COL32(30, 48, 52, 255) : IM_COL32(18, 24, 34, 255));
                    dl->AddRectFilled(p0, p1, col, 2.0f);
                }
            }
            ImGui::InvisibleButton("##LifeGrid", ImVec2(cpx * LifeEuclidState::kGrid, cpx * LifeEuclidState::kGrid));
            if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
                const ImVec2 mp = ImGui::GetIO().MousePos;
                const int gx = static_cast<int>((mp.x - l0.x) / cpx);
                const int gy = static_cast<int>((mp.y - l0.y) / cpx);
                if (gx >= 0 && gx < LifeEuclidState::kGrid && gy >= 0 && gy < LifeEuclidState::kGrid) {
                    auto& cell = le.cells[static_cast<size_t>(gy * LifeEuclidState::kGrid + gx)];
                    cell = cell ? 0 : 1;
                }
            }

            ImGui::NextColumn();
            ImGui::TextColored(ImVec4(0.0f, 0.88f, 1.0f, 1.0f), "4-RING EUCLIDEAN POLYRHYTHM ENGINE");
            // Animated concentric Euclidean rings visual
            const ImVec2 rc0 = ImGui::GetCursorScreenPos();
            const ImVec2 center(rc0.x + 140.0f, rc0.y + 115.0f);
            dl->AddRectFilled(rc0, ImVec2(rc0.x + 280.0f, rc0.y + 230.0f), IM_COL32(10, 12, 22, 255), 8.0f);
            static constexpr ImU32 kRingCols[4] = {
                IM_COL32(255, 60, 140, 255), IM_COL32(0, 220, 255, 255),
                IM_COL32(255, 200, 40, 255), IM_COL32(160, 90, 255, 255)
            };
            for (int r = 0; r < 4; ++r) {
                const auto& ring = le.rings[static_cast<size_t>(r)];
                const float rad = 32.0f + r * 22.0f;
                dl->AddCircle(center, rad, IM_COL32(60, 70, 95, 160), 32, 1.2f);
                for (int s = 0; s < ring.steps; ++s) {
                    const float ang = static_cast<float>(s) / static_cast<float>(std::max(1, ring.steps)) * 6.283185f - 1.570796f;
                    const ImVec2 pt(center.x + std::cos(ang) * rad, center.y + std::sin(ang) * rad);
                    const bool pulse = ring.isPulseAt(s);
                    const bool isCur = (le.playing && s == ring.curStep);
                    const float dotR = isCur ? 6.5f : (pulse ? 4.8f : 2.2f);
                    dl->AddCircleFilled(pt, dotR, isCur ? IM_COL32(255, 255, 255, 255) : (pulse ? kRingCols[r] : IM_COL32(70, 75, 95, 180)));
                }
            }
            ImGui::Dummy(ImVec2(280.0f, 234.0f));

            static constexpr const char* kRingLabels[4] = {"R1 Kick", "R2 Snare", "R3 Hat", "R4 Bass"};
            for (int r = 0; r < 4; ++r) {
                auto& ring = le.rings[static_cast<size_t>(r)];
                ImGui::PushID(r);
                ImGui::Checkbox(kRingLabels[r], &ring.enabled);
                ImGui::SameLine();
                ImGui::SetNextItemWidth(72.0f);
                ImGui::SliderInt("Steps", &ring.steps, 2, 24);
                ImGui::SameLine();
                ImGui::SetNextItemWidth(72.0f);
                ImGui::SliderInt("Pulses", &ring.pulses, 0, ring.steps);
                ImGui::SameLine();
                ImGui::SetNextItemWidth(64.0f);
                ImGui::SliderInt("Rot", &ring.rotation, 0, std::max(0, ring.steps - 1));
                ImGui::PopID();
            }
            ImGui::Columns(1);
            ImGui::EndTabItem();
        }

        // ====================================================================
        // TAB 6: INSTANT ERA REMIXER FOR ANY LOADED TRACKER / MIDI SONG
        // ====================================================================
        if (ImGui::BeginTabItem("6. Instant Era Remixer")) {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.85f, 1.0f), "1-CLICK ERA & TUNING REMIXER ON CURRENT TRACKER SONG (%s)", trackerSong_.title.c_str());
            if (proLab_.hasEraBackup) {
                if (ImGui::Button("Undo Last Remix (Restore Original Song)", ImVec2(320.0f, 30.0f))) {
                    trackerSong_ = proLab_.eraBackupSong;
                    std::snprintf(trackerTitleBuf_, sizeof(trackerTitleBuf_), "%s", trackerSong_.title.c_str());
                    audio_.setTrackerSong(trackerSong_);
                    proLab_.hasEraBackup = false;
                    setStatus("Restored original tracker song before Era Remix.");
                }
            }
            ImGui::Separator();

            for (int m = 0; m < kEraRemixCount; ++m) {
                if (m % 2 == 1) ImGui::SameLine();
                if (ImGui::Button(eraRemixName(m), ImVec2(340.0f, 44.0f))) {
                    if (!proLab_.hasEraBackup) {
                        proLab_.eraBackupSong = trackerSong_;
                        proLab_.hasEraBackup = true;
                    }
                    applyEraRemixToTracker(trackerSong_, m);
                    std::snprintf(trackerTitleBuf_, sizeof(trackerTitleBuf_), "%s", trackerSong_.title.c_str());
                    audio_.setTrackerSong(trackerSong_);
                    audio_.trackerPlay(false, 0, 0);
                    showTracker_ = true;
                    setStatus(std::string("Applied Era Remix: ") + eraRemixName(m));
                }
            }
            ImGui::Spacing();
            ImGui::TextDisabled("Tip: Load any .MID song, click 'MIDI -> Tracker' in Red Tracker, then apply any 1-click Era Remix here!");
            ImGui::EndTabItem();
        }

        // ====================================================================
        // TAB 7: GAME-DEV CODE & RETRO CHIP EXPORTER (.H/.PY/.CS/.GD/.DRO/.VGM)
        // ====================================================================
        if (ImGui::BeginTabItem("7. Game-Dev & Chip Export")) {
            ImGui::TextColored(ImVec4(0.35f, 0.95f, 1.0f, 1.0f), "EXPORT SOUNDS & TRACKER SONGS AS DROP-IN GAME CODE OR RETRO CHIP FILES");
            ImGui::TextDisabled("Output folder: %s", getExeDevExportDir().c_str());
            ImGui::Separator();

            ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.20f, 1.0f), "A. Export Current / Last Sound as Source Code Array");
            static constexpr const char* kLangs[4] = {"C / C++ Header (.h)", "Python Array (.py)", "C# / Unity AudioClip (.cs)", "GDScript / Godot (.gd)"};
            static constexpr const char* kExts[4] = {".h", ".py", ".cs", ".gd"};
            ImGui::SetNextItemWidth(260.0f);
            ImGui::Combo("Target Language", &proLab_.devCodeLang, kLangs, 4);
            ImGui::SetNextItemWidth(260.0f);
            ImGui::InputText("Symbol / Variable Name", proLab_.devSymBuf_, sizeof(proLab_.devSymBuf_));

            if (ImGui::Button("Export Current Sound -> Source Code", ImVec2(320.0f, 36.0f))) {
                std::vector<float> mono;
                int sr = std::max(8000, audio_.sampleRate());
                if (project_.params.synthMode == SynthEngineMode::LoFiSampler) {
                    const auto sb = getGlobalSamplerBuffer();
                    if (sb && !sb->monoSamples.empty()) {
                        mono = sb->monoSamples;
                        sr = sb->sampleRate;
                    }
                }
                if (mono.empty()) {
                    std::vector<float> st;
                    SynthVoice::renderOffline(project_.params, static_cast<double>(sr), 1, st);
                    mono = std::move(st);
                }
                const std::string dir = getExeDevExportDir();
                std::string sym = proLab_.devSymBuf_[0] ? proLab_.devSymBuf_ : "pixelwave_sfx";
                const std::string outPath = (std::filesystem::path(dir) / (sym + kExts[std::clamp(proLab_.devCodeLang, 0, 3)])).string();
                std::string err;
                if (exportAudioAsCode(outPath, mono, sr, sym, proLab_.devCodeLang, err)) {
                    setStatus("Exported Game-Dev Code: " + outPath);
                } else {
                    setStatus("Code export failed: " + err, true);
                }
            }

            ImGui::Separator();
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.72f, 1.0f), "B. Export Current Red Tracker Song as Authentic Hardware Chip Register Logs");
            if (ImGui::Button("Export Tracker -> DOSBox AdLib OPL2 (.dro)", ImVec2(340.0f, 38.0f))) {
                const std::string outPath = (std::filesystem::path(getExeDevExportDir()) / "pixelwave_adlib.dro").string();
                std::string err;
                if (exportTrackerAsDosboxDro(outPath, trackerSong_, err)) {
                    setStatus("Exported DOSBox OPL2 .DRO: " + outPath);
                } else {
                    setStatus("DRO export failed: " + err, true);
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Export Tracker -> Sega Genesis YM2612 (.vgm)", ImVec2(340.0f, 38.0f))) {
                const std::string outPath = (std::filesystem::path(getExeDevExportDir()) / "pixelwave_genesis.vgm").string();
                std::string err;
                if (exportTrackerAsGenesisVgm(outPath, trackerSong_, err)) {
                    setStatus("Exported Sega Genesis .VGM: " + outPath);
                } else {
                    setStatus("VGM export failed: " + err, true);
                }
            }

            ImGui::Separator();
            if (ImGui::Button("Open 8. Retro CRT / 3D Waterfall Visualizer", ImVec2(360.0f, 36.0f))) {
                showCrtVisualizer_ = true;
            }
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
    ImGui::PopStyleColor(6);
}

// ============================================================================
// 8. Retro CRT / 3D Spectral Waterfall & Vector Laser Performance Visualizer
// ============================================================================
void StudioUI::drawCrtVisualizerWindow() {
    if (!showCrtVisualizer_) return;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.02f, 0.02f, 0.04f, 0.99f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.05f, 0.45f, 0.62f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.95f, 1.0f, 0.85f));
    ImGui::SetNextWindowSize(ImVec2(920.0f, 540.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("RETRO CRT / 3D WATERFALL & LASER VISUALIZER", &showCrtVisualizer_)) {
        ImGui::End();
        ImGui::PopStyleColor(3);
        return;
    }

    static constexpr const char* kVizModes[4] = {"3D Spectral Waterfall", "CRT Lissajous Laser", "16-Ch Neon Matrix", "Hyper-CRT Combined"};
    ImGui::SetNextItemWidth(220.0f);
    ImGui::Combo("Visualizer Mode##CRTM", &proLab_.crtVizMode, kVizModes, 4);
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(0.0f, 0.95f, 0.78f, 1.0f), "Peak L: %.2f  Peak R: %.2f", audio_.meterPeakL(), audio_.meterPeakR());

    // Capture live stereo scope & compute live 32-band spectrum row for 3D waterfall
    std::array<float, 512> scopeL{}, scopeR{}, mono{};
    audio_.copyScopeStereo(scopeL.data(), scopeR.data(), 512);
    for (size_t i = 0; i < 512; ++i) mono[i] = 0.5f * (scopeL[i] + scopeR[i]);

    std::vector<float> specDb;
    float domHz = 0.0f;
    WaveformRenderer::computeMagnitudeSpectrum(mono.data(), mono.size(), static_cast<double>(std::max(8000, audio_.sampleRate())), specDb, domHz);

    auto& wfRow = proLab_.crtWaterfall[static_cast<size_t>(proLab_.crtWfRow)];
    for (size_t b = 0; b < 32; ++b) {
        if (!specDb.empty()) {
            const size_t idx = b * specDb.size() / 32u;
            wfRow[b] = std::clamp((specDb[idx] + 64.0f) / 64.0f, 0.0f, 1.0f);
        } else {
            wfRow[b] = 0.0f;
        }
    }
    proLab_.crtWfRow = (proLab_.crtWfRow + 1) % static_cast<int>(proLab_.crtWaterfall.size());

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float W = std::max(280.0f, avail.x);
    const float H = std::max(220.0f, avail.y);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 p1(p0.x + W, p0.y + H);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    dl->AddRectFilled(p0, p1, IM_COL32(4, 6, 12, 255), 8.0f);

    const bool drawWf = (proLab_.crtVizMode == 0 || proLab_.crtVizMode == 3);
    const bool drawLaser = (proLab_.crtVizMode == 1 || proLab_.crtVizMode == 3);
    const bool drawMatrix = (proLab_.crtVizMode == 2 || proLab_.crtVizMode == 3);

    // 1. 3D Perspective Spectral Waterfall
    if (drawWf) {
        const int nRows = static_cast<int>(proLab_.crtWaterfall.size());
        for (int age = nRows - 1; age >= 0; --age) {
            const int rIdx = (proLab_.crtWfRow - 1 - age + nRows) % nRows;
            const auto& row = proLab_.crtWaterfall[static_cast<size_t>(rIdx)];
            const float depth = static_cast<float>(age) / static_cast<float>(nRows); // 0=front, 1=far back
            const float yBase = p1.y - 26.0f - depth * (H * 0.68f);
            const float xMargin = depth * (W * 0.22f);
            const float rowW = W - 2.0f * xMargin;
            const int alpha = static_cast<int>((1.0f - depth * 0.78f) * 240.0f);
            const ImU32 lineCol = IM_COL32(
                static_cast<int>(255.0f * (1.0f - depth * 0.5f)),
                static_cast<int>(50.0f + depth * 185.0f),
                static_cast<int>(160.0f + depth * 95.0f),
                alpha
            );
            ImVec2 prevPt{};
            for (int b = 0; b < 32; ++b) {
                const float x = p0.x + xMargin + (static_cast<float>(b) / 31.0f) * rowW;
                const float h = row[static_cast<size_t>(b)] * (H * 0.26f) * (1.0f - depth * 0.45f);
                const ImVec2 pt(x, yBase - h);
                if (b > 0) dl->AddLine(prevPt, pt, lineCol, (age < 4) ? 2.2f : 1.3f);
                prevPt = pt;
            }
        }
    }

    // 2. CRT Phosphor Lissajous Vector Laser Scope
    if (drawLaser) {
        const ImVec2 ctr = (proLab_.crtVizMode == 3)
            ? ImVec2(p0.x + W * 0.80f, p0.y + H * 0.28f)
            : ImVec2(p0.x + W * 0.50f, p0.y + H * 0.50f);
        const float rad = (proLab_.crtVizMode == 3) ? (std::min(W, H) * 0.20f) : (std::min(W, H) * 0.42f);
        dl->AddCircle(ctr, rad, IM_COL32(0, 255, 160, 55), 48, 1.5f);
        ImVec2 prev{};
        for (size_t i = 0; i < 256; ++i) {
            const ImVec2 pt(ctr.x + scopeL[i * 2] * rad, ctr.y - scopeR[i * 2] * rad);
            if (i > 0) {
                dl->AddLine(prev, pt, IM_COL32(0, 255, 155, 80), 5.0f);  // Outer phosphor glow
                dl->AddLine(prev, pt, IM_COL32(150, 255, 220, 235), 1.8f); // Bright laser core
            }
            prev = pt;
        }
    }

    // 3. 16-Channel Neon Tracker / Audio Tower Matrix
    if (drawMatrix) {
        const float bw = (proLab_.crtVizMode == 3) ? (W * 0.45f / 16.0f) : ((W - 40.0f) / 16.0f);
        const float startX = p0.x + 20.0f;
        const float maxBarH = (proLab_.crtVizMode == 3) ? (H * 0.30f) : (H * 0.78f);
        const float baseY = (proLab_.crtVizMode == 3) ? (p0.y + maxBarH + 22.0f) : (p1.y - 24.0f);
        for (int ch = 0; ch < 16; ++ch) {
            float lvl = audio_.trackerChannelPeak(ch);
            if (lvl < 0.01f) lvl = wfRow[static_cast<size_t>((ch * 2) % 32)] * 0.85f;
            const float bh = std::clamp(lvl, 0.0f, 1.0f) * maxBarH;
            const float x = startX + ch * bw;
            const ImU32 col = IM_COL32(static_cast<int>(60 + ch * 12), static_cast<int>(240 - ch * 9), 255, 220);
            dl->AddRectFilled(ImVec2(x + 2.0f, baseY - bh), ImVec2(x + bw - 3.0f, baseY), col, 3.0f);
        }
    }

    // Authentic Subtle CRT Phosphor Scanlines Overlay
    for (float y = p0.y; y < p1.y; y += 3.0f) {
        dl->AddLine(ImVec2(p0.x, y), ImVec2(p1.x, y), IM_COL32(0, 0, 0, 48), 1.0f);
    }
    dl->AddRect(p0, p1, IM_COL32(0, 230, 255, 160), 8.0f, 0, 2.0f);

    ImGui::Dummy(ImVec2(W, H));
    ImGui::End();
    ImGui::PopStyleColor(3);
}

} // namespace pw
