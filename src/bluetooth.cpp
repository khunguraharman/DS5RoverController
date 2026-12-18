#include "bluetooth.hpp"
#include <gio/gio.h>
#include <iostream>
#include <string>

namespace {
GDBusConnection* bus = nullptr;
std::string scanning, pending, lastMessage;
constexpr auto agentPath = "/rover/agent";
constexpr auto adapter = "org.bluez.Adapter1";
constexpr auto device = "org.bluez.Device1";

void status(const std::string& message) {
    if (message != lastMessage) std::cout << message << '\n';
    lastMessage = message;
}

GVariant* call(const char* path, const char* interface, const char* method,
               GVariant* args = nullptr) {
    g_autoptr(GError) error = nullptr;
    auto result = g_dbus_connection_call_sync(bus, "org.bluez", path, interface,
        method, args, nullptr, G_DBUS_CALL_FLAGS_NONE, 4000, nullptr, &error);
    if (!result) status(std::string(method) + ": " + error->message);
    return result;
}

bool flag(GVariant* props, const char* name) {
    gboolean value = false;
    g_variant_lookup(props, name, "b", &value);
    return value;
}

std::string property(GVariant* props, const char* name) {
    const char* value = "";
    g_variant_lookup(props, name, "&s", &value);
    return value;
}

void agentRequest(GDBusConnection*, const gchar* sender, const gchar*, const gchar*,
                  const gchar* method, GVariant* args, GDBusMethodInvocation* reply, gpointer) {
    std::string action(method);
    if (action == "Cancel" || action == "Release") {
        g_dbus_method_invocation_return_value(reply, nullptr);
        return;
    }
    const char* path = nullptr;
    g_variant_get_child(args, 0, "&o", &path);
    const char* uuid = nullptr;
    if (action == "AuthorizeService") g_variant_get_child(args, 1, "&s", &uuid);
    g_autoptr(GVariant) owner = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus",
        "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetNameOwner",
        g_variant_new("(s)", "org.bluez"), nullptr, G_DBUS_CALL_FLAGS_NONE, 2000, nullptr, nullptr);
    const char* name = nullptr;
    if (owner) g_variant_get(owner, "(&s)", &name);
    if (name && g_str_equal(sender, name) && pending == path &&
        (!uuid || g_str_equal(uuid, "00001124-0000-1000-8000-00805f9b34fb")))
        g_dbus_method_invocation_return_value(reply, nullptr);
    else g_dbus_method_invocation_return_dbus_error(reply, "org.bluez.Error.Rejected", "Unexpected device");
}

bool registerAgent() {
    static const auto xml = R"(<node><interface name="org.bluez.Agent1">
        <method name="Cancel"/><method name="Release"/>
        <method name="RequestConfirmation"><arg type="o" direction="in"/><arg type="u" direction="in"/></method>
        <method name="RequestAuthorization"><arg type="o" direction="in"/></method>
        <method name="AuthorizeService"><arg type="o" direction="in"/><arg type="s" direction="in"/></method>
        </interface></node>)";
    static auto info = g_dbus_node_info_new_for_xml(xml, nullptr);
    static const GDBusInterfaceVTable table{agentRequest, nullptr, nullptr, {}};
    static auto id = g_dbus_connection_register_object(bus, agentPath, info->interfaces[0],
                                                       &table, nullptr, nullptr, nullptr);
    if (!id) return false;
    g_autoptr(GVariant) result = call("/org/bluez", "org.bluez.AgentManager1", "RegisterAgent",
                                      g_variant_new("(os)", agentPath, "NoInputNoOutput"));
    return result != nullptr;
}

void finished(GObject*, GAsyncResult* result, gpointer data) {
    g_autoptr(GError) error = nullptr;
    g_autoptr(GVariant) reply = g_dbus_connection_call_finish(bus, result, &error);
    std::string method(static_cast<const char*>(data));
    if (!reply) status(method + ": " + error->message);
    else {
        status(method + " succeeded.");
        if (method == "Pair") {
            g_autoptr(GVariant) trusted = call(pending.c_str(), "org.freedesktop.DBus.Properties",
                "Set", g_variant_new("(ssv)", device, "Trusted", g_variant_new_boolean(true)));
        }
    }
    pending.clear();
}
}

void stopDiscovery() {
    if (scanning.empty()) return;
    g_autoptr(GVariant) reply = call(scanning.c_str(), adapter, "StopDiscovery");
    scanning.clear();
}

void bluetoothTick(const char* address) {
    static gint64 retry = 0;
    if (!pending.empty() || g_get_monotonic_time() < retry) return;
    if (!bus) bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, nullptr);
    if (!bus) return status("System D-Bus unavailable. Waiting for USB.");
    g_autoptr(GVariant) response = call("/", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects");
    if (!response) return;
    g_autoptr(GVariant) objects = g_variant_get_child_value(response, 0);
    std::string radio, target;
    int best = 0;
    bool powered = false;
    GVariantIter iter;
    g_variant_iter_init(&iter, objects);
    const char* path;
    GVariant* interfaces;
    while (g_variant_iter_next(&iter, "{&o@a{sa{sv}}}", &path, &interfaces)) {
        g_autoptr(GVariant) a = g_variant_lookup_value(interfaces, adapter, nullptr);
        g_autoptr(GVariant) d = g_variant_lookup_value(interfaces, device, nullptr);
        g_variant_unref(interfaces);
        if (a && !powered) {
            radio = path;
            powered = flag(a, "Powered");
        }
        if (!d || flag(d, "Blocked")) continue;
        auto name = property(d, "Name");
        auto id = property(d, "Modalias");
        bool sony = id.starts_with("usb:v054Cp0CE6") || id.starts_with("usb:v054Cp0DF2");
        if (address && g_ascii_strcasecmp(address, property(d, "Address").c_str()) != 0) continue;
        if (!address && !sony && (!id.empty() || (name != "DualSense Wireless Controller" &&
                                      name != "DualSense Edge Wireless Controller"))) continue;
        int score = flag(d, "Paired") ? (flag(d, "Connected") ? 3 : 2) : 1;
        if (score > best) {
            best = score;
            target = path;
        }
    }
    if (!powered) {
        scanning.clear();
        return status(radio.empty() ? "No Bluetooth adapter. Waiting for USB or Bluetooth."
            : "Bluetooth is off. Enable it in Settings, or connect via USB.");
    }
    if (target.empty()) {
        if (scanning.empty()) {
            g_autoptr(GVariant) result = call(radio.c_str(), adapter, "StartDiscovery");
            if (result) {
                scanning = radio;
                status("Scanning for DualSense. Hold Create + PS to pair.");
            }
        }
        return;
    }
    stopDiscovery();
    if (best == 3) return status("Bluetooth connected. Waiting for a readable gamepad input device.");
    retry = g_get_monotonic_time() + 5 * G_USEC_PER_SEC;
    static bool registered = false;
    if (best == 1 && !registered) {
        registered = registerAgent();
        if (!registered) return;
    }
    pending = target;
    const char* method = best == 1 ? "Pair" : "Connect";
    status(std::string(method) + " " + target);
    g_dbus_connection_call(bus, "org.bluez", target.c_str(), device, method, nullptr,
        nullptr, G_DBUS_CALL_FLAGS_NONE, 90000, nullptr, finished, const_cast<char*>(method));
}
