// 歌曲排序 (Arrangement) 單元測試（組員 A）。執行：ctest 或直接跑 arrangement_tests
#include "core/Arrangement.h"
#include "core/Project.h"

#include <functional>
#include <iostream>
#include <random>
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

bool barsAre(const Arrangement& a, const std::vector<int>& expected) { return a.getBars() == expected; }

// ---------------------------------------------------------------------------
void testEditing() {
    Arrangement a;
    CHECK(a.isEmpty());
    CHECK(a.appendBar(0));
    CHECK(a.appendBar(0));
    CHECK(a.appendBar(1));
    CHECK(barsAre(a, {0, 0, 1}));          // A A B
    CHECK(a.getPatternAt(2) == 1);

    CHECK(a.insertBar(0, 2));              // 插在最前面
    CHECK(a.insertBar(4, 3));              // 插在最後面 (= append)
    CHECK(barsAre(a, {2, 0, 0, 1, 3}));

    a.setBar(1, 5);
    CHECK(barsAre(a, {2, 5, 0, 1, 3}));

    CHECK(a.removeBar(0));
    CHECK(!a.removeBar(9));
    CHECK(barsAre(a, {5, 0, 1, 3}));

    a.moveBar(0, 3);                       // 第一格搬到最後
    CHECK(barsAre(a, {0, 1, 3, 5}));
    a.moveBar(3, 1);                       // 最後一格搬到第二格
    CHECK(barsAre(a, {0, 5, 1, 3}));
    a.moveBar(2, 2);
    CHECK(barsAre(a, {0, 5, 1, 3}));

    a.clear();
    CHECK(a.isEmpty() && a.getBarCount() == 0);
}

void testLimitsAndErrors() {
    Arrangement a;
    for (int i = 0; i < Arrangement::kMaxBars; ++i) {
        CHECK(a.appendBar(i % 3));
    }
    CHECK(a.isFull());
    CHECK(!a.appendBar(0));
    CHECK(!a.insertBar(0, 0));
    CHECK(a.getBarCount() == Arrangement::kMaxBars);

    Arrangement b;
    b.appendBar(0);
    CHECK(throws<std::invalid_argument>([&] { b.appendBar(-1); }));
    CHECK(throws<std::invalid_argument>([&] { b.setBar(0, -2); }));
    CHECK(throws<std::out_of_range>([&] { (void)b.getPatternAt(1); }));
    CHECK(throws<std::out_of_range>([&] { b.setBar(-1, 0); }));
    CHECK(throws<std::out_of_range>([&] { b.insertBar(3, 0); }));
    CHECK(throws<std::out_of_range>([&] { b.moveBar(0, 1); }));
}

void testSyncHooks() {
    Arrangement a;
    for (int p : {0, 1, 2, 1, 3}) a.appendBar(p);   // A B C B D

    a.onPatternRemoved(1);                           // 刪掉 B：用到 B 的小節一起刪，後面編號 -1
    CHECK(barsAre(a, {0, 1, 2}));                    // A C D

    a.onPatternInserted(1);                          // 在 1 插入（例如複製 A）
    CHECK(barsAre(a, {0, 2, 3}));

    a.onPatternMoved(0, 3);                          // 0 搬到 3：1~3 往前補
    CHECK(barsAre(a, {3, 1, 2}));
    a.onPatternMoved(3, 0);                          // 搬回來
    CHECK(barsAre(a, {0, 2, 3}));
    a.onPatternMoved(2, 2);
    CHECK(barsAre(a, {0, 2, 3}));
}

// 對真正的 Project 做幾百次隨機操作，每次呼叫對應的同步函式，
// 檢查歌曲裡每一小節「指到的 Pattern 名稱」都沒有跑掉。
void testAgainstRealProject() {
    std::mt19937 rng(20261215);
    Project      project(kSamples);
    for (int i = 0; i < 4; ++i) project.addPattern();   // Pattern 1 ~ 5

    Arrangement              song;
    std::vector<std::string> expected;                  // 每一小節應該是哪個名字
    auto addBar = [&](int index) {
        if (song.appendBar(index)) expected.push_back(project.getPattern(index).getName());
    };
    for (int i = 0; i < 12; ++i) addBar(static_cast<int>(rng() % project.getPatternCount()));

    for (int step = 0; step < 600; ++step) {
        const int count = project.getPatternCount();
        const int a     = static_cast<int>(rng() % count);
        const int b     = static_cast<int>(rng() % count);
        switch (rng() % 5) {
            case 0:   // 刪除
                if (count > 1) {
                    const std::string gone = project.getPattern(a).getName();
                    CHECK(project.removePattern(a));
                    song.onPatternRemoved(a);
                    std::vector<std::string> kept;
                    for (const std::string& n : expected) if (n != gone) kept.push_back(n);
                    expected = kept;
                }
                break;
            case 1:   // 移動
                project.movePattern(a, b);
                song.onPatternMoved(a, b);
                break;
            case 2:   // 複製（插在 a 的後面）
                if (count < 12) {
                    project.duplicatePattern(a);
                    song.onPatternInserted(a + 1);
                }
                break;
            case 3:   // 新增（加在最後，不影響編號）
                if (count < 12) project.addPattern();
                break;
            default:  // 編曲本身加一小節
                if (expected.size() < 40) addBar(a);
                break;
        }
        // 檢查：小節數一樣，每一小節的名字都對得上
        bool same = song.getBarCount() == static_cast<int>(expected.size());
        for (int i = 0; same && i < song.getBarCount(); ++i) {
            const int index = song.getPatternAt(i);
            same = index >= 0 && index < project.getPatternCount() && project.getPattern(index).getName() == expected[i];
        }
        CHECK(same);
        if (!same) {
            std::cerr << "  mismatch after random step " << step << "\n";
            break;
        }
    }
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Editing bars", testEditing},
        {"Limits and errors", testLimitsAndErrors},
        {"Sync hooks", testSyncHooks},
        {"600 random steps against a real Project", testAgainstRealProject},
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
