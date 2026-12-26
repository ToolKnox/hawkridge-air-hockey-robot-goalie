"""Export STL + STEP per printed part (print orientation, mm) and the assembly STEP.
Run (from cad/): ../../../.tools/cq-venv/bin/python export.py [--no-assembly]
"""
import json
import os
import sys
import cadquery as cq
from OCP.Bnd import Bnd_Box
from OCP.BRepBndLib import BRepBndLib
from params import *
import wall_side, wall_end, rail_side, rail_end, bridge, sheet_post, tower, carriage
import belt_clamp, mallet_robot, mallet_player, puck, goal_pocket, blower_duct, pod, drill_jig

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
FLIP = [((1, 0, 0), 180)]
# file -> (builder, orientation, qty, rotations)
PRINTED = {
    "wall-side": (lambda: wall_side.make("plain"), "deck (sheet seat) on the bed", 4, FLIP),
    "wall-side-port": (lambda: wall_side.make("port"), "deck on the bed", 1, FLIP),
    "wall-side-cable": (lambda: wall_side.make("cable"), "deck on the bed", 1, FLIP),
    "wall-end-a": (lambda: wall_end.make("a"), "deck on the bed", 2, FLIP),
    "wall-end-b": (lambda: wall_end.make("b"), "deck on the bed", 2, FLIP),
    "rail-side-long": (lambda: rail_side.make("long"), "top face on the bed", 4, FLIP),
    "rail-side-short": (lambda: rail_side.make("short"), "top face on the bed", 4, FLIP),
    "rail-end": (rail_end.make, "top face on the bed", 4, FLIP),
    "sensor-bridge": (bridge.make, "channel top (sheet side) on the bed", 4, FLIP),
    "sheet-post": (sheet_post.make, "foot on the bed", 6, []),
    "tower-motor": (lambda: tower.make("motor"), "base on the bed", 1, []),
    "tower-idler": (lambda: tower.make("idler"), "base on the bed", 1, []),
    "carriage": (carriage.make, "-x side face on the bed (bores vertical)", 1, [((0, 1, 0), 90)]),
    "belt-clamp": (belt_clamp.make, "flat", 1, []),
    "mallet-robot": (mallet_robot.make, "playing face on the bed", 1, []),
    "mallet-player": (mallet_player.make, "playing face on the bed (black PLA)", 1, []),
    "puck": (puck.make, "playing face on the bed (white PLA)", 2, []),
    "goal-pocket": (goal_pocket.make, "floor on the bed", 2, []),
    "blower-duct": (blower_duct.make, "base plate on the bed", 1, []),
    "pod": (pod.make, "floor on the bed", 1, []),
    "pod-lid": (pod.make_lid, "top face on the bed", 1, FLIP),
    "drill-jig": (drill_jig.make, "flat, pins up", 1, []),
}


def tight_bbox(shape):
    b = Bnd_Box()
    BRepBndLib.AddOptimal_s(shape.wrapped, b, False, False)
    return list(b.Get())


def to_print(shape, rots):
    s = shape
    for ax, deg in rots:
        s = s.rotate((0, 0, 0), ax, deg)
    bb = tight_bbox(s)
    return s.translate((-(bb[0] + bb[3]) / 2, -(bb[1] + bb[4]) / 2, -bb[2]))


def printed_shapes(only=None):
    res = {}
    for f, (fn, orient, qty, rots) in PRINTED.items():
        if only and f not in only:
            continue
        res[f] = dict(shape=to_print(fn().val(), rots), orient=orient, qty=qty)
    return res


def estimate(vol, area):
    skin = min(vol, area * PERIMETER_T / 2)        # half the surface area x 1.2 mm ~ shells (both sides counted once)
    v = skin + (vol - skin) * INFILL
    return v * PLA_DENSITY / 1000.0, v / FLOW_MM3_S / 3600.0


def main(step_assembly=True):
    os.makedirs(os.path.join(OUT, "stl"), exist_ok=True)
    os.makedirs(os.path.join(OUT, "step"), exist_ok=True)
    man = {}
    for f, r in printed_shapes().items():
        s = r["shape"]
        stl = os.path.join(OUT, "stl", f"{f}.stl")
        stp = os.path.join(OUT, "step", f"{f}.step")
        cq.exporters.export(s, stl, tolerance=0.005, angularTolerance=0.1)
        cq.exporters.export(s, stp)
        bb = tight_bbox(s)
        g, h = estimate(s.Volume(), s.Area())
        man[f] = dict(stl=os.path.relpath(stl, HERE), step=os.path.relpath(stp, HERE), orientation=r["orient"],
                      qty=r["qty"], bbox=[round(v, 4) for v in bb], volume_mm3=round(s.Volume(), 1),
                      area_mm2=round(s.Area(), 1), est_g=round(g, 1), est_h=round(h, 2))
        print("exported", f, flush=True)
    if step_assembly:
        import assembly
        P = assembly.parts()
        asm = cq.Assembly(name="air-hockey-robot-goalie")
        for p in P:
            asm.add(p["shape"], name=p["name"], color=cq.Color(*p["colour"]))
        asm.save(os.path.join(OUT, "step", "air-hockey-robot-goalie-assembly.step"))
        man["_assembly"] = dict(step="out/step/air-hockey-robot-goalie-assembly.step", parts=len(P),
                                xc=assembly.DEFAULT_XC)
    tot_g = sum(v["est_g"] * v["qty"] for k, v in man.items() if not k.startswith("_"))
    tot_h = sum(v["est_h"] * v["qty"] for k, v in man.items() if not k.startswith("_"))
    man["_totals"] = dict(files=len([k for k in man if not k.startswith("_")]),
                          prints=sum(v["qty"] for k, v in man.items() if not k.startswith("_")),
                          est_g=round(tot_g), est_h=round(tot_h, 1),
                          settings="0.4 nozzle, 0.2 layers, 3 perimeters (1.2 mm), 30 % infill, 8 mm3/s, PLA; "
                                   "no slicer: estimate from volume and area")
    with open(os.path.join(OUT, "manifest.json"), "w") as f:
        json.dump(man, f, indent=1)
    print(json.dumps(man["_totals"]))


if __name__ == "__main__":
    main(step_assembly="--no-assembly" not in sys.argv)
