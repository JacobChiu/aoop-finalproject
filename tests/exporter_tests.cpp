// Exporter / JsonExporter 單元測試（組員 B）。執行：ctest 或直接跑 exporter_tests
#include "core/PlaybackEngine.h"
#include "export/Exporter.h"
#include "export/JsonExporter.h"

#include <SFML/System/Err.hpp>

#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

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

// 測試故意讀不存在的音檔時，SFML 會印出一堆錯誤訊息；在這個物件存在的期間先關掉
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

// 每個測試用自己的暫存資料夾，結束時刪掉
class TempDir {
public:
    explicit TempDir(const std::string& name)
        : path(fs::temp_directory_path() / fs::u8path("drum_exporter_tests_" + name)) {
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    std::string file(const std::string& name) const { return (path / fs::u8path(name)).u8string(); }
    fs::path    path;
};

std::string toJson(const Project& project) {
    std::ostringstream out;
    JsonExporter().write(project, out);
    return out.str();
}

Project fromJson(const std::string& text, const std::string& samplesDir = kSamples,
                 std::vector<std::string>* missing = nullptr) {
    std::istringstream in(text);
    return JsonExporter().read(in, samplesDir, missing);
}

// 比較兩個 Project 的所有內容
bool sameContent(const Project& a, const Project& b) {
    if (a.getBpm() != b.getBpm() || a.getPatternCount() != b.getPatternCount() ||
        a.getCurrentPatternIndex() != b.getCurrentPatternIndex() ||
        a.getSong().getBars() != b.getSong().getBars() || a.getSwing() != b.getSwing()) {
        return false;
    }
    for (int p = 0; p < a.getPatternCount(); ++p) {
        const Pattern& pa = a.getPattern(p);
        const Pattern& pb = b.getPattern(p);
        if (pa.getName() != pb.getName() || pa.getTrackCount() != pb.getTrackCount()) return false;
        for (int t = 0; t < pa.getTrackCount(); ++t) {
            const InstrumentTrack& ta = pa.getTrack(t);
            const InstrumentTrack& tb = pb.getTrack(t);
            if (ta.getTrackName() != tb.getTrackName() || ta.getVolume() != tb.getVolume() ||
                ta.isMuted() != tb.isMuted() || ta.isSoloed() != tb.isSoloed() ||
                ta.hasSample() != tb.hasSample()) {
                return false;
            }
            for (int s = 0; s < Pattern::kStepCount; ++s) {
                if (ta.isStepActive(s) != tb.isStepActive(s) ||
                    ta.getStep(s).getProbability() != tb.getStep(s).getProbability() ||
                    ta.getStep(s).getVelocity() != tb.getStep(s).getVelocity()) {
                    return false;
                }
            }
        }
    }
    return true;
}

// 一個內容豐富的專案：3 個 Pattern、不同音量 / 力度、一條沒有音色的音軌
Project makeRichProject() {
    Project project(kSamples);
    project.setBpm(133);
    project.setSwing(62);
    Pattern& first = project.getPattern(0);
    for (int s : {0, 4, 8, 12}) first.getTrack(0).setStepActive(s, true);
    first.getTrack(0).getStep(4).setVelocity(90);
    first.getTrack(0).getStep(8).setProbability(35);   // 機率格
    first.getTrack(1).setStepActive(4, true);
    first.getTrack(1).setStepActive(12, true);
    first.getTrack(2).setVolume(35.f);

    Pattern& chorus = project.duplicatePattern(0);
    chorus.setName("Chorus");
    chorus.getTrack(3).setStepActive(15, true);
    chorus.getTrack(3).getStep(15).setVelocity(40);
    chorus.getTrack(3).setMuted(true);     // Mute / Solo 也要存
    chorus.getTrack(1).setSoloed(true);

    Pattern& custom = project.addPattern("Break");
    custom.addTrack("Empty track").setStepActive(7, true);   // 沒有音色

    for (int p : {0, 0, 1, 2}) project.getSong().appendBar(p);   // 歌曲
    project.selectPattern(1);
    return project;
}

// ---------------------------------------------------------------------------
void testPolymorphism() {
    const JsonExporter json;
    const Exporter&    exporter = json;   // 用基底類別的參考操作：不需要知道實際格式
    CHECK(exporter.fileExtension() == "json");
    CHECK(!exporter.formatName().empty());

    std::ostringstream out;
    exporter.write(Project(kSamples), out);   // 呼叫到的是 JsonExporter::write（virtual）
    CHECK(out.str().rfind("{", 0) == 0);
    CHECK(out.str().find("\"16-step-drum-machine\"") != std::string::npos);
}

void testRoundTrip() {
    Project original = makeRichProject();
    original.getPattern(0).getTrack(0).getStep(4).setCondition(3, 4);   // 條件觸發也要存
    const std::string text     = toJson(original);

    std::vector<std::string> missing;
    const Project loaded = fromJson(text, kSamples, &missing);
    CHECK(missing.empty());
    CHECK(sameContent(original, loaded));
    CHECK(loaded.getBpm() == 133);
    CHECK(loaded.getSwing() == 62);
    CHECK(loaded.getPattern(0).getTrack(0).getStep(8).getProbability() == 35);
    CHECK(loaded.getPattern(0).getTrack(1).getStep(8).getProbability() == 100);
    CHECK(loaded.getPattern(0).getTrack(0).getStep(4).getConditionA() == 3);
    CHECK(loaded.getPattern(0).getTrack(0).getStep(4).getConditionB() == 4);
    CHECK(loaded.getPattern(0).getTrack(1).getStep(4).getConditionB() == 1);   // 沒設的還是 1:1
    CHECK(text.find("\"condition\"") != std::string::npos);
    CHECK(loaded.getPattern(1).getTrack(3).isMuted());
    CHECK(loaded.getPattern(1).getTrack(1).isSoloed());
    CHECK(!loaded.getPattern(0).getTrack(3).isMuted());
    CHECK(loaded.getCurrentPattern().getName() == "Chorus");
    // 內建音色的路徑字串要和 Pattern::makeDefault 建立的一模一樣（Windows 上曾經出現 '\\' 和 '/' 兩種寫法）
    CHECK(loaded.getPattern(0).getTrack(0).getWavFilePath() ==
          original.getPattern(0).getTrack(0).getWavFilePath());
    CHECK(loaded.getPattern(0).getTrack(0).getWavFilePath() == kSamples + "/kick.wav");
    CHECK(!loaded.getPattern(2).getTrack(4).hasSample());

    // 存兩次內容一樣（存檔是穩定的）
    CHECK(toJson(loaded) == text);
}

void testReadableFile() {
    Project project(kSamples);
    for (int s : {0, 4, 8, 12}) project.getPattern(0).getTrack(0).setStepActive(s, true);
    const std::string text = toJson(project);
    CHECK(text.find("\"steps\": \"x...x...x...x...\"") != std::string::npos);
    CHECK(text.find("\"builtinSample\": \"kick.wav\"") != std::string::npos);
    CHECK(text.find(kSamples) == std::string::npos);   // 內建音色不寫完整路徑
    CHECK(text.find("\"bpm\": 120") != std::string::npos);
}

void testBuiltinSamplesArePortable() {
    // 模擬「拿到另一台電腦」：內建音色放在不同的資料夾
    TempDir other("portable");
    fs::create_directories(other.path / "samples");
    for (const char* f : {"kick.wav", "snare.wav", "hihat.wav", "clap.wav"}) {
        fs::copy_file(fs::u8path(kSamples) / f, other.path / "samples" / f);
    }
    const std::string otherSamples = other.file("samples");

    std::vector<std::string> missing;
    const Project loaded = fromJson(toJson(makeRichProject()), otherSamples, &missing);
    CHECK(missing.empty());
    const InstrumentTrack& kick = loaded.getPattern(0).getTrack(0);
    CHECK(kick.hasSample());
    CHECK(fs::u8path(kick.getWavFilePath()) == fs::u8path(otherSamples) / "kick.wav");
    CHECK(loaded.getSamplesDir() == otherSamples);   // 之後按 New 也用新電腦的音色
}

void testExternalSampleKeepsFullPath() {
    TempDir dir("external");
    const std::string myWav = dir.file("my kick 音色.wav");   // 內建資料夾以外、檔名有空白和中文
    fs::copy_file(fs::u8path(kSamples) / "kick.wav", fs::u8path(myWav));

    Project project(kSamples);
    CHECK(project.getPattern(0).getTrack(0).loadWavFile(myWav));
    const std::string text = toJson(project);
    CHECK(text.find("\"sampleFile\"") != std::string::npos);

    const Project loaded = fromJson(text);
    CHECK(loaded.getPattern(0).getTrack(0).hasSample());
    CHECK(fs::u8path(loaded.getPattern(0).getTrack(0).getWavFilePath()) == fs::u8path(myWav));
}

void testMissingSamples() {
    const std::string text = R"({
        "app": "16-step-drum-machine", "version": 1, "bpm": 100,
        "patterns": [ { "name": "P", "tracks": [
            { "name": "Gone",  "builtinSample": "nope.wav", "steps": "x..............." },
            { "name": "Gone2", "sampleFile": "/no/such/folder/x.wav", "steps": ".x.............." },
            { "name": "Fine",  "builtinSample": "snare.wav" } ] } ] })";
    const QuietSfmlErrors    quiet;
    std::vector<std::string> missing;
    Project loaded = fromJson(text, kSamples, &missing);   // 找不到音檔不是錯誤
    CHECK(missing.size() == 2);
    const Pattern& p = loaded.getPattern(0);
    CHECK(!p.getTrack(0).hasSample() && p.getTrack(0).isStepActive(0));   // 步進還是有讀進來
    CHECK(!p.getTrack(1).hasSample() && p.getTrack(1).isStepActive(1));
    CHECK(p.getTrack(2).hasSample());
    CHECK(fromJson(text).getPatternCount() == 1);   // 不想知道哪些不見時可以傳 nullptr
}

