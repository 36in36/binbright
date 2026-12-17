# BinBright

A small countertop composter built by a two-person youth team at the
469 Franklin makerspace. A clear 1-gallon jar of food scraps sits tilted
at 40° in a printed cup, like a cement mixer. A stepper motor turns the
cup now and then to mix it, a 12 V fan pulls fresh air through, and a
touch screen on the front shows what it's doing.

This repository holds everything built so far: the printed parts and the
scripts that make them, the firmware for the touch screen and the motor
board, and the handouts used at build sessions.

![Side view of the composter](printing/preview/stand-build-sheet.png)

## Where it stands (December 17, 2026)

Working on the bench:

- The printed stand, drive frame, cup with its 80-tooth ring gear, and
  20-tooth pinion. 4 motor turns = 1 drum turn.
- The motor board turns the drum on command, from its USB serial monitor
  or from the screen.
- The touch screen has a home page (clock, motor-board status, last
  mix), a menu (Mix now, Turn log, Sensors, Settings), Wi-Fi setup on the
  screen itself, and live fan speed and rpm.
- The fan runs from the motor board with PWM speed control and a speed
  sensor (tach) readout.

Not built yet:

- The hood over the jar mouth carrying the fan, air path and CO2 sensor
- The screen holder
- Sensors: temperature probe, moisture, CO2 (the Sensors page shows
  placeholders)
- Automatic mixing on a schedule ("Auto mix: off (coming next)")
- Rollers under the cup, so the jar can be filled heavier

## Design

| Part | Choice |
|---|---|
| Drum | Bought clear PET 1-gallon round jar, about 149 mm across, lid off |
| Layout | Jar tilted 40° above horizontal in a turning printed cup; stand leans the drive frame back 50° |
| Drive | NEMA17 stepper, 20-tooth module-2 pinion on an 80-tooth ring on the cup (4:1). Gear centres 100 mm apart, fixed by the drive frame |
| Axle | M8 bolt that doesn't turn; the cup spins on two 608 skateboard bearings |
| Motor board | ESP32 DevKitC on the "rev A" carrier with a BTT TMC2209 stepper driver |
| Screen | Waveshare ESP32-P4-WIFI6-Touch-LCD-4.3 (800×480 touch, Wi-Fi through its on-board ESP32-C6) |
| Fan | Noctua NF-A4x10 PWM, 12 V |
| Power | 12 V only: USB-C PD trigger at 12 V (or a listed 12 V adapter). No mains wiring built in the shop, no heater |
| Material | PETG, printed on a Bambu H2S (340 × 320 mm bed) |

The full first concept, with the reasoning behind these choices, is in
[docs/BinBright-prototype-concept.pdf](docs/BinBright-prototype-concept.pdf).
Some details there (jar, pin choices) changed later; this README is newer.

## Wiring

### Motor board (ESP32 on the rev A carrier)

| ESP32 pin | Goes to | Notes |
|---|---|---|
| GPIO4 | TMC2209 STEP | 1600 pulses = 1 motor turn on this driver (measured) |
| GPIO22 | TMC2209 DIR | |
| GPIO5 | TMC2209 EN | Low = motor on |
| GPIO33 | Screen GPIO47 (screen TX) | Screen link, UART2 RX, 115200 baud |
| GPIO27 | Screen GPIO48 (screen RX) | Screen link, UART2 TX |
| GPIO19 | Fan blue wire (PWM) | 25 kHz, 3.3 V drive is fine |
| GPIO26 | Fan green wire (tach) | 2 pulses per turn, internal pull-up on |
| GND | Screen GND, fan black | |
| 12 V | Fan yellow, motor driver | |

Don't use GPIO16/17 for the screen link: on rev A they're jumpered to the
motor driver, and the screen ended up talking to itself.

### Screen to motor board (3 jumper wires)

