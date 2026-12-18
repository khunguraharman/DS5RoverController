#include "controls.hpp"
#include <sstream>
int main() {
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
