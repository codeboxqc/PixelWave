#include "FileDialog.hpp"
#include "ProjectManager.hpp"
#include "imgui.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commdlg.h>
#endif

namespace pw {

namespace {

std::string toLowerAscii(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

bool matchSingleGlob(const char* pat, const char* str) {
    while (*pat) {
        if (*pat == '*') {
            while (*pat == '*') ++pat;
            if (!*pat) return true;
            while (*str) {
                if (matchSingleGlob(pat, str)) return true;
                ++str;
            }
            return false;
        } else if (*pat == '?') {
            if (!*str) return false;
            ++pat;
            ++str;
        } else {
            if (std::tolower(static_cast<unsigned char>(*pat)) !=
                std::tolower(static_cast<unsigned char>(*str))) {
                return false;
            }
            ++pat;
            ++str;
        }
    }
    return *str == '\0';
}

std::string getEnvVarSafe(const char* name) {
#ifdef _WIN32
    char buf[1024] = "";
    const DWORD n = GetEnvironmentVariableA(name, buf, static_cast<DWORD>(sizeof(buf)));
    if (n > 0 && n < sizeof(buf)) return std::string(buf, n);
    return {};
#else
    const char* v = std::getenv(name);
    return (v && v[0]) ? std::string(v) : std::string();
#endif
}

std::string getHomeDirSafe() {
#ifdef _WIN32
    std::string h = getEnvVarSafe("USERPROFILE");
    if (!h.empty()) return h;
#else
    std::string h = getEnvVarSafe("HOME");
    if (!h.empty()) return h;
#endif
    return ProjectManager::getExeDir();
}

std::string expandLeadingTilde(const std::string& pathStr) {
    if (pathStr.empty() || pathStr[0] != '~') return pathStr;
    if (pathStr.size() == 1 || pathStr[1] == '/' || pathStr[1] == '\\') {
        const std::string home = getHomeDirSafe();
        if (!home.empty()) {
            return home + pathStr.substr(1);
        }
    }
    return pathStr;
}

std::string resolveSafeInitialDir(const std::string& requested, const std::string& lastDir) {
    auto tryDir = [](const std::string& cand) -> std::string {
        if (cand.empty()) return {};
        try {
            std::error_code ec;
            std::filesystem::path p(expandLeadingTilde(cand));
            if (std::filesystem::exists(p, ec) && !ec) {
                if (std::filesystem::is_regular_file(p, ec) && !ec && p.has_parent_path()) {
                    p = p.parent_path();
                }
                if (std::filesystem::is_directory(p, ec) && !ec) {
                    auto absP = std::filesystem::weakly_canonical(p, ec);
                    return (!ec && !absP.empty()) ? absP.string() : p.string();
                }
            }
        } catch (...) {
        }
        return {};
    };

    if (auto d = tryDir(requested); !d.empty()) return d;
    if (auto d = tryDir(lastDir); !d.empty()) return d;
    if (auto d = tryDir(ProjectManager::getExeDir()); !d.empty()) return d;
    if (auto d = tryDir(getHomeDirSafe()); !d.empty()) return d;
    try {
        std::error_code ec;
        auto cur = std::filesystem::current_path(ec);
        if (!ec && !cur.empty()) return cur.string();
    } catch (...) {
    }
#ifdef _WIN32
    return "C:\\";
#else
    return "/";
#endif
}

std::string formatFileSize(uint64_t bytes) {
    char buf[32];
    if (bytes < 1024u) {
        std::snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
    } else if (bytes < 1024u * 1024u) {
        std::snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(bytes) / 1024.0);
    } else if (bytes < 1024ull * 1024ull * 1024ull) {
        std::snprintf(buf, sizeof(buf), "%.2f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else {
        std::snprintf(buf, sizeof(buf), "%.2f GB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    }
    return buf;
}

#ifdef _WIN32
std::string buildWin32Filter(const std::vector<FileFilter>& filters) {
    std::string result;
    for (const auto& f : filters) {
        result.append(f.label ? f.label : "Files");
        result.push_back('\0');
        result.append(f.pattern ? f.pattern : "*.*");
        result.push_back('\0');
    }
    if (result.empty()) {
        result.append("All Files (*.*)");
        result.push_back('\0');
        result.append("*.*");
        result.push_back('\0');
    }
    result.push_back('\0');
    return result;
}
#endif

enum class DialogMode {
    OpenFile,
    SaveFile,
    SelectFolder
};

struct InAppDialogState {
    bool active = false;
    bool pendingPopupOpen = false;
    DialogMode mode = DialogMode::OpenFile;
    std::string modalScope;
    std::string title = "File Browser";
    std::string currentDir;
    std::string lastVisitedDir;
    std::string defaultExt;
    std::vector<OwnedFileFilter> filters;
    int selectedFilterIdx = 0;

    char pathInputBuf[1024] = "";
    char fileNameBuf[512] = "";
    char searchBuf[128] = "";
    char newFolderBuf[128] = "";
    bool showNewFolderBar = false;
    bool showHidden = false;

    bool needsRefresh = true;
    std::vector<FileBrowserEntry> entries;
    int selectedEntryIdx = -1;
    std::string scanError;
    std::string statusError;

    bool confirmOverwrite = false;
    std::string pendingOverwritePath;

    FileDialogCallback callback;
};

InAppDialogState& dialogState() {
    static InAppDialogState s;
    return s;
}

void openInAppDialog(
    DialogMode mode,
    const std::string& title,
    const std::string& defaultName,
    const std::vector<FileFilter>& filters,
    const std::string& defaultExt,
    const std::string& initialDir,
    FileDialogCallback onChosen,
    const char* modalScope
) {
    auto& s = dialogState();
    s.active = true;
    s.pendingPopupOpen = true;
    s.mode = mode;
    s.modalScope = (modalScope && modalScope[0]) ? std::string(modalScope) : std::string();
    s.title = title.empty() ? "PixelWave File Browser" : title;
    s.defaultExt = defaultExt;
    s.filters.clear();
    bool hasAllFiles = false;
    for (const auto& f : filters) {
        OwnedFileFilter of;
        of.label = (f.label && f.label[0]) ? f.label : "Files";
        of.pattern = (f.pattern && f.pattern[0]) ? f.pattern : "*.*";
        if (of.pattern == "*.*" || of.pattern == "*") hasAllFiles = true;
        s.filters.push_back(std::move(of));
    }
    if (!hasAllFiles && mode != DialogMode::SelectFolder) {
        s.filters.push_back({"All Files (*.*)", "*.*"});
    }
    s.selectedFilterIdx = 0;

    s.currentDir = resolveSafeInitialDir(initialDir, s.lastVisitedDir);
    std::snprintf(s.pathInputBuf, sizeof(s.pathInputBuf), "%s", s.currentDir.c_str());
    std::snprintf(s.fileNameBuf, sizeof(s.fileNameBuf), "%s", defaultName.c_str());
    s.searchBuf[0] = '\0';
    s.newFolderBuf[0] = '\0';
    s.showNewFolderBar = false;
    s.selectedEntryIdx = -1;
    s.scanError.clear();
    s.statusError.clear();
    s.confirmOverwrite = false;
    s.pendingOverwritePath.clear();
    s.needsRefresh = true;
    s.callback = std::move(onChosen);
}

void navigateToDir(InAppDialogState& s, const std::string& rawDir) {
    const std::string expanded = expandLeadingTilde(rawDir);
    try {
        std::error_code ec;
        std::filesystem::path p(expanded);
        if (!std::filesystem::exists(p, ec) || ec) {
            s.statusError = "Folder does not exist: " + expanded;
            return;
        }
        if (!std::filesystem::is_directory(p, ec) || ec) {
            s.statusError = "Not a folder: " + expanded;
            return;
        }
        auto canon = std::filesystem::weakly_canonical(p, ec);
        s.currentDir = (!ec && !canon.empty()) ? canon.string() : p.string();
        s.lastVisitedDir = s.currentDir;
        std::snprintf(s.pathInputBuf, sizeof(s.pathInputBuf), "%s", s.currentDir.c_str());
        s.selectedEntryIdx = -1;
        s.statusError.clear();
        s.confirmOverwrite = false;
        s.pendingOverwritePath.clear();
        s.needsRefresh = true;
    } catch (const std::exception& e) {
        s.statusError = std::string("Cannot open folder: ") + e.what();
    } catch (...) {
        s.statusError = "Cannot open folder.";
    }
}

void finishDialogWithPath(InAppDialogState& s, const std::string& chosenPath) {
    s.lastVisitedDir = s.currentDir;
    FileDialogCallback cb = std::move(s.callback);
    s.callback = nullptr;
    s.active = false;
    s.pendingPopupOpen = false;
    s.confirmOverwrite = false;
    s.pendingOverwritePath.clear();
    ImGui::CloseCurrentPopup();
    if (cb && !chosenPath.empty()) {
        cb(chosenPath);
    }
}

} // namespace

bool matchFileFilter(const std::string& fileName, const std::string& semicolonGlobs) {
    if (semicolonGlobs.empty() || semicolonGlobs == "*" || semicolonGlobs == "*.*") return true;
    size_t start = 0;
    while (start < semicolonGlobs.size()) {
        size_t sep = semicolonGlobs.find_first_of(";,", start);
        if (sep == std::string::npos) sep = semicolonGlobs.size();
        std::string token = semicolonGlobs.substr(start, sep - start);
        // Trim spaces
        while (!token.empty() && std::isspace(static_cast<unsigned char>(token.front()))) token.erase(token.begin());
        while (!token.empty() && std::isspace(static_cast<unsigned char>(token.back()))) token.pop_back();
        if (!token.empty()) {
            if (token == "*" || token == "*.*" || matchSingleGlob(token.c_str(), fileName.c_str())) {
                return true;
            }
        }
        start = sep + 1;
    }
    return false;
}

void ensureDefaultExtension(std::string& path, const std::string& defaultExt) {
    if (defaultExt.empty() || path.empty()) return;
    const std::string dotExt = (defaultExt.front() == '.') ? defaultExt : ("." + defaultExt);
    const std::string lowerPath = toLowerAscii(path);
    const std::string lowerExt = toLowerAscii(dotExt);
    if (lowerPath.size() >= lowerExt.size() &&
        lowerPath.compare(lowerPath.size() - lowerExt.size(), lowerExt.size(), lowerExt) == 0) {
        return;
    }
    // Compound extension like ".pwinst.json" or missing extension
    const bool isCompound = (dotExt.find('.', 1) != std::string::npos);
    const std::filesystem::path p(path);
    if (isCompound || !p.has_extension()) {
        path += dotExt;
    }
}

bool safeScanDirectory(
    const std::string& dirPath,
    bool showHidden,
    const std::string& filterPattern,
    const std::string& searchText,
    bool foldersOnly,
    std::vector<FileBrowserEntry>& outEntries,
    std::string& outError,
    size_t maxEntries
) {
    outEntries.clear();
    outError.clear();

    try {
        std::error_code ec;
        const std::filesystem::path dir(dirPath);
        if (!std::filesystem::exists(dir, ec) || ec) {
            outError = "Folder does not exist: " + dirPath;
            return false;
        }
        if (!std::filesystem::is_directory(dir, ec) || ec) {
            outError = "Not a folder: " + dirPath;
            return false;
        }

        const std::string lowerSearch = toLowerAscii(searchText);
        std::filesystem::directory_iterator it(
            dir,
            std::filesystem::directory_options::skip_permission_denied,
            ec
        );
        if (ec) {
            outError = "Cannot read folder (permission denied or inaccessible): " + ec.message();
            return false;
        }

        std::filesystem::directory_iterator end;
        for (; !ec && it != end; it.increment(ec)) {
            if (outEntries.size() >= maxEntries) break;
            try {
                const auto& entry = *it;
                const std::filesystem::path ep = entry.path();
                const std::string name = ep.filename().string();
                if (name.empty()) continue;
                if (!showHidden && name[0] == '.') continue;

                std::error_code typeEc;
                const bool isDir = entry.is_directory(typeEc) && !typeEc;
                if (foldersOnly && !isDir) continue;

                if (!lowerSearch.empty()) {
                    if (toLowerAscii(name).find(lowerSearch) == std::string::npos) continue;
                }
                if (!isDir && !matchFileFilter(name, filterPattern)) continue;

                FileBrowserEntry item;
                item.name = name;
                item.fullPath = ep.string();
                item.isDir = isDir;
                if (!isDir) {
                    std::error_code szEc;
                    const auto fsz = entry.file_size(szEc);
                    item.sizeBytes = (!szEc) ? static_cast<uint64_t>(fsz) : 0u;
                }
                outEntries.push_back(std::move(item));
            } catch (...) {
                // Skip unreadable/non-UTF8 entries cleanly without ever crashing
                continue;
            }
        }

        std::sort(outEntries.begin(), outEntries.end(), [](const FileBrowserEntry& a, const FileBrowserEntry& b) {
            if (a.isDir != b.isDir) return a.isDir > b.isDir;
            return toLowerAscii(a.name) < toLowerAscii(b.name);
        });
        return true;
    } catch (const std::exception& e) {
        outError = std::string("Directory scan failed: ") + e.what();
        return false;
    } catch (...) {
        outError = "Directory scan failed.";
        return false;
    }
}

void requestOpenFile(
    const std::string& title,
    const std::vector<FileFilter>& filters,
    const std::string& initialDir,
    FileDialogCallback onChosen,
    const char* modalScope
) {
#ifdef _WIN32
    (void)modalScope;
    char fileBuf[MAX_PATH] = "";
    const std::string filterStr = buildWin32Filter(filters);
    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = filterStr.data();
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    if (!title.empty()) ofn.lpstrTitle = title.c_str();
    if (!initialDir.empty()) ofn.lpstrInitialDir = initialDir.c_str();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameA(&ofn) && onChosen) {
        onChosen(std::string(fileBuf));
    }
#else
    openInAppDialog(DialogMode::OpenFile, title, "", filters, "", initialDir, std::move(onChosen), modalScope);
#endif
}

void requestSaveFile(
    const std::string& title,
    const std::string& defaultName,
    const std::vector<FileFilter>& filters,
    const std::string& defaultExt,
    const std::string& initialDir,
    FileDialogCallback onChosen,
    const char* modalScope
) {
#ifdef _WIN32
    (void)modalScope;
    char fileBuf[MAX_PATH] = "";
    if (!defaultName.empty()) {
        std::snprintf(fileBuf, sizeof(fileBuf), "%s", defaultName.c_str());
    }
    const std::string filterStr = buildWin32Filter(filters);
    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = filterStr.data();
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    if (!title.empty()) ofn.lpstrTitle = title.c_str();
    if (!initialDir.empty()) ofn.lpstrInitialDir = initialDir.c_str();
    if (!defaultExt.empty()) ofn.lpstrDefExt = defaultExt.c_str();
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
    if (GetSaveFileNameA(&ofn) && onChosen) {
        std::string chosen(fileBuf);
        ensureDefaultExtension(chosen, defaultExt);
        onChosen(chosen);
    }
#else
    openInAppDialog(DialogMode::SaveFile, title, defaultName, filters, defaultExt, initialDir, std::move(onChosen), modalScope);
#endif
}

void requestSelectFolder(
    const std::string& title,
    const std::string& initialDir,
    FileDialogCallback onChosen,
    const char* modalScope
) {
    // Use the non-blocking built-in ImGui Folder Browser on all platforms (zero COM/GTK/fork deadlocks!)
    openInAppDialog(DialogMode::SelectFolder, title, "", {}, "", initialDir, std::move(onChosen), modalScope);
}

bool isInAppFileDialogOpen() {
    return dialogState().active;
}

void cancelInAppFileDialog() {
    auto& s = dialogState();
    s.active = false;
    s.pendingPopupOpen = false;
    s.callback = nullptr;
    s.confirmOverwrite = false;
    s.pendingOverwritePath.clear();
}

void drawInAppFileDialog(const char* modalScope) {
    auto& s = dialogState();
    if (!s.active) return;

    const std::string scopeStr = (modalScope && modalScope[0]) ? std::string(modalScope) : std::string();
    if (s.modalScope != scopeStr) return;

    const std::string popupId = s.title + "###PixelWaveFileBrowserModal";
    if (s.pendingPopupOpen) {
        ImGui::OpenPopup(popupId.c_str());
        s.pendingPopupOpen = false;
    }

    ImGui::SetNextWindowSize(ImVec2(820.0f, 540.0f), ImGuiCond_Appearing);
    ImGui::SetNextWindowSizeConstraints(ImVec2(620.0f, 400.0f), ImVec2(1400.0f, 920.0f));

    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.06f, 0.07f, 0.11f, 0.99f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.08f, 0.42f, 0.58f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.85f, 1.0f, 0.85f));

