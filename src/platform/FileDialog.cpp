#include "platform/FileDialog.h"

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>   // GetOpenFileNameW / GetSaveFileNameW（CMake 已連結 comdlg32）

#include <algorithm>
#include <filesystem>
#include <vector>

namespace platform {

namespace {

// UTF-8 → Windows 用的寬字元（UTF-16）
std::wstring widen(const std::string& utf8) { return std::filesystem::u8path(utf8).wstring(); }

// 篩選器格式："說明 (*.json)\0*.json\0All files (*.*)\0*.*\0\0"（中間的 \0 是 Windows 規定的分隔）
std::wstring makeFilter(const FileType& type) {
    const std::wstring pattern = L"*." + widen(type.extension);
    std::wstring filter = widen(type.description) + L" (" + pattern + L")";
    filter.push_back(L'\0');
    filter += pattern;
    filter.push_back(L'\0');
    filter += L"All files (*.*)";
    filter.push_back(L'\0');
    filter += L"*.*";
    filter.push_back(L'\0');
    filter.push_back(L'\0');
    return filter;
}

std::optional<std::string> runDialog(bool save, sf::WindowHandle owner, const FileType& type,
                                     const std::string& suggestedName) {
    const std::wstring filter    = makeFilter(type);
    const std::wstring extension = widen(type.extension);

    std::vector<wchar_t> buffer(32768, L'\0');   // 放使用者選的路徑（Windows 長路徑上限）
    const std::wstring suggested = widen(suggestedName);
    std::copy_n(suggested.begin(), std::min(suggested.size(), buffer.size() - 1), buffer.begin());

    OPENFILENAMEW dialog{};
    dialog.lStructSize  = sizeof(dialog);
    dialog.hwndOwner    = owner;   // 對話框屬於我們的視窗，開著時主視窗不能按
    dialog.lpstrFilter  = filter.c_str();
    dialog.nFilterIndex = 1;
    dialog.lpstrFile    = buffer.data();
    dialog.nMaxFile     = static_cast<DWORD>(buffer.size());
    dialog.lpstrDefExt  = extension.c_str();
    // OFN_NOCHANGEDIR：不要改變程式的「目前資料夾」，不然相對路徑會跑掉
    dialog.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
                   (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);

    const BOOL ok = save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog);
    if (!ok) {
        return std::nullopt;   // 按了取消（或發生錯誤）
    }
    return std::filesystem::path(buffer.data()).u8string();
}

}  // namespace

bool fileDialogsAvailable() { return true; }

std::optional<std::string> showOpenDialog(sf::WindowHandle owner, const FileType& type) {
    return runDialog(false, owner, type, "");
}

std::optional<std::string> showSaveDialog(sf::WindowHandle owner, const FileType& type,
                                          const std::string& suggestedName) {
    return runDialog(true, owner, type, suggestedName);
}

}  // namespace platform

#else   // 非 Windows：目前不支援

namespace platform {

bool fileDialogsAvailable() { return false; }

std::optional<std::string> showOpenDialog(sf::WindowHandle, const FileType&) { return std::nullopt; }

std::optional<std::string> showSaveDialog(sf::WindowHandle, const FileType&, const std::string&) {
    return std::nullopt;
}

}  // namespace platform

#endif
