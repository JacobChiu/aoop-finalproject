// 音色調整（Tune / Decay / Pan）單元測試（組員 B）。執行：ctest 或直接跑 sound_tests
//
// 現場播放要有喇叭才聽得到，所以這裡檢查兩件事：
//  1. InstrumentTrack 的數值與淡出曲線（現場播放用的就是這些函式）
//  2. WAV 匯出的結果（逐個取樣點比對），存檔 / 讀檔、複製 Pattern 都會帶著這些設定
#include "core/Project.h"
#include "export/JsonExporter.h"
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

int left(const std::vector<std::int16_t>& pcm, std::size_t frame) { return pcm[frame * 2]; }
int right(const std::vector<std::int16_t>& pcm, std::size_t frame) { return pcm[frame * 2 + 1]; }

sf::SoundBuffer loadSample(const std::string& name) {
    sf::SoundBuffer buffer;
    if (!buffer.loadFromFile(std::filesystem::u8path(kSamples + "/" + name))) std::cerr << "  cannot load " << name << "\n";
    return buffer;
}

// 只開 Kick 第 1 格、音量 100 的專案
Project kickProject() {
    Project project(kSamples);
    project.getPattern(0).getTrack(0).setStepActive(0, true);
    project.getPattern(0).getTrack(0).setVolume(100.f);
    return project;
}

void testValuesAreClamped() {
    InstrumentTrack t("T");
    CHECK(t.getTune() == 0 && t.getDecay() == 100 && t.getPan() == 0 && t.getChokeGroup() == 0);
    t.setTune(99);
    t.setDecay(0);
    t.setPan(-500);
    t.setChokeGroup(9);
    CHECK(t.getTune() == 12 && t.getDecay() == 5 && t.getPan() == -100 && t.getChokeGroup() == 3);
    t.setTune(12);
    CHECK(std::abs(t.tuneRatio() - 2.f) < 1e-5f);   // 高八度 = 兩倍速
    t.setTune(-12);
    CHECK(std::abs(t.tuneRatio() - 0.5f) < 1e-5f);
}

void testEnvelope() {
    CHECK(InstrumentTrack::decayEnvelope(0.0, 1.0) == 1.f);
    CHECK(InstrumentTrack::decayEnvelope(0.5, 1.0) == 1.f);           // 前半段不變
    CHECK(std::abs(InstrumentTrack::decayEnvelope(0.75, 1.0) - 0.5f) < 1e-5f);   // 後半段直線淡出
    CHECK(InstrumentTrack::decayEnvelope(1.0, 1.0) == 0.f);
    CHECK(InstrumentTrack::decayEnvelope(2.0, 1.0) == 0.f);

    InstrumentTrack t("Kick");
    CHECK(t.loadWavFile(kSamples + "/kick.wav"));
    const double length = t.getSampleDuration();
    CHECK(std::abs(t.decayLimit(1.f) - length) < 1e-6);
    t.setDecay(50);
    CHECK(std::abs(t.decayLimit(1.f) - length * 0.5) < 1e-6);
    CHECK(std::abs(t.decayLimit(2.f) - length * 0.25) < 1e-6);         // 兩倍速播放，響的時間也減半
}

void testTuneInWav() {
    Project project = kickProject();
    project.getPattern(0).getTrack(0).setTune(12);
    const sf::SoundBuffer kick = loadSample("kick.wav");
    const std::vector<std::int16_t> pcm = WavExporter().render(project);
    bool doubleSpeed = true;
    for (std::size_t i = 0; i < 2000; ++i) {
        if (std::abs(left(pcm, i) - kick.getSamples()[2 * i]) > 1) doubleSpeed = false;
    }
    CHECK(doubleSpeed);
}

