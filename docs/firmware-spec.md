# Firmware spec: air-hockey robot goalie (defend only)

Written by Hawkridge before the firmware; `firmware/` was written from this file only. Licence MIT.
Camera / shot-prediction-from-video mode is out of scope.

## 1. Board and toolchain

- Board: Espressif **ESP32-S3-DevKitC-1** (v1.0 or v1.1, N8R8 or N16R8), S17.
- FQBN: `esp32:esp32:esp32s3` (arduino-cli, core esp32:esp32 3.3.13 in `toolchains/arduino-cli`, pitfall 88).
- Libraries: FastAccelStepper (MIT) for step generation (ESP32-S3 supported); WebServer/WiFi from the core.
  No GPL library. Pin every version in the compile log and the workflow.
- `firmware/.github/workflows/firmware.yml` compiles it (copied to the repository root `.github/workflows/` by the
  publish card; the firmware card staged it there instead of `firmware/ci/`, as in O5 and pitfall 77).

## 2. Pin map (identical to docs/wiring.svg and the build guide; checked by `cad/wiring.py`)

| Signal | GPIO | Goes to | Note |
|---|---|---|---|
| MUX_SIG_A | GPIO4 | row A mux SIG | ADC1_CH3, row A (centre line) sensors |
| MUX_SIG_B | GPIO5 | row B mux SIG | ADC1_CH4, row B sensors |
| MUX_S0 | GPIO6 | both muxes S0 | shared select lines |
| MUX_S1 | GPIO7 | both muxes S1 | shared select lines |
| MUX_S2 | GPIO15 | both muxes S2 | shared select lines |
| MUX_S3 | GPIO16 | both muxes S3 | shared select lines |
| IR_EMIT | GPIO17 | MOSFET module 1 SIG | switches the 4 emitter strings (12 V) |
| FAN_PWM | GPIO18 | MOSFET module 2 SIG | blower, 1 kHz PWM, duty capped |
| STEP | GPIO10 | TMC2209 STEP |  |
| DIR | GPIO11 | TMC2209 DIR |  |
| EN | GPIO12 | TMC2209 EN | active low; 10 k pull-up to 3V3 = motor off at boot |
| HOME | GPIO13 | endstop NC to GND | input pull-up; HIGH = pressed or broken wire |
| GOAL_ROBOT | GPIO14 | robot-end beam receiver OUT | input pull-up; LOW = beam broken |
| GOAL_PLAYER | GPIO21 | player-end beam receiver OUT | input pull-up; LOW = beam broken |
| BTN_GO | GPIO9 | GO/STOP button to GND | input pull-up |

Status: the on-board RGB LED (`RGB_BUILTIN`; GPIO48 on v1.0, GPIO38 on v1.1). ADC2 is not used (Wi-Fi).

## 3. Geometry the firmware needs (from `cad/params.py`; copy as constants, keep the names)

- Coordinates: x across the table (0 = centre, + right seen from the player), y along it (0 = centre line,
  robot goal at y = -294.8). Units mm.
- Sensor x positions, both rows: +-12.7, +-33.02, +-53.34, +-73.66, +-93.98, +-114.3 (`TC_X`, mirrored). Mux channel
  k = 0..11 maps left to right (x = -114.3 .. +114.3): channel k -> x = sorted list[k]. Row A at y = 0, row B at
  y = -125.
- Field bounce faces x = +-142.4, y = +-294.8; puck diameter 40; robot mallet diameter 50, centre line
  y = MALLET_Y = -254.8.
- Carriage: steps/mm = 200 x 8 / 40 = 40 (1.8 deg motor, 1/8 microstep, GT2 20T). Soft limits x_c = -95 .. +95.
  The home switch trips at x_c ~ -98 (geometry check value `home_trip_xc`), hard stop at about -99.7.
  Positive x = DIR high (the firmware card verifies the sign on the bench and makes it a constant).

## 4. Sensor scan

- One scan = for each mux channel 0..11: set S0-S3, wait 20 us, read SIG A and SIG B (`analogReadMilliVolts` or
  the oneshot ADC driver), first with IR_EMIT low (ambient) then the same 12 channels with IR_EMIT high (lit; wait
  60 us after switching, TCRT5000 rise time). Signal = lit - ambient, clamped at 0. Target <= 2 ms per scan.
