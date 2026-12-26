# Air Hockey Robot Goalie firmware

Firmware for the Hawkridge air-hockey robot goalie: ESP32-S3-DevKitC-1, two rows of 12 infrared sensors read through
two 16-channel multiplexers, a NEMA17 stepper on a TMC2209 driver moving the goalie mallet on a belt, a home switch,
two goal beams, a GO/STOP button and a 12 V blower switched by a MOSFET module. The board runs its own Wi-Fi access
point and serves a score and settings page, so nothing needs the internet, a cloud or an app. Written by Hawkridge
from `docs/firmware-spec.md`. MIT licence (`LICENSE`). Library: FastAccelStepper 0.33.14 (MIT) for the step pulses.

The firmware is compile- and unit-tested and simulated; it has not yet run on a built table.

## Files

| Path | What it is |
|---|---|
| `goalie/goalie.ino` | pins, sensor scan (ambient then lit), stepper library, blower PWM, NVS, Wi-Fi access point, web server, stall guard; maps inputs and outputs only |
| `goalie/goalie_logic.h` | all behaviour: signal and calibration, puck position on each row, arrival events, shot prediction with wall bounces, move limiter, states, homing, goals, stop, faults, watchdog, idle, blower soft start, button, console and web API, boot order |
| `goalie/web_page.h` | the page served at http://192.168.4.1/ (one HTML file, no internet needed) |
| `goalie/config.h` | every constant: table geometry, timing, limits, setting defaults |
| `goalie/pins.h` | ESP32-S3 pin map (same as `docs/wiring.svg` and the build guide) |
| `host-tests/` | native unit tests (`make -C firmware/host-tests`), `mutate.sh`, and `serve_page.py` + `api_server.cpp` to try the page on a computer |
| `wokwi/` | Wokwi simulation (`diagram.json`, `wokwi.toml`) |
| `.github/workflows/firmware.yml` | CI: host tests, sanitizers, mutation check, compile for the ESP32-S3 |

## Build and flash

Rocker switch off (12 V off), USB cable in the board's **UART** port.

```
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.3.13
arduino-cli lib install FastAccelStepper@0.33.14
arduino-cli compile --fqbn esp32:esp32:esp32s3 firmware/goalie
arduino-cli upload -p <port> --fqbn esp32:esp32:esp32s3 firmware/goalie
```

Arduino IDE: add the URL above under Preferences > Additional boards manager URLs, install "esp32 by Espressif
Systems" 3.3.13 and the library "FastAccelStepper" 0.33.14, open `goalie/goalie.ino`, choose Tools > Board > esp32 >
"ESP32S3 Dev Module", keep the default settings and upload. Serial monitor: 115200 baud, newline.

## Behaviour in short

- Boot: the stepper driver is disabled (EN HIGH) before anything else, the blower and the emitters are off. Nothing
  moves until GO (button, page or `go`). At every start the board measures the empty table first (about 0.2 s;
  keep the puck off the sensor rows when you switch on); the learned puck level is kept in flash.
- Wi-Fi: there is no default password. Type `wifi <password>` (8-63 characters) on the serial console; the board
  then starts the access point `GOALIE-XXXX` and prints its name (never the password). `wifi reset` removes it.
- GO: the goalie homes (moves left at 40 mm/s to the switch, backs off 3 mm, centres), the blower starts with a 1 s
  soft start, then the game runs. First to 7 goals wins (3-15 on the page).
- Defence: when the puck crosses row A (centre line) and then row B within 400 ms, the goalie moves to where the puck
  will reach the mallet, walls included. Row A only for 60 ms: it moves towards that x at half acceleration. A puck
  going away or no puck: back to the goal centre. A puck resting on row B for 2 s: the goalie waits in front of it;
  after 5 s the page says "puck stuck: push it back by hand".
- Difficulty 1-5 sets the top speed (600-1200 mm/s), acceleration (8000-25000 mm/s2) and a reaction delay
  (120-0 ms). Default 3.
- Stops: STOP on the page, `stop`, or the button during a game (decelerate, driver off, blower off). Any fault
  (unexpected endstop, home not found, switch stuck, scan stall) stops at once with the driver off until the next GO.
  No puck seen for 60 s: the goalie parks in the centre and the table goes idle (blower and driver off).
- Button: short press = GO when stopped, STOP during a game; hold 3 s = calibrate the empty table.
- Status LED (on-board RGB): white blinking = no Wi-Fi password, blue = homing, green = ready or playing, yellow =
  goal, purple = game over, dim white = stopped, red blinking = fault, cyan = calibrating.

## Console commands (115200 baud, newline, max 72 characters)

| Command | What it does |
|---|---|
| `help`, `state` | command list; state, homed, carriage x, score, settings, calibration, Wi-Fi set or not, fault |
| `go`, `stop` | start a game (homes first) / stop at once |
| `home` | home only and stay in the bench state (motor on, blower off) |
| `move <x>` | bench move of the carriage to x mm (-95..95, clamped; only after `home`) |
| `fan <duty>` | blower duty 20..80 % (also the game setting); after `home` it runs the blower, `fan 0` stops it |
| `scan` | one scan: signal / threshold in mV for all 24 sensors |
| `cal` | calibrate the empty table (64 scans) |
| `dirtest` | when stopped: move +5 mm slowly without homing. The mallet must move right (away from the switch) |
| `set <name> <value>` | `difficulty` 1..5, `fan` 20..80, `to` 3..15, `dir` 0/1 (1 if `dirtest` moved left) |
| `wifi <password>`, `wifi reset` | set or remove the access point password (console only) |

## Web page and API

Join `GOALIE-XXXX`, open http://192.168.4.1/: score, state, GO / STOP / CALIBRATE, difficulty, blower duty, game
length, live sensor bars of both rows with their thresholds, carriage x and the last predicted x. API (GET, JSON):
`/api/state`, `/api/sensors`, `/api/go`, `/api/stop`, `/api/cal`, `/api/set?difficulty=3&fan=55&to=7`. Unknown keys
or out-of-range values answer 400 and change nothing; GO or CALIBRATE during a game answer 409.

## Tests

```
make -C firmware/host-tests                    # native unit tests (g++, no board)
bash firmware/host-tests/mutate.sh             # every seeded bug must make the tests fail
python3 firmware/host-tests/serve_page.py      # the real page on http://127.0.0.1:8080/ with a simulated table
```

The tests cover the sensor maths, calibration and puck-level learning, the row centroid, arrival events, the
prediction with 0-3 wall bounces, the defence decisions and reaction delay, the limiter, boot, homing, faults, goals,
game over, STOP from every state, the stall watchdog, idle, the blower soft start and cap, the button, the console,
the web API and the `millis()` wrap. A simulated table (carriage with acceleration, puck, sensors) checks that
straight and bank shots are blocked at difficulty 5; shots that bounce between the two sensor rows are not.

## Simulation

`wokwi/diagram.json` + `wokwi.toml` (Wokwi for VS Code or the Wokwi CLI; compile with `--output-dir firmware/build`
first). Wokwi has no CD74HC4067 multiplexer, TCRT5000 sensor, TMC2209 or MOSFET module: two knobs stand in for the
multiplexer outputs (the emitters are not simulated, so the sensor signal stays 0), LEDs show the select lines, the
emitter and blower outputs, an A4988 + stepper motor stand in for the TMC2209 + NEMA17, a slide switch is the home
switch (right = pressed) and push buttons are the goal beams and GO. Use `serve_page.py` to try the sensing on the page.
