#pragma once

#include <optional>
#include <string>

// =============================================================================
// WavPicker —— 匯入 .wav 用的檔案視窗（負責人：組員 A 徐偉瀞）
//
// 包一層組員 B 的 platform::showOpenDialog：
//   * 自動用「目前作用中的視窗」當父視窗，所以畫面程式不需要拿到 SFML 視窗，
//     MainScreen / App 也不用修改。
//   * 標頭只用標準函式庫，編輯畫面 include 它時不會把 SFML 或 windows.h 帶進來。
// =============================================================================
namespace platform {

// 這個平台有沒有檔案視窗可用（目前只有 Windows）
bool wavPickerAvailable();

// 叫出 Windows 檔案總管，只顯示 .wav。回傳 UTF-8 路徑；按「取消」回傳 std::nullopt。
std::optional<std::string> pickWavFile();

}  // namespace platform
