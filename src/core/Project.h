#pragma once

#include "core/Arrangement.h"
#include "core/Pattern.h"

#include <string>
#include <vector>

// =============================================================================
// Project —— 整個專案（負責人：組員 B 邱禹峰）
//
// 一個 Project = 好幾個 Pattern + 目前選取的 Pattern + 速度 (BPM) + 一首歌（Arrangement）。
// GUI 的「單一 Pattern 編輯畫面」編輯的就是 getCurrentPattern()；
// 播放引擎 (PlaybackEngine) 也從這裡讀 BPM 和要播放的 Pattern。
//
// 規則：
//  * 專案裡「永遠至少有一個 Pattern」，所以 getCurrentPattern() 一定拿得到東西。
//    建立 Project 時會自動放一個預設鼓組的 "Pattern 1"；刪到只剩一個時 removePattern 回傳 false。
//  * 新增 / 複製 Pattern 後，會自動選取新的那一個。
//  * 刪除 / 移動 Pattern 時，「目前選取」會跟著同一個 Pattern 走（被刪掉的話就選旁邊的）。
//  * Project 是 move-only（因為 Pattern 是）。整個程式只需要一個 Project，放在 main 裡就好。
//  * 所有帶 index 的函式，index 超出範圍會丟 std::out_of_range。
// =============================================================================
class Project {
public:
    static constexpr int kMinBpm     = 40;
    static constexpr int kMaxBpm     = 300;
    static constexpr int kDefaultBpm = 120;
    static constexpr int kMinSwing   = 50;   // Swing：50% = 沒有搖擺
    static constexpr int kMaxSwing   = 75;

    // samplesFolder：新增 Pattern 時預設鼓組的音檔資料夾（相對於執行檔）。
    explicit Project(std::string samplesFolder = "assets/samples");

    Project(Project&&) noexcept            = default;
    Project& operator=(Project&&) noexcept = default;
    Project(const Project&)                = delete;
    Project& operator=(const Project&)     = delete;

    // ---- 速度 ---------------------------------------------------------------
    int  getBpm() const;
    void setBpm(int newBpm);   // 超出 40~300 會被夾住
    int  getSwing() const;     // Swing 百分比 50~75（播放引擎用）
    void setSwing(int percent);

    // ---- Pattern 管理 -------------------------------------------------------
    int            getPatternCount() const;
    Pattern&       getPattern(int index);
    const Pattern& getPattern(int index) const;

    // 在最後新增一個預設鼓組的 Pattern 並選取它。名稱留空會自動取 "Pattern N"（不重複）。
    Pattern& addPattern(std::string name = "");
    // 把一個做好的 Pattern 放到最後並選取它（之後讀檔時會用到）。
    Pattern& addPattern(Pattern pattern);
    // 複製第 index 個 Pattern，放在它的正後方並選取。新名稱是「原名 copy」（不重複）。
    Pattern& duplicatePattern(int index);
    // 刪除第 index 個 Pattern。只剩一個時不能刪，回傳 false。
    bool     removePattern(int index);
    // 把第 from 個 Pattern 移到第 to 個位置（「播放全部」模式就是照這個順序播）。
    void     movePattern(int from, int to);

    // ---- 目前選取 -----------------------------------------------------------
    int            getCurrentPatternIndex() const;
    void           selectPattern(int index);
    Pattern&       getCurrentPattern();
    const Pattern& getCurrentPattern() const;

    // 讓 range-for 可以直接走過所有 Pattern：for (Pattern& p : project) { ... }
    std::vector<Pattern>::iterator       begin();
    std::vector<Pattern>::iterator       end();
    std::vector<Pattern>::const_iterator begin() const;
    std::vector<Pattern>::const_iterator end() const;

    // ---- 歌曲（Song 模式用）--------------------------------------------------
    // 歌曲記的是 Pattern 的 index；刪除 / 移動 / 複製 Pattern 時，Project 會自動讓歌曲跟著更新。
    Arrangement&       getSong();

    // 每一幀呼叫：所有 Pattern 的聲音照各自的 decay 淡出（PlaybackEngine 會呼叫）
    void updateVoices(double deltaSeconds);
    const Arrangement& getSong() const;

    // ---- 其他 ---------------------------------------------------------------
    void               stopAll();   // 所有 Pattern 的所有音軌停止發聲
    void               resetLoops();   // 所有 Pattern 的循環次數歸零（開始播放時，條件觸發從頭算）
    const std::string& getSamplesDir() const;

private:
    void        checkPatternIndex(int index) const;
    bool        hasPatternNamed(const std::string& name) const;
    std::string nextDefaultName() const;                        // "Pattern N"，N 取最小沒用過的
    std::string makeUniqueName(const std::string& wanted) const; // 重複時加上 " 2"、" 3"…

    std::string          samplesDir;
    int                  bpm   = kDefaultBpm;
    int                  swing = kMinSwing;
    std::vector<Pattern> patterns;
    int                  currentIndex = 0;
    Arrangement          song;
};
