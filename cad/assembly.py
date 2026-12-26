"""Assembly: printed parts + bought stand-ins + every fastener, in the assembly frame, for one carriage position.

parts(xc, static=True) -> list of dicts: name, kind (printed|bought|fastener|belt), group (static|carriage), shape,
colour, ptype. screws(xc) -> joints with absolute positions. declared(a, b, ...) -> reason or None.
"""
import cadquery as cq
from params import *
import bought as B
import joints as JT
from geom import box, zcyl
import wall_side, wall_end, rail_side, rail_end, bridge, sheet_post, tower, carriage
import belt_clamp, mallet_robot, mallet_player, puck, goal_pocket, blower_duct, pod

PLA_RED = (0.85, 0.12, 0.15)
PLA_WHITE = (0.93, 0.93, 0.91)
PLA_GREY = (0.30, 0.31, 0.34)
PLA_BLUE = (0.12, 0.35, 0.80)
PLA_BLACK = (0.10, 0.10, 0.11)
PLA_YELLOW = (0.98, 0.78, 0.15)
STEEL = (0.62, 0.62, 0.65)
ALU = (0.72, 0.74, 0.77)
GOLD = (0.80, 0.65, 0.25)
BLACK = (0.12, 0.12, 0.13)
ACRYL = (0.80, 0.90, 0.97)
PCB = (0.10, 0.45, 0.25)

DEFAULT_XC = 30.0


def T(shape, ops):
    for op in ops:
        if op[0] == "rz":
            shape = shape.rotate((0, 0, 0), (0, 0, 1), op[1])
        elif op[0] == "mx":
            shape = shape.mirror("YZ")
        elif op[0] == "my":
            shape = shape.mirror("XZ")
        elif op[0] == "t":
            shape = shape.translate(op[1])
    return shape


_CACHE = {}


def _c(key, fn):
    if key not in _CACHE:
        _CACHE[key] = fn()
    return _CACHE[key]


def static_instances():
    """(name, ptype, shape, colour) of every static printed part."""
    out = []
    ws = {v: _c("ws_" + v, lambda v=v: wall_side.make(v)) for v in ("plain", "port", "cable")}
    S = SIDE_SEG
    out += [("wall_R0", "wall-side-cable", T(ws["cable"], [("t", (0, -S, 0))])),
            ("wall_R1", "wall-side", ws["plain"]),
            ("wall_R2", "wall-side", T(ws["plain"], [("t", (0, S, 0))])),
            ("wall_L0", "wall-side", T(ws["plain"], [("rz", 180), ("t", (0, -S, 0))])),
            ("wall_L1", "wall-side-port", T(ws["port"], [("rz", 180)])),
            ("wall_L2", "wall-side", T(ws["plain"], [("rz", 180), ("t", (0, S, 0))]))]
    a, b = _c("wea", lambda: wall_end.make("a")), _c("web", lambda: wall_end.make("b"))
    out += [("endw_HR", "wall-end-a", a), ("endw_HL", "wall-end-b", b),
            ("endw_RL", "wall-end-a", T(a, [("rz", 180)])), ("endw_RR", "wall-end-b", T(b, [("rz", 180)]))]
    rl, rs = _c("rl", lambda: rail_side.make("long")), _c("rs", lambda: rail_side.make("short"))
    for t, ops in (("R", []), ("L", [("mx",)])):
        out += [(f"rail_{t}_l1", "rail-side-long", T(rl, ops)), (f"rail_{t}_l0", "rail-side-long", T(rl, [("my",)] + ops)),
                (f"rail_{t}_s1", "rail-side-short", T(rs, ops)), (f"rail_{t}_s0", "rail-side-short", T(rs, [("my",)] + ops))]
    re_ = _c("re", rail_end.make)
    out += [("erail_HR", "rail-end", re_), ("erail_HL", "rail-end", T(re_, [("mx",)])),
            ("erail_RR", "rail-end", T(re_, [("my",)])), ("erail_RL", "rail-end", T(re_, [("rz", 180)]))]
    br = _c("br", bridge.make)
    for r, y in (("A", ROW_A_Y), ("B", ROW_B_Y)):
        out += [(f"bridge_{r}_R", "sensor-bridge", T(br, [("t", (0, y, 0))])),
                (f"bridge_{r}_L", "sensor-bridge", T(br, [("rz", 180), ("t", (0, y, 0))]))]
    sp = _c("sp", sheet_post.make)
    for k, (x, y) in enumerate(POSTS):
        out.append((f"post_{k}", "sheet-post", T(sp, [("t", (x, y, 0))])))
    out += [("tower_motor", "tower-motor", _c("tm", lambda: tower.make("motor"))),
            ("tower_idler", "tower-idler", _c("ti", lambda: tower.make("idler")))]
    gp = _c("gp", goal_pocket.make)
    out += [("pocket_H", "goal-pocket", gp), ("pocket_R", "goal-pocket", T(gp, [("rz", 180)]))]
    out += [("duct", "blower-duct", _c("du", blower_duct.make)), ("pod", "pod", _c("pod", pod.make)),
            ("pod_lid", "pod-lid", _c("lid", pod.make_lid)),
            ("mallet_player", "mallet-player", _c("mp", mallet_player.make)), ("puck", "puck", _c("pk", puck.make))]
    colours = {"wall": PLA_GREY, "endw": PLA_GREY, "rail": PLA_BLUE, "erail": PLA_BLUE, "bridge": PLA_GREY,
               "post": PLA_GREY, "tower": PLA_RED, "pocket": PLA_BLUE, "duct": PLA_GREY, "pod": PLA_GREY,
               "mallet": PLA_BLACK, "puck": PLA_WHITE}
    return [(n, t, s, colours.get(n.split("_")[0], PLA_GREY)) for n, t, s in out]


