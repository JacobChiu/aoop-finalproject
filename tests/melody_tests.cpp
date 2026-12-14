// 旋律音軌 / piano roll 資料的單元測試（組員 A）。執行：ctest 或直接跑 melody_tests
#include "core/InstrumentTrack.h"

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
const std::string kKick    = kSamples + "/kick.wav";
const std::string kGuitar  = kSamples + "/guitar.wav";

InstrumentTrack makeMelody(const std::string& name = "Lead") {
    InstrumentTrack t(name);
    t.setKind(TrackKind::Melody);
    return t;
}

// ---------------------------------------------------------------------------
void testKind() {
    InstrumentTrack t("Kick");
    CHECK(t.getKind() == TrackKind::Drum);   // 預設是鼓，原本的程式不受影響
    CHECK(!t.isMelody());
    t.setKind(TrackKind::Melody);
    CHECK(t.isMelody());
    CHECK(t.getNotes().empty());
}

void testRangeAndNames() {
    InstrumentTrack t = makeMelody();
    CHECK(t.getOctave() == InstrumentTrack::kDefaultOctave);
    CHECK(t.getLowestNote() == 48);              // C3
    CHECK(t.rowToMidi(0) == 48);
    CHECK(t.rowToMidi(23) == 71);                // B4：兩個八度
    t.setOctave(2);
    CHECK(t.getLowestNote() == 36);              // C2
    t.setOctave(99);
    CHECK(t.getOctave() == InstrumentTrack::kMaxOctave);
    t.setOctave(-5);
    CHECK(t.getOctave() == InstrumentTrack::kMinOctave);

    CHECK(t.getRootNote() == 60);
    t.setRootNote(200);
    CHECK(t.getRootNote() == 127);
    t.setRootNote(-1);
    CHECK(t.getRootNote() == 0);

    CHECK(InstrumentTrack::noteName(60) == "C4");
    CHECK(InstrumentTrack::noteName(61) == "C#4");
    CHECK(InstrumentTrack::noteName(48) == "C3");
    CHECK(InstrumentTrack::noteName(71) == "B4");
    CHECK(InstrumentTrack::noteName(21) == "A0");

    CHECK(throws<std::out_of_range>([&] { (void)t.rowToMidi(24); }));
    CHECK(throws<std::out_of_range>([&] { (void)t.rowToMidi(-1); }));
}

void testAddFindRemove() {
    InstrumentTrack t = makeMelody();
    const int a = t.addNote(0, 12, 4);
    CHECK(a == 0);
    CHECK(t.getNotes().size() == 1);
    CHECK(t.findNoteAt(0, 12) == 0);
    CHECK(t.findNoteAt(3, 12) == 0);             // 長度 4：第 0~3 格都算
    CHECK(t.findNoteAt(4, 12) == -1);
    CHECK(t.findNoteAt(0, 13) == -1);            // 別的音高
    CHECK(t.getActiveStepCount() == 1);          // 旋律：音符數

    t.addNote(0, 16);                            // 同一格不同音高 = 和弦，可以共存
    CHECK(t.getNotes().size() == 2);

    CHECK(t.removeNoteAt(2, 12));                // 點在音符中間也能刪
    CHECK(t.getNotes().size() == 1);
    CHECK(!t.removeNoteAt(2, 12));
    CHECK(t.findNoteAt(0, 16) == 0);

    CHECK(throws<std::out_of_range>([&] { t.addNote(16, 0); }));
    CHECK(throws<std::out_of_range>([&] { t.addNote(0, 24); }));
    CHECK(throws<std::out_of_range>([&] { (void)t.findNoteAt(-1, 0); }));
}

void testOverlapAndLength() {
    InstrumentTrack t = makeMelody();
    t.addNote(2, 5, 4);                          // 第 2~5 格
    t.addNote(4, 5, 1);                          // 蓋到 → 舊的被刪掉
    CHECK(t.getNotes().size() == 1);
    CHECK(t.getNotes()[0].step == 4);

    t.clearNotes();
    t.addNote(14, 0, 8);                         // 長度不會超過第 16 格
    CHECK(t.getNotes()[0].length == 2);

    t.clearNotes();
    const int first = t.addNote(0, 7, 1);
    t.addNote(6, 7, 2);
    t.setNoteLength(first, 16);                  // 不能蓋到同一列後面的音符
    CHECK(t.getNotes()[first].length == 6);
    t.setNoteLength(first, 0);
    CHECK(t.getNotes()[first].length == 1);
    t.setNoteVelocity(first, 300);
    CHECK(t.getNotes()[first].velocity == 127);
    CHECK(throws<std::out_of_range>([&] { t.setNoteLength(9, 2); }));

    t.clearSteps();                              // Pattern 的 Clear all steps 也會清掉音符
    CHECK(t.getNotes().empty());
}

