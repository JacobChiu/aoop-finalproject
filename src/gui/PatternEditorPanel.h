#pragma once

#include "core/Instruments.h"
#include "core/Pattern.h"
#include "gui/SlicerWindow.h"

#include <imgui.h>

#include <array>
#include <string>

// =============================================================================
// PatternEditorPanel —— 單一 Pattern 編輯畫面（負責人：組員 A 徐偉瀞）
//
// 每條音軌一列：
//   名稱（可直接改） | 音色（Load 匯入 .wav） | 音量 | 16 格步進 | 試聽 / 上移 / 下移 / 刪除
// 下方：新增空白音軌、從 .wav 新增音軌、清除所有步進
//
// 旋律音軌（貝斯、吉他…）：Steps 欄顯示音符縮圖，Sound 欄顯示取樣的音高。
// 下方的「+ Add melody track」可以選內建音色，或匯入一個單音 .wav。
// 按旋律音軌的 Notes（或點音符縮圖）會打開 piano roll 視窗：
//   兩個八度 × 16 格；左鍵點空格放音符、往右拖拉長、右鍵刪除；點左邊琴鍵試聽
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
    void drawMuteSolo(InstrumentTrack& track);      // 組員 B 加的：Mute / Solo
    void drawEuclidPopup(InstrumentTrack& track);   // 組員 B 加的：Euclidean 節奏產生器
    void drawHeader(const Pattern& pattern, bool locked);
    void drawTrackTable(Pattern& pattern, int highlightStep, bool locked);
    void drawStepNumberRow();
    void drawTrackRow(Pattern& pattern, int index, int highlightStep, bool locked);
    void drawStepCells(InstrumentTrack& track, int index, int highlightStep);
    void drawFooter(Pattern& pattern, bool locked);
    void drawDeletePopup(Pattern& pattern, bool locked);
    void setStatus(std::string text, bool isError);
    void requestWavFor(int target);   // target = 音軌 index，或 kNewTrackTarget
    void applyPendingLoad(Pattern& pattern, bool locked);
    void drawPathPopup(Pattern& pattern, bool locked);
    void loadInto(InstrumentTrack& track, const std::string& path);
    void addTrackFromFile(Pattern& pattern, const std::string& path, bool melody);
    void drawMelodyStrip(const Pattern& pattern, InstrumentTrack& track, int index, int highlightStep);
    void drawAddMelodyMenu(Pattern& pattern);
    void addMelodyPreset(Pattern& pattern, const instruments::Instrument& item);
    void openPianoRoll(const Pattern& pattern, int index);
    void drawPianoRoll(Pattern& pattern, int highlightStep);
    void drawPianoRollGrid(InstrumentTrack& track, int highlightStep);

    static constexpr int kNewTrackTarget = -2;   // 「從 .wav 新增音軌」
    static constexpr int kNewMelodyTarget = -3;  // 「從單音 .wav 新增旋律音軌」
    static constexpr int kSliceTarget     = -4;  // 「切取樣」：選好的 .wav 交給 slicer 視窗
    void openSlicer(const std::string& path);

    std::array<char, 64> newTrackName{};

    // 刪除確認：按下 Delete 先記住要刪哪一條，確認視窗按 Delete 才真的刪
    int            pendingDelete        = -1;
    const Pattern* pendingDeletePattern = nullptr;
    bool           requestDeletePopup   = false;

    // 上移 / 下移：畫完整張表格之後才執行，避免一邊走訪一邊改變順序
    StepClipboard clipboard;   // 組員 B：⋯ 選單的「複製 / 貼上格子」

    int pendingMoveFrom = -1;
    int pendingMoveTo   = -1;

    // Windows 檔案視窗選好的檔案：等表格畫完才載入
    int         pendingLoadTarget = -1;
    std::string pendingLoadPath;

    // 沒有 Windows 檔案視窗時（非 Windows 平台）改用輸入路徑的小視窗
    int                    pathTarget       = -1;
    bool                   requestPathPopup = false;
    std::array<char, 1024> pathBuffer{};

    // 編輯區最下面的狀態訊息（例如「已刪除 Kick」、「載入失敗」）
    std::string    statusText;
    bool           statusIsError = false;
    const Pattern* statusPattern = nullptr;   // 換到別的 Pattern 時清掉訊息

    // piano roll 視窗：編輯哪一個 Pattern 的第幾條音軌（-1 = 沒有打開）
    int            pianoRollTrack   = -1;
    const Pattern* pianoRollPattern = nullptr;
    bool           pianoRollAppear  = false;   // 剛打開：把視窗放到畫面中間
    int            dragNote         = -1;      // 正在拖曳拉長的音符 index

    SlicerWindow slicer;   // 「切取樣」浮動視窗
};
