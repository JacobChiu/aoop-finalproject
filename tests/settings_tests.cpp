// 使用者設定（Settings）單元測試（組員 B）。執行：ctest 或直接跑 settings_tests
#include "core/Settings.h"

#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace {

int failures = 0;
int checks   = 0;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        ++checks;                                                                         \
        if (!(cond)) {                                                                    \
            ++failures;                                                                   \
            std::cerr << "  FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond "\n";      \
        }                                                                                 \
    } while (0)

namespace fs = std::filesystem;
const fs::path kDir = fs::temp_directory_path() / "drum_settings_tests";

void testDefaultsWhenMissingOrBroken() {
    fs::remove_all(kDir);
    const Settings missing = Settings::load((kDir / "nope.json").u8string());
    CHECK(missing.uiScalePercent == Settings::kAutoScale && missing.language == "zh");

    fs::create_directories(kDir);
    std::ofstream(kDir / "broken.json") << "{ not json";
    const Settings broken = Settings::load((kDir / "broken.json").u8string());
    CHECK(broken.uiScalePercent == Settings::kAutoScale && broken.language == "zh");

    std::ofstream(kDir / "odd.json") << R"({ "uiScale": 900, "language": "fr" })";
    const Settings odd = Settings::load((kDir / "odd.json").u8string());
    CHECK(odd.uiScalePercent == 200);   // 夾在 100%~200%
    CHECK(odd.language == "zh");        // 不認得的語言：中文
}

void testSaveAndLoad() {
    Settings s;
    s.uiScalePercent = 150;
    s.language       = "en";
    const std::string path = (kDir / "sub folder" / "settings.json").u8string();   // 資料夾不存在也會建立
    CHECK(s.save(path));
    const Settings loaded = Settings::load(path);
    CHECK(loaded.uiScalePercent == 150 && loaded.language == "en");
    fs::remove_all(kDir);
}

void testEffectiveScale() {
    Settings s;
    CHECK(s.effectiveScale(1.5f) == 1.5f);    // 自動：跟著 Windows
    CHECK(s.effectiveScale(0.5f) == 1.f);     // 不會比 100% 小
    CHECK(s.effectiveScale(1.5f, 1.35f) == 1.35f);   // 自動但螢幕放不下：用放得下的
    CHECK(s.effectiveScale(1.25f, 1.35f) == 1.25f);  // 放得下：照 Windows
    CHECK(s.effectiveScale(1.5f, 0.8f) == 1.f);      // 再小也不低於 100%
    s.uiScalePercent = 125;
    CHECK(s.effectiveScale(2.f) == 1.25f);    // 自己選的：不管 Windows
    CHECK(s.effectiveScale(2.f, 1.1f) == 1.25f);     // 自己選的也不被壓
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Settings: defaults when missing or broken", testDefaultsWhenMissingOrBroken},
        {"Settings: save and load", testSaveAndLoad},
        {"Settings: effective interface scale", testEffectiveScale},
    };
    for (const auto& [name, fn] : tests) {
        const int before = failures;
        try {
            fn();
        } catch (const std::exception& e) {
            ++failures;
            std::cerr << "  EXCEPTION " << e.what() << "\n";
        }
        std::cout << (failures == before ? "[ OK ] " : "[FAIL] ") << name << "\n";
    }
    std::cout << "\n" << checks << " checks, " << failures << " failure(s)\n";
    return failures == 0 ? 0 : 1;
}
