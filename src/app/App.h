#pragma once

#include "core/PlaybackEngine.h"
#include "core/Project.h"
#include "gui/MainScreen.h"

#include <SFML/Graphics/RenderWindow.hpp>

// =============================================================================
// App —— 整個應用程式（負責人：組員 B 邱禹峰）
//
// 擁有：SFML 視窗、Project（資料）、PlaybackEngine（播放）、MainScreen（畫面）。
//
// 主迴圈每個畫面做的事：
//   1. 處理事件（關視窗、空白鍵播放 / 停止）
//   2. 算出距離上一個畫面經過的時間 → 交給播放引擎 update()
//   3. 用 ImGui 畫出整個畫面（MainScreen）
//   4. 顯示到視窗上
//
// 成員宣告的順序很重要：engine 記住 project 的位址，所以 project 要宣告在 engine 前面
// （C++ 依照宣告順序建構、反過來的順序解構）。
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

    sf::RenderWindow window;
    Project          project;
    PlaybackEngine   engine;
    MainScreen       screen;
    bool             imguiReady = false;
};
