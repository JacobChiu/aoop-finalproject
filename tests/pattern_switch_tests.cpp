// 「全部播放」的獨立播放開關測試（組員 A）。執行：ctest 或直接跑 pattern_switch_tests
#include "core/Pattern.h"
#include "core/Project.h"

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

const std::string kSamples = std::string(DRUM_ASSETS_DIR) + "/samples";

// 有 count 個 Pattern 的專案（Pattern 1 ~ Pattern count）
Project makeProject(int count) {
    Project project(kSamples);
    while (project.getPatternCount() < count) {
        project.addPattern();
    }
    return project;
}

// ---------------------------------------------------------------------------
void testDefaultAndToggle() {
    Pattern p("P");
    CHECK(p.isEnabled());          // 預設打開：原本的 Play all 行為不變
    p.setEnabled(false);
    CHECK(!p.isEnabled());
    p.setEnabled(true);
    CHECK(p.isEnabled());
}

void testCopiesKeepSwitch() {
    Pattern p("P");
    p.setEnabled(false);
    CHECK(!p.duplicate("Copy").isEnabled());

    Project project = makeProject(2);
    project.getPattern(1).setEnabled(false);
    project.duplicatePattern(1);               // 複製插在 index 2
    CHECK(!project.getPattern(2).isEnabled());
    CHECK(project.getPattern(0).isEnabled());

    project.movePattern(2, 0);                 // 移動時開關跟著 Pattern 走
    CHECK(!project.getPattern(0).isEnabled());
    CHECK(project.getPattern(1).isEnabled());
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Switch defaults to on", testDefaultAndToggle},
        {"Copy and move keep the switch", testCopiesKeepSwitch},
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
