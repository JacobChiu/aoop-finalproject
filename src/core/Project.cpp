#include "core/Project.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

Project::Project(std::string samplesFolder) : samplesDir(std::move(samplesFolder)) {
    patterns.push_back(Pattern::makeDefault("Pattern 1", samplesDir));
}

// ---- 速度 -------------------------------------------------------------------

int Project::getBpm() const { return bpm; }

void Project::setBpm(int newBpm) { bpm = std::clamp(newBpm, kMinBpm, kMaxBpm); }

int Project::getSwing() const { return swing; }

void Project::setSwing(int percent) { swing = std::clamp(percent, kMinSwing, kMaxSwing); }

// ---- 內部工具 ---------------------------------------------------------------

void Project::checkPatternIndex(int index) const {
    if (index < 0 || index >= getPatternCount()) {
        throw std::out_of_range("Project: pattern index " + std::to_string(index) +
                                " is out of range (pattern count = " +
                                std::to_string(getPatternCount()) + ")");
    }
}

bool Project::hasPatternNamed(const std::string& name) const {
    return std::any_of(patterns.begin(), patterns.end(),
                       [&](const Pattern& p) { return p.getName() == name; });
}

std::string Project::nextDefaultName() const {
    for (int n = 1;; ++n) {
        std::string candidate = "Pattern " + std::to_string(n);
        if (!hasPatternNamed(candidate)) {
            return candidate;
        }
    }
}

std::string Project::makeUniqueName(const std::string& wanted) const {
    if (!hasPatternNamed(wanted)) {
        return wanted;
    }
    for (int n = 2;; ++n) {
        std::string candidate = wanted + " " + std::to_string(n);
        if (!hasPatternNamed(candidate)) {
            return candidate;
        }
    }
}

// ---- Pattern 管理 -----------------------------------------------------------

int Project::getPatternCount() const { return static_cast<int>(patterns.size()); }

Pattern& Project::getPattern(int index) {
    checkPatternIndex(index);
    return patterns[index];
}

const Pattern& Project::getPattern(int index) const {
    checkPatternIndex(index);
    return patterns[index];
}

Pattern& Project::addPattern(std::string name) {
    if (name.empty()) {
        name = nextDefaultName();
    }
    return addPattern(Pattern::makeDefault(std::move(name), samplesDir));
}

Pattern& Project::addPattern(Pattern pattern) {
    patterns.push_back(std::move(pattern));
    currentIndex = getPatternCount() - 1;
    return patterns.back();
}

Pattern& Project::duplicatePattern(int index) {
    checkPatternIndex(index);
    Pattern copy = patterns[index].duplicate(makeUniqueName(patterns[index].getName() + " copy"));
    patterns.insert(patterns.begin() + index + 1, std::move(copy));
    song.onPatternInserted(index + 1);   // 歌曲裡 index+1 以後的編號往後移
    currentIndex = index + 1;
    return patterns[currentIndex];
}

bool Project::removePattern(int index) {
    checkPatternIndex(index);
    if (getPatternCount() == 1) {
        return false;   // 至少要留一個
    }
    patterns[index].stopAll();
    patterns.erase(patterns.begin() + index);
    song.onPatternRemoved(index);        // 歌曲裡用到它的小節一起刪掉

    // 讓「目前選取」繼續指向同一個 Pattern；被刪的剛好是選取的那個，就改選原本位置（或最後一個）
    if (index < currentIndex) {
        --currentIndex;
    } else if (currentIndex >= getPatternCount()) {
        currentIndex = getPatternCount() - 1;
    }
    return true;
}

void Project::movePattern(int from, int to) {
    checkPatternIndex(from);
    checkPatternIndex(to);
    if (from == to) {
        return;
    }
    const auto first = patterns.begin();
    if (from < to) {
        std::rotate(first + from, first + from + 1, first + to + 1);
    } else {
        std::rotate(first + to, first + from, first + from + 1);
    }
    song.onPatternMoved(from, to);       // 歌曲裡的編號跟著搬

    // 「目前選取」跟著原本那個 Pattern 走
    if (currentIndex == from) {
        currentIndex = to;
    } else if (from < currentIndex && currentIndex <= to) {
        --currentIndex;   // 前面有一個被搬到後面，往前補一格
    } else if (to <= currentIndex && currentIndex < from) {
        ++currentIndex;   // 後面有一個被搬到前面，往後擠一格
    }
}

// ---- 目前選取 ---------------------------------------------------------------

int Project::getCurrentPatternIndex() const { return currentIndex; }

void Project::selectPattern(int index) {
    checkPatternIndex(index);
    currentIndex = index;
}

Pattern& Project::getCurrentPattern() { return patterns[currentIndex]; }

const Pattern& Project::getCurrentPattern() const { return patterns[currentIndex]; }

std::vector<Pattern>::iterator Project::begin() { return patterns.begin(); }

std::vector<Pattern>::iterator Project::end() { return patterns.end(); }

std::vector<Pattern>::const_iterator Project::begin() const { return patterns.begin(); }

std::vector<Pattern>::const_iterator Project::end() const { return patterns.end(); }

// ---- 歌曲 -------------------------------------------------------------------

void Project::updateVoices(double deltaSeconds) {
    for (Pattern& pattern : patterns) {
        pattern.updateVoices(deltaSeconds);
    }
}

Arrangement& Project::getSong() { return song; }

const Arrangement& Project::getSong() const { return song; }

// ---- 其他 -------------------------------------------------------------------

void Project::stopAll() {
    for (Pattern& p : patterns) {
        p.stopAll();
    }
}

void Project::resetLoops() {
    for (Pattern& pattern : patterns) {
        pattern.resetLoops();
    }
}

const std::string& Project::getSamplesDir() const { return samplesDir; }
