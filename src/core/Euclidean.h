#pragma once

#include "core/InstrumentTrack.h"

#include <array>

// =============================================================================
// Euclidean 節奏產生器（負責人：組員 B 邱禹峰）
//
// 「16 格裡打 k 下，盡量平均分布」——Godfried Toussaint 發現世界各地很多傳統節奏
// 都是這個規則，例如 8 格打 3 下 = x..x..x.（古巴 tresillo）、16 格打 4 下 = 四拍大鼓。
//
// 算法（Bresenham 畫直線同一個概念）：第 i 格要打，當且僅當 (i × k) mod n < k。
// rotation 把整個節奏往右轉幾格，同一個分布可以換不同的起點。
// =============================================================================
namespace euclid {

constexpr int kSteps = InstrumentTrack::kStepCount;   // 16

// hits：打幾下（0~16，超出會夾住）；rotation：往右轉幾格（可以是負的）
std::array<bool, kSteps> generate(int hits, int rotation = 0);

// 把產生的節奏寫進音軌：打開的格子用原本的力度，其他格子關掉
void apply(InstrumentTrack& track, int hits, int rotation = 0);

}  // namespace euclid
