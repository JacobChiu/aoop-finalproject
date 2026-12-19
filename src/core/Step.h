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

private:
    bool isActive = false;
    int  velocity = kDefaultVelocity;
    int  probability = kMaxProbability;
    int  ratchet     = 1;
};
