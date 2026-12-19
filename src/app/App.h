#pragma once

#include "core/DrumPads.h"
#include "core/PlaybackEngine.h"
#include "core/Project.h"
#include "export/JsonExporter.h"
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
//   3. 用 ImGui 畫出整個畫面（MainScreen），拿到使用者在 File 選單選的動作
//   4. 執行檔案動作（開檔 / 存檔視窗、JsonExporter）
//   5. 顯示到視窗上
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
    void handleFileAction(MainScreen::FileAction action);
    void newProject();
    void openProject();
    void saveProject();
    void saveProjectAs();
    void saveProjectTo(const std::string& path);
    void updateWindowTitle();

    sf::RenderWindow       window;
    std::string            samplesDir;
    Project                project;
    PlaybackEngine         engine;
    MainScreen             screen;
    DrumPads               pads;
    JsonExporter           exporter;
    std::string            currentFile;   // 目前專案的檔案路徑（UTF-8）；還沒存過是空字串
    sf::Clock              frameClock;
    MainScreen::FileAction pendingAction = MainScreen::FileAction::None;   // 快捷鍵要求的動作
    bool                   imguiReady    = false;
};
