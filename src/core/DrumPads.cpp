#include "core/DrumPads.h"

#include <algorithm>
#include <cctype>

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
        const bool closerToNext = engine.getStepProgress() >= 0.5;
        result.recordedStep     = closerToNext ? (engine.getCurrentStep() + 1) % Pattern::kStepCount
                                               : engine.getCurrentStep();
        track.setStepActive(result.recordedStep, true);
        if (closerToNext) {
            return result;   // 播放引擎馬上就會準時播出這一格，不要先響一次
        }
    }
    track.preview();
    pattern.chokeOthers(result.track);   // 打擊墊也照 choke 規則：敲 closed hat 會切掉 open hat
    result.soundedNow = true;
    return result;
}

bool DrumPads::isRecording() const { return recording; }

void DrumPads::setRecording(bool on) { recording = on; }

void DrumPads::update(double deltaSeconds) {
    const float fade = static_cast<float>(deltaSeconds) / kFlashFadeSeconds;
    for (float& f : flash) {
        f = std::max(0.f, f - fade);
    }
}

float DrumPads::getFlash(int pad) const { return pad >= 0 && pad < kPadCount ? flash[pad] : 0.f; }
