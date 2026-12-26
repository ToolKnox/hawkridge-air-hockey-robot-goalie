"""End wall half (two per end). Canonical 'a': player end, right half (x 0.15..140.25, y 292.8..319.8), goal cut at
x < 59.5 (skins, ribs) and x < 56 beyond the sheet edge (deck). 'b' = mirror image (left half).
Instances: endw_HR = a, endw_HL = b, endw_RL = rz180(a), endw_RR = rz180(b). Printed deck down.
"""
from params import *
from geom import box, ycyl
import frame


def make(kind="a"):
    s0, s1 = END_GAP, END_SEG - END_GAP
    w = frame.wall(WALL_IN_Y, WALL_OUT_Y, HY, s0, s1, END_INSERT_V, END_INSERT_X)
    w = frame.swap_xy(w)
    w = w.cut(box(-1, END_CUT_X, WALL_IN_Y + SKIN, WALL_OUT_Y + 1, DESK_Z - 1, DECK_Z0))     # skins + ribs
    w = w.cut(box(-1, GOAL_X, DECK_CUT_Y, WALL_OUT_Y + 1, DECK_Z0 - 1, SEAT_Z + 1))         # deck beyond the edge
    w = w.cut(ycyl(POCKET_SCREW_X, POCKET_SCREW_Z, WALL_OUT_Y - SKIN - 1, WALL_OUT_Y + 1, M3_CLEAR))
    if kind == "b":
        w = w.mirror("YZ")
    return w


if __name__ == "__main__":
    for k in ("a", "b"):
        s = make(k).val()
        print(k, s.isValid(), round(s.Volume()), s.BoundingBox().xmin, s.BoundingBox().xmax)
