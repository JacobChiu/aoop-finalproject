#include "core/Templates.h"

#include "core/Instruments.h"
#include "core/Kit.h"
#include "core/Project.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace templates {

namespace {

// 一條音軌的寫法：16 個字，每個字是一格
//   .  不打         x  一般（力度 100）   X  重音（127）   g  輕輕的 ghost note（55）
//   ?  50% 機率     3 / 4  這一格連打 3 / 4 下（Ratchet）
struct Row {
    kit::Role   role;
    const char* steps;
};

// 旋律音軌上的一個音符：第幾格開始、哪個音（"C2"、"Eb3"、"F#1"）、幾格長、力度
struct NoteSpec {
    int         step;
    const char* note;
    int         length;
    int         velocity = 100;
};

// 一條旋律音軌：用哪個內建樂器（instruments.json 的 id），彈哪些音
struct Line {
    const char*           instrument;
    std::vector<NoteSpec> notes;
};

struct Recipe {
    const char*       id;
    std::vector<Row>  rows;
    std::vector<Line> lines{};   // 可以沒有
};

const std::vector<Recipe>& recipes() {
    using kit::Role;
    static const std::vector<Recipe> list = {
        // House：四拍大鼓、反拍 open hat、2 和 4 拍拍手，closed hat 一直走
        {"house",
         {{Role::Kick, "X...x...X...x..."},
          {Role::Clap, "....X.......X..."},
          {Role::ClosedHat, "x.g.x.g.x.g.x.g?"},
          {Role::OpenHat, "..x...x...x...x."}}},
        // Boom bap：90 年代嘻哈，大鼓不規則、小鼓在 2 和 4、很搖擺
        {"boombap",
         {{Role::Kick, "X......x..x....."},
          {Role::Snare, "....X.......X..g"},
          {Role::ClosedHat, "x.x.x.x?x.x.x.x?"}}},
        // Trap：半速的感覺（小鼓在第 9 格），hi-hat 用 Ratchet 做出滾奏
        {"trap",
         {{Role::Kick, "X......x..x....."},
          {Role::Clap, "........X......."},
          {Role::ClosedHat, "x.x.x.x.x.x.3.x4"},
          {Role::OpenHat, "..............x."}},
         // 808 低音跟著大鼓走（C 小調：C、Eb、G）
         {{"bass_808", {{0, "C2", 6}, {7, "C2", 3}, {10, "Eb2", 4}, {14, "G1", 2}}}}},
        // Reggaeton：dembow 節奏（3 + 3 + 2）
        {"reggaeton",
         {{Role::Kick, "X...x...X...x..."},
          {Role::Snare, "...x..x....x..x."},
          {Role::ClosedHat, "x.x.x.x.x.x.x.x."},
          {Role::Tom, "..........?....."}}},
        // Disco：四拍大鼓、反拍 open hat，貝斯在八度之間跳（C → F，I–IV）
        {"disco",
         {{Role::Kick, "X...x...X...x..."},
          {Role::Snare, "....X.......X..."},
          {Role::ClosedHat, "x...x...x...x..."},
          {Role::OpenHat, "..x...x...x...x."},
          {Role::Clap, "....x.......x..."}},
         {{"bass", {{0, "C2", 1}, {2, "C3", 1}, {4, "C2", 1}, {6, "C3", 1},
                    {8, "F2", 1}, {10, "F3", 1}, {12, "F2", 1}, {14, "F3", 1}}}}},
        // Funk：切分的大鼓、小鼓旁邊很多 ghost note、16 分音符的 hi-hat 有輕有重，Clavi 打短短的和弦音
        {"funk",
         {{Role::Kick, "X.x.......x..x.."},
          {Role::Snare, "....X..g.g..X..g"},
          {Role::ClosedHat, "xgxgxgxgxgxgxgxg"}},
         {{"clavi", {{2, "C4", 1, 110}, {3, "Eb4", 1, 80}, {6, "C4", 1, 110}, {10, "G3", 1, 100},
                     {11, "Bb3", 1, 80}, {14, "C4", 1, 110}}}}},
        // Techno：909 的四拍大鼓、反拍 open hat、其他格子都是很輕的 closed hat，303 風格的 acid 低音
        {"techno",
         {{Role::Kick, "X...X...X...X..."},
          {Role::Clap, "....x.......x..."},
          {Role::ClosedHat, "gg.ggg.ggg.ggg.g"},
          {Role::OpenHat, "..x...x...x...x."},
          {Role::Ride, "x.x.x.x.x.x.x.x."}},
         {{"acid_bass", {{0, "C2", 1, 127}, {2, "C2", 1}, {3, "C3", 1, 110}, {5, "C2", 1}, {6, "Eb2", 1},
                         {8, "C2", 1, 127}, {10, "G2", 1}, {11, "C2", 1}, {13, "Bb2", 1}, {14, "C3", 2, 120}}}}},
        // UK Garage：2-step——第 3 拍不打大鼓，大鼓在第 1 拍和第 3 拍的後半；搖擺的 16 分音符，和弦打擊
        {"ukgarage",
         {{Role::Kick, "X.........x....."},
          {Role::Clap, "....X.......X..."},
          {Role::ClosedHat, "x.gx.gx.gx.gx.g."},
          {Role::Shaker, "gxgxgxgxgxgxgxgx"},
          {Role::Rim, "...x......x...x."}},
         {{"chord_stab", {{3, "C4", 1}, {6, "C4", 1}, {11, "Bb3", 1}, {14, "Bb3", 1}}}}},
        // Drum & Bass：快的 two-step——大鼓在第 1 拍和第 3 拍的後半，小鼓在 2、4 拍，加 ghost note
        {"dnb",
         {{Role::Kick, "X.........x....."},
          {Role::Snare, "....X..g....X.g."},
          {Role::ClosedHat, "x.x.x.x.x.x.x.x."},
          {Role::Ride, "x...x...x...x..."}}},
        // Afrobeats：大鼓和 rim 打出 3 + 3 + 2 的感覺，沙鈴一直走，邦哥和馬林巴點綴
        {"afrobeats",
         {{Role::Kick, "X..x....X..x...."},
          {Role::Clap, "....X.......X..."},
          {Role::Rim, "...x..x.x..x..x."},
          {Role::Shaker, "xgxgxgxgxgxgxgxg"},
          {Role::HighConga, "..x...x.....x.x."}},
         {{"marimba", {{0, "C5", 2}, {3, "Eb5", 2}, {6, "G5", 2}, {8, "F5", 2}, {11, "Eb5", 2}, {14, "C5", 2}}}}},
        // Amapiano：柔和的四拍大鼓、一直走的沙鈴、切分的木頭聲；低音是 log drum
        {"amapiano",
         {{Role::Kick, "x...x...x...x..."},
          {Role::Shaker, "xgxgxgxgxgxgxgxg"},
          {Role::Rim, "..x..x....x..x.."},
          {Role::OpenHat, "..x...x...x...x."},
          {Role::Clap, "........x......."}},
         {{"log_drum", {{0, "C2", 2}, {3, "C2", 1}, {6, "G1", 2}, {10, "Bb1", 2}, {13, "C2", 2}}}}},
        // Lo-fi hip-hop：慢、搖擺、hi-hat 偶爾掉拍；Rhodes 彈兩個七和弦（Fmaj7 → Em7）
        {"lofi",
         {{Role::Kick, "X......x..X....."},
          {Role::Snare, "....X.......X..."},
          {Role::ClosedHat, "x.x.x.x?x.x.x.x?"}},
         {{"rhodes", {{0, "F3", 7, 80}, {0, "A3", 7, 75}, {0, "C4", 7, 75}, {0, "E4", 7, 75},
                      {8, "E3", 7, 80}, {8, "G3", 7, 75}, {8, "B3", 7, 75}, {8, "D4", 7, 75}}}}},
        // Synthwave：80 年代的 LinnDrum、八分音符的貝斯、Pad 鋪和弦（Am → F）
        {"synthwave",
         {{Role::Kick, "X.......X......."},
          {Role::Snare, "....X.......X..."},
          {Role::ClosedHat, "x.x.x.x.x.x.x.x."},
          {Role::Tom, "..............xx"}},
         {{"bass", {{0, "A2", 1}, {2, "A2", 1}, {4, "A2", 1}, {6, "A2", 1},
                    {8, "F2", 1}, {10, "F2", 1}, {12, "G2", 1}, {14, "G2", 1}}},
          {"pad", {{0, "A3", 8}, {0, "C4", 8}, {0, "E4", 8}, {8, "F3", 8}, {8, "A3", 8}, {8, "C4", 8}}}}},
        // Rock：最基本的 8 beat——大鼓在 1、3 拍附近，小鼓在 2、4 拍，hi-hat 八分音符，第一拍 crash
        {"rock",
         {{Role::Kick, "X.....x.X.x....."},
          {Role::Snare, "....X.......X..."},
          {Role::ClosedHat, "x.x.x.x.x.x.x.x."},
          {Role::Crash, "X..............."}}},
        // Phonk：半速的小鼓、破音的大鼓、hi-hat 滾奏；808 cowbell 彈 Phrygian 的旋律（C、Db、G、Ab）
        {"phonk",
         {{Role::Kick, "X.....x...X..x.."},
          {Role::Snare, "........X......."},
          {Role::ClosedHat, "x.x.x.x.x.x.3.x."}},
         {{"cowbell_808", {{0, "C5", 1}, {2, "C5", 1}, {3, "Db5", 2}, {6, "C5", 2},
                           {8, "G4", 1}, {10, "Ab4", 2}, {12, "C5", 1}, {14, "Db5", 2}}},
          {"bass_808", {{0, "C2", 6}, {6, "C2", 4}, {10, "Db2", 6}}}}},
    };
    return list;
}

void applyRow(InstrumentTrack& track, const char* steps) {
    for (int i = 0; i < Pattern::kStepCount && steps[i] != '\0'; ++i) {
        Step& step = track.getStep(i);
        switch (steps[i]) {
            case 'x': step.setActive(true); step.setVelocity(100); break;
            case 'X': step.setActive(true); step.setVelocity(127); break;
            case 'g': step.setActive(true); step.setVelocity(55); break;
            case '?': step.setActive(true); step.setVelocity(80); step.setProbability(50); break;
            case '3': step.setActive(true); step.setVelocity(90); step.setRatchet(3); break;
            case '4': step.setActive(true); step.setVelocity(90); step.setRatchet(4); break;
            default: break;
        }
    }
}

// "C2" → 36、"Eb3" → 51、"F#1" → 30（C4 = 60）
int noteNumber(const char* name) {
    static const int kPitch[] = {9, 11, 0, 2, 4, 5, 7};   // A B C D E F G
    int        pitch = kPitch[name[0] - 'A'];
    const char* p    = name + 1;
    if (*p == '#') { ++pitch; ++p; }
    if (*p == 'b') { --pitch; ++p; }
    return (std::atoi(p) + 1) * 12 + pitch;
}

// 這個角色的音檔：先找指定的鼓組，沒有就依序用 808、原聲鼓的（例如預設鼓組沒有 Open Hat）
const kit::Sound* soundFor(const std::string& samplesDir, const std::string& kitId, kit::Role role) {
    for (const std::string& id : {kitId, std::string("808"), std::string("acoustic")}) {
        const kit::KitInfo* info = kit::findKit(samplesDir, id);
        if (const kit::Sound* sound = info != nullptr ? info->find(role) : nullptr) {
            return sound;
        }
    }
    return nullptr;
}

void addLine(Pattern& pattern, const Line& line, const std::string& samplesDir) {
    const instruments::Instrument* item = instruments::find(samplesDir, line.instrument);
    if (item == nullptr || line.notes.empty()) {
        return;
    }
    InstrumentTrack& track = pattern.getTrack(instruments::addTo(pattern, *item, samplesDir));
    // 樂器預設的兩個八度放不下這些音：換到放得下的八度（最低音那個 C 開始）
    int low = 127, high = 0;
    for (const NoteSpec& n : line.notes) {
        low  = std::min(low, noteNumber(n.note));
        high = std::max(high, noteNumber(n.note));
    }
    if (low < track.getLowestNote() || high >= track.getLowestNote() + InstrumentTrack::kNoteRows) {
        track.setOctave(low / 12 - 1);
    }
    for (const NoteSpec& n : line.notes) {
        const int row = noteNumber(n.note) - track.getLowestNote();
        if (row >= 0 && row < InstrumentTrack::kNoteRows) {
            track.addNote(n.step, row, n.length, n.velocity);
        }
    }
}

}  // namespace

