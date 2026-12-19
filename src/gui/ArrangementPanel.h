#pragma once

#include "core/Arrangement.h"

#include <imgui.h>

class Project;

// =============================================================================
// ArrangementPanel —— 歌曲排序的編曲列（負責人：組員 A 徐偉瀞）
//
//   Song  [A][A][B][A][C] ...                     [+ Add bar] [Clear]
//
//   * + Add bar：把「目前選取」的 Pattern 加到最後
//   * 左鍵點某一小節：換成目前選取的 Pattern
//   * 拖曳小節：調整順序；右鍵：刪除那一小節
//   * 播放中（playingBar >= 0）鎖定編輯；白框 = 正在播的小節，會自動捲過去
//
// 給組員 B：在 MainScreen 選一個位置呼叫 draw()，建議高度 preferredHeight()。
// =============================================================================
class ArrangementPanel {
public:
    // 需要的高度（標題列 + 說明文字 + 一排小節 + 捲軸），依目前字型和樣式計算，
    // 換字型（例如中文介面）也會跟著變。（組員 B：原本固定 78，放進主畫面時小節被切掉，改成用算的）
    static float preferredHeight();

    // playingBar：Song 模式播放中正在播第幾小節；沒有在播 Song 傳 -1
    // locked：要不要鎖住編輯（建議傳「正在播放」）
    void draw(const ImVec2& pos, const ImVec2& size, Arrangement& song, const Project& project, int playingBar,
              bool locked);

private:
    void drawBars(Arrangement& song, const Project& project, int playingBar, bool locked);
    void applyPendingEdit(Arrangement& song, const Project& project);

    // 在走訪小節的途中不能改 vector：先記下來，畫完再做
    int pendingSet      = -1;   // 換成目前選取的 Pattern
    int pendingRemove   = -1;
    int pendingMoveFrom = -1;
    int pendingMoveTo   = -1;

    int lastPlayingBar = -1;    // 播放頭換小節時才自動捲動
};
