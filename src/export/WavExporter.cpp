#include "export/WavExporter.h"

#include "core/Filter.h"
#include "core/PlaybackEngine.h"
#include "core/Project.h"

#include <SFML/Audio/SoundBuffer.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <limits>
#include <map>
#include <random>

namespace {

// 一個「聲音事件」：哪個取樣、從第幾秒開始、最晚第幾秒要停、多大聲、變調多少
struct Hit {
    const sf::SoundBuffer* buffer = nullptr;
    double                 start  = 0.0;
    double                 end    = std::numeric_limits<double>::infinity();
    float                  gain   = 1.f;
    float                  pitch  = 1.f;
    long                   choke  = -1;   // 同一個 choke 號碼：後一下切掉前一下（-1 = 不切）
    double                 decay  = std::numeric_limits<double>::infinity();   // Decay：最多響幾秒（會淡出）
    float                  left   = 1.f;  // Pan：左右聲道的音量
    float                  right  = 1.f;
    int                    filter = 0;    // 音軌的 FILTER 旋鈕（和現場播放用同一個 Filter 類別）
    double                 release = InstrumentTrack::kVoiceFadeSeconds;   // 到 end 之後淡出幾秒
};

// 和現場播放（miniaudio 的 balance 模式）一樣：往右轉時左邊變小，往左轉時右邊變小
void applyPan(Hit& hit, int pan) {
    const float p = static_cast<float>(pan) / static_cast<float>(InstrumentTrack::kMaxPan);
    hit.left  = p > 0.f ? 1.f - p : 1.f;
    hit.right = p < 0.f ? 1.f + p : 1.f;
}

// 音軌的 Tune / Decay / Pan 套到這一下
void applyTrackSound(Hit& hit, const InstrumentTrack& track) {
    hit.pitch *= track.tuneRatio();
    if (track.getDecay() < InstrumentTrack::kMaxDecay) {
        hit.decay = track.decayLimit(hit.pitch);
    }
    applyPan(hit, track.getPan());
    hit.filter = track.getFilter();
}

// 這個取樣用 pitch 播放，自然響完要幾秒
double naturalLength(const Hit& hit) {
    const auto frames = static_cast<double>(hit.buffer->getSampleCount() / hit.buffer->getChannelCount());
    return frames / static_cast<double>(hit.buffer->getSampleRate()) / hit.pitch;
}

void putLE(std::ostream& out, std::uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) {
        out.put(static_cast<char>((value >> (8 * i)) & 0xFF));
    }
}

}  // namespace

std::string WavExporter::formatName() const { return "WAV audio"; }

std::string WavExporter::fileExtension() const { return "wav"; }

void WavExporter::setRandomSeed(unsigned int newSeed) {
    seed      = newSeed;
    seedIsSet = true;
}

