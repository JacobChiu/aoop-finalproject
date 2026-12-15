#pragma once

#include <vector>

// =============================================================================
// Arrangement —— 歌曲排序（負責人：組員 A 徐偉瀞）
//
// 記錄「第幾小節播哪一個 Pattern」，例如 [0, 0, 1, 0, 2] = A A B A C。
// 一小節 = 一個 Pattern 的 16 格。播放引擎在 Song 模式下，每播完一小節就用
// getPatternAt(下一小節) 決定接下來播哪一個 Pattern，播完最後一小節回到第一小節。
//
// Pattern 用 Project 裡的 index 表示，所以 Project 刪除 / 移動 / 複製 Pattern 時，
// 一定要呼叫下面對應的 onPattern...() 讓編號跟著更新（各 1 行，見 README）。
// =============================================================================
class Arrangement {
public:
    static constexpr int kMaxBars = 64;

    // ---- 查詢 ---------------------------------------------------------------
    int                     getBarCount() const;
    bool                    isEmpty() const;
    bool                    isFull() const;
    int                     getPatternAt(int bar) const;   // bar 超出範圍丟 std::out_of_range
    const std::vector<int>& getBars() const;

    // ---- 編輯（patternIndex < 0 丟 std::invalid_argument）--------------------
    bool appendBar(int patternIndex);               // 已滿 (kMaxBars) 回傳 false
    bool insertBar(int bar, int patternIndex);      // bar 可以是 0 ~ getBarCount()
    void setBar(int bar, int patternIndex);         // 把第 bar 小節換成別的 Pattern
    bool removeBar(int bar);                        // bar 無效回傳 false
    void moveBar(int from, int to);                 // 跟 Project::movePattern 一樣：from 那一格搬到 to
    void clear();

    // ---- 給 Project 呼叫：Pattern 清單變動時同步編號 --------------------------
    void onPatternRemoved(int index);               // 用到它的小節一起刪掉，後面的編號 -1
    void onPatternMoved(int from, int to);          // 對應 Project::movePattern(from, to)
    void onPatternInserted(int index);              // 有 Pattern 插在 index（例如複製），>= index 的編號 +1

private:
    void checkBar(int bar) const;
    static void checkPattern(int patternIndex);

    std::vector<int> bars;
};
