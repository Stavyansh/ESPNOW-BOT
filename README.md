# ESPNOW-BOT: ESP32 wireless rover with flame alarm

![build](https://github.com/Stavyansh/ESPNOW-BOT/actions/workflows/build.yml/badge.svg)

A small wireless rover built from two ESP32 boards. A transmitter ESP32 reads `W`/`A`/`S`/`D`/`X` from a serial terminal and sends each key over ESP-NOW (Espressif's connectionless peer-to-peer protocol, no router needed) to a receiver ESP32, which drives two DC motors through an L298N. A receiver variant adds an IR flame sensor and a buzzer that sounds while a flame is detected. The project began as a wired prototype.

## Block diagram

```
 PC (serial terminal)
        | USB serial, 115200 baud
        v
 +--------------+   ESP-NOW (2.4 GHz)   +--------------+      +-------+      +--------+
 | TX ESP32     | --------------------> | RX ESP32     | ---> | L298N | ---> | 2 x DC |
 | (1-byte cmd) |   one-way, no ack     |              |      +-------+      | motors |
 +--------------+                       |              |
                                        | flame sensor | ---> buzzer   (rx_flame variant)
                                        +--------------+
```

## Repository layout

| Folder | Purpose |
|---|---|
| `babybot_now_tx/` | Transmitter sketch |
| `babybot_now_rx/` | Receiver sketch, PWM speed control via L298N ENA/ENB |
| `babybot_now_rx_flame/` | Receiver sketch with flame sensor and buzzer, no PWM |
| `babybot_serial_ip/` | Wired prototype: serial WASD control, no radio |
| `docs/babybot_review.pdf` | Course project review slides |

## Hardware

| Part | Qty | Notes |
|---|---|---|
| ESP32 development board | 2 | One transmitter, one receiver |
| L298N motor driver | 1 | |
| DC motors with rover chassis | 2 | |
| IR flame sensor module | 1 | `rx_flame` variant only |
| Active buzzer | 1 | `rx_flame` variant only |
| Battery pack | 1 | 12 V in the original build |
| Jumper wires, breadboard | | |

## Wiring (receiver)

GPIO numbers as defined in the sketches.

`babybot_now_rx` (PWM speed control):

| Signal | GPIO | L298N pin |
|---|---|---|
| Left motor enable (PWM) | 13 | ENA |
| Left motor dir 1 | 12 | IN1 |
| Left motor dir 2 | 14 | IN2 |
| Right motor enable (PWM) | 15 | ENB |
| Right motor dir 1 | 27 | IN3 |
| Right motor dir 2 | 26 | IN4 |

`babybot_now_rx_flame` (on/off direction control; the sketch does not drive ENA/ENB, so they must be enabled in hardware, e.g. by the L298N jumpers). It uses different pins from the PWM receiver:

| Signal | GPIO | Connects to |
|---|---|---|
| Left motor dir 1 | 13 | L298N IN1 |
| Left motor dir 2 | 12 | L298N IN2 |
| Right motor dir 1 | 14 | L298N IN3 |
| Right motor dir 2 | 27 | L298N IN4 |
| Flame sensor output | 34 | Sensor DO, active LOW |
| Buzzer | 26 | Active buzzer |

The transmitter needs only a USB connection.

## Controls

Type a key in the serial terminal (115200 baud) of the transmitter. Input is case-insensitive.

| Key | Action |
|---|---|
| `W` | Forward |
| `S` | Backward |
| `A` | Turn left (left side backward, right side forward) |
| `D` | Turn right |
| `X` | Stop |

The receiver stops on any character it does not recognise.

## Setting the receiver MAC address

The transmitter must know the receiver's MAC address.

1. Flash a receiver sketch and open its serial monitor at 115200 baud. It prints `Receiver MAC: XX:XX:XX:XX:XX:XX` at boot.
2. In `babybot_now_tx/babybot_now_tx.ino`, put that value in `RECEIVER_MAC` as bytes, e.g. `08:A6:F7:B1:12:F8` becomes `{0x08, 0xA6, 0xF7, 0xB1, 0x12, 0xF8}`.
3. Flash the transmitter.

The value committed in the repository belongs to the author's board and will not match yours.

## Build and flash

Sketches target the Arduino-ESP32 core (board `esp32:esp32:esp32`). The ESP-NOW callback signatures differ between core 2.x and 3.x; the code selects the right one at compile time. CI compiles against the latest core.

Arduino IDE: install the "esp32 by Espressif Systems" package, select your ESP32 board, open a sketch folder, and upload.

arduino-cli:

```sh
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32

arduino-cli compile --fqbn esp32:esp32:esp32 babybot_now_tx
arduino-cli upload  --fqbn esp32:esp32:esp32 -p /dev/ttyUSB0 babybot_now_tx
```

Replace the sketch folder and port as needed.

## Failsafe (added in the code cleanup)

Both receiver sketches stop the motors if no command has arrived for 500 ms (`FAILSAFE_TIMEOUT_MS`). To keep the rover moving between key presses, the transmitter repeats the last movement command every 200 ms (`KEEPALIVE_MS`) until `X` is sent. Without this, a rover that loses the link, or a transmitter that stops, would keep driving with its last command. This is the only behavioural change made in the cleanup; it has not been tested on hardware.

## Known limitations

- ESP-NOW is used one-way. The transmitter logs the radio-level delivery status but there is no application-level acknowledgement, retry or telemetry from the rover.
- Motor control is open loop: no encoders, so straight-line driving depends on the motors being matched.
- The packet is a single unauthenticated character and ESP-NOW encryption is disabled, so any ESP-NOW device that knows the receiver's MAC address can send commands.
- The flame sensor is digital with a threshold set on the module's potentiometer; the project review quotes a detection range of roughly 20-30 cm.
- Flame detection only sounds the buzzer; it does not stop or steer the rover.
- `babybot_now_rx_flame` runs motors at full speed (no PWM).
- `babybot_serial_ip` assigns GPIO 5, 6, 9 and 10 to motor signals. On a classic ESP32 module GPIO 6-11 are wired to the internal SPI flash and are not usable for general I/O, so these pins likely need changing for the prototype to run on that hardware. They are left as in the original code.
- Nothing here has been verified in an automated hardware test; CI checks only that the sketches compile.

## Development history

1. Wired prototype with serial WASD control and an L298N-style driver (`babybot_serial_ip`). The project review describes this stage as using an Arduino Uno, but the sketch in this repository uses the ESP32 LEDC PWM API.
2. ESP-NOW link between two ESP32 boards.
3. Flame sensor and buzzer added.

Measurements for range and response time are in the course review, `docs/babybot_review.pdf`; the figures are not re-verified here.

