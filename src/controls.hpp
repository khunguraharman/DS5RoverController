#pragma once
#include "drive.hpp"
#include <linux/input.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <string>

class Controls {
    std::map<int, int> previous;
    std::ostream& out;
    bool brake = false;
    bool armed = false;

public:
    explicit Controls(std::ostream& stream) : out(stream) {}

    Drive drive() {
        int forward = previous[ABS_RZ], reverse = previous[ABS_Z], x = previous[ABS_X];
        if (!forward && !reverse && !x && !brake) armed = true;
        return armed ? mix(forward, reverse, x, brake) : Drive{};
    }

    void event(int type, int code, int value, int low = 0, int high = 255) {
        if (type == EV_KEY) {
            if (code == BTN_SOUTH) brake = value != 0;
            static const std::map<int, std::string> names{
                {BTN_SOUTH,"Cross"}, {BTN_EAST,"Circle"}, {BTN_NORTH,"Triangle"},
                {BTN_WEST,"Square"}, {BTN_TL,"L1"}, {BTN_TR,"R1"},
                {BTN_SELECT,"Create"}, {BTN_START,"Options"}, {BTN_MODE,"PS"},
                {BTN_THUMBL,"L3"}, {BTN_THUMBR,"R3"}, {KEY_MUTE,"Mute"}
            };
            // Trigger axes carry pressure as well as press/release.
            if (code >= BTN_DPAD_UP && code <= BTN_DPAD_RIGHT) return;
            if (value != 1 || code == BTN_TL2 || code == BTN_TR2) return;
            auto it = names.find(code);
            out << (it == names.end() ? "Button " + std::to_string(code) : it->second)
                << " pressed\n";
            return;
        }
        if (type != EV_ABS || high <= low) return;
        bool trigger = code == ABS_Z || code == ABS_RZ;
        if (!trigger && code != ABS_X) return;
        double fraction = std::clamp((double(value) - low) / (high - low), 0., 1.);
        int percent = std::lround(trigger ? fraction * 100 : fraction * 200 - 100);
        if (!trigger && std::abs(percent) <= 10) percent = 0;
        if (previous[code] == percent) return;
        previous[code] = percent;
        if (trigger) {
            out << (code == ABS_RZ ? "R2 forward " : "L2 reverse ") << percent << "%\n";
        } else {
            out << "Left stick X ";
            if (!percent) out << "center";
            else out << (percent < 0 ? "left " : "right ") << std::abs(percent) << '%';
            out << '\n';
        }
    }
};