def parts(xc=DEFAULT_XC, static=True):
    P = []

    def add(n, k, s, c, g="static", t=None):
        P.append(dict(name=n, kind=k, shape=s, colour=c, group=g, ptype=t or n))

    if static:
        for n, t, s, c in static_instances():
            add(n, "printed", s, c, t=t)
        for k, (y0, y1) in enumerate(((0.0, HY), (-HY, 0.0))):
            add(f"sheet_top{k}", "bought", B.sheet(-HX, HX, y0, y1, SEAT_Z), ACRYL, t="sheet")
            add(f"sheet_floor{k}", "bought", B.sheet(-HX, HX, y0, y1, DESK_Z), (0.55, 0.57, 0.60), t="sheet")
        for z in ROD_Z:
            add(f"rod_{int(z)}", "bought", B.rod((-ROD_L / 2, ROD_Y, z), (1, 0, 0), ROD_L), STEEL, t="rod")
        body, shaft = B.nema((-TOWER_XC, MOTOR_FACE_Y, BELT_Z), (0, 1, 0), ((1, 0, 0), (0, 0, 1)))
        add("nema", "bought", body, BLACK, t="nema")
        add("shaft", "bought", shaft, STEEL, t="shaft")
        hub = MOTOR_FACE_Y + NEMA_BOSS_H + PUL_HUB_GAP
        add("pulley", "bought", B.pulley((-TOWER_XC, hub, BELT_Z), (0, 1, 0)), ALU, t="pulley")
        add("idler", "bought", B.idler((TOWER_XC, BELT_Y - IDL_W / 2, BELT_Z), (0, 1, 0)), ALU, t="idler")
        o = (SW_X0, SW_Y0, RAIL_H)
        add("switch", "bought", B.microswitch(o, (0, 1, 0), (1, 0, 0), (0, 0, 1)), BLACK, t="switch")
        add("switch_lever", "bought", B.microswitch_lever(o, (0, 1, 0), (1, 0, 0), (0, 0, 1)), STEEL, t="lever")
        for r, yr in (("A", ROW_A_Y), ("B", ROW_B_Y)):
            for sx in (-1, 1):
                x0, x1 = sorted((sx * STRIP_X0, sx * (STRIP_X0 + STRIP_L)))
                add(f"strip_{r}{sx:+d}", "bought", B.perf_strip(x0, x1, yr, STRIP_TOP), PCB, t="strip")
                for k, x in enumerate(TC_X):
                    b, l = B.tcrt5000(sx * x, yr, SEAT_Z - TC_GAP)
                    add(f"tcrt_{r}{sx:+d}_{k}", "bought", b, BLACK, t="tcrt")
                    add(f"tcrt_leads_{r}{sx:+d}_{k}", "bought", l, STEEL, t="leads")
            add(f"mux_{r}", "bought", box(8.0, 8.0 + MUX_L, yr - 32.0, yr - 32.0 + MUX_W, FLOOR_TOP, FLOOR_TOP + MUX_T),
                (0.6, 0.1, 0.5), t="mux")
        for tag, sy in (("H", 1), ("R", -1)):
            for sx in (-1, 1):
                add(f"beam_{tag}{sx:+d}", "bought", B.ir_beam_half((sx * POCKET_X, sy * BEAM_Y, BEAM_Z), sx), BLACK,
                    t="beam")
        add("blower", "bought", B.blower(), (0.15, 0.15, 0.16), t="blower")
        zp = POD[4] + POD_FLOOR + PERF_STANDOFF
        add("perfboard", "bought", B.board(PERF_ORIGIN[0], PERF_ORIGIN[1], zp, PERFBOARD[0], PERFBOARD[1], PERFBOARD[2],
                                           [(hx - PERF_ORIGIN[0], hy - PERF_ORIGIN[1]) for hx, hy in JT.perf_holes()]),
            PCB, t="perfboard")
        zt = zp + PERFBOARD[2]
        add("esp32", "bought", B.esp32_devkit(185.0, -180.0, zt + 8.5), (0.15, 0.15, 0.18), t="esp32")
        add("driver", "bought", box(190.0, 190.0 + DRV_W, -230.0, -230.0 + DRV_L, zt + 8.5, zt + 8.5 + 10.6),
            (0.2, 0.3, 0.7), t="driver")
        add("buck", "bought", box(230.0, 230.0 + BUCK_L, -230.0, -230.0 + BUCK_W, zt, zt + BUCK_H), (0.1, 0.3, 0.6),
            t="buck")
        for k, x in enumerate((185.0, 225.0)):
            add(f"mosfet_{k}", "bought", box(x, x + MOS_L, -275.0, -275.0 + MOS_W, zt, zt + MOS_H), (0.1, 0.35, 0.6),
                t="mosfet")
        add("cap100u", "bought", zcyl(212.0, -220.0, zt, zt + 12.0, 8.0), (0.1, 0.1, 0.4), t="cap")
        add("dcjack", "bought", B.dc_jack(POD[1], DCJACK_YZ[0], DCJACK_YZ[1], 1), BLACK, t="dcjack")
        add("rocker", "bought", B.rocker(POD[1], ROCKER_YZ[0], ROCKER_YZ[1], 1), (0.85, 0.1, 0.1), t="rocker")
        add("button", "bought", B.push_button(BUTTON_XY[0], BUTTON_XY[1], POD[5] + POD_LID_T), (0.9, 0.1, 0.1),
            t="button")
    # ---- carriage group ----
    tc = [("t", (xc, 0, 0))]
    add("carriage", "printed", T(_c("car", carriage.make), tc), PLA_RED, "carriage", "carriage")
    add("belt_clamp", "printed", T(_c("bc", belt_clamp.make), tc), PLA_GREY, "carriage", "belt-clamp")
    add("mallet_robot", "printed", T(_c("mr", mallet_robot.make), tc), PLA_RED, "carriage", "mallet-robot")
    for k, dx in enumerate(LM_TOP_X):
        add(f"lm_top{k}", "bought", B.lm8uu((xc + dx, ROD_Y, ROD_Z[1]), (1, 0, 0)), STEEL, "carriage", "lm8uu")
    for k, dx in enumerate(LM_BOT_X):
        add(f"lm_bot{k}", "bought", B.lm8uu((xc + dx, ROD_Y, ROD_Z[0]), (1, 0, 0)), STEEL, "carriage", "lm8uu")
    for n, s in belts(xc):
        add(n, "belt", s, BLACK, "carriage", "belt")
    # ---- fasteners ----
    for sc in screws(xc):
        g = sc["group"]
        if not static and g == "static":
            continue
        dia, hd, hh = JT.SIZES[sc["size"]]
        add(f"screw_{sc['idx']}", "fastener", B.screw(sc["p"], sc["d"], sc["L"], dia, hd, hh), STEEL, g, "screw")
        a = sc["anchor"]
        if a[0] == "insert":
            add(f"insert_{sc['idx']}", "fastener", B.insert(a[1], a[2]), GOLD, g, "insert")
        elif a[0] == "nut":
            add(f"nut_{sc['idx']}", "fastener", B.nut(a[1], a[2], M3_NUT_AF, M3_NUT_H, 2.5), STEEL, g, "nut")
    return P