std::vector<std::int16_t> WavExporter::render(const Project& project) const {
    const std::vector<int> bars  = barsToExport(project);
    const int              bpm   = project.getBpm();
    const int              swing = project.getSwing();
    constexpr int          kSteps = Pattern::kStepCount;

    // ---- 1. 每一格從第幾秒開始（和 PlaybackEngine 用同一個 swing 公式）----
    std::vector<double> stepStart;   // 第 bar * 16 + step 格
    double              time = 0.0;
    for (std::size_t bar = 0; bar < bars.size(); ++bar) {
        for (int s = 0; s < kSteps; ++s) {
            stepStart.push_back(time);
            time += PlaybackEngine::swungStepDuration(bpm, swing, s);
        }
    }
    const double songEnd = time;
    stepStart.push_back(songEnd);
    auto at = [&](std::size_t bar, int step) {
        return stepStart[std::min(bar * kSteps + static_cast<std::size_t>(step), stepStart.size() - 1)];
    };

    // ---- 2. 讀音色（同一個檔案只讀一次）----
    std::map<std::string, sf::SoundBuffer> buffers;
    auto bufferFor = [&](const InstrumentTrack& track) -> const sf::SoundBuffer* {
        if (!track.hasSample()) {
            return nullptr;
        }
        const std::string& path = track.getWavFilePath();
        auto               it   = buffers.find(path);
        if (it == buffers.end()) {
            sf::SoundBuffer buffer;
            // u8path：路徑是 UTF-8，Windows 上直接給字串會被當成 Big5，中文資料夾會丟例外
            if (!buffer.loadFromFile(std::filesystem::u8path(path)) || buffer.getSampleCount() == 0) {
                return nullptr;   // 讀不到：這條音軌就沒有聲音，和播放時一樣
            }
            it = buffers.emplace(path, std::move(buffer)).first;
        }
        return &it->second;
    };

    // ---- 3. 列出每一個聲音事件 ----
    std::mt19937                       rng(seedIsSet ? seed : std::random_device{}());
    std::uniform_int_distribution<int> dice(0, Step::kMaxProbability - 1);
    auto roll = [&](int percent) {
        if (percent >= Step::kMaxProbability) return true;
        if (percent <= 0) return false;
        return dice(rng) < percent;
    };

    std::vector<Hit> hits;
    std::map<int, int> loops;   // 條件觸發：每個 Pattern 播到第幾次了（跟現場播放一樣，從 0 算）
    for (std::size_t bar = 0; bar < bars.size(); ++bar) {
        const int      patternIndex = bars[bar];
        const Pattern& pattern      = project.getPattern(patternIndex);
        const int      loop         = loops[patternIndex]++;
        for (int t = 0; t < pattern.getTrackCount(); ++t) {
            const InstrumentTrack& track = pattern.getTrack(t);
            if (!pattern.isTrackAudible(t)) {
                continue;
            }
            const sf::SoundBuffer* buffer = bufferFor(track);
            if (buffer == nullptr) {
                continue;
            }
            if (!track.isMelody()) {
                for (int s = 0; s < kSteps; ++s) {
                    const Step& step = track.getStep(s);
                    if (step.getIsActive() && step.conditionMet(loop) && roll(step.getProbability())) {
                        // Ratchet：這一格平均分成幾下；每一下都是一個聲音事件（後一下會 choke 前一下）
                        const int    hitsInStep = step.getRatchet();
                        const double stepStartT = at(bar, s);
                        const double stepLength = at(bar, s + 1) - stepStartT;
                        for (int k = 0; k < hitsInStep; ++k) {
                            Hit hit;
                            hit.buffer = buffer;
                            hit.start  = stepStartT + stepLength * k / hitsInStep;
                            hit.gain   = track.gainFor(step.getVelocity());   // 和現場播放同一條力度曲線
                            // choke：同一條音軌一定互切；有 choke group 時，同一組的音軌也互切
                            const int group = track.getChokeGroup();
                            hit.choke = static_cast<long>(patternIndex) * 1000 + (group > 0 ? 500 + group : t);
                            applyTrackSound(hit, track);
                            hits.push_back(hit);
                        }
                    }
                }
                continue;
            }
            for (const Note& note : track.getNotes()) {
                Hit hit;
                hit.buffer = buffer;
                hit.start  = at(bar, note.step);
                hit.end    = at(bar, note.step + note.length);   // 音符多長就響多長
                hit.gain   = track.gainFor(note.velocity);
                hit.pitch  = std::pow(2.f, static_cast<float>(track.rowToMidi(note.row) - track.getRootNote()) / 12.f);
                hit.release = track.getRelease();   // 音符正常結束：照樂器的 release 淡出（和現場一樣）
                applyTrackSound(hit, track);
                hits.push_back(hit);
            }
        }
    }

    // ---- 4. choke：同一條鼓音軌，下一下開始時前一下停止 ----
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.start < b.start; });
    std::map<long, Hit*> lastHit;
    for (Hit& hit : hits) {
        if (hit.choke < 0) {
            continue;
        }
        if (auto it = lastHit.find(hit.choke); it != lastHit.end()) {
            it->second->end = std::min(it->second->end, hit.start);
        }
        lastHit[hit.choke] = &hit;
    }

    // ---- 5. 總長度：歌曲結束後讓聲音響完，最多 kTailSeconds 秒 ----
    double length = songEnd;
    for (const Hit& hit : hits) {
        length = std::max(length, std::min(hit.end + hit.release, hit.start + std::min(naturalLength(hit), hit.decay)));
    }
    // 還沒響完就到檔案結尾的聲音：最後 kEndFadeSeconds 一起淡出，不會在檔案結尾「喀」一聲斷掉
    const bool cutAtEnd = length > songEnd + kTailSeconds;
    length              = std::min(length, songEnd + kTailSeconds);
    const auto frames = static_cast<std::size_t>(std::ceil(length * kSampleRate));

    // ---- 6. 混音：每一個事件加進去（線性內插，處理變調與不同的取樣率）----
    std::vector<float> mix(frames * kChannels, 0.f);
    for (const Hit& hit : hits) {
        const sf::SoundBuffer& buffer    = *hit.buffer;
        const std::int16_t*    samples   = buffer.getSamples();
        const unsigned         srcCh     = buffer.getChannelCount();
        const std::size_t      srcFrames = static_cast<std::size_t>(buffer.getSampleCount()) / srcCh;
        const double           step      = static_cast<double>(buffer.getSampleRate()) / kSampleRate * hit.pitch;
        const auto             first     = static_cast<std::size_t>(std::llround(hit.start * kSampleRate));
        // 被切掉（同軌下一下 / Choke）的聲音：和現場一樣，從 end 起 20 ms 淡出；
        // 旋律音符正常結束：照樂器的 release 淡出
        const double           fade      = hit.release;
        const double           stopAt    = std::min({hit.end + fade, hit.start + hit.decay, length});
        const auto             last      = static_cast<std::size_t>(std::llround(stopAt * kSampleRate));
        double                 pos       = 0.0;
        // 每一下有自己的濾波器（現場播放也是每個聲音一個），左右聲道各一個
        std::array<Filter, kChannels> filters{};
        for (Filter& filter : filters) {
            filter.set(hit.filter, kSampleRate);
        }
        for (std::size_t f = first; f < std::min(last, frames); ++f, pos += step) {
            const auto i = static_cast<std::size_t>(pos);
            if (i + 1 >= srcFrames) {
                break;   // 取樣播完了
            }
            const float frac = static_cast<float>(pos - static_cast<double>(i));
            // Decay 的淡出：和現場播放用同一個 InstrumentTrack::decayEnvelope()
            const float env = std::isinf(hit.decay)
                                  ? 1.f
                                  : InstrumentTrack::decayEnvelope(static_cast<double>(f - first) / kSampleRate, hit.decay);
            const double t       = static_cast<double>(f) / kSampleRate;
            const float  release = t <= hit.end ? 1.f : static_cast<float>(std::max(0.0, 1.0 - (t - hit.end) / fade));
            for (unsigned c = 0; c < kChannels; ++c) {
                const unsigned    sc = std::min(c, srcCh - 1);   // 單聲道取樣：左右一樣
                const float       a  = samples[i * srcCh + sc];
                const float       b  = samples[(i + 1) * srcCh + sc];
                const float       side = c == 0 ? hit.left : hit.right;
                const float       raw  = filters[c].process(a + (b - a) * frac);
                mix[f * kChannels + c] += hit.gain * env * release * side * raw;
            }
        }
    }

    if (cutAtEnd) {
        const auto fadeFrames = std::min(frames, static_cast<std::size_t>(kEndFadeSeconds * kSampleRate));
        for (std::size_t i = 0; i < fadeFrames; ++i) {
            const float k = static_cast<float>(i) / static_cast<float>(fadeFrames);   // 最後一個 frame 是 0
            for (unsigned c = 0; c < kChannels; ++c) {
                mix[(frames - 1 - i) * kChannels + c] *= k;
            }
        }
    }

    // ---- 7. 太大聲就整首一起調小（不削波，聲音不會破掉）----
    float peak = 0.f;
    for (float v : mix) {
        peak = std::max(peak, std::abs(v));
    }
    constexpr float kCeiling = 32767.f * 0.98f;   // 留一點空間
    const float     scale    = peak > kCeiling ? kCeiling / peak : 1.f;
    std::vector<std::int16_t> pcm(mix.size());
    std::transform(mix.begin(), mix.end(), pcm.begin(), [scale](float v) {
        return static_cast<std::int16_t>(std::clamp(std::lround(v * scale), -32768L, 32767L));
    });
    return pcm;
}

