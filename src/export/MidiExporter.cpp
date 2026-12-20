#include "export/MidiExporter.h"

#include "core/Instruments.h"
#include "core/Kit.h"
#include "core/Pattern.h"
#include "core/Project.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <map>

// 標準 MIDI 檔（SMF）格式，第 1 型：
//   "MThd" 標頭（格式、幾軌、解析度） + 每一軌一個 "MTrk" 區塊。
//   MTrk 裡是一連串事件，每個事件前面寫「距離上一個事件幾個 tick」（可變長度數字）。
//   數字一律大端序（高位元組在前）。

namespace {

struct Event {
    int                       tick  = 0;
    int                       order = 0;   // 同一個 tick：先關音（0）再開音（1），連打才不會被自己關掉
    std::vector<std::uint8_t> bytes;
};

void put16(std::vector<std::uint8_t>& out, int value) {
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>(value & 0xFF));
}

void put32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) {
        out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFF));
    }
}

// 可變長度數字：每個位元組放 7 個 bit，最高 bit = 1 表示「後面還有」
void putVarLen(std::vector<std::uint8_t>& out, std::uint32_t value) {
    std::array<std::uint8_t, 5> buffer{};
    int                         count = 0;
    do {
        buffer[count++] = static_cast<std::uint8_t>(value & 0x7F);
        value >>= 7;
    } while (value > 0);
    while (count > 0) {
        --count;
        out.push_back(static_cast<std::uint8_t>(buffer[count] | (count > 0 ? 0x80 : 0)));
    }
}

Event meta(int tick, std::uint8_t type, const std::vector<std::uint8_t>& data) {
    Event e{tick, 0, {0xFF, type}};
    std::vector<std::uint8_t> length;
    putVarLen(length, static_cast<std::uint32_t>(data.size()));
    e.bytes.insert(e.bytes.end(), length.begin(), length.end());
    e.bytes.insert(e.bytes.end(), data.begin(), data.end());
    return e;
}

Event trackName(const std::string& name) {
    return meta(0, 0x03, std::vector<std::uint8_t>(name.begin(), name.end()));
}

void addNote(std::vector<Event>& events, int channel, int note, int velocity, int startTick, int endTick) {
    const auto ch  = static_cast<std::uint8_t>(channel & 0x0F);
    const auto key = static_cast<std::uint8_t>(std::clamp(note, 0, 127));
    const auto vel = static_cast<std::uint8_t>(std::clamp(velocity, 1, 127));   // 力度 0 在 MIDI 等於關音
    events.push_back(Event{startTick, 1, {static_cast<std::uint8_t>(0x90 | ch), key, vel}});
    events.push_back(Event{std::max(endTick, startTick + 1), 0, {static_cast<std::uint8_t>(0x80 | ch), key, 0}});
}

// 一軌：照時間排好 → 算出每個事件和前一個差幾個 tick → 包成 MTrk 區塊
std::vector<std::uint8_t> buildTrack(std::vector<Event> events) {
    std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
    });
    const int endTick = events.empty() ? 0 : events.back().tick;
    events.push_back(meta(endTick, 0x2F, {}));   // 這一軌結束

    std::vector<std::uint8_t> body;
    int                       last = 0;
    for (const Event& e : events) {
        putVarLen(body, static_cast<std::uint32_t>(e.tick - last));
        body.insert(body.end(), e.bytes.begin(), e.bytes.end());
        last = e.tick;
    }
    std::vector<std::uint8_t> chunk{'M', 'T', 'r', 'k'};
    put32(chunk, static_cast<std::uint32_t>(body.size()));
    chunk.insert(chunk.end(), body.begin(), body.end());
    return chunk;
}

std::string lowercase(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool contains(const std::string& text, const char* word) { return text.find(word) != std::string::npos; }

// 旋律音軌名稱 → General MIDI 音色（Program Change），讓匯出後一打開就是差不多的聲音
int programFor(const std::string& trackName) {
    const std::string name = lowercase(trackName);
    if (contains(name, "bass")) return 33;     // Electric Bass (finger)
    if (contains(name, "guitar")) return 25;   // Acoustic Guitar (steel)
    if (contains(name, "string")) return 48;   // String Ensemble
    if (contains(name, "pad")) return 88;      // Pad (new age)
    if (contains(name, "lead") || contains(name, "synth")) return 80;   // Lead (square)
    return 0;                                  // Acoustic Grand Piano
}

// 旋律音軌的頻道：0~15 跳過第 10 頻道（鼓）。超過 15 條就輪流共用
int melodyChannel(int index) {
    const int channel = index % 15;
    return channel >= MidiExporter::kDrumChannel ? channel + 1 : channel;
}

}  // namespace

