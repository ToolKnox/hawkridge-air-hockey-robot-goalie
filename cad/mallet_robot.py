"""Robot mallet (x_c = 0): 50 mm disc with a closed hollow, 2 insert bosses on top for the arm screws, chamfered bottom edge 1.2 mm above the playfield. Printed bottom down."""
from params import *
from geom import box, zcyl


def make():
    z0, z1 = MALLET_GAP, MALLET_GAP + MALLET_H
    s = zcyl(0, MALLET_Y, z0 + 1.0, z1, MALLET_D).union(zcyl(0, MALLET_Y, z0, z0 + 1.01, MALLET_D - 2.0))
    s = s.cut(zcyl(0, MALLET_Y, z0 + 3.0, z1 - 5.0, MALLET_D - 2 * 3.0))                   # closed hollow
    for dx in (-MALLET_SCREW_DX, MALLET_SCREW_DX):
        s = s.union(zcyl(dx, MALLET_Y, z1 - 9.0, z1, 8.0))
        s = s.cut(zcyl(dx, MALLET_Y, z1 - M3_INSERT_DEPTH, z1 + 1, M3_INSERT_HOLE))
    return s


if __name__ == "__main__":
    s = make().val()
    print(s.isValid(), round(s.Volume()))
