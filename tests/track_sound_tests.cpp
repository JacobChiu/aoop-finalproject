// InstrumentTrack / Step 的音色與步進選項測試（組員 A）。執行：ctest 或直接跑 track_sound_tests
//
// 組員 B 在 InstrumentTrack 和 Step 加了很多功能（Tune / Decay / Pan / Filter、release、
// choke、mute / solo、機率、連打、條件觸發）。這裡測的是他的測試還沒涵蓋的部分。
#include "core/InstrumentTrack.h"
#include "core/Pattern.h"
#include "core/Project.h"
#include "core/PlaybackEngine.h"
#include "core/Step.h"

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
const std::string kKick    = kSamples + "/kick.wav";

// ---- 移動 / 複製時設定不能遺失 ------------------------------------------------
// 每條音軌用 seed 產生一組不一樣的設定，比對時才分得出是不是自己的
void configure(InstrumentTrack& t, int seed) {
    t.setTune(seed % 12 - 6);
    t.setDecay(20 + seed % 70);
    t.setPan(seed % 2 == 0 ? -40 : 35);
    t.setFilter(seed % 2 == 0 ? -30 : 45);
    t.setRelease(0.1 + 0.1 * (seed % 10));
    t.setChokeGroup(seed % (InstrumentTrack::kChokeGroups + 1));
    t.setMuted(seed % 3 == 0);
    t.setSoloed(seed % 4 == 0);
    Step& s = t.getStep(seed % InstrumentTrack::kStepCount);
    s.setActive(true);
    s.setVelocity(60 + seed % 60);
    s.setProbability(30 + seed % 60);
    s.setRatchet(1 + seed % Step::kMaxRatchet);
    s.setCondition(1, 1 + seed % Step::kMaxConditionCycle);
}

bool sameSettings(const InstrumentTrack& a, const InstrumentTrack& b) {
    if (a.getTrackName() != b.getTrackName() || a.getTune() != b.getTune() || a.getDecay() != b.getDecay() ||
        a.getPan() != b.getPan() || a.getFilter() != b.getFilter() || a.getRelease() != b.getRelease() ||
        a.getChokeGroup() != b.getChokeGroup() || a.isMuted() != b.isMuted() || a.isSoloed() != b.isSoloed() ||
        a.getVolume() != b.getVolume()) {
        return false;
    }
    for (int i = 0; i < InstrumentTrack::kStepCount; ++i) {
        const Step& x = a.getStep(i);
        const Step& y = b.getStep(i);
        if (x.getIsActive() != y.getIsActive() || x.getVelocity() != y.getVelocity() ||
            x.getProbability() != y.getProbability() || x.getRatchet() != y.getRatchet() ||
            x.getConditionA() != y.getConditionA() || x.getConditionB() != y.getConditionB()) {
            return false;
        }
    }
    return true;
}

InstrumentTrack makeTrack(int seed) {
    InstrumentTrack t("T" + std::to_string(seed));
    configure(t, seed);
    return t;
}

void testSettingsSurviveVectorGrowth() {
    std::vector<InstrumentTrack> tracks;
    for (int i = 0; i < 24; ++i) {   // 一定會重新配置好幾次（每次都是 move）
        tracks.push_back(makeTrack(i));
    }
    bool allSame = true;
    for (int i = 0; i < 24; ++i) {
        allSame = allSame && sameSettings(tracks[i], makeTrack(i));
    }
    CHECK(allSame);
    tracks.erase(tracks.begin() + 5);   // 後面的往前搬
    CHECK(sameSettings(tracks[5], makeTrack(6)));
}

void testSettingsSurviveMoveAssignment() {
    InstrumentTrack a = makeTrack(7);
    CHECK(a.loadWavFile(kKick));
    InstrumentTrack b = makeTrack(3);
    b = std::move(a);                    // 手寫的 move-assignment：每個成員都要搬到
    CHECK(sameSettings(b, makeTrack(7)));
    CHECK(b.hasSample());
    CHECK(b.getStep(7).getIsActive());

    InstrumentTrack c(std::move(b));     // move constructor
    CHECK(sameSettings(c, makeTrack(7)));
    CHECK(c.hasSample());
}

void testSettingsSurviveMoveTrackAndCopies() {
    Pattern p("P");
    for (int i = 0; i < 4; ++i) {
        configure(p.addTrack("T" + std::to_string(i)), i);
    }
    p.moveTrack(0, 3);                   // T0 搬到最後
    CHECK(sameSettings(p.getTrack(3), makeTrack(0)));
    CHECK(sameSettings(p.getTrack(0), makeTrack(1)));

    const Pattern copy = p.duplicate("Copy");
    bool copied = true;
    for (int i = 0; i < 4; ++i) {
        copied = copied && sameSettings(copy.getTrack(i), p.getTrack(i));
    }
    CHECK(copied);

    Project project(kSamples);
    configure(project.getPattern(0).getTrack(0), 9);
    project.duplicatePattern(0);
    CHECK(sameSettings(project.getPattern(1).getTrack(0), project.getPattern(0).getTrack(0)));
}

