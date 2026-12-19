// DrumPads（鍵盤打擊墊 + 即時錄音）單元測試（組員 B）。執行：ctest 或直接跑 pads_tests
//
// 測試不會真的等時間經過：直接把「經過的秒數」餵給 update()，
// 所以整個測試一瞬間就跑完，而且每次結果都一樣。
// 時間都用 0.125、0.0625 這種二進位剛好表示得出來的數字，避免小數誤差。
#include "core/DrumPads.h"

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

void testKeyMapping() {
    const char keys[] = "1234QWERASDFZXCV";
    for (int pad = 0; pad < DrumPads::kPadCount; ++pad) {
        CHECK(DrumPads::padForKey(keys[pad]) == pad);
        CHECK(DrumPads::keyForPad(pad) == keys[pad]);
    }
    CHECK(DrumPads::padForKey('q') == 4);    // 小寫也可以
    CHECK(DrumPads::padForKey('a') == 8);
    CHECK(DrumPads::padForKey('5') == -1);   // 不是打擊墊的鍵
    CHECK(DrumPads::padForKey(' ') == -1);
    CHECK(DrumPads::padForKey('P') == -1);
    CHECK(DrumPads::keyForPad(16) == '?');
}

void testDrumTracksSkipMelody() {
    Project project(kSamples);
    Pattern& p = project.getPattern(0);   // Kick Snare Hi-Hat Clap
    p.addTrack("Bass").setKind(TrackKind::Melody);
    p.addTrack("Tom");
    CHECK((DrumPads::drumTracks(p) == std::vector<int>{0, 1, 2, 3, 5}));   // 旋律音軌不算
}

void testHitWhileStopped() {
    Project project(kSamples);
    PlaybackEngine engine(project);
    DrumPads pads;
    pads.setRecording(true);                  // 就算 Rec 開著，沒在播放也不錄
    const DrumPads::HitResult r = pads.hit(1, project, engine);
    CHECK(r.track == 1);
    CHECK(r.soundedNow);
    CHECK(r.recordedStep == -1);
    CHECK(project.getPattern(0).getTrack(1).getActiveStepCount() == 0);
    CHECK(pads.getFlash(1) == 1.f);

    CHECK(pads.hit(7, project, engine).track == -1);   // 只有 4 條音軌：第 8 個打擊墊沒有東西
    CHECK(pads.hit(-1, project, engine).track == -1);
    CHECK(pads.hit(16, project, engine).track == -1);
}

void testHitWhilePlayingWithoutRec() {
    Project project(kSamples);
    PlaybackEngine engine(project);
    DrumPads pads;
    engine.play();
    const DrumPads::HitResult r = pads.hit(0, project, engine);
    CHECK(r.soundedNow && r.recordedStep == -1);
    CHECK(project.getPattern(0).getTrack(0).getActiveStepCount() == 0);
    engine.stop();
}

void testRecordingQuantizes() {
    Project project(kSamples);
    PlaybackEngine engine(project);
    DrumPads pads;
    pads.setRecording(true);
    InstrumentTrack& kick = project.getPattern(0).getTrack(0);
    engine.play();

    engine.update(4 * kStep120 + 0.03);       // 第 5 格（index 4）剛過一點點
    DrumPads::HitResult r = pads.hit(0, project, engine);
    CHECK(r.recordedStep == 4);               // 靠近目前這一格
    CHECK(r.soundedNow);                      // 這一格已經過了 → 馬上發聲
    CHECK(kick.isStepActive(4));

    engine.update(0.09);                      // 第 5 格的後半（0.12 / 0.125）
    r = pads.hit(0, project, engine);
    CHECK(r.recordedStep == 5);               // 靠近下一格
    CHECK(r.soundedNow);                      // 敲下去就馬上響，不會等到下一格才出聲
    CHECK(kick.isStepActive(5));
    engine.update(0.01);                      // 走到第 6 格：剛才已經響過了，這次跳過（不會連響兩下）
    CHECK(engine.getCurrentStep() == 5);
    CHECK(engine.getLastSoundedTrackCount() == 0);
    engine.update(16 * kStep120);             // 下一小節的第 6 格：照常響
    CHECK(engine.getCurrentStep() == 5);
    CHECK(engine.getLastSoundedTrackCount() == 1);

    engine.update(10 * kStep120 + 0.1);       // 第 16 格的後半
    CHECK(engine.getCurrentStep() == 15);
    r = pads.hit(2, project, engine);
    CHECK(r.recordedStep == 0);               // 下一小節的第 1 格
    CHECK(project.getPattern(0).getTrack(2).isStepActive(0));
    engine.stop();
}

