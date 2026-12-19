#include "core/DrumPads.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace {

// 4×4 的按鍵排列，順序 = 打擊墊編號
constexpr char kPadKeys[DrumPads::kPadCount] = {'1', '2', '3', '4', 'Q', 'W', 'E', 'R',
                                                'A', 'S', 'D', 'F', 'Z', 'X', 'C', 'V'};
constexpr float kFlashFadeSeconds = 0.25f;   // 亮起來後多久完全變暗

}  // namespace

int DrumPads::padForKey(char key) {
    const char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(key)));
    for (int pad = 0; pad < kPadCount; ++pad) {
        if (kPadKeys[pad] == upper) {
            return pad;
        }
    }
    return -1;
}

char DrumPads::keyForPad(int pad) { return pad >= 0 && pad < kPadCount ? kPadKeys[pad] : '?'; }

std::vector<int> DrumPads::drumTracks(const Pattern& pattern) {
    std::vector<int> tracks;
    for (int i = 0; i < pattern.getTrackCount() && static_cast<int>(tracks.size()) < kPadCount; ++i) {
        if (!pattern.getTrack(i).isMelody()) {
            tracks.push_back(i);
        }
    }
    return tracks;
}

DrumPads::HitResult DrumPads::hit(int pad, Project& project, const PlaybackEngine& engine) {
    HitResult result;
    if (pad < 0 || pad >= kPadCount) {
        return result;
    }
    const bool playing      = engine.isPlaying();
    Pattern&   pattern      = project.getPattern(playing ? engine.getPlayingPatternIndex()
                                                         : project.getCurrentPatternIndex());
    const std::vector<int> tracks = drumTracks(pattern);
    if (pad >= static_cast<int>(tracks.size())) {
        return result;   // 這個打擊墊沒有對到音軌
    }
    result.track            = tracks[pad];
    InstrumentTrack& track  = pattern.getTrack(result.track);
    flash[pad]              = 1.f;

    if (recording && playing) {
        // 現在的位置（以格為單位，例如 4.7 = 第 5 格走了 70%）對齊到最近的格線
        const int    current = engine.getCurrentStep();
        const double here    = current + engine.getStepProgress();
        const int    target  = static_cast<int>(std::lround(here / gridSteps)) * gridSteps;
        result.recordedStep  = target % Pattern::kStepCount;
        track.setStepActive(result.recordedStep, true);
        if (target > current) {
            // 錄進還沒播到的格子：聲音已經在敲的當下響了，引擎播到那一格時跳過一次
            pattern.skipNextHit(result.track, result.recordedStep, target - current);
        }
    }
    // 不管錄到哪一格，敲下去就馬上發聲：手感靠的是「聽到的聲音跟著手」，
    // 錄進去的位置再交給對齊（MPC 等取樣機也是這樣做）
    track.preview();
    pattern.chokeOthers(result.track);   // 打擊墊也照 choke 規則：敲 closed hat 會切掉 open hat
    result.soundedNow = true;
    return result;
}

bool DrumPads::isRecording() const { return recording; }
int  DrumPads::getGridSteps() const { return gridSteps; }

void DrumPads::setGridSteps(int steps) {
    for (int choice : kGridChoices) {
        if (choice == steps) {
            gridSteps = steps;
        }
    }
}

void DrumPads::setRecording(bool on) { recording = on; }

void DrumPads::update(double deltaSeconds) {
    const float fade = static_cast<float>(deltaSeconds) / kFlashFadeSeconds;
    for (float& f : flash) {
        f = std::max(0.f, f - fade);
    }
}

float DrumPads::getFlash(int pad) const { return pad >= 0 && pad < kPadCount ? flash[pad] : 0.f; }