- Calibration (at start and on the web page): with no puck, 64 scans -> per-channel baseline b[k] and noise s[k];
  then "hold the puck over each row" or automatic: puck level p[k] = max seen during the first 30 s of play.
  Threshold t[k] = b[k] + max(6 s[k], 0.35 (p[k] - b[k])). Store in NVS (Preferences).
- Puck x on a row = weighted centroid of (signal - t) over channels above t; valid only when 1..4 adjacent
  channels are above t (more = hand or mallet: ignore). Timestamp = middle of the scan.
- The player mallet is printed in black (IR-dark) and should stay below threshold; any reading with > 4 channels or
  a level above 1.6 p[k] is ignored.

## 5. Prediction and defence (unit-testable, no hardware)

- Crossing: a row "event" = first valid scan after >= 3 invalid scans on that row (puck arrives) with (x, t).
- Incoming puck: event on row A then row B within 400 ms. vx = (xB - xA) / (tB - tA), vy = (yB - yA) / (tB - tA)
  (vy < 0). Predict the x where the puck centre reaches y = MALLET_Y + MALLET_D / 2 + PUCK_D / 2 (front of the
  mallet) with wall bounces by unfolding: x free = xB + vx (y_target - yB) / vy; fold into [-142.4 + 20,
  142.4 - 20] by reflection (any number of bounces). Clamp the target to the soft limits.
- After row A only (no B yet within 60 ms): move towards x_A (straight-line guess) at half acceleration.
- Puck going away (B then A) or no puck: return to x_c = 0 (centre of the goal).
- Slow or stopped puck in the robot half (row B sees the same x for > 2 s): stay in front of it if |x| < 75, else
  centre. Puck dead in the robot half > 5 s: status "puck stuck: push it back by hand" on the page.
- Difficulty 1-5 on the web page scales V_MAX (600..1200 mm/s), A_MAX (8000..25000 mm/s2) and adds a reaction
  delay (120..0 ms). Default 3.

## 6. Motion and safety

- Boot: EN high (motor off), FAN off, IR_EMIT low, state BOOT. Nothing moves until a GO (button or web).
- HOMING: enable, move -x at 40 mm/s until HOME reads HIGH (pressed) or 230 mm travelled (fault "home not found"),
  back off +3 mm, set x_c = home_trip_xc (constant from the geometry check), go to 0 at 200 mm/s.
- Every move goes through one limiter: target clamped to [-95, 95], V_MAX/A_MAX of the difficulty level, and is
  refused if not homed.
- HOME reads HIGH outside HOMING -> immediate stop, EN high, fault "unexpected endstop" (needs a new GO).
- Watchdog: if the scan loop stalls > 50 ms, disable the motor. If no valid puck reading for 60 s while PLAY ->
  park at 0, fan off, state IDLE (power save).
- BTN_GO in PLAY or IDLE -> STOP (decelerate, EN high, fan off). Web STOP same. Long press 3 s -> calibration.
- Fan: FAN_PWM 1 kHz, duty default 55 %, capped at FAN_MAX_DUTY = 80 % (keeps a 2.45 A blower class within the
  12 V 5 A adapter together with the motor); soft start over 1 s. Fan off in BOOT/IDLE/STOP/FAULT.
- Fan PWM frequency: the dual-D4184 module is specified for 0-20 kHz PWM, so FAN_HZ must stay at or below
  20000 (config.h static_assert and a host test). Its gate network, read from the listing photo and the published
  trace of this board: R3 "101" = 100 ohm in series to both gates, R1 "104" = 100 k pull-down, R2 "202" = 2 k for
  the LED from the gate node. Estimate per MOSFET with AOD4184A data (Qgs <= 6 nC, Qgd <= 9 nC, plateau about
  2.9 V at 1.5 A from Fig. 2), 3.3 V drive, worst blower 2.94 A shared by two MOSFETs at 12 V, 80 % cap:
  turn-on 10.76 us, turn-off 1.17 us, 105.3 uJ per cycle. Switching plus conduction (about
  40 mohm at 3.3 V) gives 0.174 W at 1 kHz, 0.595 W at 5 kHz, 2.174 W at 20 kHz and 2.7 W at 25 kHz.
  With a 3.0 V plateau: 0.256 W at 1 kHz. FAN_HZ = 1000 keeps every case under 0.5 W. If R2 (2 k) were the
  series resistor, the LED branch would take more current than it passes and the gates would never reach the
  plateau, so the module could not switch at 3.3 V at all; the trace shows the 100 ohm R3 in series instead.

