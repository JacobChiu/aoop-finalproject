#include "core/Filter.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kPi      = 3.14159265358979323846;
constexpr double kQ       = 0.70710678118654752;   // 1/√2：Butterworth，最平、沒有突起
constexpr double kOpen    = 20000.0;               // 低通全開 / 高通全關的那一頭
constexpr double kLowEnd  = 150.0;                 // 低通轉到底：只剩大鼓、貝斯
constexpr double kHighEnd = 4000.0;                // 高通轉到底：只剩 hi-hat 的亮度
constexpr double kHighStart = 20.0;

// 對數內插：t = 0 → from，t = 1 → to
double logLerp(double from, double to, double t) { return from * std::pow(to / from, t); }

}  // namespace

double Filter::cutoffFor(int amount) {
    const int a = std::clamp(amount, kMinAmount, kMaxAmount);
    if (a < 0) {
        return logLerp(kOpen, kLowEnd, static_cast<double>(-a) / kMaxAmount);
    }
    if (a > 0) {
        return logLerp(kHighStart, kHighEnd, static_cast<double>(a) / kMaxAmount);
    }
    return 0.0;
}

void Filter::set(int newAmount, double sampleRate) {
    newAmount = std::clamp(newAmount, kMinAmount, kMaxAmount);
    if (newAmount == amount && sampleRate == rate) {
        return;
    }
    amount = newAmount;
    rate   = sampleRate;
    if (amount == 0 || rate <= 0.0) {
        return;
    }
    // RBJ Audio EQ Cookbook：LPF / HPF
    const double f0    = std::min(cutoffFor(amount), rate * 0.45);   // 不能超過 Nyquist
    const double w0    = 2.0 * kPi * f0 / rate;
    const double cosw  = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * kQ);
    const double a0    = 1.0 + alpha;
    if (amount < 0) {
        b0 = (1.0 - cosw) / 2.0 / a0;
        b1 = (1.0 - cosw) / a0;
        b2 = b0;
    } else {
        b0 = (1.0 + cosw) / 2.0 / a0;
        b1 = -(1.0 + cosw) / a0;
        b2 = b0;
    }
    a1 = -2.0 * cosw / a0;
    a2 = (1.0 - alpha) / a0;
}

int Filter::getAmount() const { return amount; }

float Filter::process(float x) {
    if (amount == 0) {
        return x;
    }
    const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1;
    x1 = x;
    y2 = y1;
    y1 = y;
    return static_cast<float>(y);
}

void Filter::reset() { x1 = x2 = y1 = y2 = 0.0; }
