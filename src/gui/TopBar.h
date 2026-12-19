#pragma once

#include "core/PlaybackEngine.h"
#include "core/Project.h"
#include "core/TapTempo.h"

#include <imgui.h>

// =============================================================================
// TopBar —— 頂部控制列（負責人：組員 B 邱禹峰）
//
// ┌───────────────────────────────────────────────────────────────────────────────┐
// │ (▶)  ┌ LCD ──────────────────────────────┐  (BPM) (SWING)  [TAP  ]  [循環|全部|歌曲] │
// │      │ 120 BPM   BAR 02/05   PLAY        │                 [Click]                 │
// │      │ SW 58%    STEP 05/16  Pattern 1   │                                         │
// │      │ ▮▯▯▯ ▯▯▯▯ ▯▯▯▯ ▯▯▯▯                │                                         │
// └───────────────────────────────────────────────────────────────────────────────┘
//  * ▶ / ■：開始 / 停止播放（鍵盤空白鍵也可以）
//  * LCD（參考 Akai MPC 的螢幕）：BPM、Swing、第幾小節、第幾格、正在播的 Pattern、16 個小燈
//  * BPM、SWING 旋鈕：上下拖曳，Shift 微調，雙擊回到預設值；TAP（或 T 鍵）跟著音樂敲幾下設定速度
//  * Click：節拍器開關
//  * 模式：循環目前的 Pattern / 依序播放全部 Pattern / Song（照歌曲；歌曲是空的時候不能選）
// =============================================================================
class TopBar {
public:
    void draw(const ImVec2& pos, const ImVec2& size, Project& project, PlaybackEngine& engine);

private:
    static constexpr ImVec2 kLcdSize{400.f, 60.f};
    static void drawLcd(const Project& project, const PlaybackEngine& engine, float y);

    TapTempo tapTempo;
};
