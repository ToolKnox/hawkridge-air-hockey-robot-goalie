"""Geometry acceptance for air-hockey-robot-goalie (originals rule 4). Re-run from cad/ after export.py:
    ../../../.tools/cq-venv/bin/python checks/geometry_check.py            -> checks/results.json
    MUTATE=hole|overlap|travel ../../../.tools/cq-venv/bin/python checks/geometry_check.py  (self-tests: must FAIL)

1 every STL manifold (vertices welded by exact position, every edge shared by two faces), bbox == CAD bbox
  (0.01 mm), fits a 220 x 220 x 250 bed, every printed solid valid
2 interference at the default pose: every overlapping pair declared (assembly.declared) or reported with its volume
3 every screw: each listed hole on each part is coaxial with the screw (axis distance <= 0.05 mm)
4 carriage travel x_c over XC_TRAVEL (21 samples): no undeclared overlap with static parts; minimum clearance of the
  moving printed/bought parts to static parts >= MOVE_CLR (BRepExtrema); home flag reaches the switch lever just
  beyond the soft limit and stops before the switch body
5 design numbers: sheet seats for 300 and 304.8 sheets, sensor gap, mallet gap < puck height, sensor coverage of
  every puck position, goal mouth vs puck, carriage acceleration from the motor torque, blower pressure vs puck lift
"""
import itertools
import json
import math
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
CAD = os.path.dirname(HERE)
sys.path.insert(0, CAD)
os.chdir(CAD)
MUT = os.environ.get("MUTATE", "")
import params
if MUT == "travel":
    params.XC_TRAVEL = (-112.0, 112.0)
import joints
if MUT == "hole":
    _o = joints.carriage_joints

    def _mut():
        js = _o()
        p = js[0]["p"]
        js[0]["p"] = (p[0] + 0.3, p[1], p[2])
        return js
    joints.carriage_joints = _mut

import numpy as np
from OCP.BRepAdaptor import BRepAdaptor_Surface
from OCP.GeomAbs import GeomAbs_Cylinder
from OCP.BRepExtrema import BRepExtrema_DistShapeShape
from params import *
import bought as B
import assembly as A
import export as E

R = {"started": time.strftime("%Y-%m-%d %H:%M:%S"), "mutation": MUT or None}
FAIL = []


def fail(m):
    FAIL.append(m)


def read_stl(path):
    data = open(path, "rb").read()
    if data[:5] == b"solid" and b"facet" in data[:400]:
        v = [tuple(float(x) for x in l.split()[1:]) for l in data.decode().splitlines() if l.strip().startswith("vertex")]
        return np.array(v).reshape(-1, 3, 3)
    n = int.from_bytes(data[80:84], "little")
    arr = np.frombuffer(data[84:84 + n * 50], dtype=np.dtype([("n", "<3f4"), ("v", "<9f4"), ("a", "<u2")]))
    return arr["v"].reshape(-1, 3, 3).astype(float)


def stl_check():
    man = json.load(open(os.path.join(CAD, "out", "manifest.json")))
    shapes = E.printed_shapes()
    out = {}
    for name, m in man.items():
        if name.startswith("_"):
            continue
        tri = read_stl(os.path.join(CAD, m["stl"]))
        verts, inv = np.unique(tri.reshape(-1, 3), axis=0, return_inverse=True)
        f = inv.reshape(-1, 3)
        edges = np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), axis=1)
        _, cnt = np.unique(edges, axis=0, return_counts=True)
        manifold = bool((cnt == 2).all())
        sbb = np.concatenate([tri.reshape(-1, 3).min(0), tri.reshape(-1, 3).max(0)])
        cbb = np.array(E.tight_bbox(shapes[name]["shape"]))
        d = float(np.abs(sbb - cbb).max())
        size = cbb[3:] - cbb[:3]
        bed = bool(size[0] <= 220.0 and size[1] <= 220.0 and size[2] <= 250.0)
        valid = shapes[name]["shape"].isValid()
        out[name] = dict(triangles=int(len(tri)), manifold=manifold, bad_edges=int((cnt != 2).sum()),
                         bbox_diff=round(d, 4), size=[round(float(x), 2) for x in size], fits_bed=bed, valid=valid,
                         qty=m["qty"], est_g=m["est_g"], est_h=m["est_h"])
        if not (manifold and d <= 0.01 and bed and valid):
            fail(f"stl {name}: manifold={manifold} bbox_diff={d:.4f} bed={bed} valid={valid}")
    R["stl"] = out
    R["print_totals"] = man.get("_totals")