void testPanInWav() {
    Project project = kickProject();
    project.getPattern(0).getTrack(0).setPan(-100);   // 全左
    std::vector<std::int16_t> pcm = WavExporter().render(project);
    bool rightSilent = true, leftLoud = false;
    for (std::size_t i = 0; i < 3000; ++i) {
        rightSilent = rightSilent && right(pcm, i) == 0;
        leftLoud    = leftLoud || std::abs(left(pcm, i)) > 1000;
    }
    CHECK(rightSilent && leftLoud);

    project.getPattern(0).getTrack(0).setPan(50);      // 偏右：左邊剩一半
    pcm = WavExporter().render(project);
    const sf::SoundBuffer kick = loadSample("kick.wav");
    CHECK(std::abs(left(pcm, 500) - std::lround(kick.getSamples()[500] * 0.5f)) <= 1);
    CHECK(std::abs(right(pcm, 500) - kick.getSamples()[500]) <= 1);
}

void testDecayInWav() {
    Project          project = kickProject();
    InstrumentTrack& kick    = project.getPattern(0).getTrack(0);
    kick.setDecay(40);
    const double     limit   = kick.decayLimit(1.f);
    const std::vector<std::int16_t> pcm = WavExporter().render(project);
    const sf::SoundBuffer sample = loadSample("kick.wav");
    // 前半段和原本一樣；淡出區間變小聲；之後完全安靜
    CHECK(std::abs(left(pcm, 100) - sample.getSamples()[100]) <= 1);
    const auto fadeFrame = static_cast<std::size_t>(limit * 0.75 * kRate);
    CHECK(std::abs(left(pcm, fadeFrame)) <= std::abs(static_cast<int>(sample.getSamples()[fadeFrame])) / 2 + 2);
    bool silentAfter = true;
    for (std::size_t f = static_cast<std::size_t>(limit * kRate) + 2; f < pcm.size() / 2; ++f) {
        silentAfter = silentAfter && left(pcm, f) == 0;
    }
    CHECK(silentAfter);
}

void testSavedAndCopied() {
    Project          project = kickProject();
    InstrumentTrack& hat     = project.getPattern(0).getTrack(2);
    hat.setTune(-3);
    hat.setDecay(30);
    hat.setPan(40);
    hat.setChokeGroup(1);

    const Pattern copy = project.getPattern(0).duplicate("Copy");
    const InstrumentTrack& c = copy.getTrack(2);
    CHECK(c.getTune() == -3 && c.getDecay() == 30 && c.getPan() == 40 && c.getChokeGroup() == 1);

    std::stringstream file;
    JsonExporter().write(project, file);
    const std::string text = file.str();
    CHECK(text.find("\"tune\"") != std::string::npos && text.find("\"choke\"") != std::string::npos);
    const Project loaded = JsonExporter().read(file, kSamples);
    const InstrumentTrack& l = loaded.getPattern(0).getTrack(2);
    CHECK(l.getTune() == -3 && l.getDecay() == 30 && l.getPan() == 40 && l.getChokeGroup() == 1);
    const InstrumentTrack& untouched = loaded.getPattern(0).getTrack(1);   // 沒改的音軌：預設值
    CHECK(untouched.getTune() == 0 && untouched.getDecay() == 100 && untouched.getPan() == 0);
}

// 力度 / 音量曲線：GM / DLS 的 dB = 40 × log10(值 / 最大值)
void testVelocityCurve() {
    auto dB = [](float gain) { return 20.f * std::log10(gain); };
    CHECK(InstrumentTrack::gainFor(100.f, 127) == 1.f);
    CHECK(InstrumentTrack::gainFor(100.f, 0) == 0.f);
    CHECK(std::abs(dB(InstrumentTrack::gainFor(100.f, 64)) - 40.f * std::log10(64.f / 127.f)) < 0.01f);   // ≈ −11.9 dB
    CHECK(std::abs(dB(InstrumentTrack::gainFor(50.f, 127)) - (-12.04f)) < 0.01f);                         // 音量一半 ≈ −12 dB
    CHECK(InstrumentTrack::gainFor(150.f, 127) == 1.f);                                                    // 超出範圍會夾住
    float prev = 0.f;
    bool  rising = true;
    for (int v = 1; v <= 127; ++v) {
        const float g = InstrumentTrack::gainFor(100.f, v);
        rising = rising && g > prev;
        prev = g;
    }
    CHECK(rising);
    InstrumentTrack t("T");
    t.setVolume(80.f);
    CHECK(t.gainFor(127) == InstrumentTrack::gainFor(80.f, 127));
}

