// PlaybackEngine 單元測試（組員 B）。執行：ctest 或直接跑 playback_tests
//
// 測試不會真的等時間經過：直接把「經過的秒數」餵給 update()，
// 所以整個測試一瞬間就跑完，而且每次結果都一樣。
// 時間都用 0.125、0.0625 這種二進位剛好表示得出來的數字，避免小數誤差。
#include "core/PlaybackEngine.h"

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
constexpr double  kStep120 = 0.125;   // 120 BPM 一格的秒數

// 讓第 patternIndex 個 Pattern 在 step 這格有 soundingTracks 條音軌發聲（前幾條音軌打開）
void setHits(Project& project, int patternIndex, int step, int soundingTracks) {
    Pattern& p = project.getPattern(patternIndex);
    for (int t = 0; t < soundingTracks; ++t) {
        p.getTrack(t).setStepActive(step, true);
    }
}

// ---------------------------------------------------------------------------
void testStepDuration() {
    CHECK(PlaybackEngine::stepDurationSeconds(120) == 0.125);
    CHECK(PlaybackEngine::stepDurationSeconds(60) == 0.25);
    CHECK(PlaybackEngine::stepDurationSeconds(240) == 0.0625);
    CHECK(PlaybackEngine::stepDurationSeconds(0) > 0.0);   // 不會除以 0
}

void testIdle() {
    Project        project(kSamples);
    PlaybackEngine engine(project);
    CHECK(!engine.isPlaying());
    CHECK(engine.getMode() == PlaybackEngine::Mode::LoopPattern);
    CHECK(engine.getCurrentStep() == 0);
    CHECK(engine.update(10.0) == 0);   // 沒在播放時，時間怎麼走都不動
    CHECK(engine.getCurrentStep() == 0);
}

void testPlayTriggersFirstStep() {
    Project project(kSamples);
    setHits(project, 0, 0, 2);   // 第 0 格：Kick + Snare
    PlaybackEngine engine(project);

    engine.play();
    CHECK(engine.isPlaying());
    CHECK(engine.getCurrentStep() == 0);
    CHECK(engine.getLastSoundedTrackCount() == 2);   // 一按播放就聽到第 0 格

    engine.play();   // 播放中再按一次不會從頭來
    CHECK(engine.getCurrentStep() == 0);
    engine.stop();
}

void testTiming() {
    Project project(kSamples);   // 預設 120 BPM → 一格 0.125 秒
    setHits(project, 0, 1, 1);
    setHits(project, 0, 4, 3);
    PlaybackEngine engine(project);
    engine.play();

    CHECK(engine.update(0.0625) == 0);   // 半格：還沒到
    CHECK(engine.getCurrentStep() == 0);
    CHECK(engine.update(0.0625) == 1);   // 累積滿一格
    CHECK(engine.getCurrentStep() == 1);
    CHECK(engine.getLastSoundedTrackCount() == 1);

    CHECK(engine.update(kStep120) == 1);
    CHECK(engine.getCurrentStep() == 2);
    CHECK(engine.getLastSoundedTrackCount() == 0);   // 第 2 格是空的

    engine.update(kStep120);
    engine.update(kStep120);
    CHECK(engine.getCurrentStep() == 4);
    CHECK(engine.getLastSoundedTrackCount() == 3);

    // 走完 16 格回到 0
    for (int i = 0; i < 12; ++i) engine.update(kStep120);
    CHECK(engine.getCurrentStep() == 0);

    // 剩下的零頭會留給下一格：0.1875 = 1.5 格 → 走 1 格，再 0.0625 又滿一格
    CHECK(engine.update(0.1875) == 1);
    CHECK(engine.getCurrentStep() == 1);
    CHECK(engine.update(0.0625) == 1);
    CHECK(engine.getCurrentStep() == 2);
    engine.stop();
}

