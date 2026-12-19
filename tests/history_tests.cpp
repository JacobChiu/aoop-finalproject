// UndoHistory（復原 / 重做 / 有沒有沒存的修改）單元測試（組員 B）。執行：ctest 或直接跑 history_tests
//
// 測試不會真的等時間經過：直接把「經過的秒數」餵給 update()，
// 所以整個測試一瞬間就跑完，而且每次結果都一樣。
// 時間都用 0.125、0.0625 這種二進位剛好表示得出來的數字，避免小數誤差。
#include "core/UndoHistory.h"
#include "export/JsonExporter.h"

#include <sstream>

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

void testUndoRedo() {
    UndoHistory h;
    h.reset("A");
    CHECK(!h.canUndo() && !h.canRedo());
    CHECK(!h.record("A"));            // 沒變：不算一步
    CHECK(h.record("B"));
    CHECK(h.record("C"));
    CHECK(h.canUndo() && !h.canRedo());

    CHECK(h.undo() == "B");
    CHECK(h.undo() == "A");
    CHECK(!h.canUndo());
    CHECK(h.undo() == "A");           // 已經到底：不變
    CHECK(h.redo() == "B");
    CHECK(h.redo() == "C");
    CHECK(!h.canRedo());
    CHECK(h.redo() == "C");

    h.undo();                         // 回到 B 之後做新修改：C 那條「未來」消失
    CHECK(h.record("D"));
    CHECK(!h.canRedo());
    CHECK(h.undo() == "B");
    CHECK(h.current() == "B");
}

void testLimit() {
    UndoHistory h;
    h.reset("0");
    for (int i = 1; i <= UndoHistory::kMaxUndoSteps + 20; ++i) h.record(std::to_string(i));
    int steps = 0;
    while (h.canUndo()) {
        h.undo();
        ++steps;
    }
    CHECK(steps == UndoHistory::kMaxUndoSteps);   // 最多記 100 步
    CHECK(h.current() == "20");
}

void testModified() {
    UndoHistory h;
    h.reset("A");
    CHECK(!h.isModified());           // 剛開的專案：沒有修改
    h.record("B");
    CHECK(h.isModified());
    h.markSaved();                    // 存檔
    CHECK(!h.isModified());
    h.record("C");
    CHECK(h.isModified());
    h.undo();                         // 復原回到存檔時的內容：又變成沒修改
    CHECK(!h.isModified());
    h.undo();
    CHECK(h.isModified());
    h.reset("X");                     // 開新專案
    CHECK(!h.isModified() && !h.canUndo());
}

// App 的實際用法：用 JsonExporter 做快照，還原時讀回 Project
std::string snapshot(const Project& project) {
    JsonExporter json;
    json.setIncludeSelection(false);
    std::ostringstream out;
    json.write(project, out);
    return out.str();
}

void testWithRealProject() {
    Project project(kSamples);
    UndoHistory h;
    h.reset(snapshot(project));

    project.getPattern(0).getTrack(0).setStepActive(3, true);   // 點一格
    CHECK(h.record(snapshot(project)));
    project.addPattern("Chorus");                               // 新增 Pattern
    CHECK(h.record(snapshot(project)));
    project.selectPattern(0);                                   // 只是選取：不算修改
    CHECK(!h.record(snapshot(project)));

    std::istringstream in(h.undo());                            // 復原「新增 Pattern」
    project = JsonExporter().read(in, kSamples);
    CHECK(project.getPatternCount() == 1);
    CHECK(project.getPattern(0).getTrack(0).isStepActive(3));
    CHECK(project.getPattern(0).getTrack(0).hasSample());       // 音色也還原

    std::istringstream in2(h.undo());                           // 再復原「點一格」
    project = JsonExporter().read(in2, kSamples);
    CHECK(!project.getPattern(0).getTrack(0).isStepActive(3));
    CHECK(!h.isModified());

    std::istringstream in3(h.redo());
    project = JsonExporter().read(in3, kSamples);
    CHECK(project.getPattern(0).getTrack(0).isStepActive(3));
    CHECK(h.isModified());
}

// 快照讀回來再做一次快照，文字必須一模一樣；不然每次復原都會被當成「新的修改」，重做就失效了
void testSnapshotIsStable() {
    Project project(kSamples);
    project.setBpm(97);
    Pattern& p = project.getPattern(0);
    p.getTrack(0).setStepActive(2, true);
    p.getTrack(0).getStep(2).setVelocity(77);
    p.getTrack(1).setVolume(33.f);
    InstrumentTrack& bass = p.addTrack("Bass");             // 組員 A 的旋律音軌
    bass.setKind(TrackKind::Melody);
    bass.loadWavFile(kSamples + "/bass.wav");
    bass.addNote(0, 5, 3);
    bass.addNote(8, 12, 2, 90);
    project.duplicatePattern(0);
    for (int b : {0, 1, 0}) project.getSong().appendBar(b);   // 歌曲

    const std::string first = snapshot(project);
    std::istringstream in(first);
    const Project again = JsonExporter().read(in, kSamples);
    CHECK(snapshot(again) == first);
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"UndoHistory undo / redo", testUndoRedo},
        {"UndoHistory step limit", testLimit},
        {"UndoHistory modified flag", testModified},
        {"UndoHistory with a real project", testWithRealProject},
        {"Snapshot round trip is stable (melody + song)", testSnapshotIsStable},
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
