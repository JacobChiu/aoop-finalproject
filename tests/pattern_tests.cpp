// Pattern 單元測試（組員 B）。執行：ctest 或直接跑 pattern_tests
#include "core/Pattern.h"

#include <SFML/System/Err.hpp>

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

const std::string kAssets  = DRUM_ASSETS_DIR;
const std::string kSamples = kAssets + "/samples";
const std::string kKick    = kSamples + "/kick.wav";

// 測試故意讀不存在的音檔時，SFML 會印出錯誤訊息；在這個物件存在的期間先關掉
class QuietSfmlErrors {
public:
    QuietSfmlErrors() : previous(sf::err().rdbuf(nullptr)) {}
    ~QuietSfmlErrors() {
        sf::err().rdbuf(previous);
        sf::err().clear();
    }
    QuietSfmlErrors(const QuietSfmlErrors&)            = delete;
    QuietSfmlErrors& operator=(const QuietSfmlErrors&) = delete;

private:
    std::streambuf* previous;
};

// 依序列出所有音軌名稱，方便檢查順序
std::vector<std::string> names(const Pattern& p) {
    std::vector<std::string> out;
    for (const InstrumentTrack& t : p) {
        out.push_back(t.getTrackName());
    }
    return out;
}

// ---------------------------------------------------------------------------
void testBasics() {
    Pattern p;
    CHECK(p.getName() == "Pattern 1");
    CHECK(p.getTrackCount() == 0);
    p.setName("Verse");
    CHECK(p.getName() == "Verse");

    Pattern q("Chorus");
    CHECK(q.getName() == "Chorus");
}

void testAddTrack() {
    Pattern p;
    InstrumentTrack& kick = p.addTrack("Kick");
    CHECK(kick.getTrackName() == "Kick");
    CHECK(p.getTrackCount() == 1);

    // 名稱留空 → 自動取名
    p.addTrack();
    p.addTrack("");
    CHECK((names(p) == std::vector<std::string>{"Kick", "Track 2", "Track 3"}));

    // 回傳的參考可以直接設定音軌
    InstrumentTrack& t = p.addTrack("Snare");
    t.setStepActive(4, true);
    CHECK(p.getTrack(3).isStepActive(4));

    CHECK(throws<std::out_of_range>([&] { (void)p.getTrack(4); }));
    CHECK(throws<std::out_of_range>([&] { (void)p.getTrack(-1); }));
}

void testRemoveTrack() {
    Pattern p;
    for (const char* n : {"A", "B", "C", "D"}) p.addTrack(n);

    p.removeTrack(1);
    CHECK((names(p) == std::vector<std::string>{"A", "C", "D"}));
    p.removeTrack(2);   // 最後一條
    CHECK((names(p) == std::vector<std::string>{"A", "C"}));
    p.removeTrack(0);   // 第一條
    CHECK((names(p) == std::vector<std::string>{"C"}));

    CHECK(throws<std::out_of_range>([&] { p.removeTrack(1); }));
    p.removeTrack(0);
    CHECK(p.getTrackCount() == 0);
    CHECK(throws<std::out_of_range>([&] { p.removeTrack(0); }));
}

void testMoveTrack() {
    Pattern p;
    for (const char* n : {"A", "B", "C", "D", "E"}) p.addTrack(n);

    p.moveTrack(1, 3);   // B 往後移
    CHECK((names(p) == std::vector<std::string>{"A", "C", "D", "B", "E"}));
    p.moveTrack(4, 0);   // E 移到最前面
    CHECK((names(p) == std::vector<std::string>{"E", "A", "C", "D", "B"}));
    p.moveTrack(2, 2);   // 原地不動
    CHECK((names(p) == std::vector<std::string>{"E", "A", "C", "D", "B"}));
    p.moveTrack(0, 4);   // 第一條移到最後
    CHECK((names(p) == std::vector<std::string>{"A", "C", "D", "B", "E"}));

    CHECK(throws<std::out_of_range>([&] { p.moveTrack(0, 5); }));
    CHECK(throws<std::out_of_range>([&] { p.moveTrack(-1, 0); }));
    CHECK((names(p) == std::vector<std::string>{"A", "C", "D", "B", "E"}));   // 失敗時不變
}

