#include "core/Templates.h"

#include "core/Kit.h"
#include "core/Project.h"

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

struct Recipe {
    const char*      id;
    std::vector<Row> rows;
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
          {Role::OpenHat, "..............x."}}},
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

}  // namespace

// BPM 和 Swing 的出處（README「參數怎麼來的」有完整連結）：
// - BPM 取各風格常見範圍的中間：House 120~128、Boom bap 85~95、Trap 130~150（半速的感覺）、
//   Reggaeton 90~100（iZotope、Native Instruments、Ableton 的教學整理）。
// - Swing 用 Roger Linn（MPC 的設計者）的說法：50% 沒有搖擺、54% 只有一點點、
//   58% 鬆而自然（90 年代 MPC hip-hop 的經典值）、66% 是三連音。
//   Trap / Reggaeton 是直的 16 分音符，所以 50%。
const std::vector<Template>& all() {
    static const std::vector<Template> list = {
        {"house", "House", 124, 54, "Four on the floor, off-beat open hats"},
        {"boombap", "Boom bap", 90, 58, "90s hip-hop: loose kick, classic MPC swing"},
        {"trap", "Trap", 140, 50, "Half-time snare, hi-hat rolls (ratchets)"},
        {"reggaeton", "Reggaeton", 95, 50, "The dembow rhythm (3 + 3 + 2)"},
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

    Pattern pattern(info->name);
    for (const Row& row : recipe->rows) {
        InstrumentTrack& track = pattern.addTrack(kit::defaultName(row.role));
        // 這套鼓組沒有這個聲音（例如預設鼓組沒有 Open Hat）就用 808 的
        std::string sample = kit::sampleFor(project.getSamplesDir(), kitId, row.role);
        if (sample.empty()) {
            sample = kit::sampleFor(project.getSamplesDir(), "808", row.role);
        }
        if (!sample.empty()) {
            track.loadWavFile(sample);
        }
        if (row.role == kit::Role::ClosedHat || row.role == kit::Role::OpenHat) {
            track.setChokeGroup(1);   // closed / open hat 互切
        }
        applyRow(track, row.steps);
    }
    project.addPattern(std::move(pattern));
    const int index = project.getPatternCount() - 1;
    project.selectPattern(index);
    project.setBpm(info->bpm);
    project.setSwing(info->swing);
    return index;
}

}  // namespace templates
