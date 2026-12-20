// Sample slicer 測試（組員 A）。執行：ctest 或直接跑 slicer_tests
//
// 測試自己產生一段已知內容的 loop：2 秒、立體聲、44100 Hz，第 k/8 的位置各有一下「鼓」。
#include "core/SampleSlicer.h"

#include <SFML/Audio/SoundBuffer.hpp>

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iostream>
#include <stdexcept>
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

constexpr unsigned    kRate   = 44100;
constexpr std::size_t kFrames = 2 * kRate;   // 2 秒
const fs::path        kTemp   = fs::temp_directory_path() / fs::u8path("slicer_tests 測試");

// 產生測試用的 .wav（UTF-8 路徑），回傳路徑
std::string writeWav(const std::string& name, const std::vector<std::int16_t>& samples, unsigned channels) {
    fs::create_directories(kTemp);
    const fs::path path = kTemp / fs::u8path(name);
    std::vector<sf::SoundChannel> map = channels == 1 ? std::vector<sf::SoundChannel>{sf::SoundChannel::Mono}
                                                       : std::vector<sf::SoundChannel>{sf::SoundChannel::FrontLeft,
                                                                                       sf::SoundChannel::FrontRight};
    sf::SoundBuffer buffer;
    if (!buffer.loadFromSamples(samples.data(), samples.size(), channels, kRate, map) || !buffer.saveToFile(path)) {
        throw std::runtime_error("could not write test file");
    }
    return path.u8string();
}

// 8 下鼓的 loop：第 k 下在 frame k*kFrames/8，每一下是 20 ms 的衰減方波
std::string makeLoop() {
    std::vector<std::int16_t> s(kFrames * 2, 0);
    for (int k = 0; k < 8; ++k) {
        const std::size_t at = kFrames * static_cast<std::size_t>(k) / 8;
        for (std::size_t f = 0; f < kRate / 50; ++f) {
            const double env = 1.0 - static_cast<double>(f) / (kRate / 50.0);
            const auto   v   = static_cast<std::int16_t>(((f / 20) % 2 ? 20000 : -20000) * env);
            s[(at + f) * 2]     = v;
            s[(at + f) * 2 + 1] = static_cast<std::int16_t>(-v);   // 右聲道相反，確認聲道沒被弄亂
        }
    }
    return writeWav("鼓 loop.wav", s, 2);
}

// ---------------------------------------------------------------------------
void testLoad() {
    SampleSlicer s;
    CHECK(!s.isLoaded());
    CHECK(s.getSliceCount() == 0);
    CHECK(!s.load(""));
    CHECK(!s.load((kTemp / "missing.wav").u8string()));
    CHECK(!s.isLoaded());

    const std::string loop = makeLoop();
    CHECK(s.load(loop));                  // 中文資料夾 / 檔名也能載入
    CHECK(s.isLoaded());
    CHECK(s.getSourceName() == "鼓 loop");
    CHECK(s.getSampleRate() == kRate);
    CHECK(s.getChannelCount() == 2);
    CHECK(s.getFrameCount() == kFrames);
    CHECK(std::abs(s.getDuration() - 2.0) < 1e-9);
    CHECK(s.getSliceCount() == 1);        // 剛載入：整段一塊
    CHECK(s.getMarkers()[0] == 0);
    CHECK(!s.load((kTemp / "missing.wav").u8string()));
    CHECK(s.getSourceName() == "鼓 loop");   // 載入失敗：原本的保留
}

void testPeaks() {
    SampleSlicer s;
    s.load(makeLoop());
    std::vector<float> lows, highs;
    s.computePeaks(160, lows, highs);     // 每 20 欄有一下鼓
    CHECK(lows.size() == 160 && highs.size() == 160);
    // 左右聲道相反 → 平均是 0；改用單聲道檔確認波形
    std::vector<std::int16_t> mono(kRate, 0);
    for (std::size_t f = kRate / 2; f < kRate / 2 + 441; ++f) mono[f] = 16384;
    SampleSlicer m;
    m.load(writeWav("mono.wav", mono, 1));
    m.computePeaks(100, lows, highs);
    CHECK(highs[50] > 0.45f && highs[50] < 0.55f);   // 0.5 秒處有一段 +0.5
    CHECK(highs[10] == 0.f && lows[10] == 0.f);       // 其他地方是靜音
    m.computePeaks(0, lows, highs);
    CHECK(lows.empty());
}