void testMoveKeepsSample() {
    // 移動音軌時 InstrumentTrack 會被搬移 (move)，音色必須還能播
    Pattern p = Pattern::makeDefault("P", kSamples);
    p.getTrack(0).setStepActive(0, true);   // Kick
    p.moveTrack(0, 3);
    CHECK(p.getTrack(3).getTrackName() == "Kick");
    CHECK(p.getTrack(3).hasSample());
    CHECK(p.getTrack(3).playStep(0));
    p.stopAll();
}

void testPlayStep() {
    Pattern empty;
    CHECK(empty.playStep(0) == 0);   // 沒有音軌：不發聲、不當機
    CHECK(throws<std::out_of_range>([&] { empty.playStep(16); }));
    CHECK(throws<std::out_of_range>([&] { empty.playStep(-1); }));

    Pattern p = Pattern::makeDefault("Beat", kSamples);
    InstrumentTrack& kick  = p.getTrack(0);
    kick.setStepActive(0, true);
    kick.setStepActive(8, true);
    p.getTrack(1).setStepActive(4, true);    // Snare
    p.getTrack(2).setStepActive(0, true);    // Hi-Hat
    p.addTrack("No sample").setStepActive(0, true);   // ON 但沒有音色 → 不算

    CHECK(p.playStep(0) == 2);   // Kick + Hi-Hat
    CHECK(p.playStep(4) == 1);   // Snare
    CHECK(p.playStep(8) == 1);   // Kick
    CHECK(p.playStep(1) == 0);

    // 播放引擎的典型用法：0~15 走一輪
    int total = 0;
    for (int s = 0; s < Pattern::kStepCount; ++s) total += p.playStep(s);
    CHECK(total == 4);
    p.stopAll();
}

void testClearAllSteps() {
    Pattern p = Pattern::makeDefault("P", kSamples);
    for (InstrumentTrack& t : p) {
        t.setStepActive(0, true);
        t.setStepActive(15, true);
        t.setVolume(50.f);
    }
    p.clearAllSteps();
    for (const InstrumentTrack& t : p) {
        CHECK(t.getActiveStepCount() == 0);
        CHECK(t.hasSample());            // 音色保留
        CHECK(t.getVolume() == 50.f);    // 音量保留
    }
}

void testMakeDefault() {
    Pattern p = Pattern::makeDefault("Default", kSamples);
    CHECK(p.getName() == "Default");
    CHECK((names(p) == std::vector<std::string>{"Kick", "Snare", "Hi-Hat", "Clap"}));
    for (const InstrumentTrack& t : p) {
        CHECK(t.hasSample());
        CHECK(t.getActiveStepCount() == 0);
    }
    CHECK(p.getTrack(0).getWavFilePath() == kKick);

    // 找不到音檔：仍然有 4 條音軌，只是沒有音色
    const QuietSfmlErrors quiet;
    Pattern missing = Pattern::makeDefault("Missing", "no/such/folder");
    CHECK(missing.getTrackCount() == 4);
    for (const InstrumentTrack& t : missing) CHECK(!t.hasSample());
}

