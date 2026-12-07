#pragma once

#include "core/Pattern.h"

#include <imgui.h>

// =============================================================================
// PatternEditorPanel —— 單一 Pattern 編輯畫面（正式版負責人：組員 A 徐偉瀞）
//
// ⚠ 目前這個檔案是組員 B 先放的「暫時版本」：
//    只有「每條音軌 16 格、點一下開 / 關」這個最基本的功能，
//    目的是讓主視窗、播放引擎現在就能實際測試（點格子 → 按 Play → 聽到節奏）。
//
// 組員 A 接手時：
//  * 直接改寫 PatternEditorPanel.cpp 的內容即可（可以自由新增成員函式 / 成員變數）。
//  * 只要保持 draw(...) 這個函式的參數不變，App / MainScreen 都不用改。
//  * 新增 / 刪除音軌：pattern.addTrack(...) / pattern.removeTrack(i)（見 README 的 Pattern 說明）
//  * 匯入 .wav：track.loadWavFile(utf8Path)；Windows 開檔視窗可以放在 src/platform/
//
// 參數：
//  * pattern        目前選取、要編輯的 Pattern
//  * highlightStep  正在播放的那一格（0~15），要畫出播放位置；-1 代表這個 Pattern 沒有在播
// =============================================================================
class PatternEditorPanel {
public:
    void draw(const ImVec2& pos, const ImVec2& size, Pattern& pattern, int highlightStep);

private:
    static void drawStepNumbers(float gridLeft);
    static void drawTrackRow(InstrumentTrack& track, float gridLeft, int highlightStep);
};