def screws(xc=DEFAULT_XC):
    out = []
    for k, j in enumerate(JT.all_joints()):
        j = dict(j)
        if j["group"] == "carriage":
            j["p"] = (j["p"][0] + xc, j["p"][1], j["p"][2])
            a = j["anchor"]
            if a[0] in ("insert", "nut"):
                j["anchor"] = (a[0], (a[1][0] + xc, a[1][1], a[1][2]), a[2])
        j["idx"] = k
        out.append(j)
    return out


def belts(xc):
    """GT2 belt keep-out bands (pitch-line region from the pulley OD to OD + thickness): top run in two pieces that
    end at the clamp (belt ends at |x - xc| = 6.5), bottom run free."""
    y0, y1 = BELT_Y - BELT_W / 2, BELT_Y + BELT_W / 2
    t0, t1 = BELT_Z + BELT_R0, BELT_Z + BELT_R1
    b0, b1 = BELT_Z - BELT_R1, BELT_Z - BELT_R0
    return [("belt_top_L", box(-TOWER_XC, xc - 6.5, y0, y1, t0, t1)),
            ("belt_top_R", box(xc + 6.5, TOWER_XC, y0, y1, t0, t1)),
            ("belt_bottom", box(-TOWER_XC, TOWER_XC, y0, y1, b0, b1))]


def declared(a, b, types, kinds, S):
    ta, tb = types[a], types[b]
    tp = {ta, tb}
    if "insert" in tp and "printed" in (kinds[a], kinds[b]):
        return "heat-set insert melted into its pilot hole"
    if "screw" in tp:
        s, o = (a, b) if ta == "screw" else (b, a)
        si = S[int(s.split("_")[1])]
        if types[o] in ("insert", "nut") and o.split("_")[1] == str(si["idx"]):
            return "screw thread in its insert/nut"
        if o in si["holes"] and si["holes"][o] < JT.SIZES[si["size"]][0] - 1e-6:
            return "thread cut into a pilot (motor thread / self-tapping)"
        if types[o] == "nema" and o in si["holes"]:
            return "screw in the motor thread"
    if tp == {"rod", "lm8uu"}:
        return "rod in its linear bearing (sliding contact)"
    if tp == {"lm8uu", "carriage"}:
        return "LM8UU press fit (bore 14.9 for 15.0)"
    if tp <= {"shaft", "pulley", "nema"} and len(tp) == 2:
        return "pulley on the motor shaft / shaft leaves the motor"
    if tp == {"leads", "strip"}:
        return "sensor leads soldered through the perfboard strip"
    return None
