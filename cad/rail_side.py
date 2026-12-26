"""Side rails: 'long' (213.2, x4) and 'short' (106.6, x4). Canonical: right side, long y 0..213.2, short
y 213.2..319.8. Hole sets are symmetric about each rail's middle, so one STL per type serves every position.
The short rails carry four insert pilots for the gantry tower base screws. Printed top down.
"""
from params import *
import frame


def make(kind="long"):
    if kind == "long":
        s0, s1 = 0.0, RAIL_LONG
        screws = list(INSERT_S)
        inserts = ()
    else:
        s0, s1 = RAIL_LONG, RAIL_LONG + RAIL_SHORT
        screws = [s0 + INSERT_S[0], s0 + INSERT_S[1]]
        inserts = [s0 + s for s in RAIL_TOWER_INSERT_S]
    return frame.rail(RAIL_IN_X, RAIL_STEP, WALL_OUT_X, s0, s1, screws, INSERT_U, inserts, TOWER_SCREWS[0][0])


if __name__ == "__main__":
    for k in ("long", "short"):
        s = make(k).val()
        print(k, s.isValid(), round(s.Volume()))
