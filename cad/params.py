"""Every dimension of the air-hockey robot goalie (mm). Builders may change the values marked (B).

Frame: x across the table (right +), y along it (robot goal at -y, player goal at +y), z up; z = 0 is the top of the
playfield sheet (3.0 mm nominal). The desk is at z = DESK_Z. Bought-part dimensions cite docs/sources.md (S-ids);
"ASSUMED" = not on a maker drawing (listed in docs/risks.md).
"""

# ---------------- fits (docs/design-rules.md) ----------------
SLIDE = 0.2            # sliding fit per side (boards, plates in pockets, sheets in seats)
LOOSE = 0.3            # loose locating fit per side (nuts, covers, sheet edges)
MOVE_CLR = 1.0         # minimum clearance of anything that moves, checked by sampling its travel
M2_CLEAR = 2.4         # ISO 273 medium (S10)
M2_PILOT = 1.6         # self-tapping M2 into PLA (switch screws)
M3_CLEAR = 3.4
M3_INSERT_HOLE = 4.0   # CNC Kitchen M3 insert pilot (S11)
M3_INSERT_L = 5.7
M3_INSERT_DEPTH = 7.0  # pilot depth = insert length + 1.3
M3_INSERT_OD = 4.4     # stand-in knurl OD (melts into the 4.0 hole: declared fit)
M3_HEAD_D, M3_HEAD_H = 5.5, 3.0
M3_CBORE = 6.2         # counterbore for an M3 socket head
M3_NUT_AF, M3_NUT_H = 5.5, 2.4      # ISO 4032 (S25)
M3_NUT_POCKET = 6.1                  # hex pocket across flats (nut + 2 x LOOSE)
M4_CLEAR = 4.5
M4_HEAD_D, M4_HEAD_H = 7.0, 4.0
M4_NUT_AF, M4_NUT_H = 7.0, 3.2
M2_HEAD_D, M2_HEAD_H = 3.8, 2.0

# ---------------- sheets (B: 12 x 12 in or 300 x 300 mm, 3 mm; four needed) ----------------
SHEET = 304.8          # design size (12 in); SHEET_MIN must also fit (checked)
SHEET_MIN = 300.0
SHEET_T = 3.0          # nominal; 1/8 in sheets are 3.175: the rail lip leaves room up to SHEET_T_MAX
SHEET_T_MAX = 3.3
SEAT_Z = -SHEET_T      # top of every seat (wall deck, bridges, posts) = underside of the playfield
DESK_Z = -51.0
FLOOR_TOP = DESK_Z + SHEET_T        # top of the floor sheets (-48)
HX = SHEET / 2         # sheet half width (x) = 152.4
HY = SHEET             # playfield runs y -HY..+HY (two sheets butted at y = 0)

# ---------------- walls (hollow U profile, printed deck-down) ----------------
W_IN = 12.0            # walls reach this far under the sheet edge (seat width)
W_OUT = 15.0           # and this far outside it
WALL_IN_X = HX - W_IN              # 140.4 inner face of the side walls
WALL_OUT_X = HX + W_OUT            # 167.4 outer face
WALL_IN_Y = HY - W_IN              # 292.8 inner face of the end walls
WALL_OUT_Y = HY + W_OUT            # 319.8
SKIN = 2.4             # inner and outer skins, ribs
DECK_T = 3.0
DECK_Z0 = SEAT_Z - DECK_T          # -6
RIB_STEP_U = HX + 0.6              # ribs reach the desk outside the floor sheet edge (locates the floor sheets)
BOSS_D = 8.0
BOSS_DEPTH = 9.0                   # boss below the deck bottom
SIDE_SEG = 2 * WALL_OUT_Y / 3      # 213.2: three identical wall segments per long side
END_SEG = WALL_IN_X                # 140.4: two halves per end (x 0..140.4)
END_GAP = 0.15                     # half gap at x = 0 and at the side-wall faces
INSERT_S = (20.0, 86.6, 126.6, 193.2)   # wall-boss positions along a side segment (symmetric about 106.6)
INSERT_U = 160.0       # boss line (outside the sheet edge, under the rail)
END_INSERT_X = (71.0, 127.4)            # end-wall boss x (per half), = end-rail screws
END_INSERT_V = 310.0                    # boss line on the end walls (|y|)