std::string MidiExporter::formatName() const { return "Standard MIDI file"; }

std::string MidiExporter::fileExtension() const { return "mid"; }

// General MIDI 鼓組的音符（GM Level 1 Percussion Key Map）
int MidiExporter::drumNoteFor(kit::Role role) {
    switch (role) {
        case kit::Role::Kick: return 36;        // Bass Drum 1
        case kit::Role::Snare: return 38;       // Acoustic Snare
        case kit::Role::Rim: return 37;         // Side Stick
        case kit::Role::Clap: return 39;        // Hand Clap
        case kit::Role::ClosedHat: return 42;   // Closed Hi-Hat
        case kit::Role::OpenHat: return 46;     // Open Hi-Hat
        case kit::Role::Crash: return 49;       // Crash Cymbal 1
        case kit::Role::Ride: return 51;        // Ride Cymbal 1
        case kit::Role::LowTom: return 45;      // Low Tom
        case kit::Role::Tom: return 47;         // Low-Mid Tom
        case kit::Role::HighTom: return 50;     // High Tom
        case kit::Role::Cowbell: return 56;     // Cowbell
        case kit::Role::HighConga: return 63;   // Open Hi Conga
        case kit::Role::LowConga: return 64;    // Low Conga
        case kit::Role::Shaker: return 70;      // Maracas
        case kit::Role::Clave: return 75;       // Claves
        case kit::Role::Unknown: break;
    }
    return -1;
}

int MidiExporter::drumNoteFor(const std::string& trackName, int position) {
    // 名字認得出來（Kick、Open Hat、Low Tom、Cabasa…）就用同一套角色表
    const int byName = drumNoteFor(kit::roleOf(trackName));
    if (byName >= 0) {
        return byName;
    }
    // 認不出來：照音軌的位置給一個不重複的鼓組音符
    static constexpr std::array<int, 16> kByPosition = {36, 38, 42, 39, 46, 45, 47, 50,
                                                        49, 51, 37, 56, 54, 70, 75, 76};
    return kByPosition[static_cast<std::size_t>(std::clamp(position, 0, 15))];
}

int MidiExporter::stepTick(int step, int swing) {
    // 和 PlaybackEngine::swungStepDuration() 同一個規則：每兩格一組，第一格佔 swing%
    const int pairStart = (step / 2) * 2 * kTicksPerStep;
    if (step % 2 == 0) {
        return pairStart;
    }
    const int clamped = std::clamp(swing, Project::kMinSwing, Project::kMaxSwing);
    return pairStart + (2 * kTicksPerStep * clamped + 50) / 100;
}

