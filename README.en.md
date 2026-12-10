# SwissArmyKnife

[🇫🇷 Français](README.md) · 🇬🇧 English

SwissArmyKnife is a firmware for the ESP32: a toolbox designed for digital-arts students at ESA Saint-Luc Brussels. It connects sensors and actuators to a computer (Godot, Chataigne…) **without writing any C/C++ code**: everything is driven with OSC messages.

How it works: send `/setup/<component>` to the board with the pins in use, the board replies with the number of the new component, then it sends its values (sensors) or follows commands (actuators).

```
-> /setup/potentiometer 34           creates a potentiometer on pin 34
<- /potentiometer/0/status 0         the board confirms: this is potentiometer #0
<- /potentiometer/0 2048             then sends its value whenever it changes
```

## Contents

- [Installation](#installation)
- [Network](#network)
- [General behaviour](#general-behaviour)
- [Components](#components)
- [Chataigne](#chataigne)
- [Development](#development)

## Installation

The firmware is installed with **PlatformIO** (VS Code extension or command line). The required libraries are listed in `platformio.ini` and installed automatically on the first build.

1. Clone this repository.
2. Open the folder with PlatformIO.
3. Plug in the ESP32 and run **Upload** (or `pio run -e esp32dev -t upload`).

To check the core without a board: `./test/native/run.sh`.

### Flashing a batch of boards with unique names

`scripts/upload.mjs` (requires [zx](https://github.com/google/zx): `npm i -g zx`) flashes the connected board with the first name in `scripts/device_names.txt`. That name becomes the WiFi access-point name, and its simplified form the network name ("Téngkōng" → `tengkong.local`).

```sh
./scripts/upload.mjs                    # from any folder
./scripts/upload.mjs --port /dev/cu.usbserial-0001
./scripts/upload.mjs --erase            # also erases the settings stored on the board
./scripts/upload.mjs --name Brinnig     # re-flashes a board with this name, leaving the list untouched
```

The name is only removed from the list when the upload succeeds. It is then recorded in `scripts/flashed.csv`, together with the board's MAC address. With `--name`, neither the list nor `flashed.csv` is changed: use it during development. Without the script, the board is called `SwissArmyKnife` (`knife.local`).

## Network

### Default settings

| Setting | Value |
|---|---|
| Connection type | access point (0) |
| WiFi name (SSID) | the name given by `upload.mjs`, otherwise `SwissArmyKnife` |
| Password | none |
| Network name (hostname) | the simplified name given by `upload.mjs`, otherwise `knife` |
| Board IP | 192.168.4.1 |
| OSC input port | 8888 |
| OSC output IP | 192.168.4.255 (whole network) |
| OSC output port | 9999 |

### Changing the settings

Settings are stored in the board's memory: they survive a restart and take effect **at the next startup** (`/restart`). Every value is checked: an accepted value is confirmed with `<address>/status`, a rejected one returns `/error`.

To go back to the default settings: connect pin 4 to GND while powering up, or send `/reset`.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/SSID` | String | WiFi name, 1 to 32 bytes |
| -> | `/setup/PWD` | String | password: empty (open WiFi) or 8 to 63 characters |
| -> | `/setup/hostname` | String | network name: letters, digits and `-` |
| -> | `/setup/inPort` | Integer | input port, 1 to 65535 |
| -> | `/setup/outPort` | Integer | output port, 1 to 65535 |
| -> | `/setup/outIP` | Integer ×4 | output IP (e.g. `192 168 4 255`) |
| -> | `/setup/localIP` | Integer ×4 | board IP |
| -> | `/setup/gateway` | Integer ×4 | gateway IP |
| -> | `/setup/subnet` | Integer ×4 | subnet mask (default `255 255 0 0`) |
| -> | `/setup/conType` | Integer | 0: access point, 1: existing WiFi, 2: USB serial |
| <- | `/setup/<setting>/status` | the accepted value | confirmation (for the password: `1`, it is never sent back) |
| -> | `/setup/wait` | Integer | pause of 0 to 1000 ms on every loop (immediate) |
| -> | `/setup/debug` | Integer | 1: print on the serial monitor the values sent by **every** component, including those created later; 0: print none of them (immediate, not saved) |
| -> | `/restart` | | restarts the board (applies the network settings) |
| -> | `/reset` | | erases **all** settings (network and saved components) and restarts |

## General behaviour

### Common messages

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `*` | | every message received blinks the board's LED |
| -> | `/describe` | | asks for the list of everything the board understands |
| <- | `/describe/command` | address, arguments, help | a system command (settings, `/burn`…) |
| <- | `/describe/type` | name, arguments, maximum, resource | a component type (empty resource if it shares none) |
| <- | `/describe/resource` | name, used, capacity | a shared hardware resource (e.g. `"PWM channel" 3 8`) |
| <- | `/describe/device` | type, number | an existing component (e.g. `potentiometer 0`), including those restored by `/burn` |
| <- | `/error` | String | readable error: wrong arguments, unknown address, too many components, missing module… |
| -> | `/burn` | | saves the components created: they will be recreated at startup |
| <- | `/burn/status` | Integer | number of components saved |
| -> | `/clear` | | erases the saved components and restarts |

`/burn` only saves the components and their parameters: the network settings have their own memory.

At startup, the serial monitor (115200 baud) prints the full list of addresses the board understands (the same information as `/describe`), then, each time a component is created, the addresses it listens to.

### Component addresses

Each component gets a number per type, starting at 0: the first potentiometer is `/potentiometer/0`, the next one `/potentiometer/1`.

- `/<type>/<n>/<command>`: command or setting of component #n.
- `/<type>/last/<command>`: same, on the **last** component created of that type. Handy right after a `/setup`.
- Every accepted command is confirmed with `/<type>/<n>/<command>/status` (usually with the value applied).
- A **parameter** (`delay`, `active`, `strob`, `brightness`, `speed`, `timeout`) sent **without an argument** returns its current value: `/potentiometer/0/delay` replies `/potentiometer/0/delay/status 20`. Parameters are saved by `/burn`, except `debug`.
- `/<type>/<n>/debug 1|0` (every component): prints, or stops printing, the values this component sends on the serial monitor. By default the monitor only shows `/status` replies and errors. `/setup/debug` sets every component at once; `/<type>/<n>/debug` then sets them one by one.

### Common sensor parameters

All sensors (input, input_pullup, polyButton, potentiometer, encoder, touch, dist, tempHumidity, heartBeat, mpu9250, accel) have these three parameters:

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/<type>/<n>/delay` | Integer | minimum time between two messages, in ms (default: see each sensor) |
| -> | `/<type>/<n>/active` | Integer | 0: the sensor is stopped, 1: it runs |
| -> | `/<type>/<n>/strob` | Integer | 0: send only when the value changes (default), 1: send continuously |

In the tables below, "(ID)" is the component's number.

## Components

Pins usable as outputs: 4, 5, 12, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33. Pins 34 to 39 are input only. Pins 21 and 22 are the I2C bus.

### Buttons: input and input_pullup

`input` reads a pin as is. `input_pullup` enables the board's internal resistor: simply wire the button between the pin and GND, and the value is 1 while the button is pressed. (ID) from 0 to 16. Default `delay`: 100 ms.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/input` | pin | button read as is |
| -> | `/setup/input_pullup` | pin | button between the pin and GND |
| <- | `/input/(ID)/status` | Integer | confirms the button's number (same for `input_pullup`) |
| <- | `/input/(ID)` | Integer | 0 or 1, whenever it changes |

### PolyButton

Several buttons read as a single value: each added pin is read in turn while the others are grounded. (ID) from 0 to 1. Default `delay`: 100 ms.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/polyButton` | | creates the polyButton (no pin) |
| <- | `/polyButton/(ID)/status` | Integer | confirms the number |
| -> | `/polyButton/(ID)/add` | pin | adds a pin (16 at most), saved by `/burn` |
| <- | `/polyButton/(ID)/add/status` | Integer | confirms the added pin |
| <- | `/polyButton/(ID)` | String | one character per pin, in `add` order: 0 connected, 1 not connected |

### Potentiometer

Analog input, on pins 32, 33, 34, 35, 36 and 39. (ID) from 0 to 3. Default `delay`: 0.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/potentiometer` | pin | creates the potentiometer |
| <- | `/potentiometer/(ID)/status` | Integer | confirms the number |
| <- | `/potentiometer/(ID)` | Integer | 0 to 4095, whenever it changes |

### Rotary encoder

Counting is done in hardware: no step is lost, even with a high `delay`. (ID) from 0 to 7. Default `delay`: 0.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/encoder` | DT pin, CLK pin | creates the encoder |
| <- | `/encoder/(ID)/status` | Integer | confirms the number |
| <- | `/encoder/(ID)` | Integer | position in steps (can be negative), whenever it changes |
| -> | `/encoder/(ID)/reset` | | sets the position back to 0 |

### Touch (capacitive sensor)

Pins 4, 12, 13, 14, 15, 27, 32 and 33. The value drops when touched. (ID) from 0 to 7. Default `delay`: 100 ms (the value moves constantly: a very short `delay` would flood the network).

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/touch` | pin | creates the sensor |
| <- | `/touch/(ID)/status` | Integer | confirms the number |
| <- | `/touch/(ID)` | Integer | sensor value, whenever it changes |

### Distance (ultrasonic)

HC-SR04 or compatible sensor. Measuring never blocks the board, one measurement every 60 ms at most. (ID) from 0 to 7. Default `delay`: 100 ms.

> ⚠ The HC-SR04 runs on 5 V: its ECHO pin outputs 5 V. Add a voltage divider (e.g. 1 kΩ / 2 kΩ) on ECHO, or use a 3.3 V module. Two sensors facing the same area may pick up each other's echo.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/dist` | TRIG pin, ECHO pin | creates the sensor (ECHO can be on 34 to 39) |
| <- | `/dist/(ID)/status` | Integer | confirms the number |
| <- | `/dist/(ID)` | Float | distance in cm, -1 when nothing is detected (no echo, out of range, sensor unplugged) |

### Temperature and humidity

DHT11 (default), DHT12, DHT21/AM2301 and DHT22 sensors. (ID) from 0 to 3. Default `delay`: 2000 ms (the sensor cannot measure faster). If the sensor does not answer (unplugged, wrong type), the board sends a single `/error`, then nothing until it answers again.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/tempHumidity` | pin [type] | type: 11 (default), 12, 21 or 22 |
| <- | `/tempHumidity/(ID)/status` | Integer | confirms the number |
| <- | `/tempHumidity/(ID)` | Float, Float | temperature in °C, humidity in %, when a value changes |

### RFID

125 kHz serial reader (RDM6300, ID-12LA, ID-20LA…): only its TX output is wired to the board. The checksum is verified when the reader sends one, a corrupt frame is ignored. RFID and Serial share 8 software serial ports.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/rfid` | pin | creates the reader |
| <- | `/rfid/(ID)/status` | Integer | confirms the number |
| <- | `/rfid/(ID)` | String | the tag (10 characters), when it arrives |
| <- | `/rfid/(ID)` | `""` | when the tag is removed |
| -> | `/rfid/(ID)/timeout` | Integer | ms without a reading before the tag is considered removed (default 500) |
| -> | `/rfid/(ID)/active` | Integer | 0: stopped, 1: reading |

### Serial

Generic software serial port, for any module that sends text line by line (GPS, barcode reader, another board…). Serial and RFID share 8 software serial ports.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/serial` | RX pin [baud rate [TX pin]] | default baud rate 9600; without TX: receive only |
| <- | `/serial/(ID)/status` | Integer | confirms the number |
| <- | `/serial/(ID)` | String | each line received (`\r` ignored, lines over 128 characters are split) |
| -> | `/serial/(ID)/print` | String | sends the text (TX needed) |
| -> | `/serial/(ID)/println` | String | sends the text followed by `\r\n` (TX needed) |
| -> | `/serial/(ID)/active` | Integer | 0: ignores incoming data, 1: reading |

### Digital output

LED, relay… (ID) from 0 to 15.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/output` | pin | creates the output |
| <- | `/output/(ID)/status` | Integer | confirms the number |
| -> | `/output/(ID)/run` | Integer | 0: off, any other value: on |

### Sound (tone)

Passive buzzer, small speaker… (ID) from 0 to 7. Each sound has its own frequency: several can play at the same time. A sound uses one of the **8 PWM channels shared** with PWM, servo and DC motor (see below). An active buzzer, which beeps as soon as it is powered, cannot play notes: drive it with `output`.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/tone` | pin | creates the output (not pins 34 to 39) |
| <- | `/tone/(ID)/status` | Integer | confirms the number |
| -> | `/tone/(ID)/freq` | Integer | 0: silence, 1 to 20000: frequency in Hz (e.g. 440 for A) |
| <- | `/tone/(ID)/freq/status` | Integer | the frequency applied |

### PWM, servo and DC motor

> **These three components, and sounds (tone), share 8 PWM channels** in total (the ESP32 has 16 channels grouped in pairs with the same frequency). For example 5 PWM + 3 servos, or 8 DC motors. Beyond that, the board replies `/error "/setup/servo : no PWM channel left (8/8 used)"`. Pins 34 to 39 cannot do PWM.

**PWM** (dimmable LED, fan…), 1000 Hz:

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/PWM` | pin | creates the PWM output |
| <- | `/PWM/(ID)/status` | Integer | confirms the number |
| -> | `/PWM/(ID)/run` | Integer | 0 to 255 |

**Servo**, 50 Hz:

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/servo` | pin | creates the servo |
| <- | `/servo/(ID)/status` | Integer | confirms the number |
| -> | `/servo/(ID)/pos` | Integer | position from 0 to 180 degrees |

**DC motor**, through an H-bridge. Two wirings, the number of pins selects the mode:
- **3 pins** (L298N, L9110 with an ENABLE pin…): A and B set the direction, the speed pin gets the PWM;
- **2 pins** (DRV8833, MX1508…): the PWM goes to IN1 to move forward, to IN2 to move backward.

Either way, the motor uses only one of the 8 shared PWM channels. It starts stopped, speed 0; when stopped, it coasts freely.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/DCmotor` | pin A, pin B, speed pin | 3-pin motor |
| -> | `/setup/DCmotor` | IN1 pin, IN2 pin | 2-pin motor |
| <- | `/DCmotor/(ID)/status` | Integer | confirms the number |
| -> | `/DCmotor/(ID)/speed` | Integer | speed from 0 to 100 |
| -> | `/DCmotor/(ID)/dir` | Integer | -1: backward, 0: stop, 1: forward (only the sign matters) |
| -> | `/DCmotor/(ID)/freq` | Integer | PWM frequency, 100 to 40000 Hz (default 20000, inaudible). Lower, the motor whines; an L298N that heats up or starts badly at low speed can go back to 1000. Saved by `/burn` |

### Stepper motor

Two wirings: 2 pins for a STEP/DIR driver (A4988, DRV8825, TMC…), or 4 pins for directly driven coils (28BYJ-48 + ULN2003…). Both share the same numbering, (ID) from 0 to 7. The motor does not block the board while it turns.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/stepper` | DIR pin, STEP pin | 2-pin motor |
| -> | `/setup/stepper` | pins A, B, C, D | 4-pin motor |
| <- | `/stepper/(ID)/status` | Integer | confirms the number |
| -> | `/stepper/(ID)/speed` | Integer | 0 to 100 (default 50): from 50 to about 333 steps per second |
| -> | `/stepper/(ID)/dist` | Integer | number of steps: positive forward, negative backward, 0 stops. Replaces the current move |
| <- | `/stepper/(ID)/dist/status` | Integer | confirms the move, then `0` when it is finished |

### LED strip (WS2812B / NeoPixel)

GRB colour order, 800 kHz. (ID) from 0 to 15. The strip is refreshed only once per loop, however many messages arrive. For an animation, `pixels` sends the whole strip in a single message.

> ⚠ A white LED at full brightness draws about 60 mA: beyond a few LEDs, power the strip separately (5 V) and connect the grounds.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/strip` | pin, number of LEDs | 1 to 1024 LEDs |
| <- | `/strip/(ID)/status` | Integer | confirms the number |
| -> | `/strip/(ID)/run` | LED, R, G, B [brightness] | one LED (0 to 255 per colour), the brightness only applies to this LED |
| -> | `/strip/(ID)/fill` | R, G, B [brightness] | all LEDs |
| -> | `/strip/(ID)/clear` | | turns everything off |
| -> | `/strip/(ID)/pixels` | Blob | the whole strip: 3 bytes (R, G, B) per LED, starting at LED 0 |
| <- | `/strip/(ID)/pixels/status` | Integer | number of LEDs received |
| -> | `/strip/(ID)/brightness` | Integer | global brightness from 0 to 255 (default 255), saved by `/burn` |

### I2C modules: LCD, OLED, MPU9250, accelerometer, heart rate

All I2C modules share the same bus: **SDA on pin 21, SCL on pin 22**. They can be combined freely as long as their addresses differ. When creating one, the board checks that a module answers at the requested address and that the address is not already used. Otherwise it replies, for example, `/error "/setup/LCD : no I2C device at 0x27 (check wiring : SDA 21, SCL 22)"`.

| Module | Default address | Other possible addresses |
|---|---|---|
| LCD | 0x27 (39) | 0x3F (63), 0x20 (32)… depending on the adapter |
| OLED | 0x3C (60) | 0x3D (61) |
| MPU9250 | 0x68 (104) | 0x69 (105), AD0 pin wired to 3.3 V |
| MMA7660 accelerometer | 0x4C (76) | none: one per bus |
| MAX30102 heart rate | 0x57 (87) | none: one per bus |

> ⚠ **5 V**: most I2C LCD modules are powered at 5 V and pull SDA/SCL up to 5 V, while the ESP32 and the other modules run at 3.3 V. Remove the LCD module's pull-up resistors or use a level shifter.

#### LCD

HD44780 text display with an I2C adapter (PCF8574). (ID) from 0 to 3. Every command replies `/LCD/(ID)/<command>/status 1` if the display answers, `0` otherwise.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/LCD` | [address [columns [rows]]] | defaults: 0x27, 16 columns, 2 rows |
| <- | `/LCD/(ID)/status` | Integer | confirms the number |
| -> | `/LCD/(ID)/clear` | [row] | clears the whole display, or only the given row |
| -> | `/LCD/(ID)/home` | | cursor to the top left corner |
| -> | `/LCD/(ID)/setCursor` | column, row | moves the cursor (outside the display: `/error`) |
| -> | `/LCD/(ID)/print` | String | writes the text at the cursor |
| -> | `/LCD/(ID)/display` | 0 or 1 | hides or shows the text |
| -> | `/LCD/(ID)/backlight` | 0 or 1 | backlight |
| -> | `/LCD/(ID)/cursor` | 0 or 1 | underline cursor |
| -> | `/LCD/(ID)/blink` | 0 or 1 | blinking cursor |
| -> | `/LCD/(ID)/textDir` | 0 or 1 | 0: left to right, 1: right to left |
| -> | `/LCD/(ID)/autoscroll` | 0 or 1 | automatic scrolling |
| -> | `/LCD/(ID)/drawProgressBar` | percentage [row] | progress bar from 0 to 100, row 0 by default |
| -> | `/LCD/(ID)/isConnected` | | asks whether the display answers |

#### OLED

SSD1306 display, 128 × 64 pixels, monochrome. (ID) from 0 to 1. The image is sent in one block; the display is only redrawn when a new image arrives.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/display` | [address] | default: 0x3C |
| <- | `/display/(ID)/status` | Integer | confirms the number |
| -> | `/display/(ID)/run` | Blob | 1024-byte image: 1 bit per pixel, row by row |
| <- | `/display/(ID)/run/status` | Integer | number of bytes received |

#### MPU9250

Motion sensor: accelerometer, gyroscope, temperature. Also works with MPU6050 and MPU6500. The magnetometer is not read. (ID) from 0 to 1. Default `delay`: 100 ms. Re-activating the sensor (`active 1`) re-initialises it.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/mpu9250` | [address] | default: 0x68 |
| <- | `/mpu9250/(ID)/status` | Integer | confirms the number |
| <- | `/mpu9250/(ID)/temperature` | Float | °C |
| <- | `/mpu9250/(ID)/gyroscope` | Float ×3 | X, Y, Z in °/s (±1000) |
| <- | `/mpu9250/(ID)/accelerometer` | Float ×3 | X, Y, Z in m/s² (±2 g) |

#### MMA7660 accelerometer

One per bus. Default `delay`: 33 ms. Re-activating the sensor (`active 1`) re-initialises it.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/accel` | | creates the accelerometer |
| <- | `/accel/(ID)/status` | Integer | confirms the number |
| <- | `/accel/(ID)` | Float ×3 | X, Y, Z in g (-1.5 to 1.5), whenever it changes |

#### Heart rate (heartBeat)

MAX30102 or MAX30105 sensor, one per bus. Default `delay`: 100 ms.

| | OSC address | Arguments | Description |
|---|---|---|---|
| -> | `/setup/heartBeat` | | creates the sensor |
| <- | `/heartBeat/(ID)/status` | Integer | confirms the number |
| <- | `/heartBeat/(ID)` | Integer | -1 without a finger, 0 while computing, then the average heart rate of the last 5 beats (45 to 180). The average restarts from zero when the finger is removed |

## Chataigne

The [chataigne/SwissArmyKnife](chataigne/SwissArmyKnife/README.en.md) folder holds a module for [Chataigne](https://benjamin.kuperberg.fr/chataigne/). It gives access to the network settings, the system commands, component creation, one control panel per component and the sensor values, without typing OSC addresses. To install it, copy that folder into `Documents/Chataigne/modules/`.

## Development

- Adding a component: [docs/AJOUTER_UN_COMPOSANT.md](docs/AJOUTER_UN_COMPOSANT.md) (in French).
- Core tests, without a board: `./test/native/run.sh`.
- CI (GitHub Actions) runs the tests and builds the firmware on every push.
