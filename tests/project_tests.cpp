// Project 單元測試（組員 B）。執行：ctest 或直接跑 project_tests
#include "core/Project.h"

#include <functional>
#include <iostream>
#include <stdexcept>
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

using Names = std::vector<std::string>;

// 依序列出所有 Pattern 名稱，方便檢查順序
Names names(const Project& project) {
    Names out;
    for (const Pattern& p : project) {
        out.push_back(p.getName());
    }
    return out;
}

// 建一個 Pattern 名稱依序是 given 的專案（第一個沿用預設的 Pattern 1 改名）
Project makeProject(const Names& given) {
    Project project(kSamples);
    project.getPattern(0).setName(given.front());
    for (std::size_t i = 1; i < given.size(); ++i) {
        project.addPattern(given[i]);
    }
    return project;
}

// ---------------------------------------------------------------------------
void testNewProject() {
    Project project(kSamples);
    CHECK(project.getBpm() == Project::kDefaultBpm);
    CHECK(project.getPatternCount() == 1);
    CHECK(project.getCurrentPatternIndex() == 0);
    CHECK(project.getCurrentPattern().getName() == "Pattern 1");
    CHECK(project.getSamplesDir() == kSamples);

    // 第一個 Pattern 是預設鼓組，音色都有載入
    const Pattern& first = project.getCurrentPattern();
    CHECK(first.getTrackCount() == 4);
    for (const InstrumentTrack& t : first) CHECK(t.hasSample());
}

void testBpm() {
    Project project(kSamples);
    project.setBpm(90);
    CHECK(project.getBpm() == 90);
    project.setBpm(10);
    CHECK(project.getBpm() == Project::kMinBpm);
    project.setBpm(999);
    CHECK(project.getBpm() == Project::kMaxBpm);
    project.setBpm(Project::kMinBpm);
    CHECK(project.getBpm() == 40);
    project.setBpm(Project::kMaxBpm);
    CHECK(project.getBpm() == 300);
}

void testAddPattern() {
    Project project(kSamples);
    Pattern& second = project.addPattern();
    CHECK(second.getName() == "Pattern 2");
    CHECK(second.getTrackCount() == 4);            // 新的也是預設鼓組
    CHECK(project.getCurrentPatternIndex() == 1);  // 自動選取新的
    CHECK(&project.getCurrentPattern() == &project.getPattern(1));

    project.addPattern("Verse");
    CHECK((names(project) == Names{"Pattern 1", "Pattern 2", "Verse"}));
    CHECK(project.getCurrentPatternIndex() == 2);

    // 自動取名會補上「最小沒用過」的號碼
    CHECK(project.removePattern(1));               // 刪掉 Pattern 2
    project.addPattern();
    CHECK((names(project) == Names{"Pattern 1", "Verse", "Pattern 2"}));
    project.addPattern();
    CHECK(project.getPattern(3).getName() == "Pattern 3");

    // 放入一個做好的 Pattern
    Pattern custom("Custom");
    custom.addTrack("Only track");
    Pattern& added = project.addPattern(std::move(custom));
    CHECK(added.getName() == "Custom");
    CHECK(added.getTrackCount() == 1);
    CHECK(project.getCurrentPatternIndex() == 4);
}

void testDuplicatePattern() {
    Project project = makeProject({"A", "B", "C"});
    project.getPattern(0).getTrack(0).setStepActive(3, true);
    project.getPattern(0).getTrack(1).setVolume(33.f);

    Pattern& copy = project.duplicatePattern(0);
    CHECK((names(project) == Names{"A", "A copy", "B", "C"}));   // 放在原本的正後方
    CHECK(project.getCurrentPatternIndex() == 1);
    CHECK(copy.getTrack(0).isStepActive(3));
    CHECK(copy.getTrack(1).getVolume() == 33.f);

    // 兩份互不影響
    copy.getTrack(0).setStepActive(3, false);
    CHECK(project.getPattern(0).getTrack(0).isStepActive(3));

    // 名稱重複時加號碼
    project.duplicatePattern(0);
    CHECK(project.getPattern(1).getName() == "A copy 2");
    project.duplicatePattern(4);   // 最後一個
    CHECK((names(project) == Names{"A", "A copy 2", "A copy", "B", "C", "C copy"}));
    CHECK(project.getCurrentPatternIndex() == 5);

    CHECK(throws<std::out_of_range>([&] { project.duplicatePattern(6); }));
}

void testRemovePattern() {
    // 只剩一個不能刪
    Project single(kSamples);
    CHECK(!single.removePattern(0));
    CHECK(single.getPatternCount() == 1);
    CHECK(throws<std::out_of_range>([&] { single.removePattern(1); }));

    Project project = makeProject({"A", "B", "C", "D", "E"});
    project.selectPattern(2);   // 選 C

    CHECK(project.removePattern(4));   // 刪 E（在選取的後面）→ 選取不變
    CHECK((names(project) == Names{"A", "B", "C", "D"}));
    CHECK(project.getCurrentPattern().getName() == "C");

    CHECK(project.removePattern(0));   // 刪 A（在選取的前面）→ 仍然選 C
    CHECK((names(project) == Names{"B", "C", "D"}));
    CHECK(project.getCurrentPattern().getName() == "C");

    CHECK(project.removePattern(1));   // 刪 C 自己 → 改選原位置的 D
    CHECK((names(project) == Names{"B", "D"}));
    CHECK(project.getCurrentPattern().getName() == "D");

    CHECK(project.removePattern(1));   // 刪 D（最後一個，也是選取）→ 改選 B
    CHECK((names(project) == Names{"B"}));
    CHECK(project.getCurrentPattern().getName() == "B");
    CHECK(!project.removePattern(0));
}