# ---------------- rails ----------------
RAIL_H = 12.0          # rail top above the playfield
RAIL_IN_X = HX - 10.0              # 142.4 inner (bounce) face of the side rails
RAIL_IN_Y = HY - 10.0              # 294.8 inner face of the end rails
RAIL_LIP_Z = SEAT_Z + SHEET_T_MAX  # 0.3: underside of the lip over the sheet
RAIL_STEP = HX + 0.5               # rail underside steps down to the deck outside the sheet edge
RAIL_LONG = SIDE_SEG               # 213.2 (x4)
RAIL_SHORT = SIDE_SEG / 2          # 106.6 (x4)
RAIL_JOINTS_Y = (0.0, 213.2)       # side-rail joints (wall joints at +-106.6: staggered)
GOAL_W = 112.0         # (B) goal mouth width
GOAL_X = GOAL_W / 2    # 56
END_RAIL_X1 = RAIL_IN_X - LOOSE    # end rails stop 0.3 short of the side-rail face
RAIL_HOLLOW_WALL = 3.0

# ---------------- playfield, air ----------------
FIELD_X = RAIL_IN_X                # puck/mallet x limit (bounce faces)
FIELD_Y = RAIL_IN_Y
HOLE_D = 1.5           # (B) air holes
HOLE_PITCH = 25.0
HOLE_X = [-125.0 + 25.0 * i for i in range(11)]
HOLE_Y = [12.5 + 25.0 * k for k in range(12)] + [-(12.5 + 25.0 * k) for k in range(12)]

# ---------------- puck and mallets (printed) ----------------
PUCK_D, PUCK_H = 40.0, 4.5         # (B)
PUCK_SKIN = 0.8                    # base and top skin
PUCK_RING = 1.6
MALLET_D, MALLET_H = 50.0, 16.0    # robot mallet
MALLET_GAP = 1.2                   # (B) robot mallet underside above the playfield
PLAYER_D, PLAYER_H = 60.0, 14.0    # player mallet disc; handle on top
PLAYER_KNOB_D, PLAYER_KNOB_H = 28.0, 26.0

# ---------------- sensor rows (TCRT5000, S40) ----------------
TC_L, TC_W, TC_H = 10.2, 5.8, 7.0  # body (S40 p. 4); 7.0 from the reference plane
TC_CLIP = 1.5                      # clips below the reference plane: the body rests 1.5 above the board
TC_LEAD_X, TC_LEAD_Y = 4.65, 2.54  # lead spacing (S40 footprint)
TC_GAP = 0.5                       # sensor top below the sheet underside
TC_PITCH = 20.32                   # 8 perfboard holes
TC_X = [12.7 + TC_PITCH * k for k in range(6)]    # per half (12.7 .. 114.3), mirrored for x < 0
ROW_A_Y = 0.0          # also carries the sheet seam
ROW_B_Y = -125.0
ROWS = (ROW_A_Y, ROW_B_Y)
PERF_T = 1.6
STRIP_W = 15.24        # perfboard strip 6 holes wide
STRIP_L = 119.38       # 47 holes
STRIP_X0 = 6.35        # strip from x = 6.35 to 125.73 (per half); sensor centres sit between holes 1 and 3
BR_WALL = 2.4
BR_IN_W = STRIP_W + 2 * 0.35       # strip channel (open at the top; the sheet closes it)
BR_W = BR_IN_W + 2 * BR_WALL       # 20.74 bridge width (y)
BR_LEDGE = 3.0                     # ledges under the strip edges (lead/wire slot between them)
BR_FLOOR_T = 2.0
STRIP_TOP = SEAT_Z - TC_GAP - TC_H - TC_CLIP       # -12.0
STRIP_BOT = STRIP_TOP - PERF_T                     # -13.6
BR_STOP = 2.0                      # strip end stops (x)
BR_LEG_T = 6.0         # end leg (x) at the wall
BR_FLANGE_T = 4.0      # centre flange (x), bolted to the other half
BR_BOLT_Y = (-6.0, 6.0)
BR_BOLT_ZC = -29.0