## 7. States

BOOT -> (GO) -> HOMING -> READY (fan on, centred) -> PLAY. PLAY: DEFEND loop; GOAL_ROBOT or GOAL_PLAYER low for
>= 5 ms -> GOAL (score +1 to the other side, centre, 2 s pause, fan stays on) -> PLAY. First to 7 (setting
3..15) -> GAME_OVER (centre, fan off, page shows the score) -> GO starts a new game. Any fault -> FAULT (EN high,
fan off) until GO.

## 8. Web page (served by the board, no cloud)

- Wi-Fi AP `GOALIE-xxxx` (last 4 hex of the MAC). No default password in the repo: at first start (no password in
  NVS) the serial console asks for an 8-63 character password and stores it; until then the AP does not start and
  the page cannot be reached. Serial command `wifi reset` clears it.
- Page at 192.168.4.1: score, state, buttons GO / STOP / CALIBRATE, difficulty 1-5, fan duty (20..80 %), game length,
  live sensor bars for both rows (12 + 12 values, 10 Hz), last predicted x, carriage x.
- API (GET, plain text or JSON): `/api/state`, `/api/go`, `/api/stop`, `/api/cal`, `/api/set?difficulty=3&fan=55&to=7`,
  `/api/sensors`. Unknown or out-of-range values are rejected with 400 and change nothing.

## 9. Serial console (115200)

`help`, `state`, `go`, `stop`, `home`, `move <x>` (bench, clamped, only when homed), `fan <duty>`, `scan` (prints one
raw scan), `cal`, `wifi reset`. Every command validated; motor commands refused while not homed.

## 10. Tests the firmware card must provide (host, no board)

- Prediction: straight shots, 1, 2 and 3 bounces (left and right), vy = 0 rejection, puck going away, target clamping.
- Row centroid: 1-4 channels, 5+ channels rejected, edge channels, threshold maths, ambient subtraction clamp.
- Event detection (arrival needs >= 3 empty scans), A-then-B pairing window, B-then-A = going away.
- Limiter: clamps, refusal when not homed, difficulty scaling.
- State machine: boot safe (EN high, fan 0), homing success / not found / unexpected endstop, goal debounce, game
  over, STOP from every state, watchdog and idle timeout.
- Command and API parsing with bad input. Mutation check (sed) that the tests catch a broken fold, a missing clamp
  and an inverted EN.
- Wokwi: ESP32-S3 + pushbuttons for HOME / beams / GO, potentiometers through no mux (Wokwi has no CD74HC4067 or
  TCRT5000 part: say so); the stepper output can be shown with Wokwi's A4988/stepper part as a stand-in.

## 11. Electrical notes

TMC2209: MS1 = MS2 = GND selects 1/8 microstep in standalone mode (TMC2209 datasheet, MS1/MS2 table: the datasheet
PDF could not be saved from this host; the firmware card confirms the table). PDN_UART left as the carrier wires it
(standalone). Vref set for about 1.0 A RMS (guide). EN pull-up 10 k to 3V3 keeps the driver off while the ESP32
boots or is unplugged. Confirmed by the firmware card: TMC2209 datasheet rev 1.09 p. 14 "MS2 GND, MS1 GND = 8
microsteps" and p. 9 "ENN ... power stage switched off when driven high" (docs/sources.md S44).

## 12. Implementation decisions

The pin map did not change (`cad/wiring.py`: WIRING OK 15 pins; `docs/wiring.svg` unchanged).

1. Layout: all decisions in `firmware/goalie/goalie_logic.h` (hardware-free, host-tested), `goalie.ino` maps pins only.
   Libraries: core esp32:esp32 3.3.13 and FastAccelStepper 0.33.14 (MIT); no GPL code.
