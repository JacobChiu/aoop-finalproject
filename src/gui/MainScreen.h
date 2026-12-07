#pragma once

#include "core/PlaybackEngine.h"
#include "core/Project.h"
#include "gui/PatternEditorPanel.h"
#include "gui/PatternListPanel.h"
#include "gui/TopBar.h"

#include <imgui.h>

// =============================================================================
// MainScreen —— 主畫面的版面配置（負責人：組員 B 邱禹峰）
//
//   ┌──────────────────────── TopBar（頂部控制列）────────────────────────┐
//   ├───────────────┬─────────────────────────────────────────────────────┤
//   │ PatternList   │ PatternEditor                                       │
//   │ （所有 Pattern）│ （目前選取 Pattern 的編輯畫面，組員 A）              │
//   │               │                                                     │
//   └───────────────┴─────────────────────────────────────────────────────┘
//
// 每個畫面都呼叫一次 draw()。這裡只用 ImGui，不碰 SFML 視窗，
// 所以視窗大小由外面（App）傳進來。
// =============================================================================
class MainScreen {
public:
    void draw(const ImVec2& displaySize, Project& project, PlaybackEngine& engine);

private:
    TopBar             topBar;
    PatternListPanel   patternList;
    PatternEditorPanel patternEditor;
};