void testBigJump() {
    Project project(kSamples);
    setHits(project, 0, 7, 1);
    setHits(project, 0, 8, 4);
    PlaybackEngine engine(project);
    engine.play();

    // 程式卡住 1 秒（= 8 格）：直接跳到第 8 格，只播第 8 格
    CHECK(engine.update(1.0) == 8);
    CHECK(engine.getCurrentStep() == 8);
    CHECK(engine.getLastSoundedTrackCount() == 4);

    // 卡住超過一小節也會正確繞回來：3 秒 = 24 格 → 8 + 24 = 32 → 第 0 格
    CHECK(engine.update(3.0) == 24);
    CHECK(engine.getCurrentStep() == 0);
    engine.stop();
}

void testBpmChange() {
    Project        project(kSamples);
    PlaybackEngine engine(project);
    engine.play();

    project.setBpm(60);   // 一格變成 0.25 秒
    CHECK(engine.update(kStep120) == 0);
    CHECK(engine.update(kStep120) == 1);

    project.setBpm(240);  // 一格變成 0.0625 秒，播放中立刻生效
    CHECK(engine.update(kStep120) == 2);
    CHECK(engine.getCurrentStep() == 3);
    engine.stop();
}

void testStopAndToggle() {
    Project        project(kSamples);
    PlaybackEngine engine(project);
    engine.play();
    engine.update(0.5);   // 走到第 4 格
    CHECK(engine.getCurrentStep() == 4);

    engine.stop();
    CHECK(!engine.isPlaying());
    CHECK(engine.getCurrentStep() == 0);   // 停止後歸零
    CHECK(engine.update(1.0) == 0);

    engine.togglePlay();
    CHECK(engine.isPlaying());
    CHECK(engine.getCurrentStep() == 0);   // 從頭開始
    engine.update(0.25);
    engine.togglePlay();
    CHECK(!engine.isPlaying());
    CHECK(engine.getCurrentStep() == 0);
}

void testLoopFollowsSelection() {
    Project project(kSamples);
    project.addPattern();             // Pattern 2（並被選取）
    setHits(project, 0, 2, 1);        // Pattern 1 第 2 格：1 條
    setHits(project, 1, 2, 3);        // Pattern 2 第 2 格：3 條
    project.selectPattern(0);

    PlaybackEngine engine(project);   // 預設 LoopPattern
    engine.play();
    CHECK(engine.getPlayingPatternIndex() == 0);
    engine.update(kStep120);          // 第 1 格

    project.selectPattern(1);         // 播放中切換選取
    engine.update(kStep120);          // 第 2 格 → 改播 Pattern 2，格數接著走不重來
    CHECK(engine.getCurrentStep() == 2);
    CHECK(engine.getPlayingPatternIndex() == 1);
    CHECK(engine.getLastSoundedTrackCount() == 3);

    // 循環模式走完 16 格還是同一個 Pattern
    for (int i = 0; i < 16; ++i) engine.update(kStep120);
    CHECK(engine.getCurrentStep() == 2);
    CHECK(engine.getPlayingPatternIndex() == 1);
    engine.stop();
}