# ---------------- gantry ----------------
ROD_D, ROD_L = 8.0, 350.0          # 2 x 8 mm hardened rods 350 mm
ROD_Y = -300.0
ROD_Z = (40.0, 80.0)               # bottom, top rod axes
LM_D, LM_L = 15.0, 24.0            # LM8UU (S13)
LM_BORE = 14.9                     # declared press fit 0.05 per side
BELT_Z = 60.0                      # pulley / idler axis height
PUL_PD, PUL_OD, PUL_FL, PUL_FLW, PUL_L, PUL_HUB_D = 12.73, 12.22, 17.4, 10.3, 15.875, 9.25   # GT2 20T 5 mm (S14)
IDL_PD, IDL_OD, IDL_FL, IDL_W, IDL_BORE = 12.73, 12.22, 18.0, 8.5, 3.0     # GT2 20T idler 3 mm (S15)
BELT_W, BELT_T = 6.0, 1.38
BELT_TOP_Z = BELT_Z + PUL_PD / 2   # 66.37 pitch line of the top run
BELT_BOT_Z = BELT_Z - PUL_PD / 2
BELT_Y = -318.0                    # belt plane (behind the carriage back face)
TOWER_X0, TOWER_X1 = RAIL_IN_X, WALL_OUT_X   # tower footprint on the side rail (|x|)
TOWER_XC = (TOWER_X0 + TOWER_X1) / 2          # 154.9 = pulley / idler x
TOWER_Y1 = -286.0                  # tower front face (bottom-rod set screw seats here)
TOWER_TOP = 94.0                   # top-rod set screw seats here
TOWER_WALL = 2.4                   # walls beside the pulley / idler
TOWER_BLOCK_X = 7.4                # solid outer block holding the rods (y TOWER_BLOCK_Y0..TOWER_Y1)
TOWER_BLOCK_Y0 = -306.0
TOWER_BASE_T = 5.0
TOWER_PLATE_T = 5.0                # back plate (motor face)
TOWER_PLATE_X = (133.0, 177.0)     # back plate |x| range (motor 42.3 square centred on TOWER_XC)
TOWER_FRONT_T = 3.0
BELT_WIN = (-323.0, -313.0, 49.0, 72.0)      # window in the inner wall: y0 y1 z0 z1
TOWER_SCREWS = ((148.0, -314.0), (148.0, -292.0))   # (|x|, y) tower base -> rail inserts
RAIL_TOWER_INSERT_S = (5.8, 27.8, 78.8, 100.8)      # short-rail insert positions from its inner end (|x| = 148)
# NEMA 17 40 mm (S16 17HS4401S drawing): 42.0 max, holes 31.0, M3 4.5 min, boss 22 x 2, shaft 5 x 23
NEMA = 42.3
NEMA_L = 40.0
NEMA_HOLE = 31.0
NEMA_BOSS_D, NEMA_BOSS_H = 22.0, 2.0
NEMA_SHAFT_D, NEMA_SHAFT_L = 5.0, 23.0
NEMA_BOSS_HOLE = 22.6
PUL_HUB_GAP = 0.5                  # pulley hub end beyond the boss
MOTOR_FACE_Y = BELT_Y - (NEMA_BOSS_H + PUL_HUB_GAP + (PUL_L - PUL_FLW) + PUL_FLW / 2)   # pulley teeth on BELT_Y
TOWER_Y0 = MOTOR_FACE_Y            # tower back face = motor face (-331.225)
# carriage (relative to its centre x_c)
CAR_X = 32.0           # half width
CAR_Y0, CAR_Y1 = -313.0, -288.0
CAR_Z0, CAR_Z1 = 30.0, 90.0
LM_TOP_X = (-13.0, 13.0)           # two LM8UU on the top rod
LM_BOT_X = (0.0,)                  # one on the bottom rod
ROD_CLR_D = 10.0                   # rod passage through the carriage outside the bearings
LEDGE_Y0 = -323.0                  # belt ledge behind the carriage, full width
LEDGE_Z0 = 58.0                    # belt top run lies on the ledge (teeth down), clamp plate on its back
BELT_R0 = PUL_OD / 2               # belt band from the pulley OD ...
BELT_R1 = PUL_OD / 2 + BELT_T      # ... to OD + belt thickness (teeth inward)
LEDGE_Z1 = BELT_Z + BELT_R0        # 66.11
CLAMP_Z0 = BELT_Z + BELT_R1        # 67.49
CLAMP_T = 4.0
CLAMP_X = 20.0                     # clamp plate half width
CLAMP_Y = (-322.0, -314.0)
CLAMP_SCREW_X = 12.0
MALLET_Y = -(RAIL_IN_Y - 15.0 - MALLET_D / 2)   # -254.8 mallet centre line
ARM_Z0 = MALLET_GAP + MALLET_H      # 17.2 arm underside = mallet top
ARM_T = 6.0
ARM_Y0, ARM_Y1 = -292.0, -240.0
ARM_WEB_Y1 = -284.0
MALLET_SCREW_DX = 12.0
FLAG_X0, FLAG_X1 = -CAR_X, -CAR_X + 5.0         # home flag under the carriage (left)
FLAG_Y0, FLAG_Y1 = -312.0, -300.0
FLAG_Z0 = 14.0
XC_TRAVEL = (-95.0, 95.0)          # soft limits (firmware) of the carriage centre
XC_HOME_TRIP = None                # computed in the check from the switch lever (about -98)

