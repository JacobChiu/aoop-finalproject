#include "core/Pattern.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

// 參數不叫 name，避免 MSVC /W4 的 C4458（參數名稱遮住成員變數）
Pattern::Pattern(std::string patternName) : name(std::move(patternName)) {}

// ---- 名稱 -------------------------------------------------------------------

const std::string& Pattern::getName() const { return name; }

void Pattern::setName(std::string newName) { name = std::move(newName); }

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
    checkTrackIndex(index);
    tracks[index].stop();
    tracks.erase(tracks.begin() + index);
}

void Pattern::moveTrack(int from, int to) {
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
    // 有任何音軌按了 Solo：只播 Solo 的音軌；Mute 的音軌永遠不播
    const bool anySolo = std::any_of(tracks.begin(), tracks.end(),
                                     [](const InstrumentTrack& t) { return t.isSoloed(); });
    int sounded = 0;
    for (InstrumentTrack& track : tracks) {
        if (track.isMuted() || (anySolo && !track.isSoloed())) {
            if (track.getSoundingNoteCount() > 0) {
                track.stop();   // 播放中被靜音的旋律：正在響的長音也停掉
            }
            continue;
        }
        if (track.playStep(step)) {
            ++sounded;
        }
    }
    return sounded;
}

void Pattern::stopAll() {
    for (InstrumentTrack& track : tracks) {
        track.stop();
    }
}

// ---- 其他 -------------------------------------------------------------------

void Pattern::clearAllSteps() {
    for (InstrumentTrack& track : tracks) {
        track.clearSteps();
    }
}

Pattern Pattern::duplicate(std::string newName) const {
    Pattern copy(std::move(newName));
    for (const InstrumentTrack& src : tracks) {
        InstrumentTrack& dst = copy.addTrack(src.getTrackName());
        if (src.hasSample()) {
            dst.loadWavFile(src.getWavFilePath());
        }
        dst.setVolume(src.getVolume());
        dst.setMuted(src.isMuted());
        dst.setSoloed(src.isSoloed());
        for (int i = 0; i < kStepCount; ++i) {
            const Step& s = src.getStep(i);
            dst.setStepActive(i, s.getIsActive());
            dst.getStep(i).setVelocity(s.getVelocity());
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