// BPM 和 Swing 的出處（README「參數怎麼來的」有完整連結）：
// - BPM 取各風格常見範圍的中間：House 120~128、Boom bap 85~95、Trap 130~150（半速的感覺）、
//   Reggaeton 90~100（iZotope、Native Instruments、Ableton 的教學整理）。
// - Swing 用 Roger Linn（MPC 的設計者）的說法：50% 沒有搖擺、54% 只有一點點、
//   58% 鬆而自然（90 年代 MPC hip-hop 的經典值）、66% 是三連音。
//   Trap / Reggaeton 是直的 16 分音符，所以 50%。
//   Disco 110~130、Funk 90~110、Techno 125~140、UK Garage 130~135、Drum & Bass 170~175
//   Afrobeats 105~115、Amapiano 110~115、Lo-fi 70~90、Synthwave 80~110、Rock 110~140、Phonk 90~120
//   （audio.com、mixgraph、SampleFocus、Native Instruments 的整理）。Lo-fi 跟 Boom bap 一樣用 58% 的 MPC 搖擺。Funk 帶一點點搖擺（54%），UK Garage 的 2-step 是搖擺的 16 分音符（58%）。
// - 鼓組：選那個風格最有代表性的聲音（Boom bap = SP-1200、Techno = 909、Disco / Funk = 真鼓…）
const std::vector<Template>& all() {
    static const std::vector<Template> list = {
        {"house", "House", 124, 54, "house", "Four on the floor, off-beat open hats"},
        {"boombap", "Boom bap", 90, 58, "sp1200", "90s hip-hop: loose kick, classic MPC swing"},
        {"trap", "Trap", 140, 50, "trap", "Half-time snare, hi-hat rolls (ratchets) and an 808 bass"},
        {"reggaeton", "Reggaeton", 95, 50, "808", "The dembow rhythm (3 + 3 + 2)"},
        {"disco", "Disco", 120, 50, "acoustic", "Four on the floor, open hats and an octave-jumping bass"},
        {"funk", "Funk", 100, 54, "acoustic", "Syncopated kick, ghost notes and clavi stabs"},
        {"techno", "Techno", 130, 50, "909", "909 kick, off-beat hats and an acid bass line"},
        {"ukgarage", "UK Garage", 132, 58, "house", "Shuffled 2-step: no kick on beat 3, chord stabs"},
        {"dnb", "Drum & Bass", 174, 50, "acoustic", "Fast two-step breakbeat with ghost snares"},
        {"afrobeats", "Afrobeats", 108, 50, "house", "3 + 3 + 2 kick and rim, shaker, marimba riff"},
        {"amapiano", "Amapiano", 112, 50, "amapiano", "Soft four on the floor, shakers and a log drum bass"},
        {"lofi", "Lo-fi hip-hop", 80, 58, "lofi", "Slow, swung, dusty drums with Rhodes chords"},
        {"synthwave", "Synthwave", 100, 50, "linndrum", "80s LinnDrum, pulsing bass and a pad"},
        {"rock", "Rock", 120, 50, "acoustic", "The basic 8-beat with a crash on one"},
        {"phonk", "Phonk", 110, 50, "phonk", "Half-time, dirty 808s and a cowbell melody"},
    };
    return list;
}

