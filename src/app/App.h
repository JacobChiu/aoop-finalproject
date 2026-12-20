#pragma once

#include "core/DrumPads.h"
#include "core/PlaybackEngine.h"
#include "core/Project.h"
#include "core/Settings.h"
#include "core/UndoHistory.h"
#include "export/JsonExporter.h"
#include "platform/FileDialog.h"
#include "gui/MainScreen.h"

#include <SFML/Graphics/RenderWindow.hpp>
#include <SFML/System/Clock.hpp>

#include <string>

// =============================================================================
// App —— 整個應用程式（負責人：組員 B 邱禹峰）
//
// 擁有：SFML 視窗、Project（資料）、PlaybackEngine（播放）、MainScreen（畫面）、
//       JsonExporter（存檔 / 讀檔）。
//
// 主迴圈每個畫面做的事：
//   1. 處理事件（關視窗、空白鍵播放 / 停止、打擊墊按鍵、Ctrl+N / O / S / R 快捷鍵）
//   2. 算出距離上一個畫面經過的時間 → 交給播放引擎 update()
//   3. 用 ImGui 畫出整個畫面（MainScreen），拿到使用者在選單選的動作
//   4. 有輸入（點滑鼠、按鍵）的話，做一次快照記進 UndoHistory（復原 / 有沒有沒存的修改）
//   5. 顯示到視窗上，再執行選單動作（開檔 / 存檔視窗、JsonExporter、復原 / 重做）
//
// 成員宣告的順序很重要：C++ 依照宣告順序建構、反過來的順序解構。
// project 要用 samplesDir，engine 要記住 project 的位址，所以順序是 samplesDir → project → engine。
// =============================================================================
class App {
public:
    App();
    ~App();

    App(const App&)            = delete;
    App& operator=(const App&) = delete;

    // 開始主迴圈，直到視窗被關掉。回傳值給 main 當程式結束碼。
    int run();

private:
    void processEvents();
    void handleAction(MainScreen::MenuAction action);
    void runAfterSaveQuestion(MainScreen::MenuAction action);   // 有沒存的修改就先問
    void performAction(MainScreen::MenuAction action);
    void newProject();
    void openProject();
    void saveProject();
    void saveProjectAs();
    void saveProjectTo(const std::string& path);
    // 匯出 MIDI / WAV：拿著 Exporter&，不用知道是哪一種格式（多型）
    void exportWith(const Exporter& format, const platform::FileType& type);
    void updateWindowTitle();

    // ---- 介面大小（組員 B）------------------------------------------------------
    // 畫面用真正的螢幕像素畫（不會被 Windows 放大到糊掉），整個介面放大 uiScale 倍：
    // ImGui 用「邏輯座標」排版（跟 100% 時一樣），算圖時乘上 uiScale，字型也用這個密度畫
    void applyUiScale(bool resizeWindow);
    void saveSettings();

    // ---- 復原 / 重做 -----------------------------------------------------------
    std::string takeSnapshot() const;
    void        recordHistory();                       // 內容有變就記成新的一步
    void        restoreSnapshot(const std::string& text);

    sf::RenderWindow       window;
    std::string            samplesDir;
    Project                project;
    PlaybackEngine         engine;
    MainScreen             screen;
    DrumPads               pads;
    JsonExporter           exporter;
    std::string            currentFile;   // 目前專案的檔案路徑（UTF-8）；還沒存過是空字串
    JsonExporter           snapshotter;   // 做快照用（不含「選取哪個 Pattern」）
    UndoHistory            history;
    bool                   historyCheckPending = false;   // 有輸入，等編輯結束後檢查要不要記一步
    sf::Clock              frameClock;
    MainScreen::MenuAction pendingAction  = MainScreen::MenuAction::None;   // 快捷鍵要求的動作
    MainScreen::MenuAction deferredAction = MainScreen::MenuAction::None;   // 等「要存檔嗎？」回答後再做
    bool                   imguiReady     = false;
    Settings               settings;              // 介面大小、語言（關掉程式也記住）
    float                  systemScale = 1.f;     // Windows 的縮放比例
    float                  uiScale     = 1.f;     // 現在用的介面縮放
    float                  fitScale    = 0.f;     // 螢幕放得下整個版面的最大縮放（0 = 還沒算）
};
