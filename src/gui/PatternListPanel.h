#pragma once

#include "core/PlaybackEngine.h"
#include "core/Project.h"

#include <imgui.h>

// =============================================================================
// PatternListPanel —— 左邊的「所有 Pattern」面板（負責人：組員 B 邱禹峰）
//
//  ┌ Patterns ────────────────┐
//  │ [New] [Copy] [Delete]     │
//  │ [Move up] [Move down]     │
//  │ ▶ Pattern 1               │   ← ▶ = 正在播放
//  │   Pattern 2   (selected)  │   ← 點一下切換要編輯的 Pattern
//  │ ...                       │
//  │ Name: [Pattern 2      ]   │   ← 改名
//  │ 4 tracks · 9 steps on     │
//  └───────────────────────────┘
//
// 刪除前會跳出確認視窗；只剩一個 Pattern 時「Delete」會變成灰色不能按。
// =============================================================================
class PatternListPanel {
public:
    void draw(const ImVec2& pos, const ImVec2& size, Project& project, const PlaybackEngine& engine);

private:
    void drawToolbar(Project& project);
    void drawList(Project& project, const PlaybackEngine& engine);
    void drawSelectedDetails(Project& project);
    void drawDeleteConfirmation(Project& project);

    int pendingDeleteIndex = -1;   // 等待使用者確認要刪除的 Pattern；-1 = 沒有
};
