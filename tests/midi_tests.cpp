// MidiExporter 單元測試（組員 B）。執行：ctest 或直接跑 midi_tests
//
// 測試裡有一個很小的 MIDI 讀取器：把匯出的檔案讀回來，檢查每一個音符的
// 頻道、音高、力度、開始與結束的 tick 是不是我們想要的。
#include "core/Instruments.h"
#include "core/Kit.h"
#include "core/Project.h"
#include "export/MidiExporter.h"

#include <algorithm>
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

// ---- 小小的 MIDI 讀取器 -------------------------------------------------------

struct ParsedNote {
    int track, channel, key, velocity, start, end;
};

struct ParsedMidi {
    int                      format = -1, trackCount = -1, division = -1;
    int                      usPerQuarter = -1;
    std::vector<std::string> trackNames;
    std::vector<ParsedNote>  notes;
    std::vector<int>         programs;   // 每個 Program Change：channel * 1000 + program
    bool                     ok = true;
};

ParsedMidi parse(const std::string& data) {
    ParsedMidi              m;
    std::size_t             pos = 0;
    auto byte = [&]() -> int {
        if (pos >= data.size()) {
            m.ok = false;
            return 0;
        }
        return static_cast<unsigned char>(data[pos++]);
    };
    auto be = [&](int n) {
        int v = 0;
        for (int i = 0; i < n; ++i) v = (v << 8) | byte();
        return v;
    };
    auto varLen = [&]() {
        int v = 0, b = 0;
        do {
            b = byte();
            v = (v << 7) | (b & 0x7F);
        } while ((b & 0x80) && m.ok);
        return v;
    };
    if (data.compare(0, 4, "MThd") != 0) {
        m.ok = false;
        return m;
    }
    pos = 4;
    if (be(4) != 6) m.ok = false;
    m.format     = be(2);
    m.trackCount = be(2);
    m.division   = be(2);
    for (int t = 0; t < m.trackCount && m.ok; ++t) {
        if (data.compare(pos, 4, "MTrk") != 0) {
            m.ok = false;
            break;
        }
        pos += 4;
        const std::size_t end  = pos + static_cast<std::size_t>(be(4));
        int               tick = 0;
        std::vector<ParsedNote> open;
        bool                    sawEnd = false;
        m.trackNames.emplace_back();
        while (pos < end && m.ok) {
            tick += varLen();
            const int status = byte();
            if (status == 0xFF) {
                const int type = byte();
                const int len  = varLen();
                const std::string payload = data.substr(pos, static_cast<std::size_t>(len));
                pos += static_cast<std::size_t>(len);
                if (type == 0x03) m.trackNames.back() = payload;
                if (type == 0x51) m.usPerQuarter = ((payload[0] & 0xFF) << 16) | ((payload[1] & 0xFF) << 8) | (payload[2] & 0xFF);
                if (type == 0x2F) sawEnd = true;
            } else if ((status & 0xF0) == 0x90) {
                const int key = byte(), vel = byte();
                open.push_back({t, status & 0x0F, key, vel, tick, -1});
            } else if ((status & 0xF0) == 0x80) {
                const int key = byte();
                byte();
                auto it = std::find_if(open.begin(), open.end(), [&](const ParsedNote& n) {
                    return n.key == key && n.channel == (status & 0x0F);
                });
                if (it == open.end()) {
                    m.ok = false;   // 關了一個沒有開的音
                } else {
                    it->end = tick;
                    m.notes.push_back(*it);
                    open.erase(it);
                }
            } else if ((status & 0xF0) == 0xC0) {
                m.programs.push_back((status & 0x0F) * 1000 + byte());
            } else if ((status & 0xF0) == 0xB0) {
                byte();
                byte();
            } else {
                m.ok = false;   // 不認得的事件（我們的匯出不會用到 running status）
            }
        }
        if (!open.empty() || !sawEnd || pos != end) m.ok = false;
    }
    if (pos != data.size()) m.ok = false;
    return m;
}

ParsedMidi exportAndParse(const Project& project) {
    std::ostringstream out(std::ios::binary);
    MidiExporter().write(project, out);
    return parse(out.str());
}

