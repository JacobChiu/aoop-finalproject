// Lang（中文 / English 介面）單元測試（組員 B）。執行：ctest 或直接跑 lang_tests
//
// 測試不會真的等時間經過：直接把「經過的秒數」餵給 update()，
// 所以整個測試一瞬間就跑完，而且每次結果都一樣。
// 時間都用 0.125、0.0625 這種二進位剛好表示得出來的數字，避免小數誤差。
#include "core/Lang.h"

#include <cstring>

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

void testDefaultIsChinese() {
    CHECK(lang::getLanguage() == lang::Language::Chinese);
    CHECK(std::strcmp(tr("Play"), "播放") == 0);
    CHECK(std::strcmp(tr("Save changes?"), "要儲存變更嗎？") == 0);
}

void testEnglish() {
    lang::setLanguage(lang::Language::English);
    CHECK(std::strcmp(tr("Play"), "Play") == 0);   // 英文模式：原文
    lang::setLanguage(lang::Language::Chinese);
    CHECK(std::strcmp(tr("Play"), "播放") == 0);
}

void testMissingFallsBackToEnglish() {
    const char* text = "Some text nobody translated";
    CHECK(!lang::hasTranslation(text));
    CHECK(tr(text) == text);                       // 查不到：直接顯示英文，不會壞掉
    CHECK(tr(nullptr) == nullptr);
}

void testFormatStringsKeepPlaceholders() {
    // 翻譯必須保留一樣的 %d / %s，不然 ImGui::Text(tr(...), n) 會讀錯參數
    const char* keys[] = {"Bar %d/%d  %s  %2d/16", "%d tracks, %d steps on", "Delete \"%s\"?",
                          "Vol %.0f", "Step %d  %s  velocity %d  chance %d%%", "Bar %d: %s",
                          "This pattern now uses the %s kit.\n%d sounds replaced, %d added, %d empty tracks removed.",
                          "%d tracks with notes were kept with their old sound.", "%ds", "%s\n%d sounds", "Auto (Windows: %d%%)", "Auto (Windows: %d%%, %d%% to fit the screen)"};
    for (const char* key : keys) {
        CHECK(lang::hasTranslation(key));
        // 取出所有 %d / %s / %.0f / %%（依序），比較原文和翻譯是否一樣
        auto specs = [](const char* s) {
            std::string out;
            for (const char* p = s; *p != '\0'; ++p) {
                if (*p != '%') continue;
                if (p[1] == '%') {   // "%%" = 一個百分比符號
                    out += "%%";
                    ++p;
                    continue;
                }
                out += *p;
                while (p[1] != '\0' && !(p[1] >= 'a' && p[1] <= 'z')) out += *++p;
                if (p[1] != '\0') out += *++p;
            }
            return out;
        };
        CHECK(specs(key) == specs(tr(key)));
    }
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Lang default is Chinese", testDefaultIsChinese},
        {"Lang English", testEnglish},
        {"Lang missing text falls back to English", testMissingFallsBackToEnglish},
        {"Lang format strings keep placeholders", testFormatStringsKeepPlaceholders},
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
