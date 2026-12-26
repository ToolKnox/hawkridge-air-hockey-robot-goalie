# Design rules for Hawkridge originals (shared by the 2026-12-24 originals run)

Written by the O1 design card; later cards reuse it. This copy adds the O2 (line-maze-robot) and O4 (mecanum-wheel-robot) rules at the end. Sources: `docs/sources.md` (S10, S11).
Every value lives in the slug's `cad/params.py` so a builder can change it.

## Screw clearance holes (ISO 273, S10)

| Thread | Fine (close) | Medium (normal, default) | Coarse (loose) |
|---|---|---|---|
| M2 | 2.2 | **2.4** | 2.6 |
| M2.5 | 2.7 | **2.9** | 3.1 |
| M3 | 3.2 | **3.4** | 3.6 |
| M4 | 4.3 | **4.5** | 4.8 |

Use medium for printed parts (printed holes come out slightly small). Use coarse only where several parts stack.

## Heat-set inserts (S11)

| Insert | Pilot hole | Hole depth | Min wall around the hole |
|---|---|---|---|
| M3 x 5.7 (OD about 4.4-4.6 knurl) | **4.0 mm** | insert length + 1.3 (7.0) | 1.6 mm |

The maker (CNC Kitchen) recommends 4.0 mm for its M3 inserts. Some AliExpress "M3 x 5 x 4" inserts have a 4.0 mm
knurl OD and need a smaller hole: the BOM names an insert with a 4.4-4.6 mm OD so 4.0 mm stays right.
In assembly checks the insert stand-in (OD 4.4) overlaps its pilot hole by design: that overlap is a declared
"melt-in" fit, every other overlap is an error.

## Nuts

M2 hex nut (ISO 4032: 4.0 mm across flats, 1.6 mm thick): hex pocket 4.4 mm across flats, 2.0 mm deep, opening on
the bed face so it prints without supports.

## Fits (per side)

| Fit | Clearance | Use |
|---|---|---|
| Press / melt-in | negative, declared | heat-set inserts, wheels on D-shafts (bought) |
| Sliding fit | **0.2 mm** | boards in pockets and slots, motors in cradles |
| Loose locating fit | **0.3 mm** | nut pockets, covers |
| Moving clearance | **>= 1.0 mm** | wheels and anything that turns, checked by sampling the travel |

## Printing

- Walls and floors >= 1.6 mm (4 lines of 0.4 mm). Floors carrying screws >= 2.4 mm.
- No supports where avoidable: each part has one print orientation, named in `cad/export.py`, with every overhang
  <= 45 degrees or a short bridge. Horizontal holes <= 4 mm are allowed without supports.
- Parts fit a 220 x 220 mm bed.
- Bought parts for anything precise (wheels with tyres, bearings, shafts, belts).
- Estimates (no slicer on the build host): filament = (area x 1.2 mm skin + remaining volume x 30 % infill) x
  1.24 g/cm3 for PLA; time = that volume / 8 mm3/s. Settings: 0.4 mm nozzle, 0.2 mm layers, 3 perimeters, 30 %
  infill. A real slicer will differ; the guide says so.

## Checks (originals rule 4)

`cad/checks/geometry_check.py` in each slug: STL manifold (welded vertices, every edge used by exactly two
triangles, consistent orientation) and STL bbox == CAD bbox (0.01 mm); pairwise interference of all parts with the
declared fits; screw-hole axes <= 0.05 mm on both parts; moving parts sampled over their travel. `MUTATE=...` runs
prove the check fails on a broken design.

## Added by the O2 design card (line-maze-robot)

- **One-deck layout:** when everything can hang under one plate, print that plate top-down so pedestals, towers and
  ribs grow up from the bed (no supports). Separate small parts only where a builder may want to change a height
  (sensor mount) or must reach inside (caster cap).
- **Header strips through slots:** boards with pins already soldered downwards sit on the deck with the header
  spacer in a slot 0.3 mm wider per side than the 2.54 mm spacer; a keep-out box of at least 14 mm under the slot
  stays free for Dupont plugs (checked).
- **Bought-board holes near pins:** when a mounting hole is closer than about 4 mm to a pin hole, use a U-slot open
  away from the pin instead of a closed hole with a thin wall, and keep printed parts out of a 0.9 mm ring around
  the pin (checked as a keep-out).
- **Ball casters:** bought bearing-grade steel ball, cavity 0.3 mm larger per side, roof at exactly the ball
  diameter (the ball touches the roof when the robot stands), retaining lip with 0.3 mm vertical play (checked by
  dropping the ball by the play: it must then touch the lip without overlap).
- **Stability:** centre of mass (printed parts from the filament estimate, bought parts from typical masses) at least
  10 mm inside the wheel/caster support triangle (checked).
- **Minimum ground clearance:** 2.0 mm for every part that is not a wheel or caster ball (checked).

## Added by the O4 design card (mecanum-wheel-robot)

