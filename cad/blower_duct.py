"""Blower duct (x1, left side): flange on the outer skin of the middle left wall (4 M3, nuts in the hollow wall),
passage into the wall port, a collar around the blower's outlet end, and a base plate under the blower with two
locating pins in the blower's mounting holes. Printed base plate down."""
from params import *
from geom import box, xcyl, zcyl
import bought as B


def make():
    xw = -WALL_OUT_X
    xf = xw - DUCT_FLANGE_T
    xo = BL_OUT_X
    y0, y1, fz0, fz1 = DUCT_FLANGE
    s = box(xf, xw, y0, y1, DESK_Z, fz1)                                             # flange
    py0, py1 = PORT_Y
    pz0, pz1 = PORT_Z
    s = s.union(box(xo, xf + 0.5, py0 - 2.4, py1 + 2.4, pz0 - 2.4, pz1 + 2.4))       # passage
    # collar around the blower outlet end
    cy0, cy1 = BL_YC - 12.3, BL_YC + BL_TOP_V + 0.3
    cz1 = BL_Z0 + BL_T + 0.3
    s = s.union(box(xo - DUCT_SOCKET, xo + 0.5, cy0 - 2.4, cy1 + 2.4, DESK_Z, cz1 + 2.4))
    s = s.cut(box(xo - DUCT_SOCKET - 1, xo, cy0, cy1, BL_Z0, cz1))
    s = s.cut(box(xo - 1, xw + 1, py0, py1, pz0, pz1))
    # base plate + locating pins
    s = s.union(box(xo - BL_W - 2.0, xo + 0.5, BL_YC + BL_BOT_V - 2.0, BL_YC + BL_TOP_V + 2.0, DESK_Z, BL_Z0))
    for x, y in B.blower_hole_xy():
        s = s.union(zcyl(x, y, BL_Z0 - 0.5, BL_Z0 + 10.0, BL_HOLE_D - 0.3))
    for y, z in DUCT_SCREWS:
        s = s.cut(xcyl(y, z, xf - 1, xw + 1, M3_CLEAR))
    return s


if __name__ == "__main__":
    s = make().val()
    bb = s.BoundingBox()
    print(s.isValid(), round(s.Volume()), round(bb.xlen, 1), round(bb.ylen, 1), round(bb.zlen, 1))
