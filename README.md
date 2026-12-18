# DS5 Rover Controller

This Linux console program prints gamepad input. It sends no motor commands.
It uses BlueZ over GIO D-Bus, libudev1 for device discovery and libevdev2 for input.

## Build on Ubuntu or Raspberry Pi OS

Install the development packages for a clean build.

```sh
sudo apt install build-essential cmake pkg-config bluez libglib2.0-dev libudev-dev libevdev-dev
cmake --preset local
cmake --build --preset local
ctest --test-dir build/local --output-on-failure
./build/local/DS5RoverController
```

The local preset uses /usr/bin/g++. The debug and release presets also work.
On the original workstation, CMake is outside PATH. VS Code is configured for
it. For a terminal build, first run
`export PATH="$HOME/.local/share/cmake/cmake/data/bin:$PATH"`.

If libudev1 and libevdev2 are installed without headers, the following fallback
runs without root on Ubuntu. Repeat after deleting the entire build directory.

```sh
mkdir -p build/deps
(cd build/deps && apt-get download libevdev-dev libudev-dev && for f in *.deb; do dpkg-deb -x "$f" .; done)
```

## Use

Enable Bluetooth and start the program. For first pairing, turn the controller
off, then hold Create and PS until the lights flash. For reconnecting, press PS.
The program prefers a paired DualSense. Otherwise it pairs and marks the first
matching controller trusted. Bluetooth names can be spoofed. In shared spaces,
or if the device appears as only “Wireless Controller”, specify its verified
Bluetooth address as the only argument, e.g. `./build/local/DS5RoverController AA:BB:CC:DD:EE:FF`.
That address overrides Bluetooth name filtering. Input uses the first readable
DualSense gamepad, including USB, so use one controller at a time.

R2 prints forward pressure and L2 prints reverse pressure. Left stick X prints
steering with a 10% center dead zone. Vertical stick movement and the D-pad are ignored.
Other gamepad buttons print when pressed. Ctrl+C exits.

The user needs read access to the gamepad event node and permission to use BlueZ.
The kernel must support the DualSense through hid-playstation.

## Simulated Bluetooth test

With python3-dbus, python3-gi and dbus-run-session installed, disconnect any
physical DualSense and run the mock on a private bus.

```sh
dbus-run-session -- python3 tests/bluez.py build/local/DS5RoverController
```

## Build a Raspberry Pi OS Lite package

Target: 64-bit Raspberry Pi OS Trixie. From the project root run

```sh
./scripts/build-pi-deb.sh trixie
```

On amd64, the build needs a working Docker daemon with ARM64 emulation
and permission to use Docker. Check it with
`docker run --rm --platform linux/arm64 debian:trixie-slim dpkg --print-architecture`.
It should print `arm64`. The script builds a reusable image from
`scripts/Dockerfile.pi` with all build dependencies, then compiles as the
calling user. Set `JOBS=2` before the command to reduce parallelism.

On native ARM64 Trixie, the script builds directly. Install these packages first.

```sh
sudo apt install build-essential cmake ninja-build dpkg-dev file pkg-config libglib2.0-dev libevdev-dev libudev-dev bluez
```

Copy the resulting `build-pi-packages/ds5rovercontroller_0.1.0_trixie_arm64.deb`
to the Pi. From the directory containing that file, run

```sh
sudo apt install ./ds5rovercontroller_0.1.0_trixie_arm64.deb
DS5RoverController
```

APT resolves BlueZ and the shared library dependencies. The package installs
the console executable only. It does not enable Bluetooth or start a boot service.
