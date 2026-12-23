#pragma once
#include "drive.hpp"
#include <linux/gpio.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <chrono>
#include <mutex>
#include <thread>
#include <system_error>

class Motors {
    using Clock = std::chrono::steady_clock;
    int fd = -1;
    std::mutex mutex;
    Drive target;
    Clock::time_point refreshed{};
    int failure = 0;
    std::jthread worker;

    bool writeLines(unsigned bits) {
        gpio_v2_line_values values{bits, motorMask};
        return ioctl(fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &values) == 0;
    }

    void run(std::stop_token stop) {
        using namespace std::chrono_literals;
        Drive actual;
        auto next = Clock::now();
        unsigned last = 0;
        while (!stop.stop_requested()) {
            auto start = Clock::now();
            {
                std::lock_guard lock(mutex);
                if (start - refreshed > 150ms) actual = {};
                else if (target.brake) actual = target;
                else if (start >= next) {
                    actual = {ramp(actual.left, target.left), ramp(actual.right, target.right)};
                    next = start + 10ms;
                }
            }
            // 2 ms software PWM period, wake only at duty transitions.
            int a = std::abs(actual.left), b = std::abs(actual.right);
            for (int phase : {0, std::min(a,b), std::max(a,b)}) {
                if (phase == 100) continue;
                unsigned bits = outputs(actual, phase);
                if (bits == last) continue;
                if (phase) std::this_thread::sleep_until(start + phase * 20us);
                if (!writeLines(bits)) {
                    int error = errno;
                    writeLines(0);
                    std::lock_guard lock(mutex);
                    failure = error;
                    return;
                }
                last = bits;
            }
            std::this_thread::sleep_until(start + 2ms);
        }
    }

public:
    explicit Motors(const char* chip) {
        int device = open(chip, O_RDONLY | O_CLOEXEC);
        if (device < 0) throw std::system_error(errno, std::generic_category(), chip);
        gpio_v2_line_request request{};
        for (int pin : motorPins) request.offsets[request.num_lines++] = pin;
        request.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;
        int rc = ioctl(device, GPIO_V2_GET_LINE_IOCTL, &request);
        int error = errno;
        close(device);
        if (rc < 0) throw std::system_error(error, std::generic_category(), "Claim motor GPIOs");
        fd = request.fd;
        try {
            worker = std::jthread([this](std::stop_token stop){ run(stop); });
        } catch (...) {
            close(fd);
            throw;
        }
    }
    void command(Drive d) {
        std::lock_guard lock(mutex);
        if (failure) throw std::system_error(failure, std::generic_category(), "Motor GPIO write");
        target = d;
        refreshed = Clock::now();
    }
    ~Motors() {
        worker.request_stop();
        worker.join();
        writeLines(0);
        close(fd);
    }
};