2. EN is driven by the sketch, not by the stepper library (`setAutoEnable(false)`), so a 10 ms esp_timer stall guard
   can pull EN HIGH on its own when the loop has not run for more than 50 ms; the logic then goes to FAULT
   "scan stall" on its next step. Task watchdog 1 s (reset boots with the motor off).
3. Calibration runs at **every** power-on (64 scans, about 0.2 s, LED cyan), not only when NVS is empty: a USB-only
   start has the 12 V emitters off and would store a wrong baseline. The learned puck level p is kept from NVS at a
   boot calibration; an explicit CALIBRATE (page, `cal`, 3 s button hold) also relearns p.
4. Threshold while p is not learned (p <= b + 6 s): t = b + max(6 s, 30 mV) (`TH_DEFAULT_MV`). The 1.6 p "too high"
   rejection only applies to channels whose p was learned. Noise s has a 1 mV floor.
5. Homing: when HOME already reads pressed at GO, the goalie first moves +x up to 10 mm (`HOME_CLEAR`) until it
   releases, so the trip point is always crossed from +x; still pressed after 10 mm, or still pressed after the 3 mm
   back-off, is FAULT "endstop stuck or wire broken". Back-off timeout 1.5 s. The home trip point is the constant
   `XC_HOME_TRIP = -98.2` from `cad/checks/results.json`.
6. HOME HIGH outside the seek/back-off phases faults in every state except FAULT and CAL, also with the motor off
   (e.g. a broken wire at boot shows as FAULT "unexpected endstop"; GO then homes normally if the switch releases).
7. All moves except the homing seek/back-off go through `limitMove()` (centre moves use 200 mm/s and 2000 mm/s2;
   goal-pause centring uses the level's V_MAX/A_MAX).
8. Defence hold: a prediction is held until its predicted arrival + 500 ms, the 60 ms A-only guess until A + 400 +
   500 ms; then the goalie returns to 0. The reaction delay applies to every decision (including returns to 0).
   Slow puck: B valid with x within 6 mm for > 2 s.
9. Goal beams are debounced in every state; a beam must read clear for >= 5 ms before the next goal counts (a puck
   lying in a pocket counts once). A puck in the robot's goal (GOAL_ROBOT) scores for the player.
10. STOP: decelerate (stopMove at the current acceleration), driver off when stopped or after 600 ms; the carriage
    counts as not homed after every driver-off (it can be pushed by hand), so the next GO homes again. GO in IDLE is a
    STOP (section 6); the next GO homes and starts a new game. GO from GAME_OVER starts a new game without homing.
    READY waits for the 1 s fan soft start before PLAY.
11. Button: a press STOPs at once in HOMING/READY/PLAY/GOAL/IDLE/BENCH; a release under 3 s GOs in BOOT/STOP/FAULT/
    GAME_OVER; 3 s held calibrates (from those passive states). A button held since boot is ignored until released.
    Debounce 20 ms.
12. Extra console commands: `dirtest` (when stopped and not homed: +5 mm at 10 mm/s, then driver off; checks the DIR
    sign) and `set <difficulty|fan|to|dir> <v>`; `dir` (0/1, NVS) replaces the constant DIR sign of section 3, so a
    builder fixes a reversed motor without reflashing. `home` ends in a BENCH state (homed, motor on, blower off);
    `move` works only there; `fan <d>` sets the game duty and, in BENCH, runs the blower (`fan 0` stops it).
13. USB and 12 V are never connected together (guide step 8), so the motor and blower first-start checks run from the
    page: `GET /api/bench?c=dirtest|home|move&x=<mm>|fan&duty=<d>` uses the console rules (Wi-Fi and settings are not
    reachable from it); 200 = OK, 400 = bad value, 409 = refused (busy / not homed). The page has a "First start
    (bench)" panel for it. `/api/go` and `/api/cal` answer 409 while busy.
14. Settings (`difficulty`, `fan`, `to`, `dir`) are written to NVS when changed; Wi-Fi only from the console, never
    echoed, not in any JSON.

