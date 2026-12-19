#pragma once

#include "core/DrumPads.h"
#include "core/PlaybackEngine.h"
#include "core/Project.h"
#include "gui/ArrangementPanel.h"
#include "gui/PadPanel.h"
#include "gui/PatternEditorPanel.h"
#include "gui/PatternListPanel.h"
#include "gui/TopBar.h"

#include <imgui.h>

#include <string>

// =============================================================================
// MainScreen —— 主畫面的版面配置（負責人：組員 B 邱禹峰）
//
//   ┌ File ───────────────────────────────────────────────────────────────┐ ← 選單列
//   ├──────────────────────── TopBar（頂部控制列）────────────────────────┤
//   ├───────────────┬─────────────────────────────────────────────────────┤
//   │ PatternList   │ ArrangementPanel（歌曲編曲列，組員 A）               │
//   │ （所有 Pattern）├─────────────────────────────────────────────────────┤
//   │               │ PatternEditor                                       │
//   ├───────────────┤ （目前選取 Pattern 的編輯畫面，組員 A）              │
//   │ PadPanel（打擊墊）│                                                     │
//   └───────────────┴─────────────────────────────────────────────────────┘
//
// 每個畫面都呼叫一次 draw()。這裡只用 ImGui，不碰 SFML 視窗和檔案：
// 使用者在 File 選單選了什麼，draw() 就回傳對應的 FileAction，
// 由 App 去叫出 Windows 存檔視窗、呼叫 JsonExporter。
// =============================================================================
class MainScreen {
public:
    enum class FileAction {
        None,
        NewProject,   // 使用者已經在確認視窗按了「New project」
        Open,
        Save,
        SaveAs,
        Quit,
    };

    // 畫出整個畫面，回傳這個畫面使用者要求的檔案動作（大部分時候是 None）
    FileAction draw(const ImVec2& displaySize, Project& project, PlaybackEngine& engine, DrumPads& pads);

    // 下一個畫面跳出訊息視窗（例如存檔失敗的原因）
    void showMessage(std::string title, std::string text);
    // 下一個畫面跳出「要開新專案嗎？」確認視窗（給 Ctrl+N 用）
    void askNewProject();
    // 目前有沒有開著的選單或對話框（開著的時候 App 不處理快捷鍵）
    static bool isPopupOpen();

private:
    FileAction drawMenuBar(float& menuBarHeight);
    FileAction drawNewProjectConfirmation();
    void       drawMessage();

    TopBar             topBar;
    PatternListPanel   patternList;
    ArrangementPanel   songPanel;
    PadPanel           padPanel;
    PatternEditorPanel patternEditor;

    bool        newProjectRequested = false;
    bool        messageRequested    = false;
    std::string messageTitle;
    std::string messageText;
};