- **Motors bolted through their own holes:** TT motors fasten to a printed wall with two M3 x 25 button-head screws
  (ISO 7380, head 1.65 mm on the wheel side) and M3 nuts in hex pockets on the wall's far face. Pockets are 0.3 mm
  larger per side (AF 6.1), 2.6 mm deep, with a vertex towards the print's top so a horizontal pocket prints
  without supports; keep at least 3 mm of wall below the pocket's lower vertex.
- **Turning shafts through a wall:** a slot open at the print's top (the free wall edge) with at least 1.3 mm radial
  clearance, instead of a closed horizontal hole larger than 4 mm. Locating pegs of bought parts get the same kind
  of open groove (0.3 mm per side).
- **Wheels next to screw heads:** the clearance check uses the wheel's full envelope (diameter x width), not the
  roller model, and needs >= 1.0 mm to every head, nut and printed part; the roller model is also swept over one
  roller period (rollers repeat every 360/n degrees) in 5 degree steps.
- **Four-wheel stance:** a rigid four-wheel chassis carries its load statically indeterminate; with equal wheel
  springs each wheel must carry at least 18 % of the weight (checked); keep heavy parts near the middle.
- **Wheel hand:** mecanum wheels come in two hands; the CAD model places them so the top rollers form an X seen from
  above, and the check drives the firmware's mixing formula through the CAD rollers (pure forward, strafe, turn).
- **Ground clearance (rovers on floors):** >= 10 mm for every part that is not a wheel (checked).

## Added by the O5 design card (rc-tracked-dozer)

- **Bought tracks:** take a track set that comes with a maker drawing (sprocket diameter, rim width, ideal centre
  distance, overall loop). Put both sprockets exactly at the drawn centre distance and the same axle height, so the
  lower run lies on the ground; the track's inner edge keeps >= 1.0 mm from the hull wall and its outer edge from the
  arms (checked with the full band envelope; the band is shape-invariant while it turns).
- **Gearbox through a wall:** a micro gearmotor whose shaft is too short to reach a track outside a wall sticks its
  gearbox through a window in the wall (0.3 mm per side, bridged at the top) and rests on a cradle with a clamp
  screwed into inserts; the gearbox face then sets the sprocket position (1.0 mm shim gap).
- **Horizontal bosses on vertical walls:** teardrop section (45 degree point down) so they print without support.
- **Thrust faces:** parts that turn on a shoulder bolt or a spline keep >= 0.3 mm axial play on their thrust faces
  (declared in `assembly.THRUST`); every other moving pair keeps >= 1.0 mm.
- **Servo-driven arms:** lay the servo on its side so its output axis is the pivot axis; the horn sits in a 1.6 mm
  recess of the arm (0.3 mm per side), two self-tapping screws through the horn into 1.7 mm pilot holes, and an
  access hole for the spline screw. The other arm turns on a shoulder bolt into an insert, coaxial with the servo
  (checked). Sample the whole firmware angle range in 1 degree steps for collisions and clearances.
- **No tangent unions:** joined features overlap by >= 0.5 mm (a boss whose edge only touches a wall makes a
  non-manifold STL edge; found on this card and fixed).

## O6 additions (LED POV spinning display)

- **Turning groups are checked by their (r, y) shadow.** A rotor sweeps the solid of revolution of its radial
  profile, so the clearance of every static part is the 2D distance between (r, y) point clouds (surfaces sampled at
  <= 0.5 mm from the shortest triangle edge); a static point inside the filled shadow is a collision. A BRepExtrema
  cross-check at 5 degree steps against the nearest static parts (drum, magnet) confirms it.
- **Slip-ring speed rating sets the arm count.** Capsule slip rings are rated 250-300 rpm. POV needs about 18 Hz
  per pixel, so the rotor carries 4 arms (18 Hz at 270 rpm); the firmware caps the target at 285 rpm and trips at 300.
- **Balance ports.** Rotors get four M3 balance ports between the arms. The check searches every port for an empty
  port or one screw with 0-3 nuts and fits the least-residual set (limit 30 g mm); the guide gives that set first.
- **Stator pull-down safety.** The motor driver input that comes over the slip ring must default to "off" on an open
  circuit (DRV8833 internal pull-down), so a lost contact, an unpowered rotor or a controller reset stops the motor.
- **Closed guard.** Spinning parts sit inside a printed drum with an acrylic window; the drive bay is closed by a
  screwed rear cover. Nothing that spins can be touched with the device assembled.

## O7 air-hockey-robot-goalie additions

- Frame members longer than the bed are split into segments with joints staggered between walls (213.2) and rails
  (106.6 / 213.2); every hole set is symmetric about the member's middle so one STL serves mirrored positions.
- Hollow printed walls are printed deck-down; ribs and bosses overlap the skins by 0.5 mm (no tangent unions).
- Sheets are bought (12 x 12 in or 300 x 300 mm, 3 mm); seats leave 0.3 mm lip play for 1/8 in sheets.
- Sliding/press fits: LM8UU bores 14.9 (declared press fit 0.05 per side); rod bores 8.2; sensor strip channel
  strip + 0.35 per side.
- Overhangs: sensor-bridge ledges are 3 mm cantilevers printed without supports (top-down print).
