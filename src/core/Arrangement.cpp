#include "core/Arrangement.h"

#include <algorithm>
#include <stdexcept>
#include <string>

// ---- 查詢 -------------------------------------------------------------------

int Arrangement::getBarCount() const { return static_cast<int>(bars.size()); }

bool Arrangement::isEmpty() const { return bars.empty(); }

bool Arrangement::isFull() const { return getBarCount() >= kMaxBars; }

int Arrangement::getPatternAt(int bar) const {
    checkBar(bar);
    return bars[bar];
}

const std::vector<int>& Arrangement::getBars() const { return bars; }

void Arrangement::checkBar(int bar) const {
    if (bar < 0 || bar >= getBarCount()) {
        throw std::out_of_range("Arrangement: bar " + std::to_string(bar) + " is out of range (" +
                                std::to_string(getBarCount()) + " bars)");
    }
}

void Arrangement::checkPattern(int patternIndex) {
    if (patternIndex < 0) {
        throw std::invalid_argument("Arrangement: pattern index must not be negative");
    }
}

// ---- 編輯 -------------------------------------------------------------------

bool Arrangement::appendBar(int patternIndex) { return insertBar(getBarCount(), patternIndex); }

bool Arrangement::insertBar(int bar, int patternIndex) {
    checkPattern(patternIndex);
    if (bar < 0 || bar > getBarCount()) {
        throw std::out_of_range("Arrangement: cannot insert at bar " + std::to_string(bar));
    }
    if (isFull()) {
        return false;
    }
    bars.insert(bars.begin() + bar, patternIndex);
    return true;
}

void Arrangement::setBar(int bar, int patternIndex) {
    checkBar(bar);
    checkPattern(patternIndex);
    bars[bar] = patternIndex;
}

bool Arrangement::removeBar(int bar) {
    if (bar < 0 || bar >= getBarCount()) {
        return false;
    }
    bars.erase(bars.begin() + bar);
    return true;
}

void Arrangement::moveBar(int from, int to) {
    checkBar(from);
    checkBar(to);
    const auto first = bars.begin();
    if (from < to) {
        std::rotate(first + from, first + from + 1, first + to + 1);
    } else if (to < from) {
        std::rotate(first + to, first + from, first + from + 1);
    }
}

void Arrangement::clear() { bars.clear(); }

// ---- 跟 Project 同步 --------------------------------------------------------

void Arrangement::onPatternRemoved(int index) {
    bars.erase(std::remove(bars.begin(), bars.end(), index), bars.end());
    for (int& p : bars) {
        if (p > index) {
            --p;
        }
    }
}

void Arrangement::onPatternMoved(int from, int to) {
    if (from == to) {
        return;
    }
    for (int& p : bars) {
        if (p == from) {
            p = to;
        } else if (from < to && p > from && p <= to) {
            --p;   // 前面的被搬到後面，中間的往前補
        } else if (to < from && p >= to && p < from) {
            ++p;   // 後面的被搬到前面，中間的往後擠
        }
    }
}

void Arrangement::onPatternInserted(int index) {
    for (int& p : bars) {
        if (p >= index) {
            ++p;
        }
    }
}
