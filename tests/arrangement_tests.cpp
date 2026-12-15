// 歌曲排序 (Arrangement) 單元測試（組員 A）。執行：ctest 或直接跑 arrangement_tests
#include "core/Arrangement.h"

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

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Editing bars", testEditing},
        {"Limits and errors", testLimitsAndErrors},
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
