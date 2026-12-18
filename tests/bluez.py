"""Run under dbus-run-session with the controller executable as argument."""
import os
import subprocess
import sys
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
name = dbus.service.BusName("org.bluez", bus)
radio = "/org/bluez/hci0"
pad = radio + "/dev_00_11_22_33_44_55"
calls = []
loop = GLib.MainLoop()


class BlueZ(dbus.service.Object):
    @dbus.service.method("org.freedesktop.DBus.ObjectManager", out_signature="a{oa{sa{sv}}}")
    def GetManagedObjects(self):
        objects = {radio: {"org.bluez.Adapter1": {"Powered": True}},
                   radio + "/other": {"org.bluez.Device1": {"Name": "Headphones", "Paired": True}}}
        if "scan" in calls:
            objects[pad] = {"org.bluez.Device1": {
                "Name": "DualSense Wireless Controller", "Paired": "pair" in calls,
                "Connected": "connect" in calls}}
        return objects

    @dbus.service.method("org.bluez.Adapter1")
    def StartDiscovery(self):
        calls.append("scan")

    @dbus.service.method("org.bluez.Adapter1")
    def StopDiscovery(self):
        calls.append("stop")

    @dbus.service.method("org.bluez.AgentManager1", in_signature="os", sender_keyword="sender")
    def RegisterAgent(self, path, capability, sender):
        calls.append("agent")
        self.agent = dbus.Interface(bus.get_object(sender, path, introspect=False), "org.bluez.Agent1")
        BlueZ.agent = self.agent

    @dbus.service.method("org.bluez.Device1", async_callbacks=("done", "failed"))
    def Pair(self, done, failed):
        def accepted():
            calls.append("pair")
            done()
        self.agent.RequestAuthorization(dbus.ObjectPath(pad), reply_handler=accepted, error_handler=failed)

    @dbus.service.method("org.freedesktop.DBus.Properties", in_signature="ssv")
    def Set(self, interface, key, value):
        if key == "Trusted" and value:
            calls.append("trust")

    @dbus.service.method("org.bluez.Device1")
    def Connect(self):
        calls.append("connect")
        GLib.timeout_add(250, loop.quit)


objects = [BlueZ(bus, path) for path in ("/", "/org/bluez", radio, pad)]
env = dict(os.environ, DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"])
process = subprocess.Popen([sys.argv[1]], env=env)
GLib.timeout_add_seconds(12, loop.quit)
try:
    loop.run()
finally:
    process.terminate()
    process.wait(timeout=4)
print(calls)
assert calls == ["scan", "stop", "agent", "pair", "trust", "connect"]
