#pragma once

#include "core/InstrumentTrack.h"

#include <array>
#include <string>
#include <vector>

// 一條音軌的格子（鼓）或音符（旋律）：複製 / 貼上用
struct StepClipboard {
    TrackKind                         kind  = TrackKind::Drum;
    bool                              empty = true;
    std::array<Step, InstrumentTrack::kStepCount> steps{};
    std::vector<Note>                 notes;
};

// =============================================================================
// Pattern —— 一段 16 步的節奏（負責人：組員 B 邱禹峰）
//
// 一個 Pattern = 名稱 + 好幾條 InstrumentTrack（例如 Kick / Snare / Hi-Hat）。
// 播放引擎每走一步就呼叫 playStep(step)，讓所有音軌播放這一步。
//
// 注意：
//  * 因為 InstrumentTrack 只能移動、不能複製，Pattern 也一樣是 move-only。
//    放進 std::vector<Pattern> 沒問題；要「複製一份 Pattern」請用 duplicate()。
//  * addTrack() 回傳的 InstrumentTrack& 只在下一次新增 / 刪除 / 移動音軌之前有效，
//    之後請用 index 透過 getTrack(i) 重新取得。
//  * 所有帶 index 的函式，index 超出範圍會丟 std::out_of_range（跟 InstrumentTrack 一致）。
// =============================================================================
class Pattern {
public:
    static constexpr int kStepCount = InstrumentTrack::kStepCount;   // 16

    explicit Pattern(std::string patternName = "Pattern 1");

    Pattern(Pattern&&) noexcept            = default;
    Pattern& operator=(Pattern&&) noexcept = default;
    Pattern(const Pattern&)                = delete;
    Pattern& operator=(const Pattern&)     = delete;

    // ---- 名稱 ---------------------------------------------------------------
    const std::string& getName() const;
    void               setName(std::string newName);

    // 「全部播放」(Play all) 時要不要播這個 Pattern（提案的「獨立播放開關」，組員 A 加的）。
    // 預設打開；只影響 Play all，「循環目前 Pattern」和 Song 模式不受影響。
    bool isEnabled() const;
    void setEnabled(bool on);

    // ---- 音軌管理 -----------------------------------------------------------
    // 在最後面新增一條空音軌並回傳它（還沒有音色，要再呼叫 loadWavFile）。
    // 名稱留空時自動取名為 "Track N"。
    InstrumentTrack& addTrack(std::string trackName = "");
    // 刪除第 index 條音軌，後面的音軌會往前補。
    void             removeTrack(int index);
    // 把第 from 條音軌移到第 to 個位置，其他音軌的相對順序不變。
    void             moveTrack(int from, int to);

    int                    getTrackCount() const;
    InstrumentTrack&       getTrack(int index);
    const InstrumentTrack& getTrack(int index) const;

    // 讓 range-for 可以直接走過所有音軌：for (InstrumentTrack& t : pattern) { ... }
    std::vector<InstrumentTrack>::iterator       begin();
    std::vector<InstrumentTrack>::iterator       end();
    std::vector<InstrumentTrack>::const_iterator begin() const;
    std::vector<InstrumentTrack>::const_iterator end() const;

    // ---- 播放 ---------------------------------------------------------------
    // 讓每條音軌播放第 step 步，回傳這一步實際發聲的音軌數（給 GUI 做視覺回饋用）。
    // step 必須在 0~15，沒有任何音軌時也會檢查。
    int  playStep(int step);

    // 這條音軌現在聽得到嗎？（沒被 Mute，而且「沒有人 Solo」或「它自己有 Solo」）
    // 播放、MIDI / WAV 匯出都用同一個規則。index 超出範圍丟 std::out_of_range
    bool isTrackAudible(int index) const;

    // Choke（組員 B）：第 index 條音軌發聲時，要切掉哪些音軌（同一個 choke group 的其他音軌）。
    // 經典用法：Closed Hat 和 Open Hat 設成同一組，打 closed 時正在響的 open 會被切掉
    std::vector<int> chokeTargets(int index) const;
    void             chokeOthers(int index);   // 真的把它們停掉