void testFileWithChinesePath() {
    TempDir dir("中文路徑");
    const std::string path = dir.file("我的 節奏.json");

    Project project = makeRichProject();
    project.getPattern(0).setName("主歌");
    const JsonExporter json;
    json.saveToFile(project, path);
    CHECK(fs::exists(fs::u8path(path)));

    const Project loaded = json.loadFromFile(path, kSamples);
    CHECK(sameContent(project, loaded));
    CHECK(loaded.getPattern(0).getName() == "主歌");
}

void testErrors() {
    const auto fails = [](const std::string& text) {
        return throws<ProjectFileError>([&] { (void)fromJson(text); });
    };
    CHECK(fails("this is not json"));
    CHECK(fails("[1, 2, 3]"));
    CHECK(fails(R"({"app": "something-else", "version": 1, "patterns": []})"));
    CHECK(fails(R"({"app": "16-step-drum-machine", "version": 99, "patterns": [{}]})"));
    CHECK(fails(R"({"app": "16-step-drum-machine", "version": 1, "patterns": []})"));
    CHECK(fails(R"({"app": "16-step-drum-machine", "version": 1})"));
    CHECK(fails(R"({"app": "16-step-drum-machine", "version": 1, "bpm": "fast", "patterns": [{}]})"));
    CHECK(fails(R"({"app": "16-step-drum-machine", "version": 1, "patterns": [{"tracks": [5]}]})"));
    CHECK(fails(R"({"app": "16-step-drum-machine", "version": 1,
                    "patterns": [{"tracks": [{"name": "K", "velocity": "loud"}]}]})"));

    // 錯誤訊息要能直接給使用者看
    try {
        (void)fromJson("{ broken");
    } catch (const ProjectFileError& e) {
        CHECK(std::string(e.what()).find("not valid JSON") != std::string::npos);
    }

    const JsonExporter json;
    CHECK(throws<ProjectFileError>([&] { (void)json.loadFromFile("/no/such/file.json", kSamples); }));
    CHECK(throws<ProjectFileError>([&] { json.saveToFile(Project(kSamples), "/no/such/folder/a.json"); }));
}

