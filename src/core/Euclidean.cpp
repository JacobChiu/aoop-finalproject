#include "core/Euclidean.h"

#include <algorithm>

namespace euclid {

std::array<bool, kSteps> generate(int hits, int rotation) {
    hits = std::clamp(hits, 0, kSteps);
    const int shift = ((rotation % kSteps) + kSteps) % kSteps;   // 負的也可以
    std::array<bool, kSteps> pattern{};
    for (int i = 0; i < kSteps; ++i) {
        pattern[(i + shift) % kSteps] = (i * hits) % kSteps < hits;
    }
    return pattern;
}

void apply(InstrumentTrack& track, int hits, int rotation) {
    const std::array<bool, kSteps> pattern = generate(hits, rotation);
    for (int i = 0; i < kSteps; ++i) {
        track.setStepActive(i, pattern[i]);
    }
}

}  // namespace euclid