| Screen 40-pin header | | Motor board |
|---|---|---|
| pin 37, GPIO47 (TX) | → | GPIO33 (RX) |
| pin 39, GPIO48 (RX) | ← | GPIO27 (TX) |
| pin 40, GND | — | GND |

Both boards are 3.3 V, so no level shifter. Each board gets its own
power; never join the two 5 V pins.

### The link protocol

Plain text, one command per line. The screen sends these, and you can
type the same ones into the motor board's serial monitor:

| Command | What it does |
|---|---|
| `d <turns>` | Turn the drum (4 motor turns each) |
| `r <revs>` | Turn the motor |
| `p <pulses>` | Raw step pulses |
| `s <us>` | Gap between pulses (bigger = slower and stronger), default 2000 |
| `x` | Let the motor go limp |
| `f <0-100>` | Fan speed in percent; `f` alone reports rpm |

The motor board answers `hello`, `turning`, `done`, `off`, `fan <pct>`,
and every 2 s `rpm <n> <pct>` (screen link only).

## Building and flashing

You need ESP-IDF. The screen needs **5.5.x** (built with 5.5.6); the motor
board was built with 5.3.5. On Windows, open the ESP-IDF PowerShell
(or run its `export.ps1`) first.

### Motor board

```
cd firmware/motor-board
idf.py set-target esp32        # first time only
idf.py -p COM3 flash monitor   # use your board's COM port
```

Type `d 1` and press Enter: the drum should turn once (about 13 s).

### Touch screen

```
cd firmware/screen-p4
idf.py set-target esp32p4      # first time only
idf.py -p COM7 flash monitor   # use your board's COM port
```

The first build downloads LVGL and the Waveshare board support package
(listed in `main/idf_component.yml`), so it needs internet. The build is
for chip revision 3.x, which is what these boards ship with.

Wi-Fi is set up on the screen: Menu → Settings → Wi-Fi, pick the network,
type the password. It's saved on the board and isn't in this repo.

### Other firmware here

- `firmware/motor-board-test`: the first motor test, serial commands only.
- `firmware/splash-p4`: the first screen test, just the logo fading in.
- `firmware/arduino-starters`: two short Arduino sketches from the build
  sessions (`binbright_basics`, `motor_test`) for learning the board.

## Printing

STL files are in [printing/](printing/). Print order, hardware list and
assembly steps are in [printing/DRIVE-README.md](printing/DRIVE-README.md),
and the step-by-step stand build is on
[printing/preview/stand-build-sheet-2pages.pdf](printing/preview/stand-build-sheet-2pages.pdf).

| File | What it is |
|---|---|
| `cup-149mm-gear80.stl` | The cup the jar sits in, with the 80-tooth ring |
| `pinion-gear20-5mmD.stl` | 20-tooth pinion for the 5 mm motor shaft |
| `stand-drive-frame.stl` | Holds the motor and the axle 100 mm apart |
| `stand-side-frame.stl` | Print 2. Triangles that set the 40° tilt |
| `stand-tie-bar.stl` | Ties the two side frames together at the back |
| `stand-axle-spacer.stl`, `bolt-head-spacer-10mm.stl` | Spacers on the M8 axle |
| `demo-base-flat.stl` | Flat table base for the upright demo (no tilt) |
| `drive-plate-axle-motor-100mm.stl`, `tilt-bracket-50deg.stl` | Earlier plywood-panel version of the drive |
| `jar-fit-ring-*.stl`, `jar-step-gauge-140-158mm.stl` | Test pieces used to measure the jar |

The parts are generated by the Python scripts in `printing/generators/`
(`pip install manifold3d numpy`, then for example
`python make_stand.py <output folder>`). Change a number at the top of a
script and run it again rather than editing the STL.

## Handouts

[docs/handouts/](docs/handouts/) has the build-session sheets: ESP32
basics, how a stepper motor turns, how the ESP32 stores numbers, the
drum demo sheet, and the gear and stand drawings.
