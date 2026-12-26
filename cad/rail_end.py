"""End rail (x4): from the goal post (x = 56) to the side-rail face. Canonical: player end, right (x 56..142.1).
Instances: erail_HR = this, erail_HL = mirror x, erail_RR = mirror y, erail_RL = rz180 (carries the endstop).
Two M2 pilots for the endstop switch near the outer end (present on all four). Printed top down.
"""
import bought as B
from params import *
from geom import zcyl
import frame


def switch_pilots():
    """Canonical (player-end right) positions = rz180 of the robot-end-left switch holes."""
    return [(-(SW_X0 + B.SW_HOLE_V), -(SW_Y0 + u)) for u in B.SW_HOLES_U]


def make():
    s0, s1 = GOAL_X, END_RAIL_X1
    r = frame.rail(RAIL_IN_Y, HY + 0.5, WALL_OUT_Y, s0, s1, END_INSERT_X, END_INSERT_V, solid_s=[(126.0, s1 + 1)])
    r = frame.swap_xy(r)
    for x, y in switch_pilots():
        r = r.cut(zcyl(x, y, RAIL_H - 8.0, RAIL_H, M2_PILOT))
    return r


if __name__ == "__main__":
    s = make().val()
    print(s.isValid(), round(s.Volume()), s.BoundingBox().xmin, s.BoundingBox().xmax, s.BoundingBox().ymin)
