#include "core/TapTempo.h"

#include "core/Project.h"

#include <algorithm>
#include <cmath>

int TapTempo::tap(double nowSeconds) {
    if (!taps.empty() && (nowSeconds - taps.back() > kResetAfterSeconds || nowSeconds < taps.back())) {
        taps.clear();   // 停太久（或時間倒退）：重新開始
    }
    taps.push_back(nowSeconds);
    if (static_cast<int>(taps.size()) > kMaxTaps) {
        taps.erase(taps.begin());
    }
    if (taps.size() < 2) {
        return 0;
    }
    const double averageInterval = (taps.back() - taps.front()) / static_cast<double>(taps.size() - 1);
    if (averageInterval <= 0.0) {
        return 0;
    }
    const int bpm = static_cast<int>(std::lround(60.0 / averageInterval));
    return std::clamp(bpm, Project::kMinBpm, Project::kMaxBpm);
}

int TapTempo::getTapCount() const { return static_cast<int>(taps.size()); }
