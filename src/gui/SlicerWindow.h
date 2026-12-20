#pragma once

#include "core/SampleSlicer.h"

#include <string>
#include <vector>

class Pattern;

// =============================================================================
// SlicerWindow —— Sample slicer 的浮動視窗（負責人：組員 A 徐偉瀞）
//
//   * 上方：平均切成 2 / 4 / 8 / 16 段
//   * 波形：點一段試聽；拖曳直線移動切點；雙擊加切點；右鍵刪切點
//   * 下方：「切好的每一段變成一條鼓音軌」加進目前的 Pattern
//
// 由 PatternEditorPanel 開啟和繪製（畫在所有面板上面，跟 piano roll 一樣）。
// =============================================================================
class SlicerWindow {
public:
    // 載入要切的音檔並打開視窗；載入失敗回傳 false（視窗不打開）
    bool open(const std::string& utf8Path);
    bool isOpen() const;
    void close();

    // 每一幀呼叫。locked = 目前的 Pattern 正在播放（不能新增音軌）。
    // 回傳這一幀加進 pattern 的音軌數；0 = 沒有加
    int draw(Pattern& pattern, bool locked);

    const std::string& getSourceName() const;   // 最後一次加入的音檔名稱（給狀態訊息用）

private:
    void drawWaveform();
    int  markerNear(float mouseX, float originX, float width) const;   // 滑鼠附近的切點（-1 = 沒有）

    SampleSlicer slicer;
    std::string  sourceName;
    bool         visible      = false;
    bool         appearing    = false;   // 剛打開：放到畫面中間
    bool         placeOnSteps = true;
    int          dragMarker   = -1;
    int          selected     = -1;      // 正在試聽 / 選取的那一段
    std::string  error;

    // 波形的高低點只在換檔或寬度改變時重算（長的音檔每一幀重算太慢）
    std::vector<float> lows;
    std::vector<float> highs;
    int                peaksColumns = 0;
    bool               peaksDirty   = true;
};
