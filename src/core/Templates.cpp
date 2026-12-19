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
// - 鼓組：選那個風格最有代表性的聲音（Boom bap = SP-1200、Reggaeton = 808…）
const std::vector<Template>& all() {
    static const std::vector<Template> list = {
        {"house", "House", 124, 54, "house", "Four on the floor, off-beat open hats"},
        {"boombap", "Boom bap", 90, 58, "sp1200", "90s hip-hop: loose kick, classic MPC swing"},
        {"trap", "Trap", 140, 50, "trap", "Half-time snare, hi-hat rolls (ratchets) and an 808 bass"},
        {"reggaeton", "Reggaeton", 95, 50, "808", "The dembow rhythm (3 + 3 + 2)"},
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
