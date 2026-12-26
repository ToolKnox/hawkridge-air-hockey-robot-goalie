# Sources for bought-part dimensions and rules

Hawkridge keeps saved copies of these pages with SHA-256 sums (fetched 2026-12-25; copies saved for earlier
Hawkridge designs are byte-identical). Only bought parts and rules come from these; every printed part, the firmware spec and the wiring
are our own. Comparable builds by others were not opened for geometry, code or text. No file from these sources
ships with the project.

| Id | What we use | Source | File |
|---|---|---|---|
| S6 | Omron SS-5GL body 19.8 x 10.2 x 6.4, holes 2.35 at 5.1 / 14.6 | Omron SS datasheet | omron-ss-microswitch.pdf |
| S7 | Pololu-format driver carrier 0.6 x 0.8 in (15.24 x 20.32) | https://www.pololu.com/product/1182 | a4988-pololu.html |
| S7a | IR break beam 5 mm, housing about 20 x 10 x 8, receiver open collector | https://www.adafruit.com/product/2168 | adafruit-2168-ir-break-beam-5mm.html |
| S8 | KCD11 rocker cut-out 9-9.1 x 13.7-14 | GrabCAD KCD1-11 | kcd1-11-grabcad.html |
| S9 | 7 mm push button hole 7.2 (PBS-110; O2 rule) | O2 design rules | (O2 copy) |
| S10 | ISO 273 clearance M2 2.4, M3 3.4, M4 4.5 | https://kernelcad.com/blog/metric-clearance-holes/ | iso273-kernelcad.html |
| S11 | M3 insert pilot 4.0 mm | https://www.cnckitchen.com/blog/are-our-heat-set-insert-datasheets-wrong | cnckitchen-insert-holes.html |
| S13 | LM8UU d 8, D 15, L 24, 17 g | https://iskbearing.com/product-details/lm8uu | lm8uu-iskbearing.html |
| S14 | GT2 20T 5 mm pulley: PD 12.73, OD 12.22 | communitycad / xemstudio Misumi table / ink.parts | gt2-20t-5-pulley-communitycad.html, xemstudio-gt2-misumi.html, inkparts-GT2-20T-B8-W6.html |
| S15 | GT2 20T toothed idler 3 mm: flange 18 x 1, overall 8.5, PD 12.73, OD 12.22 | https://ink.parts/pulley/GT2-IDLER-TOOTHED-20T-B3-W6 ; xemstudio idler table | gt2-idler-20t-3mm-inkparts.html, gt2-idler-xemstudio.html |
| S16 | 17HS4401S: 42.0 max square, holes 31.0 M3 depth 4.5 min, boss 22 x 2, shaft 5 x 23, body 40 max, 0.43 N m, rotor 54 g cm2, 280 g (p. 1-2) | https://handsontec.com/dataspecs/17HS4401S.pdf | 17hs4401s-handsontec.pdf |
| S17 | ESP32-S3-DevKitC-1 v1.1 62.74 x 25.4, pin header map; ESP32-S3 ADC1 = GPIO1-10, strapping 0/3/45/46 | Espressif user guide + drawings + datasheet | esp32-s3-devkitc-1-*.pdf/html, esp32-s3-datasheet.pdf |
| S18 | MP1584 module 22 x 17 x 4 | Electrodragon | mp1584en-module-electrodragon.html |
| S25 | ISO 4032 M3 nut s 5.5, m 2.4 | ISO 4032 sample | iso4032-1999-sample.pdf |
| S40 | TCRT5000: body 10.2 x 5.8 x 7, clips 1.5, leads 4.65 x 2.54, peak 2.5 mm, Fig. 9 relative IC vs distance, VF 1.25 V, IF max 60 mA (p. 1-4) | https://www.vishay.com/docs/83760/tcrt5000.pdf | tcrt5000-vishay.pdf |
| S41 | 9733 blower: Delta BFB1012EH 97.8 x 95.5 x 33, outlet 57.9 x 29.3, centre 50 from the outlet face, holes 2 x 4.5 at (39, 39.4) and (-32, -31.6), inlet 58.9; 12 V 2.45 A (max 2.94), 46 CFM, 71.48 mm H2O max (p. 2, 7) | Delta spec BFB1012EH-A | delta-bfb1012-datasheet.pdf |
| S42 | AOD4184A logic-level MOSFET (module carrier outline ASSUMED). Rev1.0 Sep 2023 p. 2: Qgs 3/5/6 nC, Qgd 3/6/9 nC, Qg(4.5V) 10/14/17 nC, VGS(th) 1.7/2.1/2.6 V, Rg 2/3.5/5 ohm; p. 3 Fig. 2: ID 1.5 A at VGS about 2.9 V (25 C). Used for the FAN_HZ loss estimate (firmware-spec section 6). Module gate network: listing photo R3 "101", R1 "104", R2 "202"; trace https://www.codrey.com/electronics/dual-mosfet-switch-module/ | https://www.aosmd.com/res/datasheets/AOD4184A.pdf (sha256 eaeea889973f959d03caaf07ac3000604e2122dd92f4ef3efd8b25c5f4ef8abd) | aod4184a-datasheet.pdf |
| S45 | BIGTREETECH TMC2209 STEP/DIR current: I_RMS = 325 mV / (R_SENSE + 20 mohm) x 1/sqrt(2) x VREF / 2.5 V; with R_SENSE 110 mohm, I_RMS [A] = VREF [V] / sqrt(2), so 1.0 A RMS = 1.41 V (measured between the potentiometer and GND) | https://neo.bttwiki.com/en/docs/accessories-docs/tmc-driver/tmc-2209/ (section "Configuring Current in STEP/DIR Mode"; links the TMC2209 V1.3 user manual) | bttwiki-tmc2209.md |
| S43 | CD74HC4067 16:1 analog mux (TI); breakout pinout per SparkFun BOB-09056 (outline of the common clone ASSUMED) | TI datasheet; https://www.sparkfun.com/products/9056 | cd74hc4067-ti.pdf, sparkfun-bob-09056.html |
| S44 | TMC2209 (Trinamic/ADI) datasheet rev 1.09: MS2/MS1 table "GND GND 8 microsteps, GND VCC_IO 32, VCC_IO GND 64, VCC_IO VCC_IO 16" (p. 14, section MS1/MS2); a step with DIR low increases the microstep counter; ENN: power stage off (outputs floating) when driven high (p. 9, pin table) | https://cdn-learn.adafruit.com/assets/assets/000/134/427/original/TMC2209_datasheet_rev1.09.pdf (copy of the Trinamic rev 1.09 PDF), saved by Hawkridge | TMC2209_datasheet_rev1.09.pdf |

TMC2209 datasheet: saved by the firmware card as S44 (table above); the MS1/MS2 table confirms MS1 = MS2 = GND = 8
microsteps (R17 closed for the table; the real steps/mm is still measured on the first build). Acrylic sheets: nominal 12 in or 300 mm, 3 mm or 1/8 in (design checks
both).
