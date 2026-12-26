# Air Hockey Robot Goalie - Desktop Table with Self-Aiming Defender - Build Guide

GitHub: https://github.com/ToolKnox/hawkridge-air-hockey-robot-goalie

A Hawkridge original design.

Designed by Hawkridge. The printed parts and firmware are new and have not yet been printed or built; the firmware is compile- and unit-tested and simulated.

A small air-hockey table (playfield 285 x 590 mm) whose far goal is defended by a robot. A blower lifts the puck on
an air cushion; two rows of infrared sensors under the clear playfield see the puck pass, and a belt-driven mallet
slides across the robot's goal to block it. You play from the other end and keep score on the board's own Wi-Fi page.

![The whole table: goalie gantry at the far end, sensor rows under the clear playfield, blower and electronics pod beside it.](renders/cover.png)

## What to check on your first build

- Sensor bars on the web page: the puck over a sensor reads clearly above the empty baseline (R1, R2).
- The puck floats everywhere with the blower at 55 % (R5); seal leaking wall joints with foam tape.
- The robot mallet clears the playfield (1.2 mm) along the whole travel and the puck cannot pass under it (R11).
- 100 mm commanded = 100 mm moved (40 steps/mm, R17); home then centre lands on the goal centre (R12).
- The belt does not slip at the highest difficulty (R10).
- The blower MOSFET module stays only warm to the touch after 5 minutes at 80 % (3.3 V gate drive).

## What you need

See the Bill of Material. Printing: 22 files, 46 prints, about 1.27 kg PLA and 36 h (estimated from volume, no
slicer: 0.4 mm nozzle, 0.2 mm layers, 3 perimeters, 30 % infill). Print the puck in white and the player mallet in
black (the black mallet stays dark to the sensors).

| File | Qty | Orientation |
|---|---|---|
| wall-side | 4 | deck (sheet seat) on the bed |
| wall-side-port | 1 | deck on the bed |
| wall-side-cable | 1 | deck on the bed |
| wall-end-a | 2 | deck on the bed |
| wall-end-b | 2 | deck on the bed |
| rail-side-long | 4 | top face on the bed |
| rail-side-short | 4 | top face on the bed |
| rail-end | 4 | top face on the bed |
| sensor-bridge | 4 | channel top on the bed |
| sheet-post | 6 | foot on the bed |
| tower-motor | 1 | base on the bed |
| tower-idler | 1 | base on the bed |
| carriage | 1 | side face on the bed (bores vertical) |
| belt-clamp | 1 | flat |
| mallet-robot | 1 | playing face on the bed |
| mallet-player | 1 | playing face on the bed, black PLA |
| puck | 2 | playing face on the bed, white PLA |
| goal-pocket | 2 | floor on the bed |
| blower-duct | 1 | base plate on the bed |
| pod | 1 | floor on the bed |
| pod-lid | 1 | top face on the bed |
| drill-jig | 1 | flat, pins up |

![Exploded view: floor sheets, walls, sensor bridges, playfield sheets, rails, gantry, pod, blower duct and goal pockets.](renders/exploded.png)

## 1. Inserts

Melt M3 heat-set inserts into: every wall boss (from the deck face, 4 per side wall, 2 per end wall half), the 2
tower holes on each robot-end short rail (the two rails under the towers), the top and front of each tower (rod set
screws), the carriage ledge (2), the robot mallet (2), the pod's four corner bosses under the lid (4; the lid gets clearance holes) and the pod board standoffs (4).

## 2. Drill the air holes

Lay a playfield sheet on a flat board. The holes sit on a 25 mm grid: columns x = -125..125 mm from the long centre
line, rows 12.5 mm from the short (seam) edge and every 25 mm after that. Drill the first two columns of a row pair
with a ruler, then put the jig's two pins into the last drilled holes and drill through its 14 guides; step on.
1.5 mm bit, light pressure, deburr the top side only. Both clear sheets: 264 holes in total. The floor sheets get
none.

## 3. Walls, floor and posts

Put the two floor sheets on the desk, butted. Stand the six side walls and four end-wall halves on them (the ribs
locate the sheet edges; wall-side-port goes in the middle of the left side, wall-side-cable at the robot end on the
right). Tape every joint with foam tape. Set the six sheet posts on the floor sheets under the post marks
(x +-62.5, y 125 / 225 / -225 mm), tape their feet.

## 4. Sensor rows

Cut the second protoboard into 4 strips of 6 x 47 holes. Each strip: 6 TCRT5000 at a 20.32 mm pitch (8 holes),
the first centred 6.35 mm from the strip end, leads bent to the 2.54 grid, clips resting on the board. Emitters of
the 6 sensors in series with one 220 ohm resistor (12 V string); each phototransistor collector to 3V3, emitter to a
4.7 k resistor to GND and to its own wire. Slide each strip into a bridge half (sensors up), bolt the halves in
pairs (M3 x 12 + nut), and stand row A on the centre line and row B 125 mm towards the robot. Wire the 12 detector
wires of each row to channels 0-11 of its mux (left to right seen from the player), mux on the floor sheet with tape.

![Sensor rows (playfield sheets hidden): two bridges of 12 sensors each, row A on the centre line.](renders/detail-sensor-rows.png)

## 5. Playfield and rails

Lay the two clear sheets on the walls, seam on row A, holes up. Tape the seam from below if it shows a step. Screw
the side rails (long in the middle, short at the ends) and the end rails with M3 x 16 into the wall inserts.

## 6. Gantry