std::vector<ParsedNote> notesWithKey(const ParsedMidi& m, int key) {
    std::vector<ParsedNote> found;
    for (const ParsedNote& n : m.notes) {
        if (n.key == key) found.push_back(n);
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.start < b.start; });
    return found;
}

// ---- 測試 ---------------------------------------------------------------------

void testHeaderAndTempo() {
    Project project(kSamples);
    project.setBpm(125);
    const ParsedMidi m = exportAndParse(project);
    CHECK(m.ok);
    CHECK(m.format == 1);
    CHECK(m.trackCount == 2);   // 速度軌 + Drums（預設專案沒有旋律）
    CHECK(m.division == MidiExporter::kTicksPerQuarter);
    CHECK(m.usPerQuarter == 480000);   // 60,000,000 / 125
    CHECK(m.trackNames.size() == 2 && m.trackNames[1] == "Drums");
    CHECK(m.notes.empty());

    MidiExporter exporter;
    const Exporter& base = exporter;   // 透過基底類別使用（多型）
    CHECK(base.fileExtension() == "mid");
}

void testDrumNotes() {
    Project  project(kSamples);
    Pattern& p = project.getPattern(0);   // Kick, Snare, Hi-Hat, Clap
    p.getTrack(0).setStepActive(0, true);
    p.getTrack(0).setStepActive(8, true);
    p.getTrack(0).getStep(8).setVelocity(64);
    p.getTrack(1).setStepActive(4, true);
    p.getTrack(2).setStepActive(15, true);
    const ParsedMidi m = exportAndParse(project);
    CHECK(m.ok);
    CHECK(m.notes.size() == 4);
    for (const ParsedNote& n : m.notes) {
        CHECK(n.channel == MidiExporter::kDrumChannel);
        CHECK(n.track == 1);
    }
    const auto kicks = notesWithKey(m, 36);
    CHECK(kicks.size() == 2);
    CHECK(kicks.size() == 2 && kicks[0].start == 0 && kicks[1].start == 8 * MidiExporter::kTicksPerStep);
    CHECK(kicks.size() == 2 && kicks[0].velocity == 127 && kicks[1].velocity == 64);
    CHECK(notesWithKey(m, 38).size() == 1 && notesWithKey(m, 38)[0].start == 4 * 24);
    CHECK(notesWithKey(m, 42).size() == 1 && notesWithKey(m, 42)[0].start == 15 * 24);
}

void testDrumRoleFromSample() {
    Project  project(kSamples);
    Pattern& p = project.getPattern(0);
    kit::useKit(p, kSamples, "808");   // 808 的完整組成
    for (int i = 0; i < p.getTrackCount(); ++i) {
        p.getTrack(i).setTrackName("Track " + std::to_string(i));   // 名字全部改掉：只能靠音檔認
        p.getTrack(i).setStepActive(0, true);
    }
    const ParsedMidi m = exportAndParse(project);
    CHECK(m.ok);
    const kit::KitInfo* tr808 = kit::findKit(kSamples, "808");
    CHECK(static_cast<int>(m.notes.size()) == p.getTrackCount());
    for (const kit::Sound& sound : tr808->sounds) {   // 每個聲音都在自己的 GM 音符上
        CHECK(notesWithKey(m, MidiExporter::drumNoteFor(sound.role)).size() == 1);
    }
}

void testDrumNames() {
    CHECK(MidiExporter::drumNoteFor("Kick", 5) == 36);
    CHECK(MidiExporter::drumNoteFor("SNARE 2", 0) == 38);
    CHECK(MidiExporter::drumNoteFor("Open Hat", 0) == 46);
    CHECK(MidiExporter::drumNoteFor("Hi-Hat", 0) == 42);
    CHECK(MidiExporter::drumNoteFor("Clap", 0) == 39);
    CHECK(MidiExporter::drumNoteFor("Low Tom", 0) == 45);
    CHECK(MidiExporter::drumNoteFor("Cabasa", 0) == 70);
    CHECK(MidiExporter::drumNoteFor(kit::Role::HighConga) == 63);
    CHECK(MidiExporter::drumNoteFor(kit::Role::Unknown) == -1);
    for (int i = 0; i < kit::kRoleCount; ++i) {   // 16 種角色都有對應的音符，而且不重複
        for (int j = i + 1; j < kit::kRoleCount; ++j) {
            CHECK(MidiExporter::drumNoteFor(static_cast<kit::Role>(i)) != MidiExporter::drumNoteFor(static_cast<kit::Role>(j)));
        }
    }
    CHECK(MidiExporter::drumNoteFor("我的聲音", 0) == 36);   // 認不出來：照位置
    CHECK(MidiExporter::drumNoteFor("我的聲音", 2) == 42);
    CHECK(MidiExporter::drumNoteFor("???", 99) == MidiExporter::drumNoteFor("???", 15));
}

