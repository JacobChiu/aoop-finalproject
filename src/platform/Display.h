#pragma once

#include <string>

// =============================================================================
// 顯示與設定檔（負責人：組員 B 邱禹峰）
//
//  * systemUiScale()：Windows「顯示 → 縮放比例」的設定（1.0 = 100%、1.5 = 150%）。
//    要在 makeDpiAware() 之後呼叫才會拿到正確的值。其他作業系統回傳 1.0。
//  * settingsPath()：使用者設定檔的位置（介面大小、語言）。
//    Windows：%APPDATA%/16-Step Drum Machine/settings.json；Linux / macOS：~/.config/16-step-drum-machine/settings.json
// =============================================================================
namespace platform {

// Windows：宣告程式是 Per-Monitor DPI aware（V2），要在開任何視窗之前呼叫。
// 沒宣告的程式在縮放 125% / 150% 的螢幕上會被 Windows 當成圖片放大，所以看起來糊糊的。
// 其他作業系統什麼都不做
void        makeDpiAware();
float       systemUiScale();
std::string settingsPath();

}  // namespace platform
