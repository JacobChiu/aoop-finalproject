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
    CHECK(kit::roleOf("Bdrum loop") == Role::Unknown);   // 縮寫要是獨立的字才算
    CHECK(kit::roleOf("SNARE") == Role::Snare);
    CHECK(kit::roleOf("Hi-Hat") == Role::ClosedHat);
    CHECK(kit::roleOf("Open Hat") == Role::OpenHat);   // "open" 要先判斷，不然會被當成 closed
    CHECK(kit::roleOf("Clap") == Role::Clap);
    CHECK(kit::roleOf("Low Tom") == Role::LowTom);
    CHECK(kit::roleOf("Floor tom") == Role::LowTom);
    CHECK(kit::roleOf("Tom") == Role::Tom);
    CHECK(kit::roleOf("Hi Tom") == Role::HighTom);
    CHECK(kit::roleOf("Sidestick") == Role::Rim);
    CHECK(kit::roleOf("Ride Cymbal") == Role::Ride);   // ride 要在 cymbal 之前判斷
    CHECK(kit::roleOf("Cymbal") == Role::Crash);
    CHECK(kit::roleOf("Bongo Lo") == Role::LowConga);
    CHECK(kit::roleOf("Conga") == Role::HighConga);
    CHECK(kit::roleOf("Maracas") == Role::Shaker);
    CHECK(kit::roleOf("Guiro") == Role::Clave);
    CHECK(kit::roleOf("我的聲音") == Role::Unknown);

    // 角色 ↔ kit.json 的字，16 種都要能來回轉
    for (int i = 0; i < kit::kRoleCount; ++i) {
        const Role role = static_cast<Role>(i);
        CHECK(kit::roleFromId(kit::roleId(role)) == role);
    }
    CHECK(kit::roleFromId("hihat") == Role::ClosedHat);
    CHECK(kit::roleFromId("cowbell2") == Role::Unknown);
}

void testCatalog() {
    const std::vector<kit::KitInfo> kits = kit::loadCatalog(kSamples);
    CHECK(kits.size() >= 4);
    CHECK(kits.front().id == "default");   // 預設鼓組排第一
    for (std::size_t i = 2; i < kits.size(); ++i) {   // 其他照年份，沒有年份的放最後
        const int a = kits[i - 1].year == 0 ? 99999 : kits[i - 1].year;
        const int b = kits[i].year == 0 ? 99999 : kits[i].year;
        CHECK(a <= b);
    }
    for (const kit::KitInfo& info : kits) {
        CHECK(!info.name.empty());
        CHECK(info.find(kit::Role::Kick) != nullptr);   // 每套至少有大鼓和小鼓
        CHECK(info.find(kit::Role::Snare) != nullptr);
        for (const kit::Sound& sound : info.sounds) {   // kit.json 寫到的每個音檔都真的讀得到
            InstrumentTrack t("T");
            CHECK(t.loadWavFile(kit::sampleFor(kSamples, info.id, sound.role)));
        }
    }
    const kit::KitInfo* tr808 = kit::findKit(kSamples, "808");
    CHECK(tr808 != nullptr && tr808->year == 1980 && tr808->sounds.size() == 15);
    CHECK(tr808->decade() == 1980);
    CHECK(kits.front().decade() == 0);   // 預設鼓組沒有年份
    CHECK(kit::sampleFor(kSamples, "default", kit::Role::ClosedHat) == kSamples + "/hihat.wav");
    CHECK(kit::sampleFor(kSamples, "default", kit::Role::OpenHat).empty());
    CHECK(kit::sampleFor(kSamples, "808", kit::Role::Unknown).empty());
    CHECK(kit::sampleFor(kSamples, "no-such-kit", kit::Role::Kick).empty());
    CHECK(kit::loadCatalog(kSamples + "/no-such-folder").empty());
}

void testRoleFromSample() {
    Project  project(kSamples);
    Pattern& p = project.getPattern(0);
    // 內建音檔：看檔案決定角色，改了名字也認得
    p.getTrack(0).setTrackName("Boom");
    CHECK(kit::roleOfTrack(p.getTrack(0), kSamples) == kit::Role::Kick);
    CHECK(kit::roleOfTrack(p.getTrack(2), kSamples) == kit::Role::ClosedHat);   // 預設鼓組的 hihat.wav
    // 自己的音檔：不管叫什麼名字都不是鼓組的聲音
    InstrumentTrack& mine = p.addTrack("Kick 2");
    CHECK(mine.loadWavFile(kSamples + "/bass.wav"));
    CHECK(kit::roleOfTrack(mine, kSamples) == kit::Role::Unknown);
    // 還沒有音檔：看名字
    InstrumentTrack& empty = p.addTrack("Open Hat");
    CHECK(kit::roleOfTrack(empty, kSamples) == kit::Role::OpenHat);
    // 旋律音軌永遠不是鼓
    InstrumentTrack& melody = p.addTrack("Kick melody");
    melody.setKind(TrackKind::Melody);
    CHECK(kit::roleOfTrack(melody, kSamples) == kit::Role::Unknown);
}

void testApply() {
    Project project(kSamples);
    project.addPattern("B");
    InstrumentTrack& mine = project.getPattern(0).addTrack("Kick 2");   // 名字像大鼓，但是自己的音檔
    CHECK(mine.loadWavFile(kSamples + "/bass.wav"));
    project.getPattern(1).getTrack(0).setTrackName("Boom");   // 改過名字的大鼓
    const int changed = kit::apply(project, "909");
    CHECK(changed == 8);   // 兩個 Pattern × Kick / Snare / Hi-Hat / Clap
    CHECK(project.getPattern(1).getTrack(0).getWavFilePath() == kSamples + "/kits/909/kick.wav");
    CHECK(project.getPattern(1).getTrack(0).getTrackName() == "Boom");   // 只換聲音，不改名字
    CHECK(project.getPattern(0).getTrack(4).getWavFilePath() == kSamples + "/bass.wav");   // 自己的音檔不動
    CHECK(kit::apply(project, "909") == 0);   // 已經是這套：不用重新讀
    CHECK(kit::apply(project, "default") == 8);
    CHECK(project.getPattern(0).getTrack(2).getWavFilePath() == kSamples + "/hihat.wav");
}

