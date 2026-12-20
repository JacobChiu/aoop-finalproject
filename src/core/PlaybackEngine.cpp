#include "core/PlaybackEngine.h"

#include <algorithm>

PlaybackEngine::PlaybackEngine(Project& targetProject) : project(&targetProject) {}

// ---- 播放控制 ---------------------------------------------------------------

void PlaybackEngine::play() {
    if (playing) {
        return;
    }
    playing         = true;
    currentStep     = 0;
    elapsedInStep   = 0.0;
    songBar         = 0;    // Song 模式從第一小節開始
    soundingPattern = -1;
    lastRatchetCount = 0;
    project->resetLoops();   // 條件觸發（1:2、3:4…）從第一次循環開始算
    // Play all 從第一個有打開的 Pattern 開始（組員 A）
    playingPattern  = (mode == Mode::PlayAll) ? nextEnabledPattern(-1) : project->getCurrentPatternIndex();
    triggerCurrentStep();   // 按下播放的瞬間就要聽到第一拍
}

void PlaybackEngine::stop() {
    playing          = false;
    currentStep      = 0;
    elapsedInStep    = 0.0;
    lastSoundedCount = 0;
    songBar          = -1;
    soundingPattern  = -1;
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
    if (deltaSeconds > 0.0) {
        project->updateVoices(deltaSeconds);   // decay 淡出：停止時（試聽、打擊墊）也要跑
    }
    if (!playing || deltaSeconds <= 0.0) {
        return 0;
    }
    const double before = elapsedInStep;
    elapsedInStep += deltaSeconds;

    // Ratchet（組員 B）：這一格裡的連打，照「這一格走到哪裡」補上
    if (elapsedInStep < currentStepDuration()) {
        playRatchets(before / currentStepDuration(), elapsedInStep / currentStepDuration());
        return 0;
    }
    playRatchets(before / currentStepDuration(), 1.0);   // 這一格剩下的連打

    // 每一格都重新讀 BPM 和 Swing，播放中調整會立刻生效。
    // 剩下的零頭留給下一格，長時間播放才不會越跑越偏。
    int stepsAdvanced = 0;
    while (elapsedInStep >= currentStepDuration() && stepsAdvanced < 100000) {
        elapsedInStep -= currentStepDuration();
        advanceOneStep();
        ++stepsAdvanced;
    }
    triggerCurrentStep();   // 落後好幾格時只播最後一格
    playRatchets(0.0, elapsedInStep / currentStepDuration());
    return stepsAdvanced;
}

double PlaybackEngine::currentStepDuration() const {
    return swungStepDuration(project->getBpm(), project->getSwing(), currentStep);
}

double PlaybackEngine::swungStepDuration(int bpm, int swingPercent, int step) {
    // 每兩格一組（總長 = 兩格）：第一格佔 swing%，第二格佔剩下的。50% = 平均，沒有搖擺
    const double pair  = 2.0 * stepDurationSeconds(bpm);
    const double swing = std::clamp(swingPercent, Project::kMinSwing, Project::kMaxSwing) / 100.0;
    return step % 2 == 0 ? pair * swing : pair * (1.0 - swing);
}

void PlaybackEngine::advanceOneStep() {
    ++currentStep;
    if (currentStep >= Pattern::kStepCount) {
        currentStep = 0;   // 一小節播完
        if (mode == Mode::PlayAll) {
            playingPattern = nextEnabledPattern(playingPattern);   // 跳過關掉的 Pattern（組員 A）
        } else if (mode == Mode::Song && !project->getSong().isEmpty()) {
            songBar = (songBar + 1) % project->getSong().getBarCount();
        }
    }
}

// Play all 的獨立播放開關（組員 A）：從 after 的下一個開始往後找（循環）第一個打開的 Pattern。
// 剛好只有一個打開 → 一直播它；全部都關掉 → 退回播「目前選取」的 Pattern，不會卡住或沒聲音。
// 播放中把正在播的 Pattern 關掉：這一小節照樣播完，下一小節才跳過。
int PlaybackEngine::nextEnabledPattern(int after) const {
    const int count = project->getPatternCount();
    for (int i = 1; i <= count; ++i) {
        const int candidate = ((after + i) % count + count) % count;
        if (project->getPattern(candidate).isEnabled()) {
            return candidate;
        }
    }
    return project->getCurrentPatternIndex();
}