def _ov(a, b, m=0.0):
    return not (a.xmax + m < b.xmin or b.xmax + m < a.xmin or a.ymax + m < b.ymin or b.ymax + m < a.ymin
                or a.zmax + m < b.zmin or b.zmax + m < a.zmin)


def interference(P, S, label):
    sol = {p["name"]: p["shape"].val() for p in P}
    types = {p["name"]: p["ptype"] for p in P}
    kinds = {p["name"]: p["kind"] for p in P}
    bb = {n: s.BoundingBox() for n, s in sol.items()}
    bad, decl = [], {}
    names = sorted(sol)
    for a, b in itertools.combinations(names, 2):
        if not _ov(bb[a], bb[b]):
            continue
        v = sol[a].intersect(sol[b]).Volume()
        if v > 1e-3:
            why = A.declared(a, b, types, kinds, S)
            if why:
                decl[why] = decl.get(why, 0) + 1
            else:
                bad.append([a, b, round(v, 3)])
    for x in bad:
        fail(f"interference {label}: {x}")
    return dict(undeclared=bad, declared=decl)


def cyl_axes(shape):
    res = []
    for f in shape.Faces():
        ad = BRepAdaptor_Surface(f.wrapped)
        if ad.GetType() != GeomAbs_Cylinder:
            continue
        c = ad.Cylinder()
        l, d = c.Axis().Location(), c.Axis().Direction()
        res.append(((l.X(), l.Y(), l.Z()), (d.X(), d.Y(), d.Z()), 2 * c.Radius()))
    return res


def axis_dist(p, d, q, e):
    p, d, q, e = map(np.array, (p, d, q, e))
    if abs(abs(d @ e) - 1) > 1e-6:
        return 1e9
    w = q - p
    return float(np.linalg.norm(w - (w @ d) * d))


def screw_check(P, S):
    by = {p["name"]: p["shape"].val() for p in P}
    axes, worst, n, bad = {}, 0.0, 0, []
    for s in S:
        for inst, dia in s["holes"].items():
            if inst not in by:
                bad.append([s["name"], inst, "instance missing"])
                continue
            axes.setdefault(inst, cyl_axes(by[inst]))
            best = min((axis_dist(s["p"], s["d"], q, e) for q, e, dd in axes[inst] if abs(dd - dia) < 0.051),
                       default=1e9)
            n += 1
            if best < 1e8:
                worst = max(worst, best)
            if best > 0.05:
                bad.append([s["name"], inst, dia, None if best > 1e8 else round(best, 4)])
    for b in bad:
        fail(f"screw: {b}")
    R["screws"] = dict(screws=len(S), hole_checks=n, worst_axis_mm=round(worst, 4), bad=bad)


