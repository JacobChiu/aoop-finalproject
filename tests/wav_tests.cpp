// WavExporter 單元測試（組員 B）。執行：ctest 或直接跑 wav_tests
//
// 內建音色都是 44.1 kHz 單聲道，所以可以一個取樣點一個取樣點比對：
// 「第 n 個輸出取樣」應該剛好等於「音色的第 n 個取樣 × 音量 × 力度」。
#include "core/PlaybackEngine.h"
#include "core/Project.h"
#include "export/WavExporter.h"

#include <SFML/Audio/SoundBuffer.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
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

constexpr int kRate = 44100;
// 音量 80、力度 127 的實際倍數（GM / DLS 曲線：(80/100)² × (127/127)²）
const float kFullGain = InstrumentTrack::gainFor(80.f, 127);

// 取得第 frame 個取樣點的左聲道
int left(const std::vector<std::int16_t>& pcm, std::size_t frame) { return pcm[frame * 2]; }

std::size_t frameCount(const std::vector<std::int16_t>& pcm) { return pcm.size() / 2; }

bool silentBetween(const std::vector<std::int16_t>& pcm, std::size_t from, std::size_t to) {
    for (std::size_t f = from; f < std::min(to, frameCount(pcm)); ++f) {
        if (pcm[f * 2] != 0 || pcm[f * 2 + 1] != 0) return false;
    }
    return true;
}

sf::SoundBuffer loadSample(const std::string& name) {
    sf::SoundBuffer buffer;
    if (!buffer.loadFromFile(std::filesystem::u8path(kSamples + "/" + name))) {
        std::cerr << "  cannot load " << name << "\n";
    }
    return buffer;
}

// 輸出的第 offset + i 個取樣點 == 音色第 i 個取樣 × gain（允許 1 的捨入誤差）
bool matchesSample(const std::vector<std::int16_t>& pcm, std::size_t offset, const sf::SoundBuffer& sample,
                   float gain, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        const long expected = std::lround(sample.getSamples()[i] * gain);
        if (std::abs(left(pcm, offset + i) - expected) > 1 || pcm[(offset + i) * 2 + 1] != left(pcm, offset + i)) {
            return false;
        }
    }
    return true;
}

Project emptyProject() {
    Project project(kSamples);   // 120 BPM：一格 0.125 秒 = 5512.5 個取樣點，一小節 2 秒
    return project;
}

void testEmptyBar() {
    const std::vector<std::int16_t> pcm = WavExporter().render(emptyProject());
    CHECK(frameCount(pcm) == 2u * kRate);   // 一小節，沒有聲音也沒有尾巴
    CHECK(silentBetween(pcm, 0, frameCount(pcm)));
}

void testSingleKick() {
    Project project = emptyProject();
    project.getPattern(0).getTrack(0).setStepActive(4, true);   // 第 5 格 = 0.5 秒
    const sf::SoundBuffer kick = loadSample("kick.wav");
    const std::vector<std::int16_t> pcm = WavExporter().render(project);
    CHECK(frameCount(pcm) == 2u * kRate);                       // 0.5 + 0.45 秒，還在一小節裡
    CHECK(silentBetween(pcm, 0, kRate / 2));
    CHECK(matchesSample(pcm, kRate / 2, kick, kFullGain, kick.getSampleCount() - 1));   // 音量 80、力度 127 → (0.8)² = 0.64
    CHECK(silentBetween(pcm, kRate / 2 + kick.getSampleCount(), frameCount(pcm)));
}