void testDuplicate() {
    Pattern a = Pattern::makeDefault("A", kSamples);
    a.getTrack(0).setStepActive(0, true);
    a.getTrack(0).getStep(0).setVelocity(60);
    a.getTrack(1).setStepActive(12, true);
    a.getTrack(2).setVolume(25.f);
    a.addTrack("Empty");   // 沒有音色的音軌也要複製

    Pattern b = a.duplicate("B");
    CHECK(b.getName() == "B");
    CHECK(names(b) == names(a));
    for (int i = 0; i < a.getTrackCount(); ++i) {
        const InstrumentTrack& ta = a.getTrack(i);
        const InstrumentTrack& tb = b.getTrack(i);
        CHECK(tb.hasSample() == ta.hasSample());
        CHECK(tb.getWavFilePath() == ta.getWavFilePath());
        CHECK(tb.getVolume() == ta.getVolume());
        for (int s = 0; s < Pattern::kStepCount; ++s) {
            CHECK(tb.isStepActive(s) == ta.isStepActive(s));
            CHECK(tb.getStep(s).getVelocity() == ta.getStep(s).getVelocity());
        }
    }
    CHECK(b.getTrack(0).getStep(0).getVelocity() == 60);

    // 兩份互不影響
    b.getTrack(0).toggleStep(0);
    b.getTrack(2).setVolume(90.f);
    b.removeTrack(4);
    CHECK(a.getTrack(0).isStepActive(0));
    CHECK(a.getTrack(2).getVolume() == 25.f);
    CHECK(a.getTrackCount() == 5);

    CHECK(b.playStep(12) == 1);   // 複製出來的音色可以播
    a.stopAll();
    b.stopAll();
}

// Project 之後很可能用 std::vector<Pattern> 存多個 Pattern：
// vector 擴充時會搬移 Pattern，裡面的音軌音色必須仍然可用
void testPatternsInVector() {
    std::vector<Pattern> patterns;
    for (int i = 0; i < 10; ++i) {
        patterns.push_back(Pattern::makeDefault("P" + std::to_string(i + 1), kSamples));
        patterns.back().getTrack(i % 4).setStepActive(i, true);
    }
    int played = 0;
    for (int i = 0; i < 10; ++i) {
        played += patterns[i].playStep(i);
    }
    CHECK(played == 10);

    patterns.erase(patterns.begin() + 2);
    CHECK(patterns.size() == 9);
    CHECK(patterns[2].getName() == "P4");
    CHECK(patterns[2].playStep(3) == 1);
    for (Pattern& p : patterns) p.stopAll();
}

void testMuteSolo() {
    Pattern p = Pattern::makeDefault("P", kSamples);
    for (InstrumentTrack& t : p) t.setStepActive(0, true);   // 4 條音軌第 1 格都打開
    CHECK(p.playStep(0) == 4);

    p.getTrack(1).setMuted(true);                 // 靜音 Snare
    CHECK(p.playStep(0) == 3);
    p.getTrack(2).setSoloed(true);                // Solo Hi-Hat：只剩它
    CHECK(p.playStep(0) == 1);
    p.getTrack(1).setSoloed(true);                // Snare 同時 Mute + Solo：Mute 優先
    CHECK(p.playStep(0) == 1);
    p.getTrack(2).setSoloed(false);
    p.getTrack(1).setSoloed(false);
    CHECK(p.playStep(0) == 3);

    // 狀態跟著音軌走：移動、複製都保留
    p.moveTrack(1, 3);
    CHECK(p.getTrack(3).getTrackName() == "Snare" && p.getTrack(3).isMuted());
    CHECK(!p.getTrack(1).isMuted());
    p.getTrack(0).setSoloed(true);
    Pattern copy = p.duplicate("Copy");
    CHECK(copy.getTrack(3).isMuted() && copy.getTrack(0).isSoloed());
    CHECK(copy.playStep(0) == 1);
    p.stopAll();
    copy.stopAll();
}

void testProbability() {
    Step s;
    CHECK(s.getProbability() == 100);
    s.setProbability(150);
    CHECK(s.getProbability() == 100);
    s.setProbability(-5);
    CHECK(s.getProbability() == 0);

    Pattern p = Pattern::makeDefault("P", kSamples);
    p.getTrack(0).setStepActive(0, true);
    p.getTrack(1).setStepActive(0, true);
    p.getTrack(1).getStep(0).setProbability(0);   // Snare 第 1 格：永遠不響
    for (int i = 0; i < 50; ++i) CHECK(p.playStep(0) == 1);

    // 50%：播 2000 次，大約一半（固定種子，結果每次都一樣）
    Pattern::setRandomSeed(1234);
    p.getTrack(1).getStep(0).setProbability(50);
    int snareHits = 0;
    for (int i = 0; i < 2000; ++i) snareHits += p.playStep(0) - 1;
    CHECK(snareHits > 850 && snareHits < 1150);

    // 同一個種子：同樣的結果
    Pattern::setRandomSeed(99);
    std::vector<int> first;
    for (int i = 0; i < 30; ++i) first.push_back(p.playStep(0));
    Pattern::setRandomSeed(99);
    std::vector<int> second;
    for (int i = 0; i < 30; ++i) second.push_back(p.playStep(0));
    CHECK(first == second);

    Pattern copy = p.duplicate("Copy");                // 複製也帶著機率
    CHECK(copy.getTrack(1).getStep(0).getProbability() == 50);
    p.stopAll();
    copy.stopAll();
}

