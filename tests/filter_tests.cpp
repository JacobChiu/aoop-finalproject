// 每軌濾波器（Filter）單元測試（組員 B）。執行：ctest 或直接跑 filter_tests
#include "core/Filter.h"
#include "core/Project.h"
#include "export/JsonExporter.h"
#include "export/WavExporter.h"

#include <cmath>
#include <functional>
#include <iostream>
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

// 正弦波經過濾波器後，穩定下來的音量（RMS）相對原本的比例
double gainAt(int amount, double freq) {
    Filter filter;
    filter.set(amount, 44100.0);
    double in = 0.0, out = 0.0;
    for (int i = 0; i < 44100; ++i) {
        const float x = static_cast<float>(std::sin(2.0 * 3.14159265358979 * freq * i / 44100.0));
        const float y = filter.process(x);
        if (i > 4410) {   // 前 0.1 秒是濾波器的暫態，不算
            in += x * x;
            out += y * y;
        }
    }
    return std::sqrt(out / in);
}

void testCutoffMapping() {
    CHECK(Filter::cutoffFor(0) == 0.0);
    CHECK(std::abs(Filter::cutoffFor(-1) - 20000.0) < 2000.0);   // 低通剛轉一點點：幾乎全開
    CHECK(std::abs(Filter::cutoffFor(-100) - 150.0) < 1e-6);
    CHECK(std::abs(Filter::cutoffFor(100) - 4000.0) < 1e-6);
    CHECK(Filter::cutoffFor(-500) == Filter::cutoffFor(-100));    // 超出範圍：夾住
    for (int a = -99; a < 0; ++a) CHECK(Filter::cutoffFor(a) > Filter::cutoffFor(a - 1));   // 越往左越悶
    for (int a = 2; a <= 100; ++a) CHECK(Filter::cutoffFor(a) > Filter::cutoffFor(a - 1));  // 越往右越薄
    // 對數尺度：中間（-50）在 20 kHz 和 150 Hz 的幾何平均（約 1.7 kHz）
    CHECK(std::abs(Filter::cutoffFor(-50) - std::sqrt(20000.0 * 150.0)) < 1.0);
}

void testResponse() {
    CHECK(std::abs(gainAt(0, 5000.0) - 1.0) < 1e-6);     // 0 = 原封不動
    CHECK(gainAt(-80, 5000.0) < 0.05);                   // 低通：高音幾乎沒了
    CHECK(gainAt(-80, 80.0) > 0.9);                      // 低音還在
    CHECK(gainAt(80, 80.0) < 0.05);                      // 高通：低音沒了
    CHECK(gainAt(80, 12000.0) > 0.9);                    // 高音還在
    // 截止頻率上剛好是 -3 dB（Butterworth，Q = 0.707）
    CHECK(std::abs(gainAt(-50, Filter::cutoffFor(-50)) - std::sqrt(0.5)) < 0.03);
    Filter f;
    f.set(-60, 44100.0);
    CHECK(f.getAmount() == -60);
    f.process(1.f);
    f.reset();
    CHECK(f.process(0.f) == 0.f);   // reset 之後沒有殘留
}

double energy(const std::vector<std::int16_t>& pcm) {
    double sum = 0.0;
    for (std::int16_t v : pcm) sum += static_cast<double>(v) * v;
    return sum;
}

void testTrackFilterInExportAndSave() {
    Project          project(kSamples);
    InstrumentTrack& hat = project.getPattern(0).getTrack(2);   // Hi-Hat：幾乎都是高頻
    for (int i = 0; i < 16; i += 2) hat.setStepActive(i, true);
    const double open = energy(WavExporter().render(project));
    hat.setFilter(-90);   // 低通轉很多：hi-hat 應該幾乎聽不到
    CHECK(hat.getFilter() == -90);
    const double closed = energy(WavExporter().render(project));
    CHECK(closed < open * 0.1);
    hat.setFilter(300);
    CHECK(hat.getFilter() == Filter::kMaxAmount);   // 夾住
    hat.setFilter(-90);

    // 存檔、複製 Pattern 都要帶著
    std::stringstream file;
    JsonExporter().write(project, file);
    CHECK(file.str().find("\"filter\": -90") != std::string::npos);
    const Project loaded = JsonExporter().read(file, kSamples);
    CHECK(loaded.getPattern(0).getTrack(2).getFilter() == -90);
    CHECK(loaded.getPattern(0).getTrack(0).getFilter() == 0);
    project.duplicatePattern(0);
    CHECK(project.getPattern(1).getTrack(2).getFilter() == -90);
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Filter knob to cutoff", testCutoffMapping},
        {"Filter frequency response", testResponse},
        {"Track filter: WAV export, save, duplicate", testTrackFilterInExportAndSave},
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
