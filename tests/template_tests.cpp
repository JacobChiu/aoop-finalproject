// 風格範本（Templates）單元測試（組員 B）。執行：ctest 或直接跑 template_tests
//
// 測試不會真的等時間經過：直接把「經過的秒數」餵給 update()，
// 所以整個測試一瞬間就跑完，而且每次結果都一樣。
// 時間都用 0.125、0.0625 這種二進位剛好表示得出來的數字，避免小數誤差。
#include "core/Templates.h"
#include "core/Kit.h"
#include "core/Project.h"

#include <sstream>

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

const std::string kSamples = std::string(DRUM_ASSETS_DIR) + "/samples";

int countSteps(const InstrumentTrack& t) { return t.getActiveStepCount(); }

void testEveryTemplateLoads() {
    CHECK(templates::all().size() >= 4);
    for (const templates::Template& t : templates::all()) {
        CHECK(kit::findKit(kSamples, t.kitId) != nullptr);              // 指定的鼓組真的存在
        Project   project(kSamples);
        const int index = templates::load(project, t.id);
        CHECK(index == 1);                                            // 新的 Pattern 放在最後
        CHECK(project.getCurrentPatternIndex() == 1);                 // 而且被選取
        CHECK(project.getPattern(1).getName() == t.name);
        CHECK(project.getPattern(0).getTrackCount() == 4);            // 原本的 Pattern 沒被動到
        CHECK(project.getBpm() == t.bpm && project.getSwing() == t.swing);
        const Pattern& p = project.getPattern(1);
        CHECK(p.getTrackCount() >= 3);
        for (const InstrumentTrack& track : p) {
            CHECK(track.hasSample());                                 // 每條音軌都有聲音
            CHECK(countSteps(track) > 0);                             // 鼓有格子、旋律有音符
            if (!track.isMelody()) {
                // 鼓的聲音來自範本的鼓組（沒有的才借 808 / 原聲鼓）
                const kit::Sound* own = kit::findKit(kSamples, t.kitId)->find(kit::roleOfTrack(track, kSamples));
                if (own != nullptr) {
                    CHECK(track.getWavFilePath() == kSamples + "/" + own->relativePath);
                }
            }
        }
    }
}

void testDetails() {
    Project project(kSamples);
    templates::load(project, "house", "909");   // 指定用 909
    const Pattern& house = project.getPattern(1);
    CHECK(house.getTrack(0).getTrackName() == "Kick");
    CHECK(house.getTrack(0).getWavFilePath() == kSamples + "/kits/909/kick.wav");
    CHECK(house.getTrack(0).isStepActive(0) && house.getTrack(0).isStepActive(12));
    CHECK(house.getTrack(0).getStep(0).getVelocity() == 127);             // 'X' = 重音
    CHECK(house.getTrack(2).getStep(2).getVelocity() == 55);              // 'g' = ghost note
    CHECK(house.getTrack(2).getStep(15).getProbability() == 50);          // '?' = 50%
    CHECK(house.getTrack(2).getChokeGroup() == 1 && house.getTrack(3).getChokeGroup() == 1);

    templates::load(project, "trap", "808");
    const Pattern& trap = project.getPattern(2);
    CHECK(trap.getTrack(2).getStep(12).getRatchet() == 3);                // hi-hat 滾奏
    CHECK(trap.getTrack(2).getStep(15).getRatchet() == 4);

    // 預設鼓組沒有 Open Hat：改用 808 的
    templates::load(project, "house", "default");
    CHECK(project.getPattern(3).getTrack(3).getWavFilePath() == kSamples + "/kits/808/open_hat.wav");
    CHECK(project.getPattern(3).getTrack(0).getWavFilePath() == kSamples + "/kick.wav");

    CHECK(templates::load(project, "polka", "808") == -1);               // 沒有這個範本
    CHECK(project.getPatternCount() == 4);
}

void testMelodyLines() {
    Project project(kSamples);
    templates::load(project, "trap");   // 自己的鼓組 + 808 低音
    const Pattern& trap = project.getPattern(1);
    const InstrumentTrack& bass = trap.getTrack(trap.getTrackCount() - 1);
    CHECK(bass.isMelody());
    CHECK(bass.getTrackName() == "808 Bass");
    CHECK(bass.getNotes().size() == 4);
    // 音符的音高要對：第一個 C2 = MIDI 36、最後一個 G1 = 31（放不下就換八度）
    int lowest = 127, highest = 0;
    for (const Note& n : bass.getNotes()) {
        lowest  = std::min(lowest, bass.rowToMidi(n.row));
        highest = std::max(highest, bass.rowToMidi(n.row));
    }
    CHECK(lowest == 31 && highest == 39);
    CHECK(bass.getNotes()[0].step == 0 && bass.getNotes()[0].length == 6);
    CHECK(trap.getTrack(0).getWavFilePath() == kSamples + "/kits/trap/kick.wav");   // 範本自己的鼓組

    // 每個音符都有放進 piano roll（音域超過預設八度的會換八度，不會被丟掉）
    const std::vector<std::pair<const char*, int>> expected = {{"disco", 8}, {"funk", 6}, {"techno", 10}, {"ukgarage", 4},
                                                                     {"afrobeats", 6}, {"amapiano", 5}, {"lofi", 8},
                                                                     {"synthwave", 6}, {"phonk", 3}};
    for (const auto& [id, count] : expected) {
        Project   other(kSamples);
        const int index  = templates::load(other, id);
        const Pattern& p = other.getPattern(index);
        const InstrumentTrack& line = p.getTrack(p.getTrackCount() - 1);
        CHECK(line.isMelody() && static_cast<int>(line.getNotes().size()) == count);
    }
    // Phonk：兩條旋律（cowbell + 808），Lo-fi：Rhodes 一次彈四個音（和弦）
    Project phonk(kSamples);
    const Pattern& ph = phonk.getPattern(templates::load(phonk, "phonk"));
    CHECK(ph.getTrack(ph.getTrackCount() - 2).getTrackName() == "808 Cowbell");
    CHECK(ph.getTrack(ph.getTrackCount() - 2).getNotes().size() == 8);
    Project lofi(kSamples);
    const Pattern& lo = lofi.getPattern(templates::load(lofi, "lofi"));
    int chordNotesAtStart = 0;
    for (const Note& n : lo.getTrack(lo.getTrackCount() - 1).getNotes()) chordNotesAtStart += n.step == 0 ? 1 : 0;
    CHECK(chordNotesAtStart == 4);
    // Disco 的貝斯：C2 和 C3 交替（差一個八度）
    Project disco(kSamples);
    const Pattern& d    = disco.getPattern(templates::load(disco, "disco"));
    const InstrumentTrack& discoBass = d.getTrack(d.getTrackCount() - 1);
    CHECK(discoBass.rowToMidi(discoBass.getNotes()[0].row) == 36 && discoBass.rowToMidi(discoBass.getNotes()[1].row) == 48);
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Every template loads", testEveryTemplateLoads},
        {"Template details", testDetails},
        {"Template melody lines", testMelodyLines},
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
