# Risks: what only a real build can show

Designed by Hawkridge. The printed parts and firmware are new and have not yet been printed or built.

| Id | Risk | Why it matters | What to check on the first build |
|---|---|---|---|
| R1 | Sensing through the clear sheet | Each TCRT5000 sees the puck through 3 mm acrylic (about 3.8 mm to the puck, ~0.85 of peak per S40 Fig. 9); the sheet surfaces reflect some IR back (baseline). | Web page sensor bars: baseline vs puck over a sensor; at least 3x margin. If too weak, change the 4.7 k resistors (2.2 k-10 k). |
| R2 | Room light | Sunlight and halogen light add IR through the clear sheet; LED room light adds little. Ambient subtraction (emitters pulsed) is in the spec. | Try the table in daylight; calibrate after moving it. |
| R3 | Motor speed and torque at 12 V | The check assumes 0.12 N m usable at speed (ASSUMED; 0.40 N m holding, S16). Peak 1.2 m/s needs 1800 rpm at 12 V. | Raise difficulty step by step; lost steps show as a wrong position after a few saves (re-home). |
| R4 | Reaction time | A 2 m/s shot crosses from row B to the mallet in about 65 ms; the robot cannot reach every bank shot. It is a game, not a wall. | Play: hard corner shots should sometimes score. |
| R5 | Puck float | Printed puck ~3 g needs ~24 Pa under 40 mm; a 9733 blower makes far more (S41) but clones vary and joints leak. | Puck glides with fan at 55 %; seal wall joints with foam tape if not. |
| R6 | Air holes by hand | 264 holes of 1.5 mm drilled with the jig; burrs catch the puck. | Deburr the top side lightly; check the puck glides over every area. |
| R7 | Seam at the centre line | Two sheets butt on row A; a height step catches the puck. | Feel the seam; both sheets rest on the same bridge walls; tape from below. |
| R8 | Sheet size | 12 in (304.8) and 300 mm sheets both fit (checked); 1/8 in sheets are 3.175 thick (lip play 0.125). | Sheet lies flat under the rails without rocking. |
| R9 | Printed press fits | LM8UU in 14.9 mm bores (0.05 per side) and sensor channels depend on the printer. | Bearings press in by hand, carriage slides with the belt off. |
| R10 | Belt clamp | Friction clamp between the two belt ends under one plate with 2 screws. | Belt does not slip at the highest difficulty. |
| R11 | Mallet gap | Robot mallet 1.2 mm above the playfield; rod sag or a warped sheet changes it. | Puck cannot pass under the mallet anywhere along the travel. |
| R12 | Endstop position | Lever operating point of the switch (ASSUMED 1.5 mm, S6 lists ranges) sets the home value. | Home, then move to x = 0: mallet centred on the goal within 2 mm; adjust `home_trip_xc` if not. |
| R13 | Wall stiffness | Printed hollow walls joined only through rails, sheets and floor; corners are not screwed to each other. | Table does not rack when pushed; add tape or glue at the corners if needed. |
| R14 | Player mallet seen by the sensors | Black PLA should stay below the threshold; some black filaments reflect IR. | Sensor bars with the mallet held over row A; print it in another black if it shows. |
| R15 | Blower current | BFB1012EH class draws up to 2.94 A at full speed (S41); duty is capped at 80 % so motor + fan stay within 5 A. | Measure supply current at full play. |
| R16 | Generic module outlines | CD74HC4067 breakout and AOD4184 module sizes are ASSUMED from common listings; protoboard corner holes ASSUMED 2.5 mm in. | Boards fit; drill the protoboard if its holes differ. |
| R17 | TMC2209 microstep table | Table confirmed by the firmware card (S44, datasheet p. 14: MS2 = MS1 = GND = 8 microsteps). Carriers that tie MS1/MS2 differently would change the scale. | 40 steps/mm: `home`, `move -50`, `move 50`, measure 100 mm. |