void testLenientValues() {
    // 手動改過、數值超出範圍的檔案：盡量讀進來，數值自動修正
    const std::string text = R"({
        "app": "16-step-drum-machine", "version": 1, "bpm": 999, "currentPattern": 7,
        "patterns": [ { "name": "P", "tracks": [
            { "name": "K", "builtinSample": "kick.wav", "steps": "x.x",
              "velocity": [500, -3, 64] } ] } ] })";
    const Project loaded = fromJson(text);
    CHECK(loaded.getBpm() == Project::kMaxBpm);
    CHECK(loaded.getCurrentPatternIndex() == 0);
    const InstrumentTrack& k = loaded.getPattern(0).getTrack(0);
    CHECK(k.isStepActive(0) && !k.isStepActive(1) && k.isStepActive(2) && !k.isStepActive(3));
    CHECK(k.getStep(0).getVelocity() == 127);
    CHECK(k.getStep(1).getVelocity() == 0);
    CHECK(k.getStep(2).getVelocity() == 64);
    CHECK(k.getStep(3).getVelocity() == Step::kDefaultVelocity);
    CHECK(k.getVolume() == InstrumentTrack::kDefaultVolume);
}

// App 開檔時的做法：停止播放 → 用讀進來的 Project 取代原本的內容 → 播放引擎繼續可以用
void testOpenReplacesProjectUnderEngine() {
    Project        project(kSamples);
    PlaybackEngine engine(project);   // 引擎記住的是 project 這個變數
    engine.setMode(PlaybackEngine::Mode::PlayAll);
    engine.play();
    engine.update(1.0);

    Project loaded = fromJson(toJson(makeRichProject()));
    engine.stop();
    project = std::move(loaded);      // 同一個變數，內容換掉
    CHECK(project.getPatternCount() == 3);

    engine.play();                    // 播放全部：從第 1 個 Pattern 開始
    CHECK(engine.getPlayingPatternIndex() == 0);
    CHECK(engine.getLastSoundedTrackCount() == 1);   // 第 1 個 Pattern 的第 0 格只有 Kick
    engine.update(16 * PlaybackEngine::stepDurationSeconds(project.getBpm()));
    CHECK(engine.getPlayingPatternIndex() == 1);
    engine.stop();

    project = Project(kSamples);      // File → New project
    CHECK(project.getPatternCount() == 1);
    engine.play();
    CHECK(engine.isPlaying() && engine.getPlayingPatternIndex() == 0);
    engine.stop();
}