void testRatchet() {
    Step s;
    CHECK(s.getRatchet() == 1);
    s.setRatchet(9);
    CHECK(s.getRatchet() == Step::kMaxRatchet);
    s.setRatchet(0);
    CHECK(s.getRatchet() == 1);

    Pattern p = Pattern::makeDefault("P", kSamples);
    p.getTrack(0).setStepActive(0, true);
    p.getTrack(0).getStep(0).setRatchet(4);   // 一格連打 4 下：1/4、2/4、3/4 的位置各再響一次
    CHECK(p.playStep(0) == 1);
    CHECK(p.playRatchetHits(0, 0.0, 1.0) == 3);
    CHECK(p.playStep(0) == 1);
    CHECK(p.playRatchetHits(0, 0.0, 0.5) == 2);   // 0.25、0.5
    CHECK(p.playRatchetHits(0, 0.5, 1.0) == 1);   // 0.75
    CHECK(p.playRatchetHits(3, 0.0, 1.0) == 0);   // 別的格子：沒有
    p.getTrack(0).getStep(0).setProbability(0);   // 第一下沒骰中 → 也不連打
    CHECK(p.playStep(0) == 0);
    CHECK(p.playRatchetHits(0, 0.0, 1.0) == 0);
    Pattern copy = p.duplicate("C");
    CHECK(copy.getTrack(0).getStep(0).getRatchet() == 4);
    p.stopAll();
    copy.stopAll();
}

