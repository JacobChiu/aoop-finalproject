// InstrumentTrack / Step 的音色與步進選項測試（組員 A）。執行：ctest 或直接跑 track_sound_tests
//
// 組員 B 在 InstrumentTrack 和 Step 加了很多功能（Tune / Decay / Pan / Filter、release、
// choke、mute / solo、機率、連打、條件觸發）。這裡測的是他的測試還沒涵蓋的部分。
#include "core/InstrumentTrack.h"
#include "core/Pattern.h"
#include "core/Project.h"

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

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Settings survive vector growth", testSettingsSurviveVectorGrowth},
        {"Settings survive move assignment", testSettingsSurviveMoveAssignment},
        {"Settings survive moveTrack and copies", testSettingsSurviveMoveTrackAndCopies},
        {"Relocating a sample keeps the sound", testRelocateSample},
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
