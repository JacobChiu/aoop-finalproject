#pragma once

#include "core/Pattern.h"

#include <imgui.h>

// =============================================================================
// PatternEditorPanel —— 單一 Pattern 編輯畫面（負責人：組員 A 徐偉瀞）
//
// 每條音軌一列：
//   名稱（可直接改） | 音色檔名 | 音量 | 16 格步進
//   （接下來會加上：新增 / 刪除音軌、匯入 .wav、試聽）
//
// 操作：
//   * 左鍵點格子：開 / 關
//   * 右鍵點格子：調整這一步的力度 (velocity, 0~127)，顏色越亮力度越大
//
// 跟組員 B 的約定：draw(...) 的參數保持不變，MainScreen 不需要修改。
//   highlightStep：正在播放的格子 (0~15)；-1 = 這個 Pattern 沒有在播
// =============================================================================
class PatternEditorPanel {
public:
    void draw(const ImVec2& pos, const ImVec2& size, Pattern& pattern, int highlightStep);

private:
    void drawHeader(const Pattern& pattern);
    void drawTrackTable(Pattern& pattern, int highlightStep);
    void drawStepNumberRow();
    void drawTrackRow(Pattern& pattern, int index, int highlightStep);
    void drawStepCells(InstrumentTrack& track, int highlightStep);
};
