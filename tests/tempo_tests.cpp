// Metronome（節拍器）與 TapTempo 單元測試（組員 B）。執行：ctest 或直接跑 tempo_tests
//
// 測試不會真的等時間經過：直接把「經過的秒數」餵給 update()，
// 所以整個測試一瞬間就跑完，而且每次結果都一樣。
// 時間都用 0.125、0.0625 這種二進位剛好表示得出來的數字，避免小數誤差。
#include "core/PlaybackEngine.h"
#include "core/TapTempo.h"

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
constexpr double  kStep120 = 0.125;

void testMetronomeBeats() {
    Metronome m;
    CHECK(m.load(kSamples));
    CHECK(!m.load("/no/such/folder"));
    for (int s = 0; s < 16; ++s) m.onStep(s);
    CHECK(m.getClickCount() == 0);              // 預設關閉
    m.setEnabled(true);
    for (int s = 0; s < 16; ++s) m.onStep(s);
    CHECK(m.getClickCount() == 4);              // 每一拍一聲：第 1、5、9、13 格
    CHECK(!m.wasLastAccent());                  // 最後一聲是第 13 格
    m.onStep(0);
    CHECK(m.wasLastAccent());                   // 小節第一拍是重音
}

void testMetronomeWithEngine() {
    Project project(kSamples);
    PlaybackEngine engine(project);
    engine.getMetronome().load(kSamples);
    engine.getMetronome().setEnabled(true);
    engine.play();                              // 第 1 格：重音
    CHECK(engine.getMetronome().getClickCount() == 1);
    CHECK(engine.getMetronome().wasLastAccent());
    for (int i = 0; i < 15; ++i) engine.update(kStep120);
    CHECK(engine.getMetronome().getClickCount() == 4);
    engine.update(kStep120);                    // 下一小節第一拍
    CHECK(engine.getMetronome().getClickCount() == 5);
    CHECK(engine.getMetronome().wasLastAccent());
    engine.getMetronome().setEnabled(false);
    engine.update(16 * kStep120);
    CHECK(engine.getMetronome().getClickCount() == 5);
    engine.stop();
}

void testTapTempo() {
    TapTempo t;
    CHECK(t.tap(10.0) == 0);                    // 第一下：還算不出來
    CHECK(t.tap(10.5) == 120);                  // 間隔 0.5 秒 = 120 BPM
    CHECK(t.tap(11.0) == 120);
    CHECK(t.tap(11.7) == 106);                  // 平均 (11.7 - 10) / 3 = 0.567 秒 → 105.9
    // 只看最近 5 下
    TapTempo many;
    double now = 0.0;
    for (int i = 0; i < 10; ++i) many.tap(now += 1.0);   // 60 BPM
    for (int i = 0; i < 4; ++i) now += 0.25, many.tap(now);   // 改成 240 BPM
    CHECK(many.getTapCount() == TapTempo::kMaxTaps);
    CHECK(many.tap(now += 0.25) == 240);
    // 停超過 2 秒：重新開始
    CHECK(many.tap(now += 3.0) == 0);
    CHECK(many.getTapCount() == 1);
    // 超出範圍會被夾住
    TapTempo slow;
    slow.tap(0.0);
    CHECK(slow.tap(1.99) == Project::kMinBpm);  // 30 BPM → 40
    TapTempo fast;
    fast.tap(0.0);
    CHECK(fast.tap(0.1) == Project::kMaxBpm);   // 600 BPM → 300
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Metronome clicks on beats", testMetronomeBeats},
        {"Metronome driven by the engine", testMetronomeWithEngine},
        {"TapTempo", testTapTempo},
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