# endstop: Omron SS-5GL (S6) on the left end rail top, lever towards +x
SW_X0 = -(RAIL_IN_X - 0.5)         # body from x = -141.9 towards +x (SW_H 10.2)
SW_Y0 = -315.0                     # body from y = -315 along +y (SW_L 19.8)

# ---------------- goal pockets ----------------
POCKET_X = 59.0        # outer half width
POCKET_WALL = 2.4
POCKET_Y0 = WALL_IN_Y + 3.2        # front wall under the deck (296.0)
POCKET_Y1 = 380.0
POCKET_FLANGE_X = (62.0, 90.0)
POCKET_FLANGE_T = 3.0
POCKET_SCREW_X = 80.0
POCKET_SCREW_Z = -26.0
BEAM_Y = 345.0
BEAM_Z = -28.0
END_CUT_X = POCKET_X + 0.5         # end-wall skins and ribs removed for |x| < 59.5
DECK_CUT_Y = HY + 0.5              # deck removed beyond the sheet edge for |x| < GOAL_X

# ---------------- blower (Delta BFB1012EH drawing, S41) ----------------
BL_W, BL_H, BL_T = 97.8, 95.5, 33.0          # u (from the outlet face), v, thickness
BL_CU = 50.0                                  # impeller centre from the outlet face
BL_TOP_V, BL_BOT_V = 52.0, -43.5              # body top / bottom edge from the centre (v)
BL_OUT_V = (-5.9, 52.0)                       # outlet opening (v), 57.9
BL_OUT_WALL = 1.85                            # outlet wall each side (thickness)
BL_INLET_D = 58.9
BL_HOLES = ((39.0, 39.4), (-32.0, -31.6))     # (u, v) from the centre, 4.5 holes
BL_HOLE_D = 4.5
PORT_Y = (-27.0, 27.0)                        # wall port (inner), y
PORT_Z = (-45.0, -17.0)
PORT_WALL = 2.0
DUCT_L = 14.0                                 # duct from the wall face to the blower outlet face
DUCT_FLANGE_T = 3.0
DUCT_SOCKET = 8.0                             # blower outlet end sits 8 mm deep in the duct socket
DUCT_FLANGE = (-46.0, 46.0, -50.0, -9.0)      # y0, y1, z0, z1 of the flange on the wall
DUCT_SCREWS = ((-38.0, -42.0), (38.0, -42.0), (-38.0, -13.0), (38.0, -13.0))   # (y, z) on the wall
BL_PLATE_T = 4.0
BL_Z0 = DESK_Z + BL_PLATE_T                   # blower underside (-47)
BL_OUT_X = -(WALL_OUT_X + DUCT_L)             # blower outlet face x
BL_YC = -(BL_OUT_V[0] + BL_OUT_V[1]) / 2      # blower centre y so the outlet is centred on y = 0