void testShiftTrack() {
    Pattern          p("P");
    InstrumentTrack& kick = p.addTrack("Kick");
    kick.setStepActive(0, true);
    kick.getStep(0).setVelocity(90);
    kick.getStep(0).setRatchet(3);
    kick.setStepActive(15, true);
    p.shiftTrack(0, 1);   // 往右一格：第 16 格繞回第 1 格
    CHECK(p.getTrack(0).isStepActive(1) && p.getTrack(0).isStepActive(0));
    CHECK(!p.getTrack(0).isStepActive(15));
    CHECK(p.getTrack(0).getStep(1).getVelocity() == 90 && p.getTrack(0).getStep(1).getRatchet() == 3);
    p.shiftTrack(0, -1);   // 往左一格：回到原本的樣子
    CHECK(p.getTrack(0).isStepActive(0) && p.getTrack(0).isStepActive(15) && p.getTrack(0).getActiveStepCount() == 2);
    p.shiftTrack(0, 16);   // 移一整圈：不變
    CHECK(p.getTrack(0).isStepActive(0) && p.getTrack(0).isStepActive(15));

    InstrumentTrack& bass = p.addTrack("Bass");
    bass.setKind(TrackKind::Melody);
    bass.addNote(12, 5, 4, 100);   // 第 13~16 格
    p.shiftTrack(1, 2);            // 繞到第 15 格開始：長度截成 2 格
    CHECK(p.getTrack(1).getNotes().size() == 1);
    CHECK(p.getTrack(1).getNotes()[0].step == 14 && p.getTrack(1).getNotes()[0].length == 2);
    CHECK(p.getTrack(1).getNotes()[0].row == 5);
    bool threw = false;
    try {
        p.shiftTrack(5, 1);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

void testCopyPasteSteps() {
    Pattern          p("P");
    InstrumentTrack& a = p.addTrack("A");
    a.setStepActive(3, true);
    a.getStep(3).setProbability(40);
    p.addTrack("B").setStepActive(9, true);
    const StepClipboard clip = p.copySteps(0);
    CHECK(!clip.empty && clip.kind == TrackKind::Drum);
    CHECK(p.pasteSteps(1, clip));   // 取代原本的格子
    CHECK(p.getTrack(1).isStepActive(3) && !p.getTrack(1).isStepActive(9));
    CHECK(p.getTrack(1).getStep(3).getProbability() == 40);
    CHECK(p.getTrack(1).getTrackName() == "B");   // 名稱、音色不動

    InstrumentTrack& m = p.addTrack("Keys");
    m.setKind(TrackKind::Melody);
    m.addNote(0, 4, 2, 90);
    CHECK(!p.pasteSteps(2, clip));            // 鼓的格子不能貼到旋律
    CHECK(p.getTrack(2).getNotes().size() == 1);
    const StepClipboard notes = p.copySteps(2);
    InstrumentTrack& m2 = p.addTrack("Keys 2");
    m2.setKind(TrackKind::Melody);
    CHECK(p.pasteSteps(3, notes));
    CHECK(p.getTrack(3).getNotes().size() == 1 && p.getTrack(3).getNotes()[0].length == 2);
    CHECK(!p.pasteSteps(0, StepClipboard{}));   // 空的剪貼簿
}

void testTrigConditions() {
    Step step(true);
    CHECK(step.getConditionA() == 1 && step.getConditionB() == 1);   // 預設：每次都響
    for (int loop = 0; loop < 8; ++loop) CHECK(step.conditionMet(loop));
    step.setCondition(1, 2);   // 第 1、3、5…次
    CHECK(step.conditionMet(0) && !step.conditionMet(1) && step.conditionMet(2));
    step.setCondition(4, 4);   // 每 4 次的最後一次
    CHECK(!step.conditionMet(0) && !step.conditionMet(2) && step.conditionMet(3) && step.conditionMet(7));
    step.setCondition(9, 9);   // 夾住：B 最多 4，A 最多 B
    CHECK(step.getConditionB() == 4 && step.getConditionA() == 4);
    step.setCondition(0, 3);
    CHECK(step.getConditionA() == 1 && step.getConditionB() == 3);

    // Pattern：playStep(0) 算一次新的循環，條件看這是第幾次
    Pattern          p("P");
    InstrumentTrack& kick = p.addTrack("Kick");
    CHECK(kick.loadWavFile(kSamples + "/kick.wav"));
    kick.setStepActive(4, true);
    kick.getStep(4).setCondition(2, 2);   // 只有第 2、4…次響
    std::vector<int> sounded;
    for (int loop = 0; loop < 4; ++loop) {
        for (int s = 0; s < Pattern::kStepCount; ++s) {
            const int n = p.playStep(s);
            if (s == 4) sounded.push_back(n);
        }
    }
    CHECK((sounded == std::vector<int>{0, 1, 0, 1}));
    CHECK(p.getLoopIndex() == 3);
    p.resetLoops();
    CHECK(p.getLoopIndex() == 0);
    p.playStep(0);
    CHECK(p.playStep(4) == 0);   // 重新開始：又是第 1 次
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Pattern basics", testBasics},
        {"Pattern addTrack", testAddTrack},
        {"Pattern removeTrack", testRemoveTrack},
        {"Pattern moveTrack", testMoveTrack},
        {"Pattern moveTrack keeps sample", testMoveKeepsSample},
        {"Pattern playStep", testPlayStep},
        {"Pattern clearAllSteps", testClearAllSteps},
        {"Pattern makeDefault", testMakeDefault},
        {"Pattern duplicate", testDuplicate},
        {"Pattern in std::vector", testPatternsInVector},
        {"Pattern mute / solo", testMuteSolo},
        {"Pattern step probability", testProbability},
        {"Pattern ratchet", testRatchet},
        {"Pattern shift a track", testShiftTrack},
        {"Pattern copy / paste steps", testCopyPasteSteps},
        {"Pattern trig conditions", testTrigConditions},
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