int load(Project& project, const std::string& templateId, const std::string& kitId) {
    const Template* info   = nullptr;
    const Recipe*   recipe = nullptr;
    for (const Template& t : all()) {
        if (templateId == t.id) info = &t;
    }
    for (const Recipe& r : recipes()) {
        if (templateId == r.id) recipe = &r;
    }
    if (info == nullptr || recipe == nullptr) {
        return -1;
    }

    const std::string& dir  = project.getSamplesDir();
    const std::string  kit  = kitId.empty() ? info->kitId : kitId;
    Pattern            pattern(info->name);
    for (const Row& row : recipe->rows) {
        const kit::Sound* sound = soundFor(dir, kit, row.role);
        InstrumentTrack&  track = pattern.addTrack(sound != nullptr ? sound->name : kit::defaultName(row.role));
        if (sound != nullptr) {
            track.loadWavFile(dir + "/" + sound->relativePath);
        }
        if (row.role == kit::Role::ClosedHat || row.role == kit::Role::OpenHat) {
            track.setChokeGroup(1);   // closed / open hat 互切
        }
        applyRow(track, row.steps);
    }
    for (const Line& line : recipe->lines) {
        addLine(pattern, line, dir);
    }
    project.addPattern(std::move(pattern));
    const int index = project.getPatternCount() - 1;
    project.selectPattern(index);
    project.setBpm(info->bpm);
    project.setSwing(info->swing);
    return index;
}

}  // namespace templates