void testPlayAll() {
    Project project(kSamples);
    project.addPattern();
    project.addPattern();
    // 每個 Pattern 在第 0 格發聲的音軌數不同：1、2、3 條，用來分辨現在播到哪一個
    setHits(project, 0, 0, 1);
    setHits(project, 1, 0, 2);
    setHits(project, 2, 0, 3);
    project.selectPattern(2);   // 選取第 3 個，但「播放全部」一律從第 1 個開始

    PlaybackEngine engine(project);
    engine.setMode(PlaybackEngine::Mode::PlayAll);
    engine.play();
    CHECK(engine.getPlayingPatternIndex() == 0);
    CHECK(engine.getLastSoundedTrackCount() == 1);

    const double bar = 16 * kStep120;   // 一小節 = 2 秒
    engine.update(bar);
    CHECK(engine.getCurrentStep() == 0);
    CHECK(engine.getPlayingPatternIndex() == 1);
    CHECK(engine.getLastSoundedTrackCount() == 2);

    engine.update(bar);
    CHECK(engine.getPlayingPatternIndex() == 2);
    CHECK(engine.getLastSoundedTrackCount() == 3);

    engine.update(bar);                 // 播完最後一個 → 回到第一個
    CHECK(engine.getPlayingPatternIndex() == 0);
    CHECK(engine.getLastSoundedTrackCount() == 1);

    // 一個一個格子走，確認是在第 15 格之後才換 Pattern
    for (int i = 0; i < 15; ++i) engine.update(kStep120);
    CHECK(engine.getCurrentStep() == 15);
    CHECK(engine.getPlayingPatternIndex() == 0);
    engine.update(kStep120);
    CHECK(engine.getCurrentStep() == 0);
    CHECK(engine.getPlayingPatternIndex() == 1);

    // 照 Project 的順序播：把第 3 個移到最前面
    engine.stop();
    project.movePattern(2, 0);
    engine.play();
    CHECK(engine.getLastSoundedTrackCount() == 3);
    engine.stop();
}

void testPlayAllWhenPatternRemoved() {
    Project project(kSamples);
    project.addPattern();
    project.addPattern();
    PlaybackEngine engine(project);
    engine.setMode(PlaybackEngine::Mode::PlayAll);
    engine.play();
    engine.update(2 * 16 * kStep120);   // 播到第 3 個
    CHECK(engine.getPlayingPatternIndex() == 2);

    // 播放中把正在播的（最後一個）刪掉，下一格不能出錯
    CHECK(project.removePattern(2));
    // 還沒走到下一格時，GUI 拿到的 index 也必須有效（拿去 getPattern 不能丟例外）
    CHECK(engine.getPlayingPatternIndex() < project.getPatternCount());
    CHECK(project.getPattern(engine.getPlayingPatternIndex()).getTrackCount() == 4);
    engine.update(kStep120);
    CHECK(engine.getPlayingPatternIndex() == 0);
    CHECK(engine.getCurrentStep() == 1);

    // 刪到只剩一個也照樣循環
    CHECK(project.removePattern(1));
    engine.update(16 * kStep120);
    CHECK(engine.getPlayingPatternIndex() == 0);
    CHECK(engine.getCurrentStep() == 1);
    engine.stop();
}

void testSwitchModeWhilePlaying() {
    Project project(kSamples);
    project.addPattern();
    project.selectPattern(1);
    PlaybackEngine engine(project);
    engine.play();                       // LoopPattern，播 Pattern 2
    CHECK(engine.getPlayingPatternIndex() == 1);

    engine.setMode(PlaybackEngine::Mode::PlayAll);   // 從 Pattern 2 接著往下播
    engine.update(16 * kStep120);
    CHECK(engine.getPlayingPatternIndex() == 0);    // 2 之後繞回 1

    project.selectPattern(1);
    engine.setMode(PlaybackEngine::Mode::LoopPattern);
    engine.update(kStep120);
    CHECK(engine.getPlayingPatternIndex() == 1);    // 回到循環選取的那個
    engine.stop();
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"PlaybackEngine step duration", testStepDuration},
        {"PlaybackEngine idle", testIdle},
        {"PlaybackEngine play triggers first step", testPlayTriggersFirstStep},
        {"PlaybackEngine timing", testTiming},
        {"PlaybackEngine big time jump", testBigJump},
        {"PlaybackEngine bpm change", testBpmChange},
        {"PlaybackEngine stop / toggle", testStopAndToggle},
        {"PlaybackEngine loop follows selection", testLoopFollowsSelection},
        {"PlaybackEngine play all", testPlayAll},
        {"PlaybackEngine play all + pattern removed", testPlayAllWhenPatternRemoved},
        {"PlaybackEngine switch mode while playing", testSwitchModeWhilePlaying},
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
