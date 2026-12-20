// 「全部播放」的獨立播放開關測試（組員 A）。執行：ctest 或直接跑 pattern_switch_tests
#include "core/Pattern.h"
#include "core/Project.h"
#include "core/PlaybackEngine.h"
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

// ---- 播放引擎：Play all ------------------------------------------------------
// 播 bars 個小節，記下每個小節播的是第幾個 Pattern（1 起算）
std::string playBars(Project& project, PlaybackEngine& engine, int bars) {
    std::string seq;
    const double step = PlaybackEngine::stepDurationSeconds(project.getBpm()) + 1e-9;
    for (int bar = 0; bar < bars; ++bar) {
        seq += std::to_string(engine.getPlayingPatternIndex() + 1);
        for (int s = 0; s < Pattern::kStepCount; ++s) {
            engine.update(step);
        }
    }
    return seq;
}

void testPlayAllSkipsSwitchedOff() {
    Project project = makeProject(4);
    project.getPattern(1).setEnabled(false);   // Pattern 2 關掉
    PlaybackEngine engine(project);
    engine.setMode(PlaybackEngine::Mode::PlayAll);
    engine.play();
    CHECK(playBars(project, engine, 7) == "1341341");
    engine.stop();
}

void testStartsAtFirstSwitchedOn() {
    Project project = makeProject(3);
    project.getPattern(0).setEnabled(false);
    PlaybackEngine engine(project);
    engine.setMode(PlaybackEngine::Mode::PlayAll);
    engine.play();
    CHECK(playBars(project, engine, 4) == "2323");
}

void testOnlyOneOrNoneSwitchedOn() {
    Project project = makeProject(3);
    project.getPattern(0).setEnabled(false);
    project.getPattern(2).setEnabled(false);
    PlaybackEngine engine(project);
    engine.setMode(PlaybackEngine::Mode::PlayAll);
    engine.play();
    CHECK(playBars(project, engine, 3) == "222");   // 只剩一個：一直播它
    engine.stop();

    project.getPattern(1).setEnabled(false);         // 全部關掉 → 退回播目前選取的，不會卡住
    project.selectPattern(2);
    engine.play();
    CHECK(playBars(project, engine, 3) == "333");
}

void testSwitchingOffWhilePlaying() {
    Project project = makeProject(3);
    PlaybackEngine engine(project);
    engine.setMode(PlaybackEngine::Mode::PlayAll);
    engine.play();
    CHECK(playBars(project, engine, 1) == "1");     // 播完第 1 小節，現在在 Pattern 2
    CHECK(engine.getPlayingPatternIndex() == 1);
    project.getPattern(1).setEnabled(false);         // 把正在播的關掉：這一小節播完才跳過
    CHECK(engine.getPlayingPatternIndex() == 1);
    CHECK(playBars(project, engine, 4) == "2313");
}

void testOtherModesIgnoreSwitch() {
    Project project = makeProject(2);
    project.getPattern(0).setEnabled(false);
    project.selectPattern(0);
    PlaybackEngine engine(project);
    engine.setMode(PlaybackEngine::Mode::LoopPattern);   // 循環目前的 Pattern：關掉的也照播
    engine.play();
    CHECK(playBars(project, engine, 2) == "11");
    engine.stop();

    project.getSong().appendBar(0);                       // Song 模式照歌曲播
    project.getSong().appendBar(1);
    engine.setMode(PlaybackEngine::Mode::Song);
    engine.play();
    CHECK(playBars(project, engine, 4) == "1212");
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Switch defaults to on", testDefaultAndToggle},
        {"Copy and move keep the switch", testCopiesKeepSwitch},
        {"Save and load the switch", testSaveLoad},
        {"Files without switched-off patterns do not change", testFileStaysTheSameWhenAllOn},
        {"Old and damaged files", testOldAndDamagedFiles},
        {"Play all skips switched-off patterns", testPlayAllSkipsSwitchedOff},
        {"Play all starts at the first switched-on pattern", testStartsAtFirstSwitchedOn},
        {"Only one or no pattern switched on", testOnlyOneOrNoneSwitchedOn},
        {"Switching off the playing pattern", testSwitchingOffWhilePlaying},
        {"Loop and Song modes ignore the switch", testOtherModesIgnoreSwitch},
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
