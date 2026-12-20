#include "core/Settings.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

float Settings::effectiveScale(float systemScale, float fitScale) const {
    if (uiScalePercent == kAutoScale) {
        const float wanted = fitScale > 0.f ? std::min(systemScale, fitScale) : systemScale;
        return std::clamp(wanted, 1.f, 3.f);
    }
    return static_cast<float>(std::clamp(uiScalePercent, 100, 200)) / 100.f;
}

Settings Settings::load(const std::string& path) {
    Settings      settings;
    std::ifstream file(fs::u8path(path), std::ios::binary);
    if (!file) {
        return settings;
    }
    try {
        const nlohmann::json in = nlohmann::json::parse(file);
        settings.uiScalePercent = in.value("uiScale", kAutoScale);
        if (settings.uiScalePercent != kAutoScale) {
            settings.uiScalePercent = std::clamp(settings.uiScalePercent, 100, 200);
        }
        const std::string language = in.value("language", std::string("zh"));
        settings.language          = language == "en" ? "en" : "zh";
    } catch (const std::exception&) {
        return Settings{};   // 壞掉的設定檔：用預設值
    }
    return settings;
}

bool Settings::save(const std::string& path) const {
    std::error_code ec;
    fs::create_directories(fs::u8path(path).parent_path(), ec);
    std::ofstream file(fs::u8path(path), std::ios::binary | std::ios::trunc);
    if (!file) {
        return false;
    }
    file << nlohmann::json{{"uiScale", uiScalePercent}, {"language", language}}.dump(2) << "\n";
    return static_cast<bool>(file);
}
