#pragma once

#include "core/PlaybackEngine.h"
#include "core/Project.h"

#include <array>
#include <vector>

// =============================================================================
// DrumPads —— 鍵盤打擊墊 + 即時錄音（負責人：組員 B 邱禹峰）
//
// 像 MPC 一樣，把鍵盤當成 4×4 的打擊墊：
//
//     [1] [2] [3] [4]        打擊墊 1~4
//     [Q] [W] [E] [R]        打擊墊 5~8
//     [A] [S] [D] [F]        打擊墊 9~12
//     [Z] [X] [C] [V]        打擊墊 13~16
//
// 第 n 個打擊墊 = 目前 Pattern 的第 n 條「鼓」音軌（旋律音軌不算）。
//
// 即時錄音（Rec 打開、而且正在播放時）：敲下去的時間對齊到「最近的格子」寫進 Pattern。
//  * 比較靠近目前這一格（這一格還沒走過一半）：寫進這一格，並且馬上發聲。
//  * 比較靠近下一格：寫進下一格，這時「不」馬上發聲——再過不到半格，播放引擎就會
//    準時播出它，聽起來剛好在拍子上（不會一下太早、一下重複響兩次）。
//  * 已經在下一小節的話（第 16 格後半敲下去），寫進同一個 Pattern 的第 1 格。
// 沒在播放、或 Rec 沒打開：只發出聲音，不寫進格子。
//
// 這個類別不碰鍵盤和畫面：App 把按鍵轉成「第幾個打擊墊」，畫面呼叫 hit() 和 getFlash()。
// =============================================================================
class DrumPads {
public:
    static constexpr int kPadCount = 16;

    // 鍵盤字元（'1'、'Q'、'a'…）→ 打擊墊編號 0~15；不是打擊墊的鍵回傳 -1
    static int  padForKey(char key);
    // 打擊墊編號 → 鍵盤上的字（大寫），給畫面顯示用
    static char keyForPad(int pad);

    // 這個 Pattern 的打擊墊對應：第 i 個元素 = 第 i 個打擊墊對到的音軌 index（只有鼓音軌）
    static std::vector<int> drumTracks(const Pattern& pattern);

    struct HitResult {
        int  track        = -1;      // 對到哪條音軌；-1 = 這個打擊墊沒有音軌
        int  recordedStep = -1;      // 寫進第幾格；-1 = 沒有錄音
        bool soundedNow   = false;   // 這次有沒有馬上發聲
    };

    // 敲第 pad 個打擊墊。播放中敲的是「正在播的 Pattern」，沒在播放時是「目前選取的 Pattern」。
    HitResult hit(int pad, Project& project, const PlaybackEngine& engine);

    bool isRecording() const;
    void setRecording(bool on);

    // 錄音的對齊解析度（像 MPC 的 Timing Correct、SP-404 的 Quantize GRID）：
    // 1 = 1/16 音符（每一格）、2 = 1/8（每兩格）、4 = 1/4（每一拍）。
    // 敲下去的時間對齊到最近的格線；格子比較粗時，比較不容易「敲早一點就錄到隔壁格」
    static constexpr int kGridChoices[] = {1, 2, 4};
    int  getGridSteps() const;
    void setGridSteps(int steps);   // 不是 1 / 2 / 4 的值會被忽略

    // 畫面用的亮度（敲下去 = 1，之後慢慢變暗）；update() 每個畫面呼叫一次
    void  update(double deltaSeconds);
    float getFlash(int pad) const;

private:
    bool                       recording = false;
    int                        gridSteps = 1;
    std::array<float, kPadCount> flash{};
};
