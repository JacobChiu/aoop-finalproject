#include "core/Pattern.h"

#include <algorithm>
#include <random>
#include <stdexcept>
#include <utility>

// 參數不叫 name，避免 MSVC /W4 的 C4458（參數名稱遮住成員變數）
Pattern::Pattern(std::string patternName) : name(std::move(patternName)) {}

// ---- 名稱 -------------------------------------------------------------------

const std::string& Pattern::getName() const { return name; }

void Pattern::setName(std::string newName) { name = std::move(newName); }

bool Pattern::isEnabled() const { return enabled; }

void Pattern::setEnabled(bool on) { enabled = on; }

// ---- 音軌管理 ---------------------------------------------------------------

void Pattern::checkTrackIndex(int index) const {
    if (index < 0 || index >= getTrackCount()) {
        throw std::out_of_range("Pattern: track index " + std::to_string(index) +
                                " is out of range (track count = " +
                                std::to_string(getTrackCount()) + ")");
    }
}

void Pattern::checkStep(int step) {
    if (step < 0 || step >= kStepCount) {
        throw std::out_of_range("Pattern: step " + std::to_string(step) +
                                " is out of range [0, " + std::to_string(kStepCount - 1) + "]");
    }
}

InstrumentTrack& Pattern::addTrack(std::string trackName) {
    if (trackName.empty()) {
        trackName = "Track " + std::to_string(getTrackCount() + 1);
    }
    tracks.emplace_back(std::move(trackName));
    return tracks.back();
}

void Pattern::removeTrack(int index) {
    firedAtStep.clear();   // 音軌的位置變了，上一格的 Ratchet 記錄不再對應
    padSkips.clear();
    checkTrackIndex(index);
    tracks[index].stop();
    tracks.erase(tracks.begin() + index);
}

void Pattern::moveTrack(int from, int to) {
    firedAtStep.clear();   // 音軌的位置變了，上一格的 Ratchet 記錄不再對應
    checkTrackIndex(from);
    checkTrackIndex(to);
    if (from == to) {
        return;
    }
    // rotate：只把 from 那一條搬到 to，中間的音軌各往前 / 往後移一格
    const auto first = tracks.begin();
    if (from < to) {
        std::rotate(first + from, first + from + 1, first + to + 1);
    } else {
        std::rotate(first + to, first + from, first + from + 1);
    }
}

int Pattern::getTrackCount() const { return static_cast<int>(tracks.size()); }

InstrumentTrack& Pattern::getTrack(int index) {
    checkTrackIndex(index);
    return tracks[index];
}

const InstrumentTrack& Pattern::getTrack(int index) const {
    checkTrackIndex(index);
    return tracks[index];
}

std::vector<InstrumentTrack>::iterator Pattern::begin() { return tracks.begin(); }

std::vector<InstrumentTrack>::iterator Pattern::end() { return tracks.end(); }

std::vector<InstrumentTrack>::const_iterator Pattern::begin() const { return tracks.begin(); }

std::vector<InstrumentTrack>::const_iterator Pattern::end() const { return tracks.end(); }

// ---- 播放 -------------------------------------------------------------------

int Pattern::playStep(int step) {
    checkStep(step);
    if (step == 0) {
        ++loopCount;   // 又從頭播一次（條件觸發用）
    }
    int sounded = 0;
    for (int i = 0; i < getTrackCount(); ++i) {
        InstrumentTrack& track = tracks[static_cast<std::size_t>(i)];
        markFired(i, -1);   // 先當作這一格沒響；真的響了才記下來（Ratchet 只跟著有響的那一下）
        if (!isTrackAudible(i)) {
            if (track.getSoundingNoteCount() > 0) {
                track.fadeOut();   // 播放中被靜音的旋律：正在響的長音也停掉
            }
            continue;
        }
        // 打擊墊剛錄進這一格、而且當下已經響過了：這次跳過
        if (consumeSkip(i, step)) {
            continue;
        }
        // 條件觸發：這一次循環不該響（例如 1:2 的第 2 次）。機率格：沒骰中，這一次也不發聲
        // （旋律音軌照音符播，不用條件和機率）
        if (!track.isMelody() && track.isStepActive(step) &&
            (!track.getStep(step).conditionMet(getLoopIndex()) || !rollChance(track.getStep(step).getProbability()))) {
            continue;
        }
        if (track.playStep(step)) {
            ++sounded;
            if (!track.isMelody()) {
                chokeOthers(i);   // 同一組的其他音軌被切掉（同一格裡後面的音軌會再響起來：最後一個贏）
                markFired(i, step);
            }
        }
    }
    return sounded;
}