void testSongBars() {
    Project project(kSamples);
    project.getPattern(0).getTrack(0).setStepActive(0, true);   // Pattern 1：Kick
    Pattern& b = project.addPattern("B");
    b.getTrack(1).setStepActive(0, true);                       // B：Snare
    for (int bar : {0, 1, 1, 0}) project.getSong().appendBar(bar);
    project.selectPattern(1);

    const ParsedMidi m = exportAndParse(project);
    CHECK(m.ok);
    const int bar = 16 * MidiExporter::kTicksPerStep;
    const auto kicks  = notesWithKey(m, 36);
    const auto snares = notesWithKey(m, 38);
    CHECK(kicks.size() == 2 && kicks[0].start == 0 && kicks[1].start == 3 * bar);
    CHECK(snares.size() == 2 && snares[0].start == bar && snares[1].start == 2 * bar);

    // 條件觸發：Pattern 1 的 kick 設 2:2，歌曲裡 Pattern 1 出現兩次（第 1、4 小節），只有第 2 次響
    project.getPattern(0).getTrack(0).getStep(0).setCondition(2, 2);
    const auto conditional = notesWithKey(exportAndParse(project), 36);
    CHECK(conditional.size() == 1 && conditional[0].start == 3 * bar);
    project.getPattern(0).getTrack(0).getStep(0).setCondition(1, 1);

    project.getSong().clear();   // 沒有歌曲：只匯出目前選取的 Pattern（B）
    const ParsedMidi single = exportAndParse(project);
    CHECK(single.notes.size() == 1 && single.notes[0].key == 38);
    CHECK(MidiExporter::barsToExport(project) == std::vector<int>{1});
}

void testMuteSoloAndProbability() {
    Project  project(kSamples);
    Pattern& p = project.getPattern(0);
    for (int t = 0; t < 4; ++t) p.getTrack(t).setStepActive(0, true);
    p.getTrack(1).setMuted(true);
    CHECK(exportAndParse(project).notes.size() == 3);   // Snare 靜音
    p.getTrack(2).setSoloed(true);
    const ParsedMidi solo = exportAndParse(project);
    CHECK(solo.notes.size() == 1 && solo.notes[0].key == 42);   // 只有 Hi-Hat
    p.getTrack(2).setSoloed(false);
    p.getTrack(1).setMuted(false);
    p.getTrack(0).getStep(0).setProbability(30);   // 機率格：還是會匯出
    p.getTrack(3).getStep(0).setProbability(0);    // 0%：永遠不響，不匯出
    CHECK(exportAndParse(project).notes.size() == 3);
}

void testSwing() {
    CHECK(MidiExporter::stepTick(0, 50) == 0);
    CHECK(MidiExporter::stepTick(1, 50) == 24);
    CHECK(MidiExporter::stepTick(1, 75) == 36);    // 第一格佔 75% 的兩格時間
    CHECK(MidiExporter::stepTick(2, 75) == 48);    // 每兩格一組，總長不變
    CHECK(MidiExporter::stepTick(3, 60) == 48 + 29);
    Project project(kSamples);
    project.setSwing(75);
    project.getPattern(0).getTrack(2).setStepActive(1, true);
    const ParsedMidi m = exportAndParse(project);
    CHECK(m.notes.size() == 1 && m.notes[0].start == 36);
}

