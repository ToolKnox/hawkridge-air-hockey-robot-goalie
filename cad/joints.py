"""Every screw of the table, in one place (absolute frame). The parts cut their holes from params; the geometry check
compares each screw axis below with the cylindrical faces of every part it passes (independent code path).

A joint: name, p (head seat point), d (axis into the stack), size, L (shank length), holes {instance: diameter
expected on that instance}, anchor ('insert', face_pt, d) | ('nut', start_pt, d) | ('thread', instance), group
('static' or 'carriage' = moves with the carriage; carriage joints are given for x_c = 0).
"""
from params import *
import bought as B

SIZES = {"M2": (2.0, M2_HEAD_D, M2_HEAD_H), "M3": (3.0, M3_HEAD_D, M3_HEAD_H), "M4": (4.0, M4_HEAD_D, M4_HEAD_H)}


def J(name, p, d, size, L, holes, anchor, group="static"):
    return dict(name=name, p=tuple(float(v) for v in p), d=tuple(float(v) for v in d), size=size, L=L, holes=holes,
                anchor=anchor, group=group)


# ---------------- instance lookup ----------------
def side_rail_inst(side, y):
    t = "R" if side > 0 else "L"
    if y < -213.2:
        return f"rail_{t}_s0"
    if y < 0:
        return f"rail_{t}_l0"
    if y < 213.2:
        return f"rail_{t}_l1"
    return f"rail_{t}_s1"


def side_wall_inst(side, y):
    t = "R" if side > 0 else "L"
    k = 0 if y < -106.6 else (1 if y < 106.6 else 2)
    return f"wall_{t}{k}"


def end_inst(prefix, x, y):
    return f"{prefix}_{'H' if y > 0 else 'R'}{'R' if x > 0 else 'L'}"


def side_screw_ys():
    ys = []
    for k, y0 in enumerate((-WALL_OUT_Y, -WALL_OUT_Y + SIDE_SEG, -WALL_OUT_Y + 2 * SIDE_SEG)):
        ys += [round(y0 + s, 4) for s in INSERT_S]
    return ys


# ---------------- joints ----------------
def frame_joints():
    out = []
    # side rails -> side wall bosses (M3 x 16, head in a 4 mm counterbore in the rail top)
    for side in (-1, 1):
        for y in side_screw_ys():
            x = side * INSERT_U
            out.append(J(f"side rail M3x16 ({x:.0f},{y:.1f})", (x, y, RAIL_H - 4.0), (0, 0, -1), "M3", 16.0,
                         {side_rail_inst(side, y): M3_CLEAR, side_wall_inst(side, y): M3_INSERT_HOLE},
                         ("insert", (x, y, SEAT_Z), (0, 0, -1))))
    # end rails -> end wall bosses
    for sy in (-1, 1):
        for sx in (-1, 1):
            for xi in END_INSERT_X:
                x, y = sx * xi, sy * END_INSERT_V
                out.append(J(f"end rail M3x16 ({x:.0f},{y:.0f})", (x, y, RAIL_H - 4.0), (0, 0, -1), "M3", 16.0,
                             {end_inst("erail", x, y): M3_CLEAR, end_inst("endw", x, y): M3_INSERT_HOLE},
                             ("insert", (x, y, SEAT_Z), (0, 0, -1))))
    return out


def tower_joints():
    out = []
    for side, inst in ((-1, "tower_motor"), (1, "tower_idler")):
        rail = side_rail_inst(side, -300.0)
        for xa, y in TOWER_SCREWS:
            x = side * xa
            out.append(J(f"{inst} base M3x10 y{y:.0f}", (x, y, RAIL_H + TOWER_BASE_T), (0, 0, -1), "M3", 10.0,
                         {inst: M3_CLEAR, rail: M3_INSERT_HOLE}, ("insert", (x, y, RAIL_H), (0, 0, -1))))
        xs = side * (WALL_OUT_X - 3.7)
        out.append(J(f"{inst} top-rod set screw M3x10", (xs, ROD_Y, TOWER_TOP), (0, 0, -1), "M3", 10.0,
                     {inst: M3_INSERT_HOLE}, ("insert", (xs, ROD_Y, TOWER_TOP), (0, 0, -1))))
        out.append(J(f"{inst} bottom-rod set screw M3x10", (xs, TOWER_Y1, ROD_Z[0]), (0, -1, 0), "M3", 10.0,
                     {inst: M3_INSERT_HOLE}, ("insert", (xs, TOWER_Y1, ROD_Z[0]), (0, -1, 0))))
    pf = TOWER_Y0 + TOWER_PLATE_T
    for i in (-1, 1):
        for j in (-1, 1):
            x, z = -TOWER_XC + i * NEMA_HOLE / 2, BELT_Z + j * NEMA_HOLE / 2
            out.append(J(f"motor M3x8 {i}{j}", (x, pf, z), (0, -1, 0), "M3", 8.0,
                         {"tower_motor": M3_CLEAR, "nema": 2.5}, ("thread", "nema")))
    out.append(J("idler axle M3x30", (TOWER_XC, IDL_WEB_Y1, BELT_Z), (0, -1, 0), "M3", 30.0,
                 {"tower_idler": M3_CLEAR, "idler": IDL_BORE}, ("nut", (TOWER_XC, TOWER_Y0, BELT_Z), (0, -1, 0))))
    return out