void testRecordingGrid() {
    Project project(kSamples);
    PlaybackEngine engine(project);
    DrumPads pads;
    CHECK(pads.getGridSteps() == 1);
    pads.setGridSteps(3);                     // 不是 1 / 2 / 4：不理它
    CHECK(pads.getGridSteps() == 1);
    pads.setGridSteps(4);                     // 1/4 音符：只錄在拍子上（第 1、5、9、13 格）
    CHECK(pads.getGridSteps() == 4);
    pads.setRecording(true);
    InstrumentTrack& kick = project.getPattern(0).getTrack(0);
    engine.play();

    engine.update(5 * kStep120 + 0.03);       // 第 6 格：比第 5 格晚一點 → 還是第 5 格
    DrumPads::HitResult r = pads.hit(0, project, engine);
    CHECK(r.recordedStep == 4 && r.soundedNow);
    engine.update(kStep120 + 0.06);           // 第 7 格的一半（6.5）：比較接近第 9 格（index 8）
    r = pads.hit(0, project, engine);
    CHECK(r.recordedStep == 8 && r.soundedNow);
    engine.update(kStep120);                  // 第 8 格：不是剛錄的那一格，照常
    engine.update(kStep120);                  // 第 9 格：跳過一次
    CHECK(engine.getCurrentStep() == 8);
    CHECK(engine.getLastSoundedTrackCount() == 0);
    CHECK(kick.isStepActive(4) && kick.isStepActive(8) && kick.getActiveStepCount() == 2);

    pads.setGridSteps(2);                     // 1/8 音符：只錄在偶數格（第 1、3、5…格）
    engine.update(5 * kStep120 + 0.0625 - 0.09);   // 13.5 → 對齊到 14（第 15 格）
    CHECK(engine.getCurrentStep() == 13);
    r = pads.hit(1, project, engine);
    CHECK(r.recordedStep == 14);
    engine.update(2 * kStep120 + 0.0075);     // 15.56 → 對齊到 16 = 下一小節的第 1 格
    r = pads.hit(1, project, engine);
    CHECK(r.recordedStep == 0);
    engine.stop();
}

void testSkipExpires() {
    Project project(kSamples);
    Pattern& p = project.getPattern(0);
    p.getTrack(0).setStepActive(3, true);
    p.skipNextHit(0, 3, 1);                   // 應該下一格就播到第 4 格，結果沒有
    CHECK(p.playStep(0) == 0);                // 走過一格：作廢
    CHECK(p.playStep(3) == 1);                // 之後播到第 4 格照常響
    p.skipNextHit(0, 3, 2);
    CHECK(p.playStep(2) == 0);
    CHECK(p.playStep(3) == 0);                // 在期限內播到：跳過
    CHECK(p.playStep(3) == 1);                // 只跳過一次
    p.skipNextHit(0, 3, 4);
    p.stopAll();                              // 停止播放：作廢
    CHECK(p.playStep(3) == 1);
    p.stopAll();
}

void testRecordsIntoPlayingPattern() {
    Project project(kSamples);
    project.addPattern("Other");
    project.selectPattern(0);
    for (int p : {1}) project.getSong().appendBar(p);
    PlaybackEngine engine(project);
    engine.setMode(PlaybackEngine::Mode::Song);   // 選取 Pattern 1，但歌曲播的是 Other
    DrumPads pads;
    pads.setRecording(true);
    engine.play();
    pads.hit(1, project, engine);
    CHECK(project.getPattern(1).getTrack(1).isStepActive(0));   // 錄進正在播的 Pattern
    CHECK(project.getPattern(0).getTrack(1).getActiveStepCount() == 0);
    engine.stop();
}

void testFlashFades() {
    Project project(kSamples);
    PlaybackEngine engine(project);
    DrumPads pads;
    pads.hit(3, project, engine);
    CHECK(pads.getFlash(3) == 1.f);
    pads.update(0.125);
    CHECK(pads.getFlash(3) > 0.4f && pads.getFlash(3) < 0.6f);
    pads.update(1.0);
    CHECK(pads.getFlash(3) == 0.f);
    CHECK(pads.getFlash(0) == 0.f);
    CHECK(pads.getFlash(99) == 0.f);
}

void testStepProgress() {
    Project project(kSamples);
    PlaybackEngine engine(project);
    CHECK(engine.getStepProgress() == 0.0);   // 沒在播放
    engine.play();
    engine.update(0.0625);
    CHECK(engine.getStepProgress() == 0.5);
    engine.update(0.0625);                    // 下一格開始
    CHECK(engine.getStepProgress() == 0.0);
    engine.stop();
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"DrumPads key mapping", testKeyMapping},
        {"DrumPads skip melody tracks", testDrumTracksSkipMelody},
        {"DrumPads hit while stopped", testHitWhileStopped},
        {"DrumPads hit while playing without Rec", testHitWhilePlayingWithoutRec},
        {"DrumPads recording quantizes to nearest step", testRecordingQuantizes},
        {"DrumPads recording grid 1/16, 1/8, 1/4", testRecordingGrid},
        {"Pattern pad skip expires", testSkipExpires},
        {"DrumPads records into the playing pattern", testRecordsIntoPlayingPattern},
        {"DrumPads flash fades", testFlashFades},
        {"PlaybackEngine step progress", testStepProgress},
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
