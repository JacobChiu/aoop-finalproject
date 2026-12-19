#pragma once

#include "core/PlaybackEngine.h"
#include "core/Project.h"
#include "core/TapTempo.h"

#include <imgui.h>

// =============================================================================
// TopBar —— 頂部控制列（負責人：組員 B 邱禹峰）
//
// ┌──────────────────────────────────────────────────────────────────────────┐
// │ [ Play ]  BPM [====|=====] 120   (•) Loop pattern ( ) Play all   ▮▯▯▯ ... │
// └──────────────────────────────────────────────────────────────────────────┘
//  * Play / Stop：開始 / 停止播放（鍵盤空白鍵也可以）
//  * BPM：速度 40~300（Ctrl + 點一下可以直接輸入數字）；Tap（或 T 鍵）跟著音樂敲幾下設定速度
//  * 節拍器開關、Swing
//  * 模式：循環目前的 Pattern / 依序播放全部 Pattern / Song（照歌曲；歌曲是空的時候不能選）
//  * 右邊 16 個小燈：正在播第幾格，以及正在播哪個 Pattern（Song 模式再加上第幾小節）
// =============================================================================
class TopBar {
public:
    void draw(const ImVec2& pos, const ImVec2& size, Project& project, PlaybackEngine& engine);

private:
    static void  drawStepLights(const PlaybackEngine& engine);
    static float stepLightsWidth();

    TapTempo tapTempo;
};