def carriage_joints():
    out = []
    for sx in (-1, 1):
        x = sx * CLAMP_SCREW_DX
        out.append(J(f"belt clamp M3x10 x{x:+.1f}", (x, BELT_Y, CLAMP_Z0 + CLAMP_T), (0, 0, -1), "M3", 10.0,
                     {"belt_clamp": M3_CLEAR, "carriage": M3_INSERT_HOLE}, ("insert", (x, BELT_Y, LEDGE_Z1), (0, 0, -1)),
                     "carriage"))
        x = sx * MALLET_SCREW_DX
        out.append(J(f"mallet M3x10 x{x:+.0f}", (x, MALLET_Y, ARM_Z0 + ARM_T), (0, 0, -1), "M3", 10.0,
                     {"carriage": M3_CLEAR, "mallet_robot": M3_INSERT_HOLE},
                     ("insert", (x, MALLET_Y, ARM_Z0), (0, 0, -1)), "carriage"))
    return out


def switch_joints():
    out = []
    for u in B.SW_HOLES_U:
        x, y = SW_X0 + B.SW_HOLE_V, SW_Y0 + u
        out.append(J(f"endstop M2x10 u{u}", (x, y, RAIL_H + B.SW_T), (0, 0, -1), "M2", 10.0,
                     {"switch": B.SW_HOLE_D, "erail_RL": M2_PILOT}, ("thread", "erail_RL")))
    return out


def bridge_joints():
    out = []
    for r, yr in (("A", ROW_A_Y), ("B", ROW_B_Y)):
        R, L = f"bridge_{r}_R", f"bridge_{r}_L"
        x_out = END_GAP + BR_FLANGE_T
        for yb, sgn, head in ((BR_BOLT_Y[1], -1, R), (BR_BOLT_Y[0], 1, L)):
            p = (-sgn * x_out, yr + yb, BR_BOLT_ZC)
            nut_start = (sgn * (x_out - M3_NUT_H), yr + yb, BR_BOLT_ZC)
            out.append(J(f"bridge {r} M3x12 y{yb:+.0f}", p, (sgn, 0, 0), "M3", 12.0, {R: M3_CLEAR, L: M3_CLEAR},
                         ("nut", nut_start, (sgn, 0, 0))))
    return out


def pocket_joints():
    out = []
    for sy, tag in ((1, "H"), (-1, "R")):
        for sx in (-1, 1):
            x = sx * POCKET_SCREW_X
            p = (x, sy * (WALL_OUT_Y + POCKET_FLANGE_T), POCKET_SCREW_Z)
            out.append(J(f"pocket {tag} M3x10 x{x:+.0f}", p, (0, -sy, 0), "M3", 10.0,
                         {f"pocket_{tag}": M3_CLEAR, end_inst("endw", x, sy): M3_CLEAR},
                         ("nut", (x, sy * (WALL_OUT_Y - SKIN), POCKET_SCREW_Z), (0, -sy, 0))))
    return out


def duct_joints():
    out = []
    for y, z in DUCT_SCREWS:
        p = (-(WALL_OUT_X + DUCT_FLANGE_T), y, z)
        out.append(J(f"duct M3x10 ({y:+.0f},{z:.0f})", p, (1, 0, 0), "M3", 10.0, {"duct": M3_CLEAR, "wall_L1": M3_CLEAR},
                     ("nut", (-(WALL_OUT_X - SKIN), y, z), (1, 0, 0))))
    return out


def pod_joints():
    out = []
    for y in POD_SCREWS_Y:
        p = (POD[0] + POD_WALL, y, POD_SCREW_Z)
        out.append(J(f"pod M3x10 y{y:.0f}", p, (-1, 0, 0), "M3", 10.0, {"pod": M3_CLEAR, side_wall_inst(1, y): M3_CLEAR},
                     ("nut", (WALL_OUT_X - SKIN, y, POD_SCREW_Z), (-1, 0, 0))))
    zb = POD[4] + POD_FLOOR + PERF_STANDOFF
    for hx, hy in perf_holes():
        out.append(J(f"perfboard M3x6 ({hx:.1f},{hy:.1f})", (hx, hy, zb + PERFBOARD[2]), (0, 0, -1), "M3", 6.0,
                     {"perfboard": 3.0, "pod": M3_INSERT_HOLE}, ("insert", (hx, hy, zb), (0, 0, -1))))
    for x, y in pod_lid_xy():
        out.append(J(f"pod lid M3x8 ({x:.1f},{y:.1f})", (x, y, POD[5] + POD_LID_T), (0, 0, -1), "M3", 8.0,
                     {"pod_lid": M3_CLEAR, "pod": M3_INSERT_HOLE}, ("insert", (x, y, POD[5]), (0, 0, -1))))
    return out


def perf_holes():
    x0, y0 = PERF_ORIGIN
    i = PERF_HOLE_INSET
    return [(x0 + i, y0 + i), (x0 + PERFBOARD[0] - i, y0 + i), (x0 + i, y0 + PERFBOARD[1] - i),
            (x0 + PERFBOARD[0] - i, y0 + PERFBOARD[1] - i)]


def pod_lid_xy():
    c = POD_WALL + 3.0
    return [(POD[0] + c, POD[2] + c), (POD[1] - c, POD[2] + c), (POD[0] + c, POD[3] - c), (POD[1] - c, POD[3] - c)]


def all_joints():
    return (frame_joints() + tower_joints() + carriage_joints() + switch_joints() + bridge_joints() + pocket_joints()
            + duct_joints() + pod_joints())