void testChoke() {
    Project  project(kSamples);
    Pattern& p    = project.getPattern(0);   // Kick, Snare, Hi-Hat, Clap
    InstrumentTrack& open = p.addTrack("Open Hat");
    CHECK(open.loadWavFile(kSamples + "/clap.wav"));   // 用比較長的聲音當 open hat
    CHECK(p.chokeTargets(2).empty());                 // 還沒分組：誰都不切
    p.getTrack(2).setChokeGroup(1);
    open.setChokeGroup(1);
    CHECK(p.chokeTargets(2) == std::vector<int>{4});
    CHECK(p.chokeTargets(4) == std::vector<int>{2});
    CHECK(p.chokeTargets(0).empty());

    // WAV：open hat 在第 1 格、closed hat 在第 2 格 → open 在 0.125 秒被切掉
    open.setVolume(100.f);
    open.setStepActive(0, true);
    p.getTrack(2).setStepActive(1, true);
    p.getTrack(2).setVolume(0.f);   // closed hat 本身無聲，剩下的就只看 open hat 有沒有被切
    const std::vector<std::int16_t> pcm = WavExporter().render(project);
    const auto cut = static_cast<std::size_t>(std::llround(0.125 * kRate));
    bool before = false, after = true;
    for (std::size_t f = 0; f < cut; ++f) before = before || left(pcm, f) != 0;
    // 被切掉後還有 20 ms 淡出（不會「喀」一聲），之後才完全安靜
    const auto fade = static_cast<std::size_t>(std::llround(InstrumentTrack::kVoiceFadeSeconds * kRate));
    for (std::size_t f = cut + fade + 1; f < cut + fade + 3000; ++f) after = after && left(pcm, f) == 0;
    CHECK(before && after);

    open.setChokeGroup(0);           // 不同組：open hat 繼續響
    const std::vector<std::int16_t> free = WavExporter().render(project);
    bool rings = false;
    for (std::size_t f = cut + 1; f < cut + 3000; ++f) rings = rings || left(free, f) != 0;
    CHECK(rings);
}

void testRatchetExport() {
    Project project = kickProject();
    project.getPattern(0).getTrack(0).getStep(0).setRatchet(2);   // 第 1 格連打 2 下：0 秒和 0.0625 秒
    project.getPattern(0).getTrack(0).setVolume(70.f);   // 兩下在淡出時會疊在一起；音量小一點，整首不會被壓小
    const float gain = InstrumentTrack::gainFor(70.f, 127);
    const sf::SoundBuffer kick = loadSample("kick.wav");
    const std::vector<std::int16_t> pcm = WavExporter().render(project);
    const auto second = static_cast<std::size_t>(std::llround(0.0625 * kRate));
    bool restarted = true;   // 第二下從頭開始（第一下在 20 ms 內淡出）
    const auto fade = static_cast<std::size_t>(std::llround(InstrumentTrack::kVoiceFadeSeconds * kRate));
    for (std::size_t i = fade + 1; i < fade + 1000; ++i) {
        restarted = restarted && std::abs(left(pcm, second + i) - std::lround(kick.getSamples()[i] * gain)) <= 1;
    }
    CHECK(restarted);

    std::stringstream file;
    JsonExporter().write(project, file);
    CHECK(file.str().find("\"ratchet\"") != std::string::npos);
    const Project loaded = JsonExporter().read(file, kSamples);
    CHECK(loaded.getPattern(0).getTrack(0).getStep(0).getRatchet() == 2);
    CHECK(loaded.getPattern(0).getTrack(0).getStep(1).getRatchet() == 1);
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"Tune / Decay / Pan are clamped", testValuesAreClamped},
        {"Decay envelope", testEnvelope},
        {"Tune in WAV export", testTuneInWav},
        {"Pan in WAV export", testPanInWav},
        {"Decay in WAV export", testDecayInWav},
        {"Saved, loaded and copied", testSavedAndCopied},
        {"Velocity / volume curve", testVelocityCurve},
        {"Choke groups", testChoke},
        {"Ratchet in WAV and save file", testRatchetExport},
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
