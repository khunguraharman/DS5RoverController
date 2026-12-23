#pragma once
#include <algorithm>
#include <array>
#include <cmath>

struct Drive {
    int left = 0, right = 0;
    bool brake = false;
};

inline Drive mix(int forward, int reverse, int x, bool brake) {
    if (brake) return {0, 0, true};
    double throttle = forward - reverse;
    double turn = x * 0.65;
    double scale = std::max(100., std::abs(throttle) + std::abs(turn));
    return {int(std::round(100 * (throttle + turn) / scale)),
            int(std::round(100 * (throttle - turn) / scale))};
}

// Every 10 ms, approach the target by up to two percentage points.
// Hold zero for at least one tick before changing polarity.
inline int ramp(int current, int target) {
    if (current * target < 0) target = 0;
    return current + std::clamp(target - current, -2, 2);
}

// Each board uses IN1, IN2, IN3, IN4 and a shared ENA/ENB, in that order.
inline constexpr std::array motorPins{
    8, 25, 24, 23, 12, // left
    6,  5, 16, 26, 13  // right
};
inline constexpr unsigned motorMask = (1u << motorPins.size()) - 1;

inline unsigned outputs(Drive d, int phase) {
    auto side = [phase, brake = d.brake](int power) -> unsigned {
        constexpr unsigned enable = 0b10000;
        if (brake) return enable; // All four direction inputs low.
        unsigned direction = power > 0 ? 0b0101 : power < 0 ? 0b1010 : 0;
        return direction | (phase < std::abs(power) ? enable : 0);
    };
    // The left board uses opposite polarity. Keep mixer speeds wheel-relative.
    return side(-d.left) | (side(d.right) << 5);
}
