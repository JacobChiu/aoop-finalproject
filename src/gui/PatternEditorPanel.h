#pragma once

#include "core/Pattern.h"

#include <imgui.h>

#include <array>
#include <string>

// =============================================================================
// PatternEditorPanel —— 單一 Pattern 編輯畫面（負責人：組員 A 徐偉瀞）
//
// 每條音軌一列：
//   名稱（可直接改） | 音色檔名 | 音量 | 16 格步進
//   上移 / 下移 / 刪除音軌；下方可以新增空白音軌、清除所有步進
//
// 操作：
//   * 左鍵點格子：開 / 關
//   * 右鍵點格子：調整這一步的力度 (velocity, 0~127)，顏色越亮力度越大
//   * 這個 Pattern 正在播放時，新增 / 刪除 / 移動音軌會被鎖住（防呆）；
//     步進、力度、音量仍然可以即時調整
//   * 刪除音軌前會先跳出確認視窗
//
// 跟組員 B 的約定：draw(...) 的參數保持不變，MainScreen 不需要修改。
//   highlightStep：正在播放的格子 (0~15)；-1 = 這個 Pattern 沒有在播
// =============================================================================
class PatternEditorPanel {
public:
    void draw(const ImVec2& pos, const ImVec2& size, Pattern& pattern, int highlightStep);

private:
    void drawHeader(const Pattern& pattern, bool locked);
    void drawTrackTable(Pattern& pattern, int highlightStep, bool locked);
    void drawStepNumberRow();
    void drawTrackRow(Pattern& pattern, int index, int highlightStep, bool locked);
    void drawStepCells(InstrumentTrack& track, int highlightStep);
    void drawFooter(Pattern& pattern, bool locked);
    void drawDeletePopup(Pattern& pattern, bool locked);
    void setStatus(std::string text, bool isError);

    std::array<char, 64> newTrackName{};

    // 刪除確認：按下 Delete 先記住要刪哪一條，確認視窗按 Delete 才真的刪
    int            pendingDelete        = -1;
    const Pattern* pendingDeletePattern = nullptr;
    bool           requestDeletePopup   = false;

    // 上移 / 下移：畫完整張表格之後才執行，避免一邊走訪一邊改變順序
    int pendingMoveFrom = -1;
    int pendingMoveTo   = -1;

    // 編輯區最下面的狀態訊息（例如「已刪除 Kick」、「載入失敗」）
    std::string    statusText;
    bool           statusIsError = false;
    const Pattern* statusPattern = nullptr;   // 換到別的 Pattern 時清掉訊息
};