void Pattern::skipNextHit(int index, int step, int stepsAhead) {
    checkTrackIndex(index);
    checkStep(step);
    if (static_cast<int>(padSkips.size()) < getTrackCount()) {
        padSkips.resize(static_cast<std::size_t>(getTrackCount()));
    }
    padSkips[static_cast<std::size_t>(index)] = {step, std::max(stepsAhead, 1)};
}

bool Pattern::consumeSkip(int index, int step) {
    if (index >= static_cast<int>(padSkips.size())) {
        return false;
    }
    PadSkip& skip = padSkips[static_cast<std::size_t>(index)];
    if (skip.step < 0) {
        return false;
    }
    if (skip.step == step) {
        skip = {};
        return true;
    }
    if (--skip.stepsLeft <= 0) {
        skip = {};   // 該播的時候沒播到：作廢，不要影響之後的小節
    }
    return false;
}

void Pattern::markFired(int index, int step) {
    if (static_cast<int>(firedAtStep.size()) < getTrackCount()) {
        firedAtStep.resize(static_cast<std::size_t>(getTrackCount()), -1);
    }
    firedAtStep[static_cast<std::size_t>(index)] = step;
}

int Pattern::playRatchetHits(int step, double fromFraction, double toFraction) {
    checkStep(step);
    int sounded = 0;
    for (int i = 0; i < getTrackCount() && i < static_cast<int>(firedAtStep.size()); ++i) {
        InstrumentTrack& track = tracks[static_cast<std::size_t>(i)];
        if (track.isMelody() || firedAtStep[static_cast<std::size_t>(i)] != step || !isTrackAudible(i)) {
            continue;
        }
        const int hits = track.getStep(step).getRatchet();
        for (int k = 1; k < hits; ++k) {
            const double at = static_cast<double>(k) / hits;
            if (at > fromFraction && at <= toFraction && track.playStep(step)) {
                chokeOthers(i);
                ++sounded;
            }
        }
    }
    return sounded;
}

std::vector<int> Pattern::chokeTargets(int index) const {
    const int        group = getTrack(index).getChokeGroup();
    std::vector<int> targets;
    if (group == 0) {
        return targets;
    }
    for (int i = 0; i < getTrackCount(); ++i) {
        if (i != index && getTrack(i).getChokeGroup() == group) {
            targets.push_back(i);
        }
    }
    return targets;
}

void Pattern::chokeOthers(int index) {
    for (int target : chokeTargets(index)) {
        tracks[static_cast<std::size_t>(target)].fadeOut();   // 組員 B：Choke 用 20 ms 淡出，不會「喀」一聲
    }
}

void Pattern::updateVoices(double deltaSeconds) {
    for (InstrumentTrack& track : tracks) {
        track.update(deltaSeconds);
    }
}

bool Pattern::isTrackAudible(int index) const {
    const InstrumentTrack& track = getTrack(index);
    // 有任何音軌按了 Solo：只播 Solo 的音軌；Mute 的音軌永遠不播
    const bool anySolo = std::any_of(tracks.begin(), tracks.end(),
                                     [](const InstrumentTrack& t) { return t.isSoloed(); });
    return !track.isMuted() && (!anySolo || track.isSoloed());
}

namespace {
std::mt19937& randomEngine() {
    static std::mt19937 engine{std::random_device{}()};
    return engine;
}
}  // namespace

void Pattern::setRandomSeed(unsigned int seed) { randomEngine().seed(seed); }

int Pattern::getLoopIndex() const { return std::max(loopCount, 0); }

void Pattern::resetLoops() { loopCount = -1; }

bool Pattern::rollChance(int percent) {
    if (percent >= Step::kMaxProbability) {
        return true;   // 100%：不用骰，也不會用掉亂數
    }
    if (percent <= 0) {
        return false;
    }
    std::uniform_int_distribution<int> dice(0, Step::kMaxProbability - 1);
    return dice(randomEngine()) < percent;
}

void Pattern::stopAll() {
    padSkips.clear();
    for (InstrumentTrack& track : tracks) {
        track.stop();
    }
}

