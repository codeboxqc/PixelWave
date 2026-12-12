#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace pw {

struct FileFilter {
    const char* label;   // Human-readable label, e.g. "WAV Audio (*.wav)"
    const char* pattern; // Semicolon-separated globs, e.g. "*.wav;*.mp3"
};

struct OwnedFileFilter {
    std::string label;
    std::string pattern;
};

struct FileBrowserEntry {
    std::string name;
    std::string fullPath;
    bool isDir = false;
    uint64_t sizeBytes = 0;
};

using FileDialogCallback = std::function<void(const std::string& chosenPath)>;

// Non-blocking cross-platform file & folder dialogs.
// - On Windows: Open/Save use native Win32 dialogs (invoking onChosen immediately);
//               SelectFolder uses the built-in ImGui Folder Browser.
// - On Linux/macOS: ALL dialogs use the built-in ImGui File & Folder Browser (zero fork/popen/zenity/kdialog,
//                   so multi-threaded audio/OpenGL never freezes or deadlocks).
// - modalScope: pass nullptr for normal Studio windows; pass a unique scope string (e.g. "ExportAudio")
//               when triggered from inside another ImGui::BeginPopupModal, and call
//               drawInAppFileDialog(modalScope) inside that popup modal.
void requestOpenFile(
    const std::string& title,
    const std::vector<FileFilter>& filters,
    const std::string& initialDir,
    FileDialogCallback onChosen,
    const char* modalScope = nullptr
);

void requestSaveFile(
    const std::string& title,
    const std::string& defaultName,
    const std::vector<FileFilter>& filters,
    const std::string& defaultExt,
    const std::string& initialDir,
    FileDialogCallback onChosen,
    const char* modalScope = nullptr
);

void requestSelectFolder(
    const std::string& title,
    const std::string& initialDir,
    FileDialogCallback onChosen,
    const char* modalScope = nullptr
);

// Call once per frame from StudioUI::renderFrame() with nullptr, and inside nested modals with their scope string.
void drawInAppFileDialog(const char* modalScope = nullptr);

// True while the built-in ImGui File & Folder Browser is open (use to pause piano/global key shortcuts).
bool isInAppFileDialogOpen();

// Cancels any pending dialog and clears its callback (safe to call on shutdown).
void cancelInAppFileDialog();

// Pure-C++ helpers (also directly unit-testable on every platform)
bool matchFileFilter(const std::string& fileName, const std::string& semicolonGlobs);
void ensureDefaultExtension(std::string& path, const std::string& defaultExt);
bool safeScanDirectory(
    const std::string& dirPath,
    bool showHidden,
    const std::string& filterPattern,
    const std::string& searchText,
    bool foldersOnly,
    std::vector<FileBrowserEntry>& outEntries,
    std::string& outError,
    size_t maxEntries = 4000
);

} // namespace pw
