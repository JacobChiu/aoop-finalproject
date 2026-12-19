#pragma once

#include <vector>

// =============================================================================
// TapTempo —— 跟著音樂敲幾下，算出 BPM（負責人：組員 B 邱禹峰）
//
// 每敲一下呼叫 tap(現在的秒數)。用最近幾下的平均間隔算速度；
// 停超過 2 秒再敲，就當作重新開始。
// =============================================================================
class TapTempo {
public:
    static constexpr double kResetAfterSeconds = 2.0;   // 停這麼久就重新算
    static constexpr int    kMaxTaps           = 5;     // 只看最近 5 下

    // 回傳算出來的 BPM（40~300）；才敲第一下還算不出來時回傳 0
    int tap(double nowSeconds);
    int getTapCount() const;

private:
    std::vector<double> taps;
};