int PlaybackEngine::resolvePatternToPlay() {
    const Arrangement& song = project->getSong();
    if (mode == Mode::Song && !song.isEmpty()) {
        if (songBar < 0 || songBar >= song.getBarCount()) {
            songBar = 0;   // 剛切到 Song 模式，或播放中有小節被刪掉
        }
        // 每一格都重新查歌曲：Pattern 被移動 / 刪除時，歌曲裡的編號會被 Project 更新
        return song.getPatternAt(songBar);
    }
    if (mode == Mode::PlayAll) {
        // 播放中有 Pattern 被刪掉，避免 index 超出範圍
        return playingPattern < project->getPatternCount() ? playingPattern : nextEnabledPattern(-1);
    }
    // LoopPattern（以及歌曲是空的 Song 模式）：播「目前選取」的 Pattern。
    // 排隊模式下，播放中選了別的 Pattern 要等到小節開頭（第 0 格）才換過去
    const int selected = project->getCurrentPatternIndex();
    if (!switchAtBarEnd || currentStep == 0 || soundingPattern < 0 ||
        playingPattern >= project->getPatternCount()) {
        return selected;
    }
    return playingPattern;
}

bool PlaybackEngine::getSwitchAtBarEnd() const { return switchAtBarEnd; }

void PlaybackEngine::setSwitchAtBarEnd(bool atBarEnd) { switchAtBarEnd = atBarEnd; }

int PlaybackEngine::getQueuedPatternIndex() const {
    const bool followsSelection = mode == Mode::LoopPattern || (mode == Mode::Song && project->getSong().isEmpty());
    if (!playing || !switchAtBarEnd || !followsSelection) {
        return -1;
    }
    const int selected = project->getCurrentPatternIndex();
    return selected != getPlayingPatternIndex() ? selected : -1;
}

void PlaybackEngine::triggerCurrentStep() {
    playingPattern = resolvePatternToPlay();
    if (soundingPattern != playingPattern) {
        stopMelodyTails(soundingPattern);   // 換 Pattern 了：舊的旋律長音放開，不要拖到新的小節
        soundingPattern = playingPattern;
    }
    lastSoundedCount = project->getPattern(playingPattern).playStep(currentStep);
    metronome.onStep(currentStep);
}

Metronome& PlaybackEngine::getMetronome() { return metronome; }

const Metronome& PlaybackEngine::getMetronome() const { return metronome; }

void PlaybackEngine::playRatchets(double fromFraction, double toFraction) {
    if (soundingPattern < 0 || soundingPattern >= project->getPatternCount() || toFraction <= fromFraction) {
        return;
    }
    lastRatchetCount += project->getPattern(soundingPattern).playRatchetHits(currentStep, fromFraction, toFraction);
}

int PlaybackEngine::getRatchetHitCount() const { return lastRatchetCount; }

void PlaybackEngine::stopMelodyTails(int patternIndex) {
    if (patternIndex < 0 || patternIndex >= project->getPatternCount()) {
        return;
    }
    for (InstrumentTrack& track : project->getPattern(patternIndex)) {
        if (track.isMelody()) {
            track.releaseNotes();   // 只放開旋律（照 release 淡出）；鼓的尾音（例如銅鈸）讓它自然響完
        }
    }
}

// ---- 給 GUI 顯示用 ----------------------------------------------------------

int PlaybackEngine::getCurrentStep() const { return currentStep; }

int PlaybackEngine::getPlayingPatternIndex() const {
    // 播放中有 Pattern 被刪掉時，在走到下一格之前也要回傳有效的 index，
    // 不然 GUI 用它去 project.getPattern() 會丟出 out_of_range
    return std::min(playingPattern, project->getPatternCount() - 1);
}

int PlaybackEngine::getLastSoundedTrackCount() const { return lastSoundedCount; }

double PlaybackEngine::getStepProgress() const {
    if (!playing) {
        return 0.0;
    }
    return std::clamp(elapsedInStep / currentStepDuration(), 0.0, 1.0);
}

int PlaybackEngine::getPlayingBar() const {
    const Arrangement& song = project->getSong();
    if (!playing || mode != Mode::Song || song.isEmpty()) {
        return -1;
    }
    return std::clamp(songBar, 0, song.getBarCount() - 1);
}
