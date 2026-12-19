// 內建鼓組（Kit）單元測試（組員 B）。執行：ctest 或直接跑 kit_tests
//
// 測試不會真的等時間經過：直接把「經過的秒數」餵給 update()，
// 所以整個測試一瞬間就跑完，而且每次結果都一樣。
// 時間都用 0.125、0.0625 這種二進位剛好表示得出來的數字，避免小數誤差。
#include "core/Kit.h"
#include "core/Project.h"
#include "export/JsonExporter.h"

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

void testRoles() {
    using kit::Role;
    CHECK(kit::roleOf("Kick") == Role::Kick);
    CHECK(kit::roleOf("BD 2") == Role::Kick);
    CHECK(kit::roleOf("SNARE") == Role::Snare);
    CHECK(kit::roleOf("Hi-Hat") == Role::ClosedHat);
    CHECK(kit::roleOf("Open Hat") == Role::OpenHat);   // "open" 要先判斷，不然會被當成 closed
    CHECK(kit::roleOf("Clap") == Role::Clap);
    CHECK(kit::roleOf("Low Tom") == Role::Tom);
    CHECK(kit::roleOf("我的聲音") == Role::Unknown);
}

void testEveryKitHasItsSounds() {
    for (const kit::KitInfo& info : kit::builtInKits()) {
        const std::string id = info.id;
        CHECK(!kit::sampleFor(kSamples, id, kit::Role::Kick).empty());
        CHECK(!kit::sampleFor(kSamples, id, kit::Role::Snare).empty());
        CHECK(!kit::sampleFor(kSamples, id, kit::Role::ClosedHat).empty());
        CHECK(!kit::sampleFor(kSamples, id, kit::Role::Clap).empty());
        if (id != "default") {   // 預設鼓組沒有 open hat 和 tom
            CHECK(!kit::sampleFor(kSamples, id, kit::Role::OpenHat).empty());
            CHECK(!kit::sampleFor(kSamples, id, kit::Role::Tom).empty());
            InstrumentTrack t("T");
            CHECK(t.loadWavFile(kit::sampleFor(kSamples, id, kit::Role::Tom)));   // 真的是讀得到的音檔
        }
    }
    CHECK(kit::sampleFor(kSamples, "default", kit::Role::OpenHat).empty());
    CHECK(kit::sampleFor(kSamples, "808", kit::Role::Unknown).empty());
    CHECK(kit::sampleFor(kSamples, "no-such-kit", kit::Role::Kick).empty());
}

void testApply() {
    Project project(kSamples);
    project.addPattern("B");
    InstrumentTrack& mine = project.getPattern(0).addTrack("我的聲音");
    CHECK(mine.loadWavFile(kSamples + "/bass.wav"));
    const int changed = kit::apply(project, "909");
    CHECK(changed == 8);   // 兩個 Pattern × Kick / Snare / Hi-Hat / Clap
    CHECK(project.getPattern(1).getTrack(0).getWavFilePath() == kSamples + "/kits/909/kick.wav");
    CHECK(project.getPattern(0).getTrack(4).getWavFilePath() == kSamples + "/bass.wav");   // 認不出來：不動
    CHECK(kit::apply(project, "909") == 0);   // 已經是這套：不用重新讀
    CHECK(kit::apply(project, "default") == 8);
    CHECK(project.getPattern(0).getTrack(2).getWavFilePath() == kSamples + "/hihat.wav");
}

void testAddMissingAndChoke() {
    Project  project(kSamples);
    Pattern& p = project.getPattern(0);
    CHECK(kit::addMissing(p, kSamples, "808") == 2);   // Open Hat、Tom
    CHECK(p.getTrackCount() == 6);
    CHECK(p.getTrack(4).getTrackName() == "Open Hat" && p.getTrack(5).getTrackName() == "Tom");
    CHECK(p.getTrack(2).getChokeGroup() == 1 && p.getTrack(4).getChokeGroup() == 1);   // closed / open hat 自動互切
    CHECK(p.getTrack(0).getChokeGroup() == 0);
    CHECK(kit::addMissing(p, kSamples, "808") == 0);   // 已經都有了
    CHECK(kit::addMissing(p, kSamples, "default") == 0);

    // 存檔：鼓組的音檔用相對路徑（換一台電腦也找得到）
    std::stringstream file;
    JsonExporter().write(project, file);
    CHECK(file.str().find("kits/808/open_hat.wav") != std::string::npos);
    const Project loaded = JsonExporter().read(file, kSamples);
    CHECK(loaded.getPattern(0).getTrack(4).getWavFilePath() == kSamples + "/kits/808/open_hat.wav");
    CHECK(loaded.getPattern(0).getTrack(4).getChokeGroup() == 1);
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Kit roles from track names", testRoles},
        {"Every kit has its sounds", testEveryKitHasItsSounds},
        {"Apply a kit to the project", testApply},
        {"Add missing sounds, hats choke", testAddMissingAndChoke},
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
