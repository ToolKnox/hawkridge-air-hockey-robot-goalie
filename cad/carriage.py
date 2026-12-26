"""Carriage (x_c = 0): three LM8UU press-fitted in through bores (two on the top rod, one on the bottom rod), a belt
ledge behind it (belt top run lies on it, clamped by the belt clamp), the arm that carries the robot mallet, and the
home flag under its left end. Printed on its -x side face (bores vertical)."""
from params import *
from geom import box, xcyl, zcyl


def make():
    s = box(-CAR_X, CAR_X, CAR_Y0, CAR_Y1, CAR_Z0, CAR_Z1)
    s = s.union(box(-CAR_X, CAR_X, LEDGE_Y0, CAR_Y0 + 0.5, LEDGE_Z0, LEDGE_Z1))          # belt ledge
    s = s.union(box(-CAR_X, CAR_X, ARM_Y0, ARM_WEB_Y1, ARM_Z0, CAR_Z0 + 0.5))           # arm web
    s = s.union(box(-CAR_X, CAR_X, ARM_Y0, ARM_Y1, ARM_Z0, ARM_Z0 + ARM_T))             # arm plate
    s = s.union(box(FLAG_X0, FLAG_X1, FLAG_Y0, FLAG_Y1, FLAG_Z0, CAR_Z0 + 0.5))         # home flag
    for z in ROD_Z:
        s = s.cut(xcyl(ROD_Y, z, -CAR_X - 1, CAR_X + 1, LM_BORE))
    for dx in (-CLAMP_SCREW_DX, CLAMP_SCREW_DX):
        s = s.cut(zcyl(dx, BELT_Y, LEDGE_Z1 - M3_INSERT_DEPTH, LEDGE_Z1 + 1, M3_INSERT_HOLE))
    for dx in (-MALLET_SCREW_DX, MALLET_SCREW_DX):
        s = s.cut(zcyl(dx, MALLET_Y, ARM_Z0 - 1, ARM_Z0 + ARM_T + 1, M3_CLEAR))
    return s


if __name__ == "__main__":
    s = make().val()
    print(s.isValid(), round(s.Volume()))
