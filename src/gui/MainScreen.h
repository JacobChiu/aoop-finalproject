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
//   ┌ File  Edit ─────────────────────────────────────────────────────────┐ ← 選單列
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
// 使用者在 File / Edit 選單選了什麼，draw() 就回傳對應的 MenuAction，
// 由 App 去叫出 Windows 存檔視窗、呼叫 JsonExporter、復原 / 重做。
// =============================================================================
class MainScreen {
public:
    // 使用者在選單、快捷鍵或對話框要求的動作；由 App 去執行（開檔視窗、存檔、復原……）
    enum class MenuAction {
        None,
        NewProject,
        Open,
        Save,
        SaveAs,
        ExportMidi,
        ExportWav,
        Quit,
        Undo,
        Redo,
        AnswerSave,       // 「要存檔嗎？」→ Save
        AnswerDontSave,   // 「要存檔嗎？」→ Don't save
        AnswerCancel,     // 「要存檔嗎？」→ Cancel
    };

    // 畫出整個畫面，回傳這個畫面使用者要求的動作（大部分時候是 None）
    MenuAction draw(const ImVec2& displaySize, Project& project, PlaybackEngine& engine, DrumPads& pads);

    // 下一個畫面跳出訊息視窗（例如存檔失敗的原因）
    void showMessage(std::string title, std::string text);
    // 下一個畫面跳出「要存檔嗎？」（有沒存的修改時，開新專案 / 開檔 / 離開之前問）
    void askToSaveChanges(std::string fileName);
    // Edit 選單的 Undo / Redo 能不能按
    void setUndoAvailable(bool canUndo, bool canRedo);
    // 目前有沒有開著的選單或對話框（開著的時候 App 不處理快捷鍵）
    static bool isPopupOpen();

private:
    MenuAction drawMenuBar(float& menuBarHeight, Project& project, const PlaybackEngine& engine);
    void       drawKitMenu(Project& project, const PlaybackEngine& engine);
    void       drawTemplateMenu(Project& project);
    std::string lastKit = "808";   // 上一次選的鼓組（風格範本不用自己的鼓組時，用它的聲音）
    bool        templateOwnKit = true;   // 風格範本用每個風格自己的鼓組
    MenuAction drawSaveChangesQuestion();
    void       drawMessage();

    TopBar             topBar;
    PatternListPanel   patternList;
    ArrangementPanel   songPanel;
    PadPanel           padPanel;
    PatternEditorPanel patternEditor;

    bool        saveQuestionRequested = false;
    std::string saveQuestionFile;
    bool        undoAvailable = false;
    bool        redoAvailable = false;
    bool        messageRequested    = false;
    std::string messageTitle;
    std::string messageText;
};
