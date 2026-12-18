#include "bluetooth.hpp"
#include "controls.hpp"
#include <gio/gio.h>
#include <libevdev/libevdev.h>
#include <libudev.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#include <chrono>
#include <csignal>
#include <cerrno>
#include <memory>

using namespace std::chrono_literals;
static volatile std::sig_atomic_t stopped = 0;
static libevdev* pad = nullptr;

static int openPad() {
    std::unique_ptr<udev, decltype(&udev_unref)> context(udev_new(), udev_unref);
    if (!context) return -1;
    std::unique_ptr<udev_enumerate, decltype(&udev_enumerate_unref)> devices(
        udev_enumerate_new(context.get()), udev_enumerate_unref);
    if (!devices) return -1;
    udev_enumerate_add_match_subsystem(devices.get(), "input");
    udev_enumerate_add_match_sysname(devices.get(), "event*");
    udev_enumerate_scan_devices(devices.get());
    udev_list_entry* entry;
    udev_list_entry_foreach(entry, udev_enumerate_get_list_entry(devices.get())) {
        std::unique_ptr<udev_device, decltype(&udev_device_unref)> device(
            udev_device_new_from_syspath(context.get(), udev_list_entry_get_name(entry)),
            udev_device_unref);
        if (!device) continue;
        auto node = udev_device_get_devnode(device.get());
        if (!node || !udev_device_get_property_value(device.get(), "ID_INPUT_JOYSTICK")) continue;
        int fd = open(node, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) {
            if (errno == EACCES) std::cerr << "No read permission for " << node << '\n';
            continue;
        }
        if (libevdev_new_from_fd(fd, &pad) == 0) {
            int product = libevdev_get_id_product(pad);
            if (libevdev_get_id_vendor(pad) == 0x054c &&
                (product == 0x0ce6 || product == 0x0df2) &&
                libevdev_has_event_code(pad, EV_ABS, ABS_RZ)) return fd;
            libevdev_free(pad);
            pad = nullptr;
        }
        close(fd);
    }
    return -1;
}

static void monitor(int fd) {
    Controls controls(std::cout);
    auto axis = [&](int code, int value) {
        if (auto a = libevdev_get_abs_info(pad, code))
            controls.event(EV_ABS, code, value, a->minimum, a->maximum);
    };
    for (int code : {ABS_X, ABS_Z, ABS_RZ})
        axis(code, libevdev_get_event_value(pad, EV_ABS, code));
    pollfd descriptor{fd, POLLIN, 0};
    unsigned flags = LIBEVDEV_READ_FLAG_NORMAL;
    while (!stopped) {
        while (g_main_context_iteration(nullptr, false)) {}
        input_event e{};
        int rc = libevdev_next_event(pad, flags, &e);
        if (rc == -EAGAIN) {
            flags = LIBEVDEV_READ_FLAG_NORMAL;
            if (poll(&descriptor, 1, 100) < 0 && errno != EINTR) break;
            if (descriptor.revents & (POLLERR | POLLHUP | POLLNVAL)) break;
            continue;
        }
        if (rc < 0) break;
        if (rc == LIBEVDEV_READ_STATUS_SYNC) flags = LIBEVDEV_READ_FLAG_SYNC;
        if (e.type == EV_KEY) controls.event(e.type, e.code, e.value);
        if (e.type == EV_ABS) axis(e.code, e.value);
    }
    libevdev_free(pad);
    pad = nullptr;
}

int main(int argc, char** argv) {
    if (argc > 2 || (argc == 2 && !g_regex_match_simple("^([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$", argv[1], G_REGEX_DEFAULT, G_REGEX_MATCH_DEFAULT))) {
        std::cerr << "Usage: DS5RoverController [controller-bluetooth-address]\n";
        return 2;
    }
    std::signal(SIGINT, [](int){ stopped = 1; });
    std::signal(SIGTERM, [](int){ stopped = 1; });
    std::cout << std::unitbuf << "Press PS to reconnect. For first pairing, hold Create + PS until the lights flash.\n";
    auto next = std::chrono::steady_clock::now();
    while (!stopped) {
        while (g_main_context_iteration(nullptr, false)) {}
        if (std::chrono::steady_clock::now() >= next) {
            int fd = openPad();
            if (fd >= 0) {
                stopDiscovery();
                std::cout << "DualSense ready. Press Ctrl+C to quit.\n";
                monitor(fd);
                close(fd);
                if (!stopped) std::cout << "Controller disconnected. Waiting to reconnect.\n";
            } else bluetoothTick(argv[1]);
            next = std::chrono::steady_clock::now() + 1s;
        }
        g_usleep(20000);
    }
    stopDiscovery();
}
