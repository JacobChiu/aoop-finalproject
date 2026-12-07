#include "core/PlaybackEngine.h"

#include <algorithm>

PlaybackEngine::PlaybackEngine(Project& targetProject) : project(&targetProject) {}

// ---- 播放控制 ---------------------------------------------------------------

void PlaybackEngine::play() {
    if (playing) {
        return;
    }
    playing        = true;
    currentStep    = 0;
    elapsedInStep  = 0.0;
    playingPattern = (mode == Mode::PlayAll) ? 0 : project->getCurrentPatternIndex();
    triggerCurrentStep();   // 按下播放的瞬間就要聽到第一拍
}

void PlaybackEngine::stop() {
    playing          = false;
    currentStep      = 0;
    elapsedInStep    = 0.0;
    lastSoundedCount = 0;
    project->stopAll();
}

void PlaybackEngine::togglePlay() {
    if (playing) {
        stop();
    } else {
        play();
    }
}

bool PlaybackEngine::isPlaying() const { return playing; }

PlaybackEngine::Mode PlaybackEngine::getMode() const { return mode; }

void PlaybackEngine::setMode(Mode newMode) { mode = newMode; }

// ---- 計時 -------------------------------------------------------------------

double PlaybackEngine::stepDurationSeconds(int bpm) {
    return 60.0 / static_cast<double>(std::max(bpm, 1)) / 4.0;
}

int PlaybackEngine::update(double deltaSeconds) {
    if (!playing || deltaSeconds <= 0.0) {
        return 0;
    }
    elapsedInStep += deltaSeconds;

    // 每次都重新讀 BPM，播放中調整速度會立刻生效
    const double stepDuration = stepDurationSeconds(project->getBpm());
    if (elapsedInStep < stepDuration) {
        return 0;
    }

    const int stepsToAdvance = static_cast<int>(elapsedInStep / stepDuration);
    elapsedInStep -= stepsToAdvance * stepDuration;   // 剩下的零頭留給下一格，長時間播放才不會越跑越偏

    for (int i = 0; i < stepsToAdvance; ++i) {
        advanceOneStep();
    }
    triggerCurrentStep();   // 落後好幾格時只播最後一格
    return stepsToAdvance;
}

void PlaybackEngine::advanceOneStep() {
    ++currentStep;
    if (currentStep >= Pattern::kStepCount) {
        currentStep = 0;
        if (mode == Mode::PlayAll) {
            playingPattern = (playingPattern + 1) % project->getPatternCount();
        }
    }
}

void PlaybackEngine::triggerCurrentStep() {
    if (mode == Mode::LoopPattern) {
        // 循環模式永遠播「目前選取」的 Pattern，播放中切換也會跟著換
        playingPattern = project->getCurrentPatternIndex();
    } else if (playingPattern >= project->getPatternCount()) {
        // 播放中有 Pattern 被刪掉，避免 index 超出範圍
        playingPattern = 0;
    }
    lastSoundedCount = project->getPattern(playingPattern).playStep(currentStep);
}

// ---- 給 GUI 顯示用 ----------------------------------------------------------

int PlaybackEngine::getCurrentStep() const { return currentStep; }

int PlaybackEngine::getPlayingPatternIndex() const {
    // 播放中有 Pattern 被刪掉時，在走到下一格之前也要回傳有效的 index，
    // 不然 GUI 用它去 project.getPattern() 會丟出 out_of_range
    return std::min(playingPattern, project->getPatternCount() - 1);
}

int PlaybackEngine::getLastSoundedTrackCount() const { return lastSoundedCount; }