void testMelody() {
    Project          project(kSamples);
    Pattern&         p    = project.getPattern(0);
    InstrumentTrack& bass = p.addTrack("Bass");
    bass.setKind(TrackKind::Melody);
    bass.setOctave(2);                // 最低的 C = C2 = MIDI 36
    bass.addNote(0, 0, 4, 100);       // C2，4 格
    bass.addNote(12, 7, 2, 90);       // G2，2 格
    p.getTrack(0).setStepActive(0, true);
    p.getTrack(0).getStep(0).setVelocity(110);

    const ParsedMidi m = exportAndParse(project);
    CHECK(m.ok);
    CHECK(m.trackCount == 3);
    CHECK(m.trackNames.size() == 3 && m.trackNames[2] == "Bass");
    std::vector<ParsedNote> melody;
    for (const ParsedNote& n : m.notes) {
        if (n.track == 2) melody.push_back(n);
    }
    std::sort(melody.begin(), melody.end(), [](const auto& a, const auto& b) { return a.start < b.start; });
    CHECK(melody.size() == 2);
    if (melody.size() == 2) {
        CHECK(melody[0].channel == 0 && melody[0].key == 36 && melody[0].velocity == 100);
        CHECK(melody[0].start == 0 && melody[0].end == 4 * 24);
        CHECK(melody[1].key == 43 && melody[1].start == 12 * 24 && melody[1].end == 14 * 24);
    }
    CHECK(std::find(m.programs.begin(), m.programs.end(), 33) != m.programs.end());   // 頻道 0、Electric Bass
}

void testInstrumentProgram() {
    Project  project(kSamples);
    Pattern& p = project.getPattern(0);
    // 內建樂器改了名字也照 instruments.json 的 GM 音色；自己的音檔照名字猜
    const instruments::Instrument* rhodes = instruments::find(kSamples, "rhodes");
    CHECK(rhodes != nullptr);
    if (rhodes == nullptr) return;
    const int keys = instruments::addTo(p, *rhodes, kSamples);
    p.getTrack(keys).setTrackName("My chords");
    p.getTrack(keys).addNote(0, 0, 4, 100);
    InstrumentTrack& mine = p.addTrack("Lead synth");
    mine.setKind(TrackKind::Melody);
    mine.loadWavFile(kSamples + "/guitar.wav");
    mine.relocateSample("/somewhere/else/my_lead.wav");   // 不是內建的音檔
    mine.addNote(0, 0, 4, 100);
    const ParsedMidi m = exportAndParse(project);
    CHECK(m.ok);
    CHECK(std::find(m.programs.begin(), m.programs.end(), 0 * 1000 + rhodes->gmProgram) != m.programs.end());
    CHECK(std::find(m.programs.begin(), m.programs.end(), 1 * 1000 + 80) != m.programs.end());   // "lead" → Lead (square)
}

void testRatchet() {
    Project project(kSamples);
    project.getPattern(0).getTrack(0).setStepActive(4, true);
    project.getPattern(0).getTrack(0).getStep(4).setRatchet(4);   // 一格 24 tick 分成 4 下：每 6 tick 一下
    const auto kicks = notesWithKey(exportAndParse(project), 36);
    CHECK(kicks.size() == 4);
    for (std::size_t k = 0; k < kicks.size(); ++k) {
        CHECK(kicks[k].start == 4 * 24 + static_cast<int>(k) * 6);
    }
}

void testSaveToFile() {
    Project project(kSamples);
    project.getPattern(0).getTrack(0).setStepActive(0, true);
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "drum_midi_test.mid";
    MidiExporter().saveToFile(project, path.string());
    std::stringstream buffer;
    {
        std::ifstream in(path, std::ios::binary);
        buffer << in.rdbuf();
    }   // 先關檔：Windows 不能刪除還開著的檔案
    const ParsedMidi m = parse(buffer.str());
    CHECK(m.ok && m.notes.size() == 1);
    std::filesystem::remove(path);
}

}  // namespace

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"MIDI header and tempo", testHeaderAndTempo},
        {"MIDI drum notes", testDrumNotes},
        {"MIDI drum notes from the kit role", testDrumRoleFromSample},
        {"MIDI drum names", testDrumNames},
        {"MIDI song bars", testSongBars},
        {"MIDI mute / solo / probability", testMuteSoloAndProbability},
        {"MIDI swing", testSwing},
        {"MIDI melody tracks", testMelody},
        {"MIDI program from the built-in instrument", testInstrumentProgram},
        {"MIDI ratchet", testRatchet},
        {"MIDI save to file", testSaveToFile},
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