void WavExporter::write(const Project& project, std::ostream& out) const {
    const std::vector<std::int16_t> pcm       = render(project);
    const auto                      dataBytes = static_cast<std::uint32_t>(pcm.size() * sizeof(std::int16_t));

    // WAV = "RIFF" 標頭 + "fmt " 區塊（格式）+ "data" 區塊（聲音），數字都是小端序
    out.write("RIFF", 4);
    putLE(out, 36 + dataBytes, 4);
    out.write("WAVE", 4);
    out.write("fmt ", 4);
    putLE(out, 16, 4);                                  // fmt 區塊長度
    putLE(out, 1, 2);                                   // 1 = PCM（沒有壓縮）
    putLE(out, kChannels, 2);
    putLE(out, kSampleRate, 4);
    putLE(out, kSampleRate * kChannels * 2, 4);         // 每秒幾個位元組
    putLE(out, kChannels * 2, 2);                       // 每個取樣點幾個位元組
    putLE(out, 16, 2);                                  // 16-bit
    out.write("data", 4);
    putLE(out, dataBytes, 4);
    for (std::int16_t sample : pcm) {
        putLE(out, static_cast<std::uint16_t>(sample), 2);
    }
    if (!out) {
        throw ProjectFileError("Could not write the WAV file.");
    }
}
