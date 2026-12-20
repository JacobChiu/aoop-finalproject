#pragma once

// =============================================================================
// Step —— 一個步進格（負責人：組員 A 徐偉瀞）
//
// 只記錄「這一格要不要發聲」以及「發聲力度」，不碰任何音訊物件。
// velocity 採 MIDI 慣例 0~127，方便日後擴充 MIDI 匯出。
// =============================================================================
class Step {
public:
    static constexpr int kMinVelocity     = 0;
    static constexpr int kMaxVelocity     = 127;
    static constexpr int kDefaultVelocity = 127;
    static constexpr int kMaxProbability  = 100;   // 機率格（組員 B 加的）：100% = 每次都響
    static constexpr int kMaxRatchet      = 4;     // Ratchet（組員 B 加的）：一格最多連打 4 下
    static constexpr int kMaxConditionCycle = 4;   // 條件觸發（組員 B 加的）：最多每 4 次一循環

    Step() = default;
    explicit Step(bool active, int velocity = kDefaultVelocity);

    void toggle();
    void setActive(bool state);
    bool getIsActive() const;

    int  getVelocity() const;
    void setVelocity(int velocity);   // 超出範圍會被夾到 0~127

    // 機率（組員 B 加的，Elektron 風格）：每次播到這一格，有幾 % 的機會真的發聲。0~100，預設 100
    int  getProbability() const;
    void setProbability(int percent);   // 超出範圍會被夾到 0~100

    // Ratchet（組員 B 加的）：這一格平均分成幾下連打（1 = 一般的一下，2~4 = 連打，hi-hat 滾奏、鼓花）
    int  getRatchet() const;
    void setRatchet(int hits);          // 超出範圍會被夾到 1~4

    // 條件觸發（組員 B 加的，Elektron 的 trig condition）：A:B = 每 B 次播到這個 Pattern，只有第 A 次響。
    // 1:1（預設）= 每次都響；1:2 = 第 1、3、5…次；2:2 = 第 2、4、6…次；4:4 = 每 4 次的最後一次（過門）
    int  getConditionA() const;
    int  getConditionB() const;
    void setCondition(int a, int b);            // b 夾在 1~4，a 夾在 1~b
    bool conditionMet(int loopIndex) const;     // 第 loopIndex 次（從 0 算）播到時要不要響

private:
    bool isActive = false;
    int  velocity = kDefaultVelocity;
    int  probability = kMaxProbability;
    int  ratchet     = 1;
    int  conditionA  = 1;
    int  conditionB  = 1;
};
