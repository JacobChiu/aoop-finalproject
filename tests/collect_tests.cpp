// SampleCollector 單元測試（組員 B）。執行：ctest 或直接跑 collect_tests
//
// 在暫存資料夾裡模擬：使用者從別的地方匯入 .wav → 存檔 → 把整個資料夾搬走 → 再打開
//
// 測試不會真的等時間經過：直接把「經過的秒數」餵給 update()，
// 所以整個測試一瞬間就跑完，而且每次結果都一樣。
// 時間都用 0.125、0.0625 這種二進位剛好表示得出來的數字，避免小數誤差。
#include "core/Project.h"
#include "export/JsonExporter.h"
#include "export/SampleCollector.h"

#include <filesystem>
#include <fstream>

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

namespace fs = std::filesystem;

// 每個測試用一個乾淨的暫存資料夾
fs::path freshFolder(const char* name) {
    const fs::path folder = fs::temp_directory_path() / "drum_collect_tests" / name;
    fs::remove_all(folder);
    fs::create_directories(folder);
    return folder;
}

// 把內建音檔複製到「使用者自己的資料夾」當作匯入的聲音
std::string userSound(const fs::path& folder, const char* builtin, const char* name) {
    fs::create_directories(folder);
    const fs::path target = folder / fs::u8path(name);   // u8path：Windows 上中文檔名才不會被當成舊的 ANSI 編碼
    fs::copy_file(fs::u8path(kSamples) / builtin, target, fs::copy_options::overwrite_existing);
    return target.generic_u8string();
}

std::string readText(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// 完整的存檔流程（和 App::saveProjectTo 一樣）
SampleCollector::Result save(Project& project, const fs::path& file) {
    const SampleCollector::Result result = SampleCollector::collect(project, file.generic_u8string());
    JsonExporter exporter;
    exporter.setProjectFolder(file.parent_path().generic_u8string());
    exporter.saveToFile(project, file.generic_u8string());
    return result;
}

void testCollectAndMove() {
    const fs::path root  = freshFolder("move");
    const std::string mine = userSound(root / "my sounds", "bass.wav", "我的大鼓.wav");
    Project project(kSamples);
    CHECK(project.getPattern(0).getTrack(0).loadWavFile(mine));

    const fs::path file = root / "work" / "my beat.json";
    fs::create_directories(file.parent_path());
    const SampleCollector::Result result = save(project, file);
    CHECK(result.copied == 1 && result.failed.empty());
    CHECK(SampleCollector::soundsFolderFor(file.generic_u8string()) == (root / "work" / "my beat_sounds").generic_u8string());
    CHECK(fs::exists(root / "work" / "my beat_sounds" / fs::u8path("我的大鼓.wav")));
    CHECK(fs::exists(fs::u8path(mine)));                                     // 原本的檔案還在
    CHECK(readText(file).find("\"sampleFile\": \"my beat_sounds/") != std::string::npos);   // 相對路徑
    CHECK(readText(file).find("my sounds") == std::string::npos);            // 不再記原本的位置
    CHECK(project.getPattern(0).getTrack(1).getWavFilePath() == kSamples + "/snare.wav");   // 內建的不動

    // 整個資料夾搬到別的地方、原本的聲音也刪掉：還是打得開、有聲音
    fs::rename(root / "work", root / "moved");
    fs::remove_all(root / "my sounds");
    std::vector<std::string> missing;
    const Project loaded = JsonExporter().loadFromFile((root / "moved" / "my beat.json").generic_u8string(), kSamples, &missing);
    CHECK(missing.empty());
    CHECK(loaded.getPattern(0).getTrack(0).hasSample());
    CHECK(fs::u8path(loaded.getPattern(0).getTrack(0).getWavFilePath()).lexically_normal() ==
          (root / "moved" / "my beat_sounds" / fs::u8path("我的大鼓.wav")).lexically_normal());
}

void testSameNameDifferentSounds() {
    const fs::path root = freshFolder("names");
    const std::string a = userSound(root / "a", "kick.wav", "kick.wav");
    const std::string b = userSound(root / "b", "snare.wav", "kick.wav");   // 同名、內容不同
    Project project(kSamples);
    Pattern& p = project.getPattern(0);
    CHECK(p.getTrack(0).loadWavFile(a));
    CHECK(p.getTrack(1).loadWavFile(b));
    CHECK(p.getTrack(2).loadWavFile(a));                                     // 同一個檔案用兩次
    const SampleCollector::Result result = save(project, root / "song.json");
    CHECK(result.copied == 2);
    const fs::path sounds = root / "song_sounds";
    CHECK(fs::exists(sounds / "kick.wav") && fs::exists(sounds / "kick (2).wav"));
    CHECK(p.getTrack(0).getWavFilePath() == p.getTrack(2).getWavFilePath());   // 共用同一份
    CHECK(p.getTrack(0).getWavFilePath() != p.getTrack(1).getWavFilePath());

    // 再存一次：已經在資料夾裡，不會再複製
    CHECK(save(project, root / "song.json").copied == 0);
}

void testSaveAsElsewhereAndOldFiles() {
    const fs::path root = freshFolder("saveas");
    const std::string mine = userSound(root / "src", "clap.wav", "clap mine.wav");
    Project project(kSamples);
    CHECK(project.getPattern(0).getTrack(3).loadWavFile(mine));
    save(project, root / "one" / "a.json");
    // 另存新檔到別的地方：聲音也複製到新位置，舊的那份不刪
    fs::create_directories(root / "two");
    CHECK(save(project, root / "two" / "b.json").copied == 1);
    CHECK(fs::exists(root / "two" / "b_sounds" / "clap mine.wav"));
    CHECK(fs::exists(root / "one" / "a_sounds" / "clap mine.wav"));

    // 舊格式：記完整路徑的檔案照樣打得開
    std::ofstream old(root / "old.json", std::ios::binary);
    old << R"({"app":"16-step-drum-machine","version":1,"bpm":120,"patterns":[{"name":"P","tracks":[{"name":"Clap","sampleFile":")"
        << mine << R"("}]}]})";
    old.close();
    std::vector<std::string> missing;
    const Project loaded = JsonExporter().loadFromFile((root / "old.json").generic_u8string(), kSamples, &missing);
    CHECK(missing.empty() && loaded.getPattern(0).getTrack(0).getWavFilePath() == mine);
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Collect sounds, move the folder, reopen", testCollectAndMove},
        {"Same name, different sounds", testSameNameDifferentSounds},
        {"Save as elsewhere; old files still open", testSaveAsElsewhereAndOldFiles},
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