    // Ratchet（組員 B）：這一格裡 (fromFraction, toFraction] 這段時間該響的「連打」。
    // fraction 是這一格走了多少（0~1）；一格連打 n 下，就在 1/n、2/n… 的位置各響一次。
    // 只有這一格剛才真的有響的音軌（機率骰中了）才會連打。回傳這次響了幾下
    int playRatchetHits(int step, double fromFraction, double toFraction);

    // 打擊墊錄音（組員 B）：敲下去的那一刻已經先響了，錄進「還沒播到」的第 step 格。
    // 播放引擎接下來 stepsAhead 格內播到這一格時，這條音軌跳過一次，才不會連響兩下。
    // 過了 stepsAhead 格還沒播到（例如換了 Pattern）就作廢
    void skipNextHit(int index, int step, int stepsAhead);

    // 條件觸發（組員 B）：這個 Pattern 從開始播放以來是第幾次循環（0 起算）。
    // playStep(0) 時加一，所以一小節裡的每一格看到的是同一個數字。resetLoops() 回到「還沒播過」
    int  getLoopIndex() const;
    void resetLoops();

    // 機率格用的亂數種子（測試時設定固定的種子，結果才會每次都一樣）
    static void setRandomSeed(unsigned int seed);
    void stopAll();
    // 每一幀呼叫：讓每條音軌照自己的 decay 淡出（PlaybackEngine 會呼叫）
    void updateVoices(double deltaSeconds);

    // ---- 編輯工具（組員 B）---------------------------------------------------
    // 整條音軌往右（amount > 0）或往左移 amount 格，超出 16 格的從另一頭繞回來（像 TR-8S 的 SHIFT）。
    // 鼓：力度、機率、連打跟著格子一起移。旋律：音符一起移，繞過頭的音符長度會被截到第 16 格
    void shiftTrack(int index, int amount);
    // 複製第 index 條音軌的格子 / 音符（不含音色、音量）
    StepClipboard copySteps(int index) const;
    // 貼到第 index 條音軌，取代原本的格子 / 音符。鼓只能貼到鼓、旋律只能貼到旋律；不能貼回傳 false
    bool pasteSteps(int index, const StepClipboard& clip);

    // ---- 其他 ---------------------------------------------------------------
    void clearAllSteps();   // 所有音軌的步進全部設為 OFF（音色、音量保留）

    // 複製出一份內容完全相同的新 Pattern：音軌名稱、音色、音量、每一步的 ON/OFF 與力度。
    // 音色會依照原本的檔案路徑重新載入一次。
    Pattern duplicate(std::string newName) const;

    // 建立預設鼓組：Kick / Snare / Hi-Hat / Clap 四條音軌（步進全空）。
    // samplesDir 是放 kick.wav 等檔案的資料夾；找不到檔案的音軌只是沒有音色，不會出錯。
    static Pattern makeDefault(std::string patternName = "Pattern 1",
                               const std::string& samplesDir = "assets/samples");

private:
    void        checkTrackIndex(int index) const;
    static void checkStep(int step);
    static bool rollChance(int percent);   // 有 percent% 的機會回傳 true
    void        markFired(int index, int step);

    std::string                  name;
    bool                         enabled = true;   // Play all 時要不要播（組員 A）
    std::vector<InstrumentTrack> tracks;
    int                          loopCount = -1;   // 條件觸發：playStep(0) 被呼叫了幾次 - 1
    std::vector<int>             firedAtStep;   // 每條音軌上一次在第幾格真的響了（Ratchet 用，-1 = 沒有）
    struct PadSkip {
        int step      = -1;   // 要跳過的格子；-1 = 沒有
        int stepsLeft = 0;    // 再走幾格就作廢
    };
    std::vector<PadSkip>         padSkips;      // 每條音軌一個（打擊墊錄音用）
    bool                         consumeSkip(int index, int step);
};