# ---------------- electronics pod (right side, robot end) ----------------
POD_X0 = WALL_OUT_X + 0.5
POD = (POD_X0, POD_X0 + 106.0, -312.0, -140.0, DESK_Z, DESK_Z + 46.0)   # x0 x1 y0 y1 z0 z1 outside
POD_WALL = 2.4
POD_FLOOR = 3.0
POD_LID_T = 3.0
PERFBOARD = (90.0, 150.0, 1.6)                # 9 x 15 cm protoboard
PERF_ORIGIN = (178.5, -301.0)
PERF_HOLE_INSET = 2.5                         # ASSUMED corner hole inset (typical 9 x 15 cm board)
PERF_STANDOFF = 6.0
DCJACK_HOLE = 12.0     # panel DC jack (DC-022 type needs 11.5-12)
DCJACK_YZ = (-290.0, -28.0)
ROCKER_CUT = (9.2, 14.0)                      # KCD11 (S8)
ROCKER_YZ = (-240.0, -28.0)
BUTTON_HOLE_D = 7.2                           # PBS-110 7 mm push button (S9)
BUTTON_XY = (255.0, -160.0)
CABLE_SLOT = (-170.0, -150.0, -36.0, -24.0)   # y0 y1 z0 z1 in the pod wall facing the table (sensor ribbon)
CABLE_SLOT_END = (190.0, 230.0, -36.0, -24.0)  # x0 x1 z0 z1 in the pod end wall (motor, switch, blower, beams)
WALL_CABLE_S = 160.0                           # cable hole (wall-side-cable variant), local s
WALL_CABLE_Z = -30.0
WALL_CABLE_D = 10.0
POD_SCREWS_Y = (-280.0, -178.0)
POD_SCREW_Z = -26.0
IDL_WEB_Y0, IDL_WEB_Y1 = -308.5, -305.5       # web in the idler tower carrying the axle
IDL_BOSS_D = 5.5
CLAMP_SCREW_DX = 3.5                          # belt clamp screws between the two belt ends

# ---------------- ESP32-S3-DevKitC-1 v1.1 (S17) ----------------
ESP_L, ESP_W, ESP_PCB_T = 62.74, 25.4, 1.6
# ---------------- Pololu-format driver carrier (S7): 15.24 x 20.32 ----------------
DRV_W, DRV_L = 15.24, 20.32
# ---------------- CD74HC4067 breakout (S43; ASSUMED outline of the common clone 40 x 18) ----------------
MUX_L, MUX_W, MUX_T = 40.6, 17.8, 1.6
# ---------------- MOSFET module (ASSUMED 34 x 17 x 10 common AOD4184 board) ----------------
MOS_L, MOS_W, MOS_H = 34.0, 17.0, 10.0
# ---------------- MP1584 buck (S18) ----------------
BUCK_L, BUCK_W, BUCK_H = 22.0, 17.0, 4.0

# ---------------- sheet posts, drill jig ----------------
POST_D = 16.0
POST_FOOT_D = 30.0
POSTS = ((-62.5, 125.0), (62.5, 125.0), (-62.5, 225.0), (62.5, 225.0), (-62.5, -225.0), (62.5, -225.0))
JIG_N = 7              # 7 x 7 guide holes = 150 x 150 mm
JIG_T = 5.0
JIG_GUIDE_D = 1.7      # guide for a 1.5 mm drill
JIG_PIN_D = 1.4        # locating pins drop into two drilled holes

# ---------------- motion limits (firmware spec) ----------------
STEPS_PER_MM = 200 * 8 / (20 * 2.0)   # 1.8 deg, 1/8 microstep (MS1 = MS2 = GND), 20T GT2
V_MAX = 1200.0         # mm/s carriage
A_MAX = 25000.0        # mm/s2

# ---------------- printing / estimates (docs/design-rules.md) ----------------
PLA_DENSITY = 1.24
PERIMETER_T = 1.2
INFILL = 0.30
FLOW_MM3_S = 8.0