int indexOfRole(const Pattern& p, kit::Role role) {
    for (int i = 0; i < p.getTrackCount(); ++i) {
        if (kit::roleOfTrack(p.getTrack(i), kSamples) == role) return i;
    }
    return -1;
}

void testUseKitBuildsTheLineup() {
    Project  project(kSamples);
    Pattern& p = project.getPattern(0);
    p.getTrack(0).setStepActive(0, true);   // 原本的大鼓有一個音符
    p.getTrack(0).getStep(0).setVelocity(90);
    const kit::KitInfo* tr808 = kit::findKit(kSamples, "808");

    const kit::UseResult r = kit::useKit(p, kSamples, "808");
    CHECK(r.replaced == 4);   // Kick / Snare / Hi-Hat / Clap 換成 808 的
    CHECK(r.added == static_cast<int>(tr808->sounds.size()) - 4);
    CHECK(r.removed == 0 && r.kept == 0);
    CHECK(p.getTrackCount() == static_cast<int>(tr808->sounds.size()));
    // 照 kit.json 的順序排，名字是 808 的叫法
    for (int i = 0; i < p.getTrackCount(); ++i) {
        CHECK(kit::roleOfTrack(p.getTrack(i), kSamples) == tr808->sounds[i].role);
        CHECK(p.getTrack(i).getTrackName() == tr808->sounds[i].name);
    }
    // 步驟和力度不動
    CHECK(p.getTrack(0).isStepActive(0) && p.getTrack(0).getStep(0).getVelocity() == 90);
    // closed / open hat 自動互切
    CHECK(p.getTrack(indexOfRole(p, kit::Role::ClosedHat)).getChokeGroup() == 1);
    CHECK(p.getTrack(indexOfRole(p, kit::Role::OpenHat)).getChokeGroup() == 1);
    // 再用一次同一套：什麼都不用換
    const kit::UseResult again = kit::useKit(p, kSamples, "808");
    CHECK(again.replaced == 0 && again.added == 0 && again.removed == 0);
    // 其他 Pattern 不動（addPattern 之後 p 就失效了，所以放最後）
    project.addPattern("B");
    CHECK(project.getPattern(1).getTrackCount() == 4);
    CHECK(project.getPattern(0).getTrackCount() == static_cast<int>(tr808->sounds.size()));
}

void testUseKitRemovesOnlyEmptyTracks() {
    Project  project(kSamples);
    Pattern& p = project.getPattern(0);
    kit::useKit(p, kSamples, "808");
    const int cowbell = indexOfRole(p, kit::Role::Cowbell);
    p.getTrack(cowbell).setStepActive(3, true);   // cowbell 有音符
    p.getTrack(indexOfRole(p, kit::Role::Kick)).setTrackName("Boom");   // 使用者改過名字
    InstrumentTrack& mine = p.addTrack("My loop");   // 自己的音檔
    CHECK(mine.loadWavFile(kSamples + "/bass.wav"));
    InstrumentTrack& melody = p.addTrack("Bass");
    melody.setKind(TrackKind::Melody);

    // 預設鼓組只有四個聲音：其他空的鼓聲刪掉，有音符的 cowbell 留著
    const kit::UseResult r = kit::useKit(p, kSamples, "default");
    CHECK(r.replaced == 4);
    CHECK(r.kept == 1);
    CHECK(r.removed == static_cast<int>(kit::findKit(kSamples, "808")->sounds.size()) - 5);
    CHECK(p.getTrackCount() == 4 + 1 + 2);   // 四個預設 + cowbell + 自己的 + 旋律
    CHECK(p.getTrack(0).getTrackName() == "Boom");   // 改過的名字不動
    CHECK(p.getTrack(0).getWavFilePath() == kSamples + "/kick.wav");
    CHECK(p.getTrack(2).getTrackName() == "Hi-Hat");
    CHECK(kit::roleOfTrack(p.getTrack(4), kSamples) == kit::Role::Cowbell);   // 鼓組以外的排在後面，順序不變
    CHECK(p.getTrack(4).getWavFilePath() == kSamples + "/kits/808/cowbell.wav");
    CHECK(p.getTrack(5).getTrackName() == "My loop" && p.getTrack(6).getTrackName() == "Bass");
    CHECK(kit::useKit(p, kSamples, "no-such-kit").replaced == 0);

    // 存檔：鼓組的音檔用相對路徑（換一台電腦也找得到）
    std::stringstream file;
    JsonExporter().write(project, file);
    CHECK(file.str().find("kits/808/cowbell.wav") != std::string::npos);
    const Project loaded = JsonExporter().read(file, kSamples);
    CHECK(loaded.getPattern(0).getTrack(4).getWavFilePath() == kSamples + "/kits/808/cowbell.wav");
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Kit roles from track names", testRoles},
        {"Kit catalog from kit.json", testCatalog},
        {"Role from the loaded sample", testRoleFromSample},
        {"Apply a kit to the project", testApply},
        {"Use a kit: full lineup in kit order", testUseKitBuildsTheLineup},
        {"Use a kit: only empty tracks are removed", testUseKitRemovesOnlyEmptyTracks},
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