void testMovePattern() {
    Project project = makeProject({"A", "B", "C", "D", "E"});

    project.selectPattern(1);   // 選 B，再把 B 往後移
    project.movePattern(1, 3);
    CHECK((names(project) == Names{"A", "C", "D", "B", "E"}));
    CHECK(project.getCurrentPattern().getName() == "B");

    project.selectPattern(2);   // 選 D；把 E 移到最前面 → D 被往後擠
    project.movePattern(4, 0);
    CHECK((names(project) == Names{"E", "A", "C", "D", "B"}));
    CHECK(project.getCurrentPattern().getName() == "D");

    project.movePattern(0, 4);  // 把 E 移到最後 → D 往前補
    CHECK((names(project) == Names{"A", "C", "D", "B", "E"}));
    CHECK(project.getCurrentPattern().getName() == "D");

    project.movePattern(1, 1);  // 原地不動
    CHECK((names(project) == Names{"A", "C", "D", "B", "E"}));

    project.movePattern(3, 4);  // 跟選取無關的兩個互換
    CHECK((names(project) == Names{"A", "C", "D", "E", "B"}));
    CHECK(project.getCurrentPattern().getName() == "D");

    CHECK(throws<std::out_of_range>([&] { project.movePattern(0, 5); }));
    CHECK(throws<std::out_of_range>([&] { project.movePattern(-1, 0); }));
}

void testSelectPattern() {
    Project project = makeProject({"A", "B", "C"});
    project.selectPattern(0);
    CHECK(project.getCurrentPattern().getName() == "A");
    project.selectPattern(2);
    CHECK(project.getCurrentPattern().getName() == "C");
    CHECK(throws<std::out_of_range>([&] { project.selectPattern(3); }));
    CHECK(throws<std::out_of_range>([&] { project.selectPattern(-1); }));
    CHECK(project.getCurrentPatternIndex() == 2);   // 失敗時選取不變
    CHECK(throws<std::out_of_range>([&] { (void)project.getPattern(3); }));

    const Project& readOnly = project;
    CHECK(readOnly.getCurrentPattern().getName() == "C");
    CHECK(readOnly.getPattern(1).getName() == "B");
}

// 新增很多 Pattern 時 vector 會重新配置、搬移 Pattern，聲音必須仍然能播
void testManyPatternsStillPlay() {
    Project project(kSamples);
    project.getPattern(0).getTrack(0).setStepActive(0, true);
    for (int i = 0; i < 20; ++i) project.addPattern();
    project.duplicatePattern(0);   // 插在中間，後面的全部往後搬
    CHECK(project.getPatternCount() == 22);
    CHECK(project.getPattern(0).playStep(0) == 1);
    CHECK(project.getPattern(1).playStep(0) == 1);   // 複製品
    CHECK(project.getPattern(21).getTrack(3).hasSample());
    project.stopAll();
}

// Pattern 的 index 變動時，歌曲（Song）要跟著同步
void testSongFollowsPatternChanges() {
    using Bars = std::vector<int>;
    Project project = makeProject({"A", "B", "C"});
    CHECK(project.getSong().isEmpty());          // 新專案沒有歌曲

    Arrangement& song = project.getSong();
    for (int p : {0, 0, 1, 0, 2}) song.appendBar(p);   // A A B A C
    CHECK((song.getBars() == Bars{0, 0, 1, 0, 2}));

    project.duplicatePattern(1);                 // B copy 插在 index 2：原本的 C 變成 3
    CHECK((names(project) == Names{"A", "B", "B copy", "C"}));
    CHECK((song.getBars() == Bars{0, 0, 1, 0, 3}));

    project.movePattern(3, 0);                   // C 移到最前面：C A B (B copy)
    CHECK((names(project) == Names{"C", "A", "B", "B copy"}));
    CHECK((song.getBars() == Bars{1, 1, 2, 1, 0}));   // 還是 A A B A C

    project.removePattern(1);                    // 刪掉 A：用到 A 的小節一起刪掉
    CHECK((names(project) == Names{"C", "B", "B copy"}));
    CHECK((song.getBars() == Bars{1, 0}));            // 剩下 B C

    project.addPattern("D");                     // 加在最後，不影響歌曲
    CHECK((song.getBars() == Bars{1, 0}));

    // 每一小節對到的 Pattern 名稱都要正確
    CHECK(project.getPattern(song.getPatternAt(0)).getName() == "B");
    CHECK(project.getPattern(song.getPatternAt(1)).getName() == "C");
}

void testSwingSetting() {
    Project project(kSamples);
    CHECK(project.getSwing() == 50);
    project.setSwing(66);
    CHECK(project.getSwing() == 66);
    project.setSwing(10);
    CHECK(project.getSwing() == Project::kMinSwing);
    project.setSwing(100);
    CHECK(project.getSwing() == Project::kMaxSwing);
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Project new", testNewProject},
        {"Project bpm", testBpm},
        {"Project addPattern", testAddPattern},
        {"Project duplicatePattern", testDuplicatePattern},
        {"Project removePattern", testRemovePattern},
        {"Project movePattern", testMovePattern},
        {"Project selectPattern", testSelectPattern},
        {"Project many patterns still play", testManyPatternsStillPlay},
        {"Project song follows pattern changes", testSongFollowsPatternChanges},
        {"Project swing setting", testSwingSetting},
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
