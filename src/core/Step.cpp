#include "core/Step.h"

#include <algorithm>

Step::Step(bool active, int velocity) : isActive(active) {
    setVelocity(velocity);
}

void Step::toggle() { isActive = !isActive; }

void Step::setActive(bool state) { isActive = state; }

bool Step::getIsActive() const { return isActive; }

int Step::getVelocity() const { return velocity; }

void Step::setVelocity(int v) { velocity = std::clamp(v, kMinVelocity, kMaxVelocity); }

int Step::getProbability() const { return probability; }

void Step::setProbability(int percent) { probability = std::clamp(percent, 0, kMaxProbability); }

int Step::getRatchet() const { return ratchet; }

void Step::setRatchet(int hits) { ratchet = std::clamp(hits, 1, kMaxRatchet); }

// ---- 條件觸發（組員 B）-------------------------------------------------------------
int Step::getConditionA() const { return conditionA; }

int Step::getConditionB() const { return conditionB; }

void Step::setCondition(int a, int b) {
    conditionB = std::clamp(b, 1, kMaxConditionCycle);
    conditionA = std::clamp(a, 1, conditionB);
}

bool Step::conditionMet(int loopIndex) const {
    if (conditionB <= 1) {
        return true;
    }
    return std::max(loopIndex, 0) % conditionB + 1 == conditionA;
}
