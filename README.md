# DS5 Rover Controller

This Linux console program monitors gamepad input by default. Pass `--drive` to control an L298N.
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
Bluetooth address as the last argument, e.g. `./build/local/DS5RoverController AA:BB:CC:DD:EE:FF`.
That address overrides Bluetooth name filtering. Input uses the first readable
DualSense gamepad, including USB, so use one controller at a time.

R2 prints forward pressure and L2 prints reverse pressure. Left stick X prints
steering with a 10% center dead zone. Vertical stick movement and the D-pad are ignored.
Other gamepad buttons print when pressed. Ctrl+C exits.

The user needs read access to the gamepad event node and permission to use BlueZ.
The kernel must support the DualSense through hid-playstation.

## Drive the rover

With power off, remove ENA and ENB jumpers on both boards and connect the Pi and driver
grounds. Use a separate motor supply. Fit pull-down resistors on both enables
so the bridge stays disabled when GPIO lines are released. Lift the wheels
for the first test. Stop any other PWM scripts before running.

| Side | Direction pins (BCM) | Enable (BCM) |
| --- | --- | --- |
| Left A | IN1 = 8, IN2 = 25 | ENA = 12 |
| Left B | IN3 = 24, IN4 = 23 | ENB = 12 |
| Right A | IN1 = 6, IN2 = 5 | ENA = 13 |
| Right B | IN3 = 16, IN4 = 26 | ENB = 13 |

### Verified forward direction

The rover drove forward with these measured BCM GPIO levels. The two
boards use opposite input polarities. Each board shares one PWM signal
across ENA and ENB. The readings below cover direction only.

| Board | IN1 | IN2 | IN3 | IN4 |
| --- | --- | --- | --- | --- |
| Left | GPIO 8 LOW | GPIO 25 HIGH | GPIO 24 LOW | GPIO 23 HIGH |
| Right | GPIO 6 HIGH | GPIO 5 LOW | GPIO 16 HIGH | GPIO 26 LOW |

Read the direction levels without changing them:

```sh
pinctrl get 8,25,24,23
pinctrl get 6,5,16,26
```

With steering centered, R2 uses the forward levels above. L2 reverses
all eight direction levels, driving GPIO 8, 24, 5 and 26 high and GPIO
25, 23, 6 and 16 low. The controller applies the left board's polarity
correction after mixing so it also applies during turns and pivots.

### Running the controller

GPIO 8 must be free for motor control. Disable SPI0 if it claims GPIO 8 as CE0.

Check that the header GPIOs are on /dev/gpiochip0 and that your user can
access it. Set ROVER_GPIOCHIP to the correct device path if different.
The program uses Linux GPIO v2 and software PWM at approximately 500 Hz.
No PWM overlay is needed. Linux scheduling can introduce jitter.

```sh
./build/local/DS5RoverController --drive
```

Center the stick and release both triggers and Cross after connecting.
R2 minus L2 sets throttle. Left stick X adds up to 65 percentage points to
one side and subtracts the same from the other. Both outputs scale together
if either exceeds 100%. Steering alone pivots the rover. With the wheels raised,
verify that R2 rotates all connected wheels forward before driving.

Power changes by up to 2 percentage points every 10 ms through zero.
Neutral ramps down to coast. Hold Cross for immediate active braking.
Releasing Cross resumes the current inputs. Check braking current against
the driver rating. Detected disconnects and normal exit disable both sides.
The PWM thread coasts after 150 ms without a main-loop refresh. This cannot
detect a stale wireless link until Linux reports the disconnect. Keep a
physical power cutoff within reach.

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
