"""Puck: 40 mm, 4.5 mm tall, open-top ring with a cross rib (light: about 3 g). Print in white PLA. Shown floating at PUCK_XY. Printed bottom down."""
from params import *
from geom import box, zcyl

PLAYER_XY = (-60.0, 200.0)
PUCK_XY = (40.0, 110.0)
FLOAT = 0.3          # air-cushion gap used for the display pose


def make():
    x, y = PUCK_XY
    z0 = FLOAT
    s = zcyl(x, y, z0 + 0.6, z0 + PUCK_H, PUCK_D).union(zcyl(x, y, z0, z0 + 0.61, PUCK_D - 1.2))
    s = s.cut(zcyl(x, y, z0 + 1.2, z0 + PUCK_H + 1, PUCK_D - 2 * PUCK_RING))
    s = s.union(box(x - PUCK_D / 2 + 1, x + PUCK_D / 2 - 1, y - 0.6, y + 0.6, z0 + 1.0, z0 + PUCK_H))
    s = s.union(box(x - 0.6, x + 0.6, y - PUCK_D / 2 + 1, y + PUCK_D / 2 - 1, z0 + 1.0, z0 + PUCK_H))
    return s


if __name__ == "__main__":
    s = make().val()
    print(s.isValid(), round(s.Volume()))
