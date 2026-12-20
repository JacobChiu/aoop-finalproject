// 內建旋律樂器（Instruments）單元測試（組員 B）。執行：ctest 或直接跑 instrument_tests
#include "core/Instruments.h"
#include "core/Project.h"
#include "export/JsonExporter.h"

#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <set>
#include <sstream>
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

void testCatalog() {
    const std::vector<instruments::Instrument> list = instruments::loadCatalog(kSamples);
    CHECK(list.size() >= 2);
    std::set<std::string> ids;
    for (const instruments::Instrument& item : list) {
        CHECK(ids.insert(item.id).second);   // id 不重複
        CHECK(!item.name.empty());
        CHECK(item.rootNote >= 0 && item.rootNote <= 127);
        CHECK(item.octave >= InstrumentTrack::kMinOctave && item.octave <= InstrumentTrack::kMaxOctave);
        CHECK(item.gmProgram >= 0 && item.gmProgram <= 127);
        CHECK(item.release >= InstrumentTrack::kMinRelease && item.release <= InstrumentTrack::kMaxRelease);
        // piano roll 一開始的兩個八度要包含 root 附近：變調不超過一個八度多一點才自然
        const int low = (item.octave + 1) * 12;
        CHECK(item.rootNote >= low - 12 && item.rootNote <= low + InstrumentTrack::kNoteRows + 12);
        InstrumentTrack t("T");   // 每個樂器的音檔都真的讀得到
        CHECK(t.loadWavFile(kSamples + "/" + item.relativePath));
    }
    const instruments::Instrument* bass = instruments::find(kSamples, "bass");
    CHECK(bass != nullptr && bass->relativePath == "bass.wav");   // "../bass.wav" 正規化
    CHECK(bass != nullptr && bass->rootNote == 48 && bass->octave == 2);
    CHECK(bass != nullptr && bass->category == instruments::Category::Bass);
    CHECK(instruments::find(kSamples, "no-such-instrument") == nullptr);
    CHECK(instruments::loadCatalog(kSamples + "/no-such-folder").empty());
    CHECK(std::string(instruments::categoryId(instruments::Category::Mallets)) == "mallets");
}

void testBrokenEntriesAreSkipped() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "drum_instrument_tests";
    fs::create_directories(dir / "instruments");
    std::ofstream(dir / "instruments" / "instruments.json") << R"({ "instruments": [
        { "id": "ok", "name": "OK", "category": "keys", "file": "ok.wav" },
        { "id": "no-file", "category": "keys" },
        { "id": "bad-category", "category": "drums", "file": "x.wav" },
        { "id": "bad-root", "category": "keys", "file": "x.wav", "root": "C4" }
    ] })";
    const auto list = instruments::loadCatalog(dir.u8string());
    CHECK(list.size() == 1 && list[0].id == "ok");
    CHECK(list.size() == 1 && list[0].rootNote == 60 && list[0].octave == 3);   // 沒寫就用預設值

    std::ofstream(dir / "instruments" / "instruments.json") << "{ this is not json";
    CHECK(instruments::loadCatalog(dir.u8string()).empty());
    fs::remove_all(dir);
}

void testAddToPattern() {
    Project  project(kSamples);
    Pattern& p = project.getPattern(0);
    const instruments::Instrument* bass = instruments::find(kSamples, "bass");
    CHECK(bass != nullptr);
    if (bass == nullptr) return;
    const int index = instruments::addTo(p, *bass, kSamples);
    CHECK(index == 4 && p.getTrackCount() == 5);
    const InstrumentTrack& track = p.getTrack(index);
    CHECK(track.isMelody());
    CHECK(track.getTrackName() == "Bass");
    CHECK(track.getRootNote() == 48 && track.getOctave() == 2);
    CHECK(track.hasSample());
    CHECK(instruments::findByTrack(track, kSamples) == bass);
    CHECK(track.getRelease() == bass->release);   // release 跟著樂器
    // 管風琴放開就停、馬林巴放開還會響
    const instruments::Instrument* organ   = instruments::find(kSamples, "pipe_organ");
    const instruments::Instrument* marimba = instruments::find(kSamples, "marimba");
    CHECK(organ != nullptr && marimba != nullptr && organ->release < 0.1 && marimba->release >= 1.0);
    CHECK(instruments::findByTrack(p.getTrack(0), kSamples) == nullptr);   // 鼓不是樂器

    // 存檔：內建樂器用相對路徑，讀回來還認得
    std::stringstream file;
    JsonExporter().write(project, file);
    CHECK(file.str().find("\"builtinSample\": \"bass.wav\"") != std::string::npos);
    CHECK(file.str().find("\"release\": 0.3") != std::string::npos);   // 存檔記住 release
    const Project loaded = JsonExporter().read(file, kSamples);
    CHECK(instruments::findByTrack(loaded.getPattern(0).getTrack(4), kSamples) == bass);
    CHECK(loaded.getPattern(0).getTrack(4).getRelease() == bass->release);
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Instrument catalog from instruments.json", testCatalog},
        {"Broken instrument entries are skipped", testBrokenEntriesAreSkipped},
        {"Add an instrument to a pattern", testAddToPattern},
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
