#pragma once

// =============================================================================
// Filter —— 每條音軌的濾波器（負責人：組員 B 邱禹峰）
//
// 一顆雙向旋鈕，跟 DJ 混音器的 FILTER 旋鈕一樣：
//   0        = 關掉（聲音原封不動）
//   往左 (-)  = 低通：越轉越悶，-100 時只剩低音（截止頻率 20 kHz → 150 Hz）
//   往右 (+)  = 高通：越轉越薄，+100 時只剩高音（截止頻率 20 Hz → 4 kHz）
// 截止頻率在對數尺度上平均移動（人耳聽音高是對數的），所以旋鈕每一段聽起來變化差不多。
//
// 濾波器本身是 RBJ「Audio EQ Cookbook」的二階 biquad（Q = 0.707，Butterworth，沒有共振峰）。
// 現場播放（每個 sf::Sound 一個）和 WAV 匯出用同一個類別，兩邊聽起來一樣。
// =============================================================================
class Filter {
public:
    static constexpr int kMinAmount = -100;
    static constexpr int kMaxAmount = 100;

    // 旋鈕位置 → 截止頻率（Hz）；0 回傳 0（沒有濾波）
    static double cutoffFor(int amount);

    // 設定旋鈕位置和取樣率；跟上次一樣就不重算係數（每個音訊區塊都會呼叫）
    void set(int amount, double sampleRate);
    int  getAmount() const;

    // 處理一個取樣（單聲道）。amount = 0 時直接回傳 x
    float process(float x);
    void  reset();   // 清掉濾波器的記憶（新的一下開始時）

private:
    int    amount = 0;
    double rate   = 0.0;
    // biquad 係數（已經除以 a0）
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    // Direct Form I 的記憶：前兩個輸入、前兩個輸出
    double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
};