void testRelocateSample() {
    InstrumentTrack empty("Empty");
    empty.relocateSample("somewhere/else.wav");   // 沒有音色：什麼都不做
    CHECK(empty.getWavFilePath().empty());
    CHECK(!empty.hasSample());

    InstrumentTrack t("Kick");
    CHECK(t.loadWavFile(kKick));
    const float duration = t.getSampleDuration();
    t.relocateSample("project/sounds/kick.wav");  // 存檔時收進專案資料夾：只換路徑，不重新載入
    CHECK(t.getWavFilePath() == "project/sounds/kick.wav");
    CHECK(t.hasSample());
    CHECK(t.getSampleDuration() == duration);
    t.setStepActive(0, true);
    CHECK(t.playStep(0));
    t.stop();
}

// ---- 旋律音符結束就停（只留 20 ms 淡出防爆音；release 設多長都一樣）------------
InstrumentTrack makeMelody(double release) {
    InstrumentTrack t("Lead");
    t.setKind(TrackKind::Melody);
    t.loadWavFile(kKick);
    t.setRelease(release);
    return t;
}

void testReleaseClamp() {
    InstrumentTrack t("x");
    CHECK(t.getRelease() == InstrumentTrack::kDefaultRelease);
    t.setRelease(0.0);
    CHECK(t.getRelease() == InstrumentTrack::kMinRelease);
    t.setRelease(99.0);
    CHECK(t.getRelease() == InstrumentTrack::kMaxRelease);
}

void testNoteStopsWhenItEnds() {
    InstrumentTrack t = makeMelody(0.5);
    t.addNote(0, 12, 2);                 // 第 0~1 格
    t.playStep(0);
    t.playStep(1);
    CHECK(t.getSoundingNoteCount() == 1);
    CHECK(t.getReleasingNoteCount() == 0);
    t.playStep(2);                       // 長度到了
    CHECK(t.getSoundingNoteCount() == 0);
    CHECK(t.getReleasingNoteCount() == 1);   // 20 ms 淡出中（不是「喀」一聲切掉）
    t.update(InstrumentTrack::kVoiceFadeSeconds / 2);
    CHECK(t.getReleasingNoteCount() == 1);
    t.update(InstrumentTrack::kVoiceFadeSeconds / 2 + 0.001);
    CHECK(t.getReleasingNoteCount() == 0);   // 20 ms 後就停了，不會照 release 0.5 秒拖著
}

void testLongReleaseDoesNotLengthenNotes() {
    // 管風琴、馬林巴這些樂器的 release 不一樣，但音符結束時一樣是 20 ms 就停
    for (double release : {InstrumentTrack::kMinRelease, 0.4, InstrumentTrack::kMaxRelease}) {
        InstrumentTrack t = makeMelody(release);
        t.addNote(0, 0, 1);
        t.playStep(0);
        t.playStep(1);
        CHECK(t.getReleasingNoteCount() == 1);
        t.update(InstrumentTrack::kVoiceFadeSeconds + 0.005);
        CHECK(t.getReleasingNoteCount() == 0);
        CHECK(t.getSoundingNoteCount() == 0);
    }
}

void testReleaseNotesAndStop() {
    InstrumentTrack t = makeMelody(0.4);
    t.addNote(0, 0, 8);
    t.addNote(0, 4, 8);
    t.addNote(0, 7, 8);
    t.playStep(0);
    CHECK(t.getSoundingNoteCount() == 3);
    t.releaseNotes();                    // 換 Pattern 時播放引擎會呼叫：全部放開
    CHECK(t.getSoundingNoteCount() == 0);
    CHECK(t.getReleasingNoteCount() == 3);
    t.update(InstrumentTrack::kVoiceFadeSeconds + 0.005);   // release 0.4，但 20 ms 就停
    CHECK(t.getReleasingNoteCount() == 0);

    t.stop();
    t.playStep(0);
    t.releaseNotes();
    CHECK(t.getReleasingNoteCount() == 3);
    t.stop();                            // Stop：淡出中的也馬上停
    CHECK(t.getReleasingNoteCount() == 0);
    CHECK(t.getSoundingNoteCount() == 0);
}