void testMoveKeepsMelody() {
    std::vector<InstrumentTrack> tracks;
    for (int i = 0; i < 12; ++i) {               // 一定會重新配置 vector
        tracks.push_back(makeMelody("M" + std::to_string(i)));
        tracks.back().setOctave(2);
        tracks.back().setRootNote(48);
        tracks.back().addNote(i % 16, i, 3);
    }
    CHECK(tracks[5].isMelody());
    CHECK(tracks[5].getOctave() == 2);
    CHECK(tracks[5].getRootNote() == 48);
    CHECK(tracks[5].findNoteAt(6, 5) == 0);

    InstrumentTrack other("x");
    other = std::move(tracks[5]);
    CHECK(other.isMelody() && other.getNotes().size() == 1);
}

// ---- 發聲 -------------------------------------------------------------------
void testMelodyPlayback() {
    InstrumentTrack t = makeMelody();
    t.addNote(0, 12, 2);                         // 第 0~1 格
    CHECK(!t.playStep(0));                       // 沒有音色：不發聲、不會當掉
    t.preview();
    t.previewNote(3);

    CHECK(t.loadWavFile(kKick));                 // 任何音檔都能當旋律音色
    CHECK(t.playStep(0));                        // 有音符開始 → true
    CHECK(t.getSoundingNoteCount() == 1);
    CHECK(!t.playStep(1));                       // 沒有新音符開始
    CHECK(t.getSoundingNoteCount() == 1);        // 長度 2，第 1 格還在響
    t.playStep(2);
    CHECK(t.getSoundingNoteCount() == 0);        // 長度到了，停掉

    // 播放引擎落後、一次跳好幾格：一樣要停
    t.clearNotes();
    t.addNote(0, 0, 3);
    t.stop();
    t.playStep(0);
    CHECK(t.getSoundingNoteCount() == 1);
    t.playStep(5);
    CHECK(t.getSoundingNoteCount() == 0);

    // 跨過第 16 格回到第 1 格
    t.clearNotes();
    t.addNote(14, 0, 2);
    t.stop();
    t.playStep(14);
    t.playStep(15);
    CHECK(t.getSoundingNoteCount() == 1);
    t.playStep(0);
    CHECK(t.getSoundingNoteCount() == 0);

    // 和弦：同一格三個音
    t.clearNotes();
    t.stop();
    t.addNote(0, 0, 4);
    t.addNote(0, 4, 4);
    t.addNote(0, 7, 4);
    CHECK(t.playStep(0));
    CHECK(t.getSoundingNoteCount() == 3);
    t.stop();
    CHECK(t.getSoundingNoteCount() == 0);
}

void testVoiceLimitAndReload() {
    InstrumentTrack t = makeMelody();
    CHECK(t.loadWavFile(kKick));
    for (int row = 0; row < 12; ++row) {         // 12 個音同時開始，超過 8 個發聲器
        t.addNote(0, row, 8);
    }
    CHECK(t.playStep(0));
    CHECK(t.getSoundingNoteCount() == InstrumentTrack::kMaxVoices);

    CHECK(t.loadWavFile(kKick));                 // 換音色時發聲器會重建，不能指向舊 buffer
    CHECK(t.getSoundingNoteCount() == 0);
    CHECK(t.playStep(0));

    t.setKind(TrackKind::Drum);                  // 換回鼓：聲音停掉，改看 Step
    CHECK(t.getSoundingNoteCount() == 0);
    CHECK(!t.playStep(0));
    t.setStepActive(0, true);
    CHECK(t.playStep(0));
    t.stop();
}

void testBuiltInSamples() {
    InstrumentTrack bass = makeMelody("Bass");
    CHECK(bass.loadWavFile(kSamples + "/bass.wav"));
    CHECK(bass.getSampleDuration() > 2.5f);      // 夠長，長音才撐得住
    InstrumentTrack guitar = makeMelody("Guitar");
    CHECK(guitar.loadWavFile(kGuitar));
    CHECK(guitar.getSampleDuration() > 2.5f);
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Track kind", testKind},
        {"Note range and names", testRangeAndNames},
        {"Add / find / remove notes", testAddFindRemove},
        {"Overlap and note length", testOverlapAndLength},
        {"Move keeps melody data", testMoveKeepsMelody},
        {"Melody playback and note length", testMelodyPlayback},
        {"Voice limit and reload", testVoiceLimitAndReload},
        {"Built-in bass and guitar", testBuiltInSamples},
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