def travel():
    stat = [p for p in A.parts(A.DEFAULT_XC) if p["group"] == "static"]
    st = [(p["name"], p["shape"].val(), p["kind"], p["ptype"]) for p in stat]
    stb = [s[1].BoundingBox() for s in st]
    lo, hi = params.XC_TRAVEL
    xs = [lo + (hi - lo) * k / 20 for k in range(21)]
    bad, minclr = [], (1e9, None)
    allowed = ({"rod", "lm8uu"}, {"belt", "pulley"}, {"belt", "idler"}, {"belt", "tower-motor"},
               {"belt", "tower-idler"})
    for xc in xs:
        mv = A.parts(xc, static=False)
        S = A.screws(xc)
        for p in mv:
            sp = p["shape"].val()
            b = sp.BoundingBox()
            for (n, s, k, t), sb in zip(st, stb):
                if not _ov(b, sb, MOVE_CLR + 0.5):
                    continue
                if {p["ptype"], t} in allowed:
                    continue
                v = sp.intersect(s).Volume() if _ov(b, sb) else 0.0
                if v > 1e-3:
                    why = A.declared(p["name"], n, {p["name"]: p["ptype"], n: t}, {p["name"]: p["kind"], n: k}, S)
                    if not why:
                        bad.append([round(xc, 1), p["name"], n, round(v, 3)])
                    continue
                if p["kind"] in ("printed", "bought", "fastener", "belt") and k in ("printed", "bought", "fastener"):
                    dd = BRepExtrema_DistShapeShape(sp.wrapped, s.wrapped).Value()
                    if dd < minclr[0]:
                        minclr = (dd, [p["name"], n, round(xc, 1)])
    if minclr[0] < MOVE_CLR - 1e-6:
        fail(f"moving clearance {minclr}")
    for b in bad:
        fail(f"travel collision {b}")
    # home switch: flag face (x_c - CAR_X) vs lever free / operating plane and switch body face
    lever_free = SW_X0 + B.SW_H + B.SW_LEVER_FP
    lever_op = SW_X0 + B.SW_H + B.SW_LEVER_OP
    body = SW_X0 + B.SW_H
    trip = lever_op + CAR_X
    hard = body + CAR_X
    soft_gap = (lo - CAR_X) - lever_free
    ok = trip < lo and hard < trip and soft_gap >= MOVE_CLR
    if not ok:
        fail(f"home switch geometry: trip {trip:.2f} hard {hard:.2f} soft gap {soft_gap:.2f}")
    R["travel"] = dict(samples=len(xs), range=[lo, hi], collisions=bad, min_clearance_mm=round(minclr[0], 3),
                       min_pair=minclr[1], home_trip_xc=round(trip, 2), hard_stop_xc=round(hard, 2),
                       flag_to_lever_at_soft_limit=round(soft_gap, 2))