Screw the endstop switch onto the left robot-end rail (M2 x 10, lever towards the goal). Screw both towers onto the
short rails (M3 x 10). Motor on the left tower back (M3 x 8), pulley on the shaft with the teeth in line with the
belt window. Idler on the M3 x 30 axle in the right tower. Press the three LM8UU into the carriage, slide the rods
through tower, carriage and tower, tighten the four set screws. Belt: from the clamp, round the pulley, under the
carriage, round the idler and back; both ends under the clamp plate between the two screws, tension by hand.
Mallet onto the arm (M3 x 10).

![Goalie gantry: carriage with the robot mallet on two rods, belt behind it, towers on the robot-end rails.](renders/detail-goalie.png)

## 7. Blower and pockets

Blower onto the duct pins, duct onto the left wall (4 x M3 x 10, nuts inside the wall from below). Goal pockets on
both end walls (M3 x 10 + nuts), IR beam halves into the pocket holes (a drop of super glue), receivers on the same side at both
ends.

## 8. Electronics pod

If your DevKit came with loose header strips, solder them on first, pins down. Protoboard: female headers for the
DevKit and the TMC2209, 100 uF across VM, MP1584 set to 5.0 V before it is
connected, 1N5819 from the buck to the DevKit 5V pin, two MOSFET modules, 10 k from EN to 3V3. DC jack and rocker
into the pod wall, button into the lid. Set the TMC2209 Vref to 1.41 V for about 1.0 A RMS (BIGTREETECH: I_RMS = Vref / 1.414). Power on with the motor
unplugged or standing still, and measure between the potentiometer and GND.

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

The ribbon from the sensor rows enters the pod through the cable hole in the robot-end right wall; motor, switch,
blower and beam cables enter through the slot in the pod end. Diagram: `docs/wiring.svg`. Only the 12 V plug-in
adapter powers the table; turn the rocker off before plugging in USB.

![Wiring diagram (also in the GitHub repository as docs/wiring.svg).](docs/wiring.png)

## 9. Flash and first start

The firmware is in the `firmware/` folder of the GitHub repository. It needs the Espressif ESP32 core
3.3.13 and the FastAccelStepper library 0.33.14.

**9.1 Flash (USB only).** Rocker off and the 12 V adapter unplugged: USB and 12 V are never connected at the same
time. Plug the USB-C data cable into the DevKit's **UART** port and flash:

```
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.3.13
arduino-cli lib install FastAccelStepper@0.33.14
arduino-cli compile --fqbn esp32:esp32:esp32s3 firmware/goalie
arduino-cli upload -p <port> --fqbn esp32:esp32:esp32s3 firmware/goalie
```

In the Arduino IDE: install "esp32 by Espressif Systems" 3.3.13 and the library "FastAccelStepper" 0.33.14, open
`firmware/goalie/goalie.ino`, pick the board "ESP32S3 Dev Module" and upload.

**9.2 Wi-Fi password (USB only).** Open the serial monitor at 115200 baud with newline. The board prints "no Wi-Fi
password set". Type `wifi ` followed by a password of 8 to 63 characters and press Enter. The board answers
"OK wifi password stored" and starts the access point `GOALIE-XXXX`. There is no default password, and the page
cannot be reached until you set one. `wifi reset` removes it. Type `state` to see the settings. Then unplug USB.

**9.3 Power on with an empty playfield.** Keep the puck and your hands off the two sensor rows and switch the rocker
on. At every start the board measures the empty table (the LED is cyan for a moment). Nothing moves and the
blower stays off until GO. Join `GOALIE-XXXX` with your phone and open http://192.168.4.1/.

**9.4 Sensors.** The page shows 12 bars per row with a red threshold mark. Put the puck on the playfield over each
sensor of row A and row B in turn: the bar under the puck must turn yellow (above its mark) and the neighbours stay
green. If the bars barely move, see "What to check on your first build": the emitter resistor value or a sheet of
the wrong clarity may need changing. After any change, press CALIBRATE with the playfield empty (or hold the button
for 3 s). The puck level is learned by itself during the first 30 s of play.

**9.5 Motor direction.** Slide the carriage to the middle by hand. Open "First start (bench)" on the page and press
**Direction test**: the mallet moves 5 mm slowly to the right, away from the switch. If it moves left, plug USB in
with the rocker off, type `set dir 1`, unplug USB and try again.

**9.6 Home and travel.** Press **Home**: the goalie moves left to the switch, backs off 3 mm and stops at the goal
centre. Press **x -50** and then **x +50** and measure the travel: 100 mm is right (40 steps per mm). Press
**Blower on**: the blower starts within 1 s and the puck floats; **Blower off** stops it. STOP ends the bench test.

**9.7 Goal beams.** Press GO. During the game, break the robot-end beam with your hand: the page counts a goal for
you. Break the player-end beam: the robot scores. A goal pauses the game for 2 s.

If the page shows a fault, the motor and the blower are already off. "unexpected endstop" means the switch was
pressed outside homing (or its wire is broken); "home not found" means the switch was not reached within 230 mm;
"endstop stuck or wire broken" means the switch did not release. Fix the cause and press GO.

## 10. Play

Press GO: the goalie homes, the blower starts, the goalie centres. Hit the puck at the robot's goal. Each goal beam
counts; first to 7 wins. STOP on the button or the page stops the motor and the blower.
On the page you can change the difficulty (1 to 5: top speed, acceleration and reaction time), the blower duty
(20 to 80 %) and the game length (3 to 15 goals). With no puck seen for 60 s the table goes idle; press STOP, then GO.
A short press on the button starts a game when stopped and stops it while playing.

## Terms of use

Printed parts, CAD, renders and this guide are shared under CC BY-NC-SA 4.0:
https://creativecommons.org/licenses/by-nc-sa/4.0/ . The firmware terms are in the firmware folder of the GitHub
repository.
