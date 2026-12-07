#pragma once

#include <SFML/Window/WindowHandle.hpp>

#include <optional>
#include <string>

// =============================================================================
// 開檔 / 存檔視窗（負責人：組員 B 邱禹峰）
//
// 在 Windows 上叫出系統內建的「開啟舊檔 / 另存新檔」視窗（Windows 檔案總管那種）。
// 路徑一律用 UTF-8，中文資料夾、中文檔名都可以。
// 其他作業系統目前不支援，fileDialogsAvailable() 會回傳 false。
//
// 用法（組員 A 做「匯入 .wav」也可以直接用）：
//
//     const platform::FileType wav{"WAV audio", "wav"};
//     if (auto path = platform::showOpenDialog(window.getNativeHandle(), wav)) {
//         track.loadWavFile(*path);
//     }
// =============================================================================
namespace platform {

struct FileType {
    std::string description;   // 給使用者看的說明，例如 "Drum machine project"
    std::string extension;     // 副檔名，不含點，例如 "json"
};

bool fileDialogsAvailable();

// 選一個已存在的檔案。按「取消」回傳 std::nullopt。
std::optional<std::string> showOpenDialog(sf::WindowHandle owner, const FileType& type);

// 選要存檔的位置。按「取消」回傳 std::nullopt。
// 使用者沒打副檔名時會自動補上；檔案已存在時 Windows 會先問要不要覆蓋。
std::optional<std::string> showSaveDialog(sf::WindowHandle owner, const FileType& type,
                                          const std::string& suggestedName);

}  // namespace platform