// ---- 其他 -------------------------------------------------------------------

void Pattern::shiftTrack(int index, int amount) {
    checkTrackIndex(index);
    InstrumentTrack& track = tracks[static_cast<std::size_t>(index)];
    const int        n     = kStepCount;
    const int        shift = ((amount % n) + n) % n;   // -1 → 15：往左一格 = 往右 15 格
    if (shift == 0) {
        return;
    }
    if (!track.isMelody()) {
        std::array<Step, kStepCount> moved{};
        for (int i = 0; i < n; ++i) {
            moved[static_cast<std::size_t>((i + shift) % n)] = track.getStep(i);
        }
        for (int i = 0; i < n; ++i) {
            track.getStep(i) = moved[static_cast<std::size_t>(i)];
        }
        return;
    }
    const std::vector<Note> notes = track.getNotes();
    track.clearNotes();
    for (const Note& note : notes) {
        const int start = (note.step + shift) % n;
        track.addNote(start, note.row, std::min(note.length, n - start), note.velocity);
    }
}

StepClipboard Pattern::copySteps(int index) const {
    checkTrackIndex(index);
    const InstrumentTrack& track = tracks[static_cast<std::size_t>(index)];
    StepClipboard          clip;
    clip.kind  = track.getKind();
    clip.empty = false;
    for (int i = 0; i < kStepCount; ++i) {
        clip.steps[static_cast<std::size_t>(i)] = track.getStep(i);
    }
    clip.notes = track.getNotes();
    return clip;
}

bool Pattern::pasteSteps(int index, const StepClipboard& clip) {
    checkTrackIndex(index);
    InstrumentTrack& track = tracks[static_cast<std::size_t>(index)];
    if (clip.empty || clip.kind != track.getKind()) {
        return false;
    }
    if (track.isMelody()) {
        track.clearNotes();
        for (const Note& note : clip.notes) {
            track.addNote(note.step, note.row, note.length, note.velocity);
        }
    } else {
        for (int i = 0; i < kStepCount; ++i) {
            track.getStep(i) = clip.steps[static_cast<std::size_t>(i)];
        }
    }
    return true;
}

void Pattern::clearAllSteps() {
    for (InstrumentTrack& track : tracks) {
        track.clearSteps();
    }
}

Pattern Pattern::duplicate(std::string newName) const {
    Pattern copy(std::move(newName));
    copy.setEnabled(enabled);   // 獨立播放開關也一起複製（組員 A）
    for (const InstrumentTrack& src : tracks) {
        InstrumentTrack& dst = copy.addTrack(src.getTrackName());
        if (src.hasSample()) {
            dst.loadWavFile(src.getWavFilePath());
        }
        dst.setVolume(src.getVolume());
        dst.setMuted(src.isMuted());
        dst.setSoloed(src.isSoloed());
        dst.setTune(src.getTune());
        dst.setDecay(src.getDecay());
        dst.setPan(src.getPan());
        dst.setFilter(src.getFilter());
        dst.setRelease(src.getRelease());
        dst.setChokeGroup(src.getChokeGroup());
        for (int i = 0; i < kStepCount; ++i) {
            dst.getStep(i) = src.getStep(i);   // Step 可以直接複製：開關、力度、機率…全部一起
        }
        // 旋律音軌（組員 A）：種類、音高範圍、音符也要一起複製
        dst.setKind(src.getKind());
        dst.setOctave(src.getOctave());
        dst.setRootNote(src.getRootNote());
        for (const Note& note : src.getNotes()) {
            dst.addNote(note.step, note.row, note.length, note.velocity);
        }
    }
    return copy;
}

Pattern Pattern::makeDefault(std::string patternName, const std::string& samplesDir) {
    struct Preset {
        const char* trackName;
        const char* file;
    };
    static constexpr Preset kPresets[] = {
        {"Kick", "kick.wav"},
        {"Snare", "snare.wav"},
        {"Hi-Hat", "hihat.wav"},
        {"Clap", "clap.wav"},
    };

    Pattern pattern(std::move(patternName));
    for (const Preset& preset : kPresets) {
        InstrumentTrack& track = pattern.addTrack(preset.trackName);
        track.loadWavFile(samplesDir + "/" + preset.file);   // 失敗就只是沒有音色
    }
    return pattern;
}