def design_numbers():
    d = {}
    # sheets: both sizes sit on the seats and under the rail lips
    for s in (SHEET, SHEET_MIN):
        on_seat_x = s / 2 - WALL_IN_X
        under_lip_x = s / 2 - RAIL_IN_X
        edge_gap_x = RAIL_STEP - s / 2
        on_seat_y = s - WALL_IN_Y
        under_lip_y = s - RAIL_IN_Y
        d[f"sheet_{s}"] = dict(seat_x=round(on_seat_x, 2), lip_x=round(under_lip_x, 2), edge_gap_x=round(edge_gap_x, 2),
                               seat_y=round(on_seat_y, 2), lip_y=round(under_lip_y, 2))
        if min(on_seat_x, under_lip_x, on_seat_y, under_lip_y) < 5.0 or edge_gap_x < 0.3:
            fail(f"sheet {s} does not sit on the seats / under the lips")
    lip_play = RAIL_LIP_Z - (SEAT_Z + 3.175)
    d["rail_lip_play_1_8in"] = round(lip_play, 3)
    if lip_play < 0:
        fail("rail lip below a 1/8 in sheet")
    # sensors
    d["sensor_to_sheet_mm"] = TC_GAP
    d["sensor_to_puck_mm"] = round(TC_GAP + SHEET_T + 0.3, 2)
    cover_bad = []
    xs = sorted([x for x in TC_X] + [-x for x in TC_X])
    for k in range(int(2 * (FIELD_X - PUCK_D / 2)) + 1):
        xp = -(FIELD_X - PUCK_D / 2) + k
        under = [x for x in xs if abs(x - xp) <= PUCK_D / 2 - TC_W / 2]
        if not under:
            cover_bad.append(round(xp, 1))
    d["puck_positions_without_full_sensor"] = len(cover_bad)
    if cover_bad:
        fail(f"puck positions not over a sensor: {cover_bad[:5]}")
    d["sensor_pitch"] = [round(b - a, 2) for a, b in zip(xs, xs[1:])]
    # mallet, goal
    d["mallet_gap"] = MALLET_GAP
    if MALLET_GAP >= PUCK_H - 1.0:
        fail("puck could pass under the robot mallet")
    d["goal_mouth"] = GOAL_W
    if GOAL_W < PUCK_D + 10:
        fail("goal mouth too narrow")
    d["mallet_x_cover"] = [XC_TRAVEL[0] - MALLET_D / 2, XC_TRAVEL[1] + MALLET_D / 2]
    if XC_TRAVEL[1] + MALLET_D / 2 + PUCK_D / 2 < GOAL_X:
        fail("robot mallet cannot cover the goal mouth")
    # drive: 17HS4401 0.40 N m holding (S16); assume 0.12 N m usable at speed (ASSUMED, risks R3)
    r = PUL_PD / 2 / 1000.0
    m_car = 0.06 + 3 * 0.017 + 0.015 + 0.01             # printed carriage (est), 3 LM8UU, mallet, screws/belt
    j_eq = 54e-7 / r ** 2                                # rotor 54 g cm2 (S16) as an equivalent mass
    f = 0.12 / r
    a = f / (m_car + j_eq)
    d["drive"] = dict(force_N=round(f, 1), moving_kg=round(m_car, 3), rotor_equiv_kg=round(j_eq, 3),
                      accel_possible_m_s2=round(a, 1), accel_spec_m_s2=A_MAX / 1000.0,
                      step_rate_at_vmax_kHz=round(V_MAX * STEPS_PER_MM / 1000.0, 1), steps_per_mm=STEPS_PER_MM)
    if a < A_MAX / 1000.0:
        fail("motor cannot reach the specified acceleration")
    t50 = 2 * math.sqrt(0.05 / (A_MAX / 1000.0))
    d["drive"]["time_50mm_ms"] = round(t50 * 1000, 1)
    # air: puck lift pressure vs blower (S41 BFB1012EH 71.48 mm H2O max at zero flow)
    m_puck = 2387 * 1.24e-6 * 1.0                        # kg at 100 % (puck.make volume 2387 mm3)
    p_lift = m_puck * 9.81 / (math.pi * (PUCK_D / 2000.0) ** 2)
    holes = len(HOLE_X) * len(HOLE_Y)
    d["air"] = dict(puck_g=round(m_puck * 1000, 2), lift_Pa=round(p_lift, 1), blower_max_Pa=round(71.48 * 9.81),
                    holes=holes, open_area_mm2=round(holes * math.pi * (HOLE_D / 2) ** 2))
    if p_lift > 0.25 * 71.48 * 9.81:
        fail("puck needs more than a quarter of the blower's maximum pressure")
    R["design"] = d


if __name__ == "__main__":
    t0 = time.time()
    if MUT == "overlap":
        import carriage
        from geom import box as _box
        _mk = carriage.make
        carriage.make = lambda: _mk().union(_box(-4.0, 4.0, -310.0, -300.0, 10.0, 31.0))   # reaches the end rails
        A._CACHE.clear()
    if not MUT:
        stl_check()
    P = A.parts(A.DEFAULT_XC)
    S = A.screws(A.DEFAULT_XC)
    R["parts"] = dict(instances=len(P), printed=sum(p["kind"] == "printed" for p in P), printed_files=len(E.PRINTED),
                      fasteners=sum(p["kind"] == "fastener" for p in P), screws=len(S))
    R["interference_default"] = interference(P, S, "default")
    screw_check(P, S)
    if MUT in ("", "travel", "overlap"):
        travel()
    if not MUT:
        design_numbers()
    R["fail"] = FAIL
    R["result"] = "PASS" if not FAIL else "FAIL"
    R["seconds"] = round(time.time() - t0)
    name = "results.json" if not MUT else f"results-mutation-{MUT}.json"
    json.dump(R, open(os.path.join(HERE, name), "w"), indent=1, default=str)
    print(R["result"], len(FAIL), "failures", R["seconds"], "s")
    for x in FAIL[:30]:
        print(" ", x)
