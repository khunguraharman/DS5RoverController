#include "controls.hpp"
#include <sstream>
int main() {
    std::ostringstream ignored;
    Controls pad(ignored);
    pad.event(EV_ABS, ABS_RZ, 255);
    if (pad.drive().left) return 1;
    pad.event(EV_ABS, ABS_RZ, 0);
    pad.drive();
    pad.event(EV_ABS, ABS_X, 255);
    auto pivot = pad.drive();
    if (pivot.left != 65 || pivot.right != -65) return 2;
    pad.event(EV_ABS, ABS_RZ, 255);
    if (pad.drive().left != 100 || pad.drive().right != 21) return 3;
    pad.event(EV_KEY, BTN_SOUTH, 1);
    if (!pad.drive().brake) return 4;
    pad.event(EV_KEY, BTN_SOUTH, 0);
    if (pad.drive().brake) return 5;
    if (mix(0,100,0,false).right != -100 || mix(50,50,0,false).left) return 6;
    if (ramp(1,-100) || ramp(0,-100) != -2 || ramp(-1,100)) return 7;
    auto highPins = [](Drive drive, int phase) {
        unsigned pins = 0;
        unsigned bits = outputs(drive, phase) & motorMask;
        for (unsigned i = 0; i < motorPins.size(); ++i)
            if (bits & (1u << i)) pins |= 1u << motorPins[i];
        return pins;
    };
    constexpr unsigned leftForward = (1u << 25) | (1u << 23);
    constexpr unsigned leftReverse = (1u << 8) | (1u << 24);
    constexpr unsigned rightForward = (1u << 6) | (1u << 16);
    constexpr unsigned rightReverse = (1u << 5) | (1u << 26);
    constexpr unsigned leftEnable = 1u << 12, rightEnable = 1u << 13;
    constexpr unsigned both = leftEnable | rightEnable;
    if (highPins({}, 0) || highPins({0,0,true}, 0) != both) return 8;
    if (highPins({50,-75}, 0) != (leftForward | both | rightReverse) ||
        highPins({50,-75}, 50) != (leftForward | rightReverse | rightEnable) ||
        highPins({50,-75}, 75) != (leftForward | rightReverse)) return 9;
    if (highPins({-100,0}, 99) != (leftReverse | leftEnable) ||
        highPins({0,100}, 0) != (rightForward | rightEnable)) return 10;
    if (highPins(pivot, 0) != (leftForward | rightReverse | both) ||
        highPins(mix(0,0,-100,false), 0) != (leftReverse | rightForward | both)) return 11;
    // Center steering with R2 held, then switch to L2.
    pad.event(EV_ABS, ABS_X, 128);
    if (highPins(pad.drive(), 99) != (leftForward | rightForward | both)) return 12;
    pad.event(EV_ABS, ABS_RZ, 0);
    if (highPins(pad.drive(), 0)) return 13;
    pad.event(EV_ABS, ABS_Z, 255);
    if (highPins(pad.drive(), 99) != (leftReverse | rightReverse | both)) return 14;
    std::ostringstream log;
    Controls c(log);
    c.event(EV_ABS, ABS_RZ, 255);
    c.event(EV_ABS, ABS_RZ, 0);
    c.event(EV_ABS, ABS_Z, 128);
    c.event(EV_ABS, ABS_X, 0);
    c.event(EV_ABS, ABS_X, 128);
    c.event(EV_ABS, ABS_X, 131);
    c.event(EV_ABS, ABS_X, 255);
    c.event(EV_ABS, ABS_Y, 0);
    c.event(EV_ABS, ABS_Y, 255);
    c.event(EV_ABS, ABS_HAT0Y, -1, -1, 1);
    c.event(EV_ABS, ABS_HAT0X, -1, -1, 1);
    c.event(EV_KEY, BTN_DPAD_UP, 1);
    c.event(EV_KEY, BTN_SOUTH, 1);
    c.event(EV_KEY, BTN_SOUTH, 0);
    c.event(EV_KEY, BTN_TR2, 1);
    std::cout << log.str();
    return log.str() != "R2 forward 100%\nR2 forward 0%\nL2 reverse 50%\n"
        "Left stick X left 100%\nLeft stick X center\nLeft stick X right 100%\n"
        "Cross pressed\n";
}