    bool keepOpen = true;
    if (ImGui::BeginPopupModal(popupId.c_str(), &keepOpen, ImGuiWindowFlags_NoSavedSettings)) {
        if (s.needsRefresh) {
            const std::string pat = (!s.filters.empty() && s.selectedFilterIdx >= 0 &&
                                     s.selectedFilterIdx < static_cast<int>(s.filters.size()))
                ? s.filters[static_cast<size_t>(s.selectedFilterIdx)].pattern
                : std::string("*.*");
            safeScanDirectory(
                s.currentDir,
                s.showHidden,
                pat,
                s.searchBuf,
                s.mode == DialogMode::SelectFolder,
                s.entries,
                s.scanError
            );
            s.needsRefresh = false;
        }

        // Top navigation bar
        if (ImGui::Button("Up (..)")) {
            std::filesystem::path cur(s.currentDir);
            if (cur.has_parent_path() && cur.parent_path() != cur) {
                navigateToDir(s, cur.parent_path().string());
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Refresh")) {
            s.needsRefresh = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("+ New Folder")) {
            s.showNewFolderBar = !s.showNewFolderBar;
            s.newFolderBuf[0] = '\0';
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-185.0f);
        if (ImGui::InputText("##FBPath", s.pathInputBuf, sizeof(s.pathInputBuf), ImGuiInputTextFlags_EnterReturnsTrue)) {
            navigateToDir(s, s.pathInputBuf);
        }
        ImGui::SameLine();
        if (ImGui::Button("Go", ImVec2(45.0f, 0.0f))) {
            navigateToDir(s, s.pathInputBuf);
        }
        ImGui::SameLine();
        if (ImGui::Checkbox("Hidden", &s.showHidden)) {
            s.needsRefresh = true;
        }

        if (s.showNewFolderBar) {
            ImGui::TextColored(ImVec4(0.45f, 0.92f, 1.0f, 1.0f), "New Folder:");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(260.0f);
            const bool enterCreate = ImGui::InputText("##FBNewFolder", s.newFolderBuf, sizeof(s.newFolderBuf), ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::SameLine();
            if (ImGui::Button("Create") || enterCreate) {
                const std::string fn = s.newFolderBuf;
                if (!fn.empty() && fn.find('/') == std::string::npos && fn.find('\\') == std::string::npos) {
                    std::error_code ec;
                    const std::filesystem::path newDir = std::filesystem::path(s.currentDir) / fn;
                    std::filesystem::create_directories(newDir, ec);
                    if (!ec) {
                        s.showNewFolderBar = false;
                        navigateToDir(s, newDir.string());
                    } else {
                        s.statusError = "Could not create folder: " + ec.message();
                    }
                } else {
                    s.statusError = "Enter a valid folder name without slashes.";
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Hide")) s.showNewFolderBar = false;
        }

        // Search bar
        ImGui::SetNextItemWidth(260.0f);
        if (ImGui::InputTextWithHint("##FBSearch", "Filter / search current folder...", s.searchBuf, sizeof(s.searchBuf))) {
            s.needsRefresh = true;
        }
        if (!s.scanError.empty()) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.42f, 0.42f, 1.0f), "%s", s.scanError.c_str());
        } else if (!s.statusError.empty()) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.42f, 0.42f, 1.0f), "%s", s.statusError.c_str());
        }