void testSliceEvenlyAndSteps() {
    SampleSlicer s;
    s.load(makeLoop());
    s.sliceEvenly(8);
    CHECK(s.getSliceCount() == 8);
    bool exact = true;
    for (int i = 0; i < 8; ++i) {
        exact = exact && s.sliceStart(i) == kFrames * static_cast<std::size_t>(i) / 8;
    }
    CHECK(exact);
    CHECK(s.sliceEnd(7) == kFrames);
    CHECK(s.stepOf(0) == 0 && s.stepOf(1) == 2 && s.stepOf(7) == 14);   // 一小節 16 格：每段隔 2 格
    s.sliceEvenly(16);
    CHECK(s.getSliceCount() == 16 && s.stepOf(15) == 15);
    s.sliceEvenly(99);
    CHECK(s.getSliceCount() == SampleSlicer::kMaxSlices);
    s.sliceEvenly(0);
    CHECK(s.getSliceCount() == 1);
    CHECK(s.sliceAt(0) == 0 && s.sliceAt(kFrames - 1) == 0);
    s.sliceEvenly(4);
    CHECK(s.sliceAt(kFrames / 4) == 1 && s.sliceAt(kFrames / 4 - 1) == 0 && s.sliceAt(kFrames - 1) == 3);

    std::vector<std::int16_t> tiny(400, 0);            // 不到 10 ms：一段都切不出來
    SampleSlicer t;
    t.load(writeWav("tiny.wav", tiny, 1));
    t.sliceEvenly(8);
    CHECK(t.getSliceCount() == 1);
}

void testMarkers() {
    SampleSlicer s;
    CHECK(s.addMarker(1000) == -1);                    // 還沒載入
    s.load(makeLoop());
    const std::size_t gap = s.secondsToFrame(SampleSlicer::kMinSliceSeconds);
    CHECK(s.addMarker(kFrames / 2) == 1);
    CHECK(s.addMarker(kFrames / 4) == 1);              // 插在中間，順序自動排好
    CHECK(s.getMarkers()[2] == kFrames / 2);
    CHECK(s.addMarker(kFrames / 2 + gap / 2) == -1);   // 離旁邊太近
    CHECK(s.addMarker(gap / 2) == -1);                 // 離開頭太近
    CHECK(s.addMarker(kFrames - gap / 2) == -1);       // 離結尾太近
    CHECK(s.addMarker(kFrames + 5) == -1);             // 超出範圍

    s.moveMarker(1, 10);                               // 拖到最前面：夾在 0 + gap
    CHECK(s.getMarkers()[1] == gap);
    s.moveMarker(1, kFrames);                          // 拖過頭：夾在下一個切點前面
    CHECK(s.getMarkers()[1] == kFrames / 2 - gap);
    s.moveMarker(2, kFrames * 2);                      // 最後一個：夾在結尾前面
    CHECK(s.getMarkers()[2] == kFrames - gap);
    CHECK(throws<std::out_of_range>([&] { s.moveMarker(0, 50); }));   // 第 0 個不能動
    CHECK(throws<std::out_of_range>([&] { s.moveMarker(9, 50); }));

    CHECK(!s.removeMarker(0));
    CHECK(s.removeMarker(1));
    CHECK(s.getSliceCount() == 2);
    CHECK(!s.removeMarker(5));
    CHECK(throws<std::out_of_range>([&] { (void)s.sliceStart(2); }));

    s.sliceEvenly(16);
    CHECK(s.addMarker(kFrames / 3) == -1);             // 已經 16 段：不能再加
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Load", testLoad},
        {"Waveform peaks", testPeaks},
        {"Slice evenly and map to steps", testSliceEvenlyAndSteps},
        {"Add, move and remove markers", testMarkers},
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
    std::error_code ec;
    fs::remove_all(kTemp, ec);
    std::cout << "\n" << checks << " checks, " << failures << " failure(s)\n";
    return failures == 0 ? 0 : 1;
}
