"""Gantry towers on the robot-end side rails, in the assembly frame.
'motor' (left, x < 0): back plate carries the NEMA17 (boss hole + 4 screws), pulley inside.
'idler' (right): back plate + web carry the M3 idler axle with spacer bosses.
Both: outer block holds the two 8 mm rods (set screws from the top and the front), inner wall with a belt window,
base screwed to the rail inserts. Printed standing on the base.
"""
from params import *
from geom import box, xcyl, ycyl, zcyl


def make(kind="motor"):
    sx = -1 if kind == "motor" else 1

    def X(a, b):
        return (sx * a, sx * b)

    y0, y1 = TOWER_Y0, TOWER_Y1
    zb, zt = RAIL_H, TOWER_TOP
    xa, xb = X(TOWER_X0, TOWER_X1)
    s = box(xa, xb, y0, y1, zb, zb + TOWER_BASE_T)                                   # base
    pa, pb = X(TOWER_PLATE_X[0], TOWER_PLATE_X[1])
    s = s.union(box(pa, pb, y0, y0 + TOWER_PLATE_T, zb, zt))                         # back plate
    s = s.union(box(*X(TOWER_X1 - TOWER_WALL, TOWER_X1), y0, y1, zb, zt))            # outer wall
    s = s.union(box(*X(TOWER_X1 - TOWER_BLOCK_X, TOWER_X1), TOWER_BLOCK_Y0, y1, zb, zt))   # rod block
    s = s.union(box(*X(TOWER_X0, TOWER_X0 + TOWER_WALL), y0, y1, zb, zt))            # inner wall
    s = s.union(box(xa, xb, y1 - TOWER_FRONT_T, y1, zb, zt))                         # front wall
    if kind == "idler":
        s = s.union(box(xa, xb, IDL_WEB_Y0, IDL_WEB_Y1, zb, zt))                     # axle web
        s = s.union(ycyl(sx * TOWER_XC, BELT_Z, IDL_WEB_Y0 - 4.75, IDL_WEB_Y0 + 0.5, IDL_BOSS_D))
        s = s.union(ycyl(sx * TOWER_XC, BELT_Z, y0 + TOWER_PLATE_T - 0.5, y0 + TOWER_PLATE_T + 3.475, IDL_BOSS_D))
        s = s.cut(ycyl(sx * TOWER_XC, BELT_Z, y0 - 1, IDL_WEB_Y1 + 1, M3_CLEAR))
    else:
        s = s.cut(ycyl(-TOWER_XC, BELT_Z, y0 - 1, y0 + TOWER_PLATE_T + 1, NEMA_BOSS_HOLE))
        for i in (-1, 1):
            for j in (-1, 1):
                s = s.cut(ycyl(-TOWER_XC + i * NEMA_HOLE / 2, BELT_Z + j * NEMA_HOLE / 2, y0 - 1,
                               y0 + TOWER_PLATE_T + 1, M3_CLEAR))
    # belt window in the inner wall
    wy0, wy1, wz0, wz1 = BELT_WIN
    s = s.cut(box(*X(TOWER_X0 - 1, TOWER_X0 + TOWER_WALL + 1), wy0, wy1, wz0, wz1))
    # rods
    for z in ROD_Z:
        s = s.cut(xcyl(ROD_Y, z, sx * (TOWER_X0 - 1), sx * (TOWER_X1 + 1), ROD_D + 2 * 0.1))
    xs = sx * (WALL_OUT_X - 3.7)
    s = s.cut(zcyl(xs, ROD_Y, zt - M3_INSERT_DEPTH, zt + 1, M3_INSERT_HOLE))
    s = s.cut(zcyl(xs, ROD_Y, ROD_Z[1], zt - M3_INSERT_DEPTH + 0.01, M3_CLEAR))
    s = s.cut(ycyl(xs, ROD_Z[0], y1 - M3_INSERT_DEPTH, y1 + 1, M3_INSERT_HOLE))
    s = s.cut(ycyl(xs, ROD_Z[0], ROD_Y, y1 - M3_INSERT_DEPTH + 0.01, M3_CLEAR))
    # base screws
    for xa_, y in TOWER_SCREWS:
        s = s.cut(zcyl(sx * xa_, y, zb - 1, zb + TOWER_BASE_T + 1, M3_CLEAR))
    return s


if __name__ == "__main__":
    for k in ("motor", "idler"):
        s = make(k).val()
        bb = s.BoundingBox()
        print(k, s.isValid(), round(s.Volume()), round(bb.xlen, 2), round(bb.ylen, 2), round(bb.zlen, 2))