void testEngineReleasesWhenPatternChanges() {
    // 一整小節長的旋律音：Play all 換到下一個 Pattern 時要被放開，不能繼續卡著
    Project project(kSamples);
    project.addPattern();
    InstrumentTrack& lead = project.getPattern(0).addTrack("Lead");
    lead.setKind(TrackKind::Melody);
    CHECK(lead.loadWavFile(kKick));
    lead.setRelease(0.3);
    lead.addNote(0, 12, InstrumentTrack::kStepCount);

    PlaybackEngine engine(project);
    engine.setMode(PlaybackEngine::Mode::PlayAll);
    engine.play();
    const double step = PlaybackEngine::stepDurationSeconds(project.getBpm()) + 1e-9;
    for (int s = 0; s < Pattern::kStepCount - 1; ++s) {
        engine.update(step);
    }
    const InstrumentTrack& playing = project.getPattern(0).getTrack(project.getPattern(0).getTrackCount() - 1);
    CHECK(playing.getSoundingNoteCount() == 1);   // 第 16 格，還在響
    engine.update(step);                           // 換到 Pattern 2
    CHECK(engine.getPlayingPatternIndex() == 1);
    CHECK(playing.getSoundingNoteCount() == 0);
    CHECK(playing.getReleasingNoteCount() == 1);   // 20 ms 淡出中
    engine.update(step);                           // 下一格：早就停了
    CHECK(playing.getReleasingNoteCount() == 0);
    engine.stop();
}

// ---- Step 的選項：機率、連打、條件觸發 ------------------------------------------
void testStepDefaultsAndClamps() {
    Step s;
    CHECK(s.getProbability() == Step::kMaxProbability);
    CHECK(s.getRatchet() == 1);
    CHECK(s.getConditionA() == 1 && s.getConditionB() == 1);

    s.setProbability(-5);
    CHECK(s.getProbability() == 0);
    s.setProbability(250);
    CHECK(s.getProbability() == 100);

    s.setRatchet(0);
    CHECK(s.getRatchet() == 1);
    s.setRatchet(9);
    CHECK(s.getRatchet() == Step::kMaxRatchet);

    s.setCondition(3, 9);                // b 夾到 4
    CHECK(s.getConditionA() == 3 && s.getConditionB() == 4);
    s.setCondition(5, 2);                // a 不能超過 b
    CHECK(s.getConditionA() == 2 && s.getConditionB() == 2);
    s.setCondition(0, 0);
    CHECK(s.getConditionA() == 1 && s.getConditionB() == 1);
}

void testConditionTruthTable() {
    // a:b = 每 b 次播放裡的第 a 次才響。所有組合 × 前 12 次循環全部檢查
    bool allRight = true;
    for (int b = 1; b <= Step::kMaxConditionCycle; ++b) {
        for (int a = 1; a <= b; ++a) {
            Step s;
            s.setCondition(a, b);
            for (int loop = 0; loop < 12; ++loop) {
                const bool expected = (b == 1) || (loop % b == a - 1);
                if (s.conditionMet(loop) != expected) {
                    allRight = false;
                    std::cerr << "  condition " << a << ":" << b << " loop " << loop << " wrong\n";
                }
            }
        }
    }
    CHECK(allRight);
    Step s;
    s.setCondition(2, 3);
    CHECK(!s.conditionMet(-1));          // 還沒開始播（-1）當作第 0 次
}

void testStepOptionsInPattern() {
    // 實際放進 Pattern 播放：條件 2:4 只在第 2、6、10 次循環響；機率 0% 永遠不響、100% 每次都響
    Pattern p("P");
    p.addTrack("Cond");                  // 先全部加完再拿參考：加音軌可能讓 vector 重新配置
    p.addTrack("Never");
    p.addTrack("Always");
    InstrumentTrack& cond   = p.getTrack(0);
    InstrumentTrack& never  = p.getTrack(1);
    InstrumentTrack& always = p.getTrack(2);
    for (InstrumentTrack* t : {&cond, &never, &always}) {
        CHECK(t->loadWavFile(kKick));
        t->setStepActive(0, true);
    }
    cond.getStep(0).setCondition(2, 4);
    never.getStep(0).setProbability(0);
    always.getStep(0).setProbability(100);

    std::string fired;
    for (int loop = 0; loop < 12; ++loop) {
        fired += std::to_string(p.playStep(0));   // 每次循環只播第 0 格
    }
    // 每一次：Always 一定響 (1)，Cond 在第 2、6、10 次多響一個 (2)，Never 從不響
    CHECK(fired == "121112111211");
    p.stopAll();
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Settings survive vector growth", testSettingsSurviveVectorGrowth},
        {"Settings survive move assignment", testSettingsSurviveMoveAssignment},
        {"Settings survive moveTrack and copies", testSettingsSurviveMoveTrackAndCopies},
        {"Relocating a sample keeps the sound", testRelocateSample},
        {"Release time is clamped", testReleaseClamp},
        {"A note stops 20 ms after it ends", testNoteStopsWhenItEnds},
        {"A long release does not lengthen notes", testLongReleaseDoesNotLengthenNotes},
        {"releaseNotes() and stop()", testReleaseNotesAndStop},
        {"Changing pattern releases long notes", testEngineReleasesWhenPatternChanges},
        {"Step defaults and clamps", testStepDefaultsAndClamps},
        {"Trig condition truth table", testConditionTruthTable},
        {"Step options inside a pattern", testStepOptionsInPattern},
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
