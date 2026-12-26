"""Side wall segment (three per long side, 213.2 long). Canonical: right side, middle position (y -106.6..106.6).
variant 'plain' (x4), 'port' (blower port, left middle = rz180 of this), 'cable' (cable hole + pod nut holes, right
robot-end segment = this translated by -SIDE_SEG). Printed deck down.
"""
from params import *
from geom import box, xcyl
import frame


def make(variant="plain"):
    s0, s1 = -SIDE_SEG / 2, SIDE_SEG / 2
    boss = [s0 + s for s in INSERT_S]
    w = frame.wall(WALL_IN_X, WALL_OUT_X, HX, s0, s1, INSERT_U, boss)
    if variant == "port":
        y0, y1 = PORT_Y
        z0, z1 = PORT_Z
        tube = box(WALL_IN_X, WALL_OUT_X, y0 - PORT_WALL, y1 + PORT_WALL, z0 - PORT_WALL, z1 + PORT_WALL + 0.5)
        w = w.union(tube).cut(box(WALL_IN_X - 1, WALL_OUT_X + 1, y0, y1, z0, z1))
        for y, z in DUCT_SCREWS:          # symmetric in y: valid for the rz180 instance
            w = w.cut(xcyl(y, z, WALL_OUT_X - SKIN - 1, WALL_OUT_X + 1, M3_CLEAR))
    if variant == "cable":
        dy = SIDE_SEG                      # this segment sits at y - SIDE_SEG in the assembly
        yc = s0 + WALL_CABLE_S
        w = w.cut(xcyl(yc, WALL_CABLE_Z, WALL_IN_X - 1, WALL_OUT_X + 1, WALL_CABLE_D))
        for y in POD_SCREWS_Y:
            w = w.cut(xcyl(y + dy, POD_SCREW_Z, WALL_OUT_X - SKIN - 1, WALL_OUT_X + 1, M3_CLEAR))
    return w


if __name__ == "__main__":
    for v in ("plain", "port", "cable"):
        s = make(v).val()
        print(v, s.isValid(), round(s.Volume()))
