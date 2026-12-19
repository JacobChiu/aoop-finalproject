// Euclidean 節奏產生器單元測試（組員 B）。執行：ctest 或直接跑 euclid_tests
//
// 測試不會真的等時間經過：直接把「經過的秒數」餵給 update()，
// 所以整個測試一瞬間就跑完，而且每次結果都一樣。
// 時間都用 0.125、0.0625 這種二進位剛好表示得出來的數字，避免小數誤差。
#include "core/Euclidean.h"

#include <algorithm>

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

std::string text(const std::array<bool, euclid::kSteps>& p) {
    std::string s;
    for (bool on : p) s += on ? 'x' : '.';
    return s;
}

void testKnownRhythms() {
    CHECK(text(euclid::generate(4)) == "x...x...x...x...");    // 四拍大鼓
    CHECK(text(euclid::generate(0)) == "................");
    CHECK(text(euclid::generate(16)) == "xxxxxxxxxxxxxxxx");
    CHECK(text(euclid::generate(8)) == "x.x.x.x.x.x.x.x.");
    CHECK(text(euclid::generate(2)) == "x.......x.......");
    CHECK(text(euclid::generate(-3)) == "................");   // 超出範圍夾住
    CHECK(text(euclid::generate(99)) == "xxxxxxxxxxxxxxxx");
}

// 每一種打擊數：剛好打 k 下，而且「最平均」——相鄰兩下的間隔最多只差 1 格
void testMaximallyEven() {
    for (int k = 1; k <= 16; ++k) {
        const auto p = euclid::generate(k);
        std::vector<int> onsets;
        for (int i = 0; i < 16; ++i) if (p[i]) onsets.push_back(i);
        CHECK(static_cast<int>(onsets.size()) == k);
        CHECK(p[0]);                                           // 沒轉的時候從第 1 格開始
        int shortest = 99, longest = 0;
        for (int i = 0; i < k; ++i) {
            const int gap = (onsets[(i + 1) % k] - onsets[i] + 16) % 16;
            shortest = std::min(shortest, gap == 0 ? 16 : gap);
            longest  = std::max(longest, gap == 0 ? 16 : gap);
        }
        CHECK(longest - shortest <= 1);
    }
}

void testRotation() {
    CHECK(text(euclid::generate(4, 1)) == ".x...x...x...x..");
    CHECK(text(euclid::generate(4, 16)) == text(euclid::generate(4, 0)));
    CHECK(text(euclid::generate(4, -1)) == "...x...x...x...x");
}

void testApplyToTrack() {
    InstrumentTrack track("Kick");
    track.setStepActive(1, true);
    track.getStep(0).setVelocity(80);
    euclid::apply(track, 4);
    CHECK(track.getActiveStepCount() == 4);
    CHECK(track.isStepActive(0) && track.isStepActive(4) && !track.isStepActive(1));
    CHECK(track.getStep(0).getVelocity() == 80);                // 保留原本的力度
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Euclid known rhythms", testKnownRhythms},
        {"Euclid maximally even", testMaximallyEven},
        {"Euclid rotation", testRotation},
        {"Euclid apply to a track", testApplyToTrack},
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