void testVelocityAndTail() {
    Project project = emptyProject();
    Step&   step    = project.getPattern(0).getTrack(0).getStep(15);   // 最後一格：1.875 秒
    step.setActive(true);
    step.setVelocity(64);
    project.getPattern(0).getTrack(0).setVolume(100.f);
    const sf::SoundBuffer kick = loadSample("kick.wav");
    const std::vector<std::int16_t> pcm = WavExporter().render(project);
    const std::size_t start = static_cast<std::size_t>(std::llround(1.875 * kRate));
    // 歌曲 2 秒結束，但最後一下要讓它響完 → 檔案變長
    CHECK(frameCount(pcm) == start + kick.getSampleCount() - 1 || frameCount(pcm) == start + kick.getSampleCount());
    CHECK(matchesSample(pcm, start, kick, InstrumentTrack::gainFor(100.f, 64), kick.getSampleCount() - 1));
}

void testChoke() {
    Project project = emptyProject();
    InstrumentTrack& kick = project.getPattern(0).getTrack(0);
    kick.setStepActive(0, true);
    kick.setStepActive(1, true);   // 0.125 秒後再打一下：前一下被切掉，不是疊在一起
    const sf::SoundBuffer sample = loadSample("kick.wav");
    const std::vector<std::int16_t> pcm = WavExporter().render(project);
    const std::size_t second = static_cast<std::size_t>(std::llround(0.125 * kRate));
    const std::size_t fade   = static_cast<std::size_t>(std::llround(InstrumentTrack::kVoiceFadeSeconds * kRate));
    CHECK(matchesSample(pcm, 0, sample, kFullGain, second));
    // 前一下不是瞬間切掉：20 ms 內從原本的音量直線降到 0（跟新的一下疊在一起）
    const std::size_t mid      = second + fade / 2;
    const float       release  = 1.f - static_cast<float>((static_cast<double>(mid) / kRate - 0.125) / InstrumentTrack::kVoiceFadeSeconds);
    CHECK(release > 0.45f && release < 0.55f);
    const float       expected = kFullGain * (sample.getSamples()[mid - second] + release * sample.getSamples()[mid]);
    CHECK(std::abs(left(pcm, mid) - expected) <= 2.f);
    // 淡出結束後，只剩新的一下
    bool onlyNew = true;
    for (std::size_t i = fade + 1; i < 2000; ++i) {
        if (std::abs(left(pcm, second + i) - std::lround(sample.getSamples()[i] * kFullGain)) > 1) onlyNew = false;
    }
    CHECK(onlyNew);
}

void testMuteSoloAndSong() {
    Project  project = emptyProject();
    Pattern& p       = project.getPattern(0);
    p.getTrack(0).setStepActive(0, true);
    p.getTrack(0).setMuted(true);
    CHECK(silentBetween(WavExporter().render(project), 0, 4 * kRate));
    p.getTrack(0).setMuted(false);
    p.getTrack(1).setSoloed(true);   // 只聽 Snare，但 Snare 沒有格子
    CHECK(silentBetween(WavExporter().render(project), 0, 4 * kRate));
    p.getTrack(1).setSoloed(false);

    Pattern& b = project.addPattern("B");
    b.getTrack(1).setStepActive(0, true);
    for (int bar : {0, 1, 0}) project.getSong().appendBar(bar);
    const sf::SoundBuffer kick  = loadSample("kick.wav");
    const sf::SoundBuffer snare = loadSample("snare.wav");
    const std::vector<std::int16_t> pcm = WavExporter().render(project);
    CHECK(frameCount(pcm) == 6u * kRate);
    CHECK(matchesSample(pcm, 0, kick, kFullGain, 1000));
    CHECK(matchesSample(pcm, 2 * kRate, snare, kFullGain, 1000));
    CHECK(matchesSample(pcm, 4 * kRate, kick, kFullGain, 1000));
}

void testSwing() {
    Project project = emptyProject();
    project.setSwing(75);
    project.getPattern(0).getTrack(0).setStepActive(1, true);   // 第一格佔 75%：0.1875 秒才開始
    const std::vector<std::int16_t> pcm = WavExporter().render(project);
    const std::size_t start = static_cast<std::size_t>(std::llround(0.1875 * kRate));
    CHECK(silentBetween(pcm, 0, start));
    CHECK(matchesSample(pcm, start, loadSample("kick.wav"), kFullGain, 1000));
}

