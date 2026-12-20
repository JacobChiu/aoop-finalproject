#pragma once

#include <string>

// =============================================================================
// Settings —— 使用者設定，關掉程式也會記住（負責人：組員 B 邱禹峰）
//
// 存在 platform::settingsPath() 的一個小 JSON 檔。讀不到或格式錯就用預設值，不會讓程式開不起來。
// =============================================================================
struct Settings {
    static constexpr int kAutoScale = 0;   // 介面大小跟著 Windows 的縮放比例

    int         uiScalePercent = kAutoScale;   // 0 = 自動；否則 100、125、150、175、200
    std::string language       = "zh";         // "zh" 或 "en"

    // 實際要用的縮放：自動時用 systemScale，其他夾在 100%~200%
    float effectiveScale(float systemScale) const;

    static Settings load(const std::string& path);
    bool            save(const std::string& path) const;   // 寫不進去回傳 false（不影響使用）
};
