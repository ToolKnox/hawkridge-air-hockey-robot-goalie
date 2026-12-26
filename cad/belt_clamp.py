"""Belt clamp plate (x_c = 0): presses both belt ends onto the carriage ledge; 2 M3 into inserts between the belt ends. Printed flat."""
from params import *
from geom import box, zcyl


def make():
    s = box(-CLAMP_X, CLAMP_X, CLAMP_Y[0], CLAMP_Y[1], CLAMP_Z0, CLAMP_Z0 + CLAMP_T)
    for dx in (-CLAMP_SCREW_DX, CLAMP_SCREW_DX):
        s = s.cut(zcyl(dx, BELT_Y, CLAMP_Z0 - 1, CLAMP_Z0 + CLAMP_T + 1, M3_CLEAR))
    return s


if __name__ == "__main__":
    s = make().val()
    print(s.isValid(), round(s.Volume()))