void testProbabilityIsRepeatable() {
    Project project = emptyProject();
    for (int s = 0; s < 16; ++s) {
        project.getPattern(0).getTrack(2).setStepActive(s, true);
        project.getPattern(0).getTrack(2).getStep(s).setProbability(50);
    }
    WavExporter a, b;
    a.setRandomSeed(7);
    b.setRandomSeed(7);
    CHECK(a.render(project) == b.render(project));
    for (int s = 0; s < 16; ++s) project.getPattern(0).getTrack(2).getStep(s).setProbability(0);
    CHECK(silentBetween(a.render(project), 0, 2 * kRate));
}

void testMelodyPitchAndLength() {
    Project          project = emptyProject();
    InstrumentTrack& bass    = project.getPattern(0).addTrack("Bass");
    bass.setKind(TrackKind::Melody);
    CHECK(bass.loadWavFile(kSamples + "/bass.wav"));
    bass.setVolume(100.f);
    bass.setRootNote(48);                        // bass.wav 是 C3
    bass.setOctave(3);                           // 最低的 C = C3
    bass.addNote(0, 12, 2, 127);                 // 高八度（播放速度 × 2），長 2 格 = 0.25 秒
    const sf::SoundBuffer sample = loadSample("bass.wav");
    const std::vector<std::int16_t> pcm = WavExporter().render(project);
    bool doubleSpeed = true;
    for (std::size_t i = 0; i < 1000; ++i) {
        if (std::abs(left(pcm, i) - sample.getSamples()[2 * i]) > 1) doubleSpeed = false;
    }
    CHECK(doubleSpeed);
    // 音符結束後照 release（預設 0.25 秒）淡出，然後安靜；淡出中聲音越來越小
    const double      release = bass.getRelease();
    const std::size_t end     = kRate / 4 + static_cast<std::size_t>(std::llround(release * kRate));
    CHECK(std::abs(left(pcm, kRate / 4 + 1)) > 0);
    CHECK(silentBetween(pcm, end + 1, frameCount(pcm)));
    auto peakIn = [&pcm](std::size_t from, std::size_t to) {
        int peak = 0;
        for (std::size_t i = from; i < to && i < frameCount(pcm); ++i) peak = std::max(peak, std::abs(left(pcm, i)));
        return peak;
    };
    const std::size_t noteEnd = kRate / 4;
    const std::size_t third   = static_cast<std::size_t>(release * kRate / 3);
    CHECK(peakIn(noteEnd + third, noteEnd + 2 * third) > 0);   // 放開之後還在響（不是瞬間切掉）

    // release 設短：跟原本一樣 20 ms 就停
    bass.setRelease(InstrumentTrack::kMinRelease);
    const std::vector<std::int16_t> shortRelease = WavExporter().render(project);
    CHECK(silentBetween(shortRelease, kRate / 4 + static_cast<std::size_t>(0.02 * kRate) + 1, frameCount(shortRelease)));
    bass.setRelease(99.0);
    CHECK(bass.getRelease() == InstrumentTrack::kMaxRelease);   // 夾住
}

void testEndOfFileFadesInsteadOfCutting() {
    Project          project = emptyProject();
    InstrumentTrack& longOne = project.getPattern(0).addTrack("Long");
    CHECK(longOne.loadWavFile(kSamples + "/instruments/pad.wav"));   // 3 秒的取樣
    longOne.setTune(-24);                                            // 降兩個八度：變成 12 秒，超過上限
    longOne.setStepActive(0, true);
    const std::vector<std::int16_t> pcm = WavExporter().render(project);
    // 長度到上限（一小節 + kTailSeconds），最後一個取樣是 0：淡出到底，沒有被硬切
    const double bar = 16 * PlaybackEngine::stepDurationSeconds(project.getBpm());
    CHECK(frameCount(pcm) == static_cast<std::size_t>(std::ceil((bar + WavExporter::kTailSeconds) * kRate)));
    CHECK(left(pcm, frameCount(pcm) - 1) == 0);
    int nearEnd = 0;
    for (std::size_t i = frameCount(pcm) - kRate / 2; i < frameCount(pcm) - kRate / 3; ++i) {
        nearEnd = std::max(nearEnd, std::abs(left(pcm, i)));
    }
    CHECK(nearEnd > 0);   // 淡出之前還在響
}