        ImGui::Separator();

        // Main content: Left Places sidebar + Right file list
        const float footerH = s.confirmOverwrite ? 112.0f : 82.0f;
        const float bodyH = std::max(180.0f, ImGui::GetContentRegionAvail().y - footerH);

        std::string pendingNavDir;
        std::string pendingImmediateChoose;

        ImGui::BeginChild("##FBPlaces", ImVec2(158.0f, bodyH), true);
        ImGui::TextColored(ImVec4(0.0f, 0.90f, 1.0f, 1.0f), "PLACES");
        ImGui::Separator();

        auto placeBtn = [&](const char* label, const std::string& targetPath, bool requireExists) {
            if (targetPath.empty()) return;
            if (requireExists) {
                std::error_code ec;
                if (!std::filesystem::is_directory(targetPath, ec) || ec) return;
            }
            if (ImGui::Selectable(label, s.currentDir == targetPath)) {
                pendingNavDir = targetPath;
            }
        };

        const std::string home = getHomeDirSafe();
        placeBtn("Home (~)", home, true);
        placeBtn("App Folder", ProjectManager::getExeDir(), true);
        placeBtn("wav/", ProjectManager::getExeWavDir(), false);
        placeBtn("rec/", ProjectManager::getExeRecDir(), false);
        placeBtn("instrument/", ProjectManager::getExeInstrumentDir(), false);
        placeBtn("presets/", ProjectManager::getWritableAppSubdir("presets"), false);
        ImGui::Separator();
        placeBtn("Desktop", (std::filesystem::path(home) / "Desktop").string(), true);
        placeBtn("Documents", (std::filesystem::path(home) / "Documents").string(), true);
        placeBtn("Music", (std::filesystem::path(home) / "Music").string(), true);
        placeBtn("Downloads", (std::filesystem::path(home) / "Downloads").string(), true);
        ImGui::Separator();
#ifdef _WIN32
        const DWORD mask = GetLogicalDrives();
        for (int d = 0; d < 26; ++d) {
            if ((mask & (1u << d)) == 0u) continue;
            char drv[8];
            std::snprintf(drv, sizeof(drv), "%c:\\", 'A' + d);
            placeBtn(drv, drv, false);
        }
#else
        placeBtn("Root (/)", "/", true);
#endif
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("##FBList", ImVec2(0.0f, bodyH), true);
        if (ImGui::BeginTable("##FBEntries", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY)) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 72.0f);
            ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 88.0f);
            ImGui::TableHeadersRow();

            for (int i = 0; i < static_cast<int>(s.entries.size()); ++i) {
                const auto& e = s.entries[static_cast<size_t>(i)];
                ImGui::TableNextRow();
                ImGui::PushID(i);

                ImGui::TableSetColumnIndex(0);
                const bool sel = (s.selectedEntryIdx == i);
                if (e.isDir) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.82f, 0.30f, 1.0f));
                const std::string disp = e.isDir ? ("[DIR] " + e.name) : e.name;
                if (ImGui::Selectable(disp.c_str(), sel, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick)) {
                    s.selectedEntryIdx = i;
                    s.confirmOverwrite = false;
                    s.statusError.clear();
                    if (!e.isDir) {
                        std::snprintf(s.fileNameBuf, sizeof(s.fileNameBuf), "%s", e.name.c_str());
                    }
                    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                        if (e.isDir) {
                            pendingNavDir = e.fullPath;
                        } else if (s.mode == DialogMode::OpenFile) {
                            pendingImmediateChoose = e.fullPath;
                        } else if (s.mode == DialogMode::SaveFile) {
                            std::snprintf(s.fileNameBuf, sizeof(s.fileNameBuf), "%s", e.name.c_str());
                            pendingImmediateChoose = e.fullPath;
                        }
                    }
                }
                if (e.isDir) ImGui::PopStyleColor();

                ImGui::TableSetColumnIndex(1);
                ImGui::TextDisabled("%s", e.isDir ? "Folder" : "File");

                ImGui::TableSetColumnIndex(2);
                if (!e.isDir) {
                    const std::string szStr = formatFileSize(e.sizeBytes);
                    ImGui::TextDisabled("%s", szStr.c_str());
                } else {
                    ImGui::TextDisabled("--");
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        ImGui::EndChild();

        // Apply deferred navigation safely AFTER table rendering finishes
        if (!pendingNavDir.empty()) {
            // Ensure quick-place dirs exist if it's one of the app subdirs
            std::error_code ec;
            if (!std::filesystem::exists(pendingNavDir, ec)) {
                std::filesystem::create_directories(pendingNavDir, ec);
            }
            navigateToDir(s, pendingNavDir);
        }

        ImGui::Separator();

        // Footer controls
        auto attemptConfirm = [&](const std::string& explicitPath) {
            if (s.mode == DialogMode::SelectFolder) {
                std::string target = s.currentDir;
                if (s.selectedEntryIdx >= 0 && s.selectedEntryIdx < static_cast<int>(s.entries.size()) &&
                    s.entries[static_cast<size_t>(s.selectedEntryIdx)].isDir) {
                    target = s.entries[static_cast<size_t>(s.selectedEntryIdx)].fullPath;
                }
                finishDialogWithPath(s, target);
                return;
            }

            std::string chosen = explicitPath;
            if (chosen.empty()) {
                const std::string fn = s.fileNameBuf;
                if (fn.empty()) {
                    s.statusError = "Please select or enter a file name.";
                    return;
                }
                const std::filesystem::path rawP(expandLeadingTilde(fn));
                chosen = rawP.is_absolute() ? rawP.string() : (std::filesystem::path(s.currentDir) / rawP).string();
            }

            if (s.mode == DialogMode::OpenFile) {
                std::error_code ec;
                if (std::filesystem::is_directory(chosen, ec) && !ec) {
                    navigateToDir(s, chosen);
                    return;
                }
                if (!std::filesystem::is_regular_file(chosen, ec) || ec) {
                    s.statusError = "File does not exist: " + chosen;
                    return;
                }
                finishDialogWithPath(s, chosen);
            } else {
                ensureDefaultExtension(chosen, s.defaultExt);
                std::error_code ec;
                if (std::filesystem::is_directory(chosen, ec) && !ec) {
                    s.statusError = "Target path is an existing folder.";
                    return;
                }
                if (std::filesystem::exists(chosen, ec) && !ec && !s.confirmOverwrite) {
                    s.confirmOverwrite = true;
                    s.pendingOverwritePath = chosen;
                    return;
                }
                finishDialogWithPath(s, chosen);
            }
        };

        if (!pendingImmediateChoose.empty()) {
            attemptConfirm(pendingImmediateChoose);
        }

        if (s.active) {
            if (s.mode == DialogMode::SelectFolder) {
                ImGui::TextColored(ImVec4(0.45f, 0.95f, 0.65f, 1.0f), "Folder: %s", s.currentDir.c_str());
            } else {
                ImGui::TextUnformatted("File:");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(-250.0f);
                const bool enterFile = ImGui::InputText("##FBFileName", s.fileNameBuf, sizeof(s.fileNameBuf), ImGuiInputTextFlags_EnterReturnsTrue);
                if (enterFile) attemptConfirm("");

                ImGui::SameLine();
                ImGui::SetNextItemWidth(-1.0f);
                if (!s.filters.empty()) {
                    const char* curLabel = s.filters[static_cast<size_t>(std::clamp(s.selectedFilterIdx, 0, static_cast<int>(s.filters.size()) - 1))].label.c_str();
                    if (ImGui::BeginCombo("##FBFilter", curLabel)) {
                        for (int fi = 0; fi < static_cast<int>(s.filters.size()); ++fi) {
                            if (ImGui::Selectable(s.filters[static_cast<size_t>(fi)].label.c_str(), fi == s.selectedFilterIdx)) {
                                s.selectedFilterIdx = fi;
                                s.needsRefresh = true;
                            }
                        }
                        ImGui::EndCombo();
                    }
                }
            }

            if (s.confirmOverwrite) {
                ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.25f, 1.0f), "File already exists. Overwrite?");
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.22f, 0.25f, 1.0f));
                if (ImGui::Button("Confirm Overwrite", ImVec2(150.0f, 0.0f))) {
                    const std::string p = s.pendingOverwritePath;
                    finishDialogWithPath(s, p);
                }
                ImGui::PopStyleColor();
                ImGui::SameLine();
                if (ImGui::Button("Back", ImVec2(80.0f, 0.0f))) {
                    s.confirmOverwrite = false;
                    s.pendingOverwritePath.clear();
                }
            }

            if (s.active) {
                const char* okLabel = (s.mode == DialogMode::SaveFile)
                    ? "Save"
                    : ((s.mode == DialogMode::SelectFolder) ? "Select Folder" : "Open");
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.65f, 0.42f, 1.0f));
                if (ImGui::Button(okLabel, ImVec2(130.0f, 0.0f))) {
                    attemptConfirm("");
                }
                ImGui::PopStyleColor();
                ImGui::SameLine();
                if (ImGui::Button("Cancel", ImVec2(100.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                    cancelInAppFileDialog();
                    ImGui::CloseCurrentPopup();
                }
            }
        }

        if (!keepOpen) {
            cancelInAppFileDialog();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    } else if (!keepOpen) {
        cancelInAppFileDialog();
    }

    ImGui::PopStyleColor(3);
}

} // namespace pw