void MidiExporter::write(const Project& project, std::ostream& out) const {
    const std::vector<int> bars  = barsToExport(project);
    const int              swing = project.getSwing();
    const int              barTicks = Pattern::kStepCount * kTicksPerStep;
    // 第 step 格（可以是 16，代表下一小節的開頭）在整首歌的第幾個 tick
    auto at = [&](int bar, int step) {
        return bar * barTicks + (step >= Pattern::kStepCount ? barTicks : stepTick(step, swing));
    };

    // ---- 第 1 軌：速度與拍號 ----
    std::vector<Event> tempoTrack{trackName("16-Step Drum Machine")};
    const auto usPerQuarter = static_cast<std::uint32_t>(60'000'000 / std::max(project.getBpm(), 1));
    tempoTrack.push_back(meta(0, 0x51, {static_cast<std::uint8_t>(usPerQuarter >> 16),
                                        static_cast<std::uint8_t>(usPerQuarter >> 8),
                                        static_cast<std::uint8_t>(usPerQuarter)}));
    tempoTrack.push_back(meta(0, 0x58, {4, 2, 24, 8}));   // 4/4 拍

    // ---- 鼓與旋律 ----
    std::vector<Event>                       drums{trackName("Drums")};
    std::vector<std::string>                 melodyNames;   // 依第一次出現的順序
    std::map<std::string, std::vector<Event>> melodies;

    std::map<int, int> loops;   // 條件觸發：每個 Pattern 播到第幾次了（跟現場播放、WAV 匯出一樣）
    for (int bar = 0; bar < static_cast<int>(bars.size()); ++bar) {
        const Pattern& pattern = project.getPattern(bars[static_cast<std::size_t>(bar)]);
        const int      loop    = loops[bars[static_cast<std::size_t>(bar)]]++;
        for (int t = 0; t < pattern.getTrackCount(); ++t) {
            if (!pattern.isTrackAudible(t)) {
                continue;
            }
            const InstrumentTrack& track = pattern.getTrack(t);
            if (!track.isMelody()) {
                // 內建鼓組的聲音看音檔認角色（改了名字也對）；自己的音檔才看名字 / 位置
                const kit::Role role = kit::roleOfTrack(track, project.getSamplesDir());
                const int       note = role != kit::Role::Unknown ? drumNoteFor(role) : drumNoteFor(track.getTrackName(), t);
                for (int s = 0; s < Pattern::kStepCount; ++s) {
                    const Step& step = track.getStep(s);
                    if (step.getIsActive() && step.getProbability() > 0 && step.conditionMet(loop)) {
                        // Ratchet：一格平均分成幾下，每一下一個音符
                        const int hits   = step.getRatchet();
                        const int start  = at(bar, s);
                        const int length = at(bar, s + 1) - start;
                        for (int k = 0; k < hits; ++k) {
                            const int t = start + length * k / hits;
                            addNote(drums, kDrumChannel, note, step.getVelocity(), t, t + std::max(1, length / hits / 2));
                        }
                    }
                }
                continue;
            }
            const std::string& name = track.getTrackName();
            if (melodies.find(name) == melodies.end()) {
                const int channel = melodyChannel(static_cast<int>(melodyNames.size()));
                melodyNames.push_back(name);
                std::vector<Event>& events = melodies[name];
                events.push_back(trackName(name));
                // 內建樂器：用 instruments.json 寫的 GM 音色；自己的音檔才從名字猜
                const instruments::Instrument* builtIn = instruments::findByTrack(track, project.getSamplesDir());
                const int program = builtIn != nullptr ? builtIn->gmProgram : programFor(name);
                events.push_back(Event{0, 0, {static_cast<std::uint8_t>(0xC0 | channel),
                                              static_cast<std::uint8_t>(std::clamp(program, 0, 127))}});
                // 音量（CC 7）：程式裡的 0~100 換成 MIDI 的 0~127
                const int volume = static_cast<int>(track.getVolume() / InstrumentTrack::kMaxVolume * 127.f + 0.5f);
                events.push_back(Event{0, 0, {static_cast<std::uint8_t>(0xB0 | channel), 7,
                                              static_cast<std::uint8_t>(std::clamp(volume, 0, 127))}});
                // Pan（CC 10）：-100~100 換成 0~127，64 = 中間
                const int pan = 64 + track.getPan() * 63 / InstrumentTrack::kMaxPan;
                events.push_back(Event{0, 0, {static_cast<std::uint8_t>(0xB0 | channel), 10,
                                              static_cast<std::uint8_t>(std::clamp(pan, 0, 127))}});
            }
            std::vector<Event>& events  = melodies[name];
            const int           channel = melodyChannel(static_cast<int>(
                std::find(melodyNames.begin(), melodyNames.end(), name) - melodyNames.begin()));
            for (const Note& n : track.getNotes()) {
                addNote(events, channel, track.rowToMidi(n.row) + track.getTune(), n.velocity, at(bar, n.step),
                        at(bar, n.step + n.length));
            }
        }
    }

    // ---- 組成檔案 ----
    std::vector<std::vector<std::uint8_t>> chunks;
    chunks.push_back(buildTrack(std::move(tempoTrack)));
    chunks.push_back(buildTrack(std::move(drums)));
    for (const std::string& name : melodyNames) {
        chunks.push_back(buildTrack(std::move(melodies[name])));
    }

    std::vector<std::uint8_t> file{'M', 'T', 'h', 'd'};
    put32(file, 6);
    put16(file, 1);                                     // 第 1 型：多軌同時播放
    put16(file, static_cast<int>(chunks.size()));
    put16(file, kTicksPerQuarter);
    for (const auto& chunk : chunks) {
        file.insert(file.end(), chunk.begin(), chunk.end());
    }
    out.write(reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size()));
    if (!out) {
        throw ProjectFileError("Could not write the MIDI file.");
    }
}
