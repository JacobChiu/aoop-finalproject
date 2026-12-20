// 「全部播放」的獨立播放開關測試（組員 A）。執行：ctest 或直接跑 pattern_switch_tests
#include "core/Pattern.h"
#include "core/Project.h"
#include "export/Exporter.h"
#include "export/JsonExporter.h"

#include <functional>
#include <iostream>
#include <sstream>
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

template <typename E, typename F>
bool throws(F&& f) {
    try {
        f();
    } catch (const E&) {
        return true;
    } catch (...) {
    }
    return false;
}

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

// ---- 存檔 / 讀檔 ------------------------------------------------------------
std::string save(const Project& project) {
    std::ostringstream out;
    JsonExporter().write(project, out);
    return out.str();
}

Project load(const std::string& text) {
    std::istringstream in(text);
    return JsonExporter().read(in, kSamples);
}

void testSaveLoad() {
    Project project = makeProject(3);
    project.getPattern(1).setEnabled(false);
    const Project back = load(save(project));
    CHECK(back.getPatternCount() == 3);
    CHECK(back.getPattern(0).isEnabled());
    CHECK(!back.getPattern(1).isEnabled());
    CHECK(back.getPattern(2).isEnabled());
}

void testFileStaysTheSameWhenAllOn() {
    // 全部打開時存檔裡不會出現 "enabled"，跟加這個功能以前的檔案一模一樣
    Project allOn = makeProject(2);
    CHECK(save(allOn).find("\"enabled\"") == std::string::npos);
    allOn.getPattern(0).setEnabled(false);
    CHECK(save(allOn).find("\"enabled\": false") != std::string::npos);
}

void testOldAndDamagedFiles() {
    // 舊檔案沒有 "enabled" → 打開
    const std::string old = R"({"app":"16-step-drum-machine","version":1,"bpm":120,
        "patterns":[{"name":"A","tracks":[]},{"name":"B","tracks":[]}]})";
    const Project p = load(old);
    CHECK(p.getPattern(0).isEnabled() && p.getPattern(1).isEnabled());

    // "enabled" 不是 true / false → 存檔損壞
    const std::string bad = R"({"app":"16-step-drum-machine","version":1,"bpm":120,
        "patterns":[{"name":"A","enabled":"no","tracks":[]}]})";
    CHECK(throws<ProjectFileError>([&] { (void)load(bad); }));
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Switch defaults to on", testDefaultAndToggle},
        {"Copy and move keep the switch", testCopiesKeepSwitch},
        {"Save and load the switch", testSaveLoad},
        {"Files without switched-off patterns do not change", testFileStaysTheSameWhenAllOn},
        {"Old and damaged files", testOldAndDamagedFiles},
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
