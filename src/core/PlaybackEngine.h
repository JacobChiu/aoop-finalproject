#pragma once

#include "core/Metronome.h"
#include "core/Project.h"

// =============================================================================
// PlaybackEngine —— 播放引擎 / BPM 計時（負責人：組員 B 邱禹峰）
//
// 讓 Project 裡的節奏「照速度動起來」：每過一格的時間，就讓 Pattern 播放下一格。
//
// 一格的時間 = 60 / BPM / 4 秒（16 格 = 4 拍 = 一小節，所以一格是 1/4 拍）。
//   例：120 BPM → 每格 0.125 秒，一小節 2 秒。
// Swing（MPC 的招牌功能）：每兩格一組，第一格拉長、第二格縮短，反拍晚一點出來，節奏有搖擺感。
//   50% = 平均（沒有搖擺），66% ≈ 三連音的感覺，最多 75%。
//
// 用法：主程式的迴圈每一個畫面呼叫一次 update(經過的秒數)，引擎會自己判斷時間到了沒。
// 這樣不需要開執行緒，也不會跟 GUI 同時改到資料。
//
// 三種模式：
//  * LoopPattern：一直循環「目前選取」的 Pattern。播放中選了別的 Pattern，
//                 這一小節播完才換過去（像 Elektron、TR-8S 的 pattern 排隊，節奏不會被切斷）；
//                 setSwitchAtBarEnd(false) 就改成下一格馬上換。
//  * PlayAll    ：從第一個 Pattern 開始，依照 Project 裡的順序一個接一個播，播完回到第一個。
//  * Song       ：照 Project 的歌曲（Arrangement）一小節一小節播，播完最後一小節回到第一小節。
//                 歌曲是空的時候，跟 LoopPattern 一樣循環目前選取的 Pattern。
//
// 換到別的 Pattern 時，舊 Pattern 裡「旋律音軌」還在響的長音會立刻停掉
// （鼓的尾音不停，讓銅鈸之類的聲音自然響完）。
//
// 注意：引擎記住的是 Project 的位址，Project 必須比引擎活得久（兩個都放在 main 裡就好）。
// =============================================================================
class PlaybackEngine {
public:
    enum class Mode {
        LoopPattern,   // 循環目前的 Pattern
        PlayAll,       // 依序播放全部 Pattern
        Song,          // 照歌曲（Arrangement）的小節順序播放
    };

    explicit PlaybackEngine(Project& project);

    // ---- 播放控制 -----------------------------------------------------------
    // 從第 0 格開始播放，並立刻播出第 0 格。已經在播放時呼叫不會有任何作用。
    void play();
    // 停止播放、所有聲音停止，下次 play() 從頭開始。
    void stop();
    // 播放中就停止，停止中就播放（給空白鍵 / 播放按鈕用）。
    void togglePlay();
    bool isPlaying() const;

    Mode getMode() const;
    void setMode(Mode newMode);   // 播放中也可以切換，從下一格開始生效

    // Pattern 排隊（LoopPattern 模式）：true（預設）= 播放中選了別的 Pattern，播完這一小節才換
    bool getSwitchAtBarEnd() const;
    void setSwitchAtBarEnd(bool atBarEnd);
    // 排在下一小節要播的 Pattern；沒有排隊（或沒在播放）回傳 -1。畫面用來顯示「下一個」
    int getQueuedPatternIndex() const;

    // ---- 計時 ---------------------------------------------------------------
    // 主迴圈每個畫面呼叫一次，傳入距離上次呼叫經過的秒數。
    // 回傳這次往前走了幾格（0 代表時間還沒到）。
    // 如果一次經過太久（例如拖動視窗時程式卡住），會直接跳到正確的位置，
    // 只播出最後那一格，不會一口氣補播一堆聲音。
    int update(double deltaSeconds);

    // ---- 給 GUI 顯示用 -------------------------------------------------------
    int getCurrentStep() const;            // 目前（剛播出）的是第幾格，0~15
    int getPlayingPatternIndex() const;    // 正在播哪一個 Pattern（播放中才有意義；保證是有效的 index）
    int getLastSoundedTrackCount() const;  // 最近一格有幾條音軌發聲
    int getPlayingBar() const;             // Song 模式播放中：正在播歌曲的第幾小節；其他情況 -1
    // 這一格已經走了多少（0 = 剛播出這一格，接近 1 = 快到下一格）。即時錄音對齊格子用。
    double getStepProgress() const;
    int    getRatchetHitCount() const;   // 開始播放以來的 Ratchet 連打數（測試用）

    // 節拍器（打開後每一拍響一聲）
    Metronome&       getMetronome();
    const Metronome& getMetronome() const;

    // 某個 BPM 下一格的秒數 = 60 / BPM / 4
    static double stepDurationSeconds(int bpm);
    // 加上 Swing 之後第 step 格的秒數：偶數格（1、3、5…拍點）變長，奇數格變短，兩格加起來不變
    static double swungStepDuration(int bpm, int swingPercent, int step);

private:
    int  nextEnabledPattern(int after) const;   // Play all：下一個有打開的 Pattern（組員 A）
    void advanceOneStep();
    void triggerCurrentStep();
    int    resolvePatternToPlay();
    double currentStepDuration() const;          // 依照模式決定這一格要播哪個 Pattern
    void stopMelodyTails(int patternIndex);

    Project* project;
    Mode     mode               = Mode::LoopPattern;
    bool     playing            = false;
    int      currentStep        = 0;
    int      playingPattern     = 0;
    int      lastSoundedCount   = 0;
    int      songBar            = -1;    // Song 模式正在播的小節
    bool     switchAtBarEnd     = true;  // Pattern 排隊：小節結束才換
    int      soundingPattern    = -1;    // 上一格實際發聲的 Pattern（用來偵測「換 Pattern 了」）
    int      lastRatchetCount   = 0;     // 開始播放以來響了幾下 Ratchet 連打（測試用）
    void     playRatchets(double fromFraction, double toFraction);
    double   elapsedInStep      = 0.0;   // 這一格已經過了幾秒
    Metronome metronome;
};
