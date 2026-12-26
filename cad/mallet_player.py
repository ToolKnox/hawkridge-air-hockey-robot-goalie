"""Player mallet: 60 mm disc with a knob (print in black PLA: dark to the IR sensors). Shown floating at PLAYER_XY. Printed bottom down."""
from params import *
from geom import box, zcyl

PLAYER_XY = (-60.0, 200.0)
PUCK_XY = (40.0, 110.0)
FLOAT = 0.3          # air-cushion gap used for the display pose


def make():
    x, y = PLAYER_XY
    z0 = FLOAT
    s = zcyl(x, y, z0 + 1.0, z0 + PLAYER_H, PLAYER_D).union(zcyl(x, y, z0, z0 + 1.01, PLAYER_D - 2.0))
    s = s.union(zcyl(x, y, z0 + PLAYER_H - 0.5, z0 + PLAYER_H + PLAYER_KNOB_H - 8.0, 18.0))
    s = s.union(zcyl(x, y, z0 + PLAYER_H + PLAYER_KNOB_H - 8.0, z0 + PLAYER_H + PLAYER_KNOB_H, PLAYER_KNOB_D))
    return s


if __name__ == "__main__":
    s = make().val()
    print(s.isValid(), round(s.Volume()))