void testLoudMixIsScaledNotClipped() {
    Project project = emptyProject();
    Pattern& p      = project.getPattern(0);
    // 同一格疊 6 條 Kick、音量全開：加起來一定超過 16-bit
    for (int t = 0; t < 4; ++t) p.getTrack(t).loadWavFile(kSamples + "/kick.wav");
    for (int i = 0; i < 2; ++i) p.addTrack("Kick").loadWavFile(kSamples + "/kick.wav");
    for (int t = 0; t < p.getTrackCount(); ++t) {
        p.getTrack(t).setVolume(100.f);
        p.getTrack(t).setStepActive(0, true);
    }
    const std::vector<std::int16_t> pcm = WavExporter().render(project);
    int peak = 0, atLimit = 0;
    for (std::int16_t v : pcm) {
        peak = std::max(peak, std::abs(static_cast<int>(v)));
        atLimit += std::abs(static_cast<int>(v)) >= 32767;
    }
    CHECK(peak > 30000 && peak < 32767);   // 調小到剛好放得下
    CHECK(atLimit == 0);                   // 沒有被削掉的取樣
    // 形狀不變：和一條 Kick 成正比
    const sf::SoundBuffer kick = loadSample("kick.wav");
    const float ratio = static_cast<float>(left(pcm, 500)) / kick.getSamples()[500];
    CHECK(std::abs(static_cast<float>(left(pcm, 2000)) - ratio * kick.getSamples()[2000]) < 3.f);
}

void testWavFile() {
    Project project = emptyProject();
    project.getPattern(0).getTrack(0).setStepActive(0, true);
    std::ostringstream out(std::ios::binary);
    WavExporter        exporter;
    exporter.write(project, out);
    const std::string data = out.str();
    auto le = [&](std::size_t pos, int bytes) {
        std::uint32_t v = 0;
        for (int i = bytes - 1; i >= 0; --i) v = (v << 8) | static_cast<unsigned char>(data[pos + i]);
        return v;
    };
    CHECK(data.compare(0, 4, "RIFF") == 0 && data.compare(8, 8, "WAVEfmt ") == 0);
    CHECK(le(4, 4) == data.size() - 8);
    CHECK(le(20, 2) == 1 && le(22, 2) == 2 && le(24, 4) == 44100 && le(34, 2) == 16);
    CHECK(data.compare(36, 4, "data") == 0 && le(40, 4) == data.size() - 44);
    CHECK(le(40, 4) == 2u * kRate * 4);
    // 讀回來是 SFML 也認得的音檔
    sf::SoundBuffer back;
    CHECK(back.loadFromMemory(data.data(), data.size()));
    CHECK(back.getChannelCount() == 2 && back.getSampleRate() == 44100);
    CHECK(back.getSampleCount() == 2u * kRate * 2);
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"WAV empty bar", testEmptyBar},
        {"WAV single kick", testSingleKick},
        {"WAV velocity and tail", testVelocityAndTail},
        {"WAV choke", testChoke},
        {"WAV mute / solo / song", testMuteSoloAndSong},
        {"WAV swing", testSwing},
        {"WAV probability is repeatable", testProbabilityIsRepeatable},
        {"WAV melody pitch and length", testMelodyPitchAndLength},
        {"WAV end of file fades instead of cutting", testEndOfFileFadesInsteadOfCutting},
        {"WAV loud mix is scaled, not clipped", testLoudMixIsScaledNotClipped},
        {"WAV file header", testWavFile},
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
