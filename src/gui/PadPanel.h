#pragma once

#include "core/DrumPads.h"

#include <imgui.h>

// =============================================================================
// PadPanel —— 左下角的 4×4 打擊墊（負責人：組員 B 邱禹峰）
//
//   ┌ Pads ──────────────────────┐
//   │ [● Rec]  keys 1-4 Q-R A-F Z-V │
//   │ [1 Kick ][2 Snare][3 Hi-Hat][4 Clap ] │
//   │ [Q     ][W     ][E     ][R     ] │
//   │ ...                            │
//   └────────────────────────────┘
//  * 每個打擊墊顯示對應的按鍵和音軌名稱；用滑鼠點也可以敲
//  * 敲下去會亮一下；播放中，這一格有打開的音軌也會跟著拍子亮（像 MPC 的打擊墊燈）
//  * Rec 打開 + 播放中：敲的節奏會寫進正在播的 Pattern（對齊到最近的格子）
// =============================================================================
class PadPanel {
public:
    // 這個面板需要的高度（依目前字型計算）。preferred 是墊子最大的時候，
    // minimum 是視窗太矮時墊子縮到最小（還放得下按鍵字母和音軌名稱）
    static float preferredHeight();
    static float minimumHeight();

    void draw(const ImVec2& pos, const ImVec2& size, DrumPads& pads, Project& project,
              const PlaybackEngine& engine);
};