void testSong() {
    // 存檔、讀回來，歌曲一樣
    const Project loaded = fromJson(toJson(makeRichProject()));
    CHECK((loaded.getSong().getBars() == std::vector<int>{0, 0, 1, 2}));
    CHECK(toJson(makeRichProject()).find("\"song\": [") != std::string::npos);

    // 舊檔案沒有 song 欄位：空的歌
    const std::string base = R"({"app": "16-step-drum-machine", "version": 1,
                                 "patterns": [{"name": "A"}, {"name": "B"}])";
    CHECK(fromJson(base + "}").getSong().isEmpty());
    CHECK((fromJson(base + R"(, "song": [1, 0, 1]})").getSong().getBars() == std::vector<int>{1, 0, 1}));

    // 用到不存在的 Pattern：檔案壞了
    CHECK(throws<ProjectFileError>([&] { (void)fromJson(base + R"(, "song": [0, 2]})"); }));
    CHECK(throws<ProjectFileError>([&] { (void)fromJson(base + R"(, "song": [-1]})"); }));
    CHECK(throws<ProjectFileError>([&] { (void)fromJson(base + R"(, "song": ["A"]})"); }));

    // 超過上限的小節不讀
    std::string many = base + R"(, "song": [0)";
    for (int i = 1; i < Arrangement::kMaxBars + 10; ++i) many += ", 1";
    CHECK(fromJson(many + "]}").getSong().getBarCount() == Arrangement::kMaxBars);
}

// assets/examples/demo-song.json（上台 demo 的備案）一定要開得起來，而且音色都找得到
void testExampleSongLoads() {
    std::vector<std::string> missing;
    const Project project = JsonExporter().loadFromFile(std::string(DRUM_ASSETS_DIR) + "/examples/demo-song.json",
                                                        kSamples, &missing);
    CHECK(missing.empty());
    CHECK(project.getPatternCount() == 2);
    CHECK(project.getSong().getBarCount() == 8);
    CHECK(project.getSwing() > 50);
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Exporter polymorphism", testPolymorphism},
        {"JsonExporter round trip", testRoundTrip},
        {"JsonExporter readable file", testReadableFile},
        {"JsonExporter built-in samples are portable", testBuiltinSamplesArePortable},
        {"JsonExporter external sample keeps full path", testExternalSampleKeepsFullPath},
        {"JsonExporter missing samples", testMissingSamples},
        {"JsonExporter Chinese file path", testFileWithChinesePath},
        {"JsonExporter errors", testErrors},
        {"JsonExporter lenient values", testLenientValues},
        {"Open replaces project under the engine", testOpenReplacesProjectUnderEngine},
        {"JsonExporter song", testSong},
        {"Example demo song loads", testExampleSongLoads},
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
