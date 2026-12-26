"""Goal pocket (x2): catches the puck behind each goal mouth; front wall under the end-wall deck, back stop above the
playfield, IR break-beam holes across it, two flanges screwed to the end-wall outer skin (nuts inside the hollow
wall). Canonical: player end (y > 0); the robot-end pocket is rz180. Printed floor down."""
from params import *
from geom import box, xcyl, ycyl


def make():
    xo, w = POCKET_X, POCKET_WALL
    y0, y1 = POCKET_Y0, POCKET_Y1
    z0 = DESK_Z
    ztop_in = DECK_Z0 - 0.3                 # under the deck
    ztop_out = RAIL_H + 3.0                 # back stop beyond the end wall
    yw = WALL_OUT_Y + 0.3
    s = box(-xo, xo, y0, y1, z0, z0 + 3.0)                                         # floor
    s = s.union(box(-xo, xo, y0, y0 + w, z0, ztop_in))                             # front wall (under the deck)
    s = s.union(box(-xo, xo, y1 - w, y1, z0, ztop_out))                            # back stop
    yt = WALL_OUT_Y + 0.3                   # tall walls start beyond the end wall and the end rails
    for sx in (-1, 1):
        a, b = sorted((sx * xo, sx * (xo - w)))
        s = s.union(box(a, b, y0, yt + 0.5, z0, ztop_in))                          # side wall under the deck
        s = s.union(box(a, b, yt, y1, z0, ztop_out))                               # side wall outside
        fa, fb = sorted((sx * (xo - 0.5), sx * POCKET_FLANGE_X[1]))
        s = s.union(box(fa, fb, WALL_OUT_Y, WALL_OUT_Y + POCKET_FLANGE_T, z0, -12.0))   # flange
        s = s.cut(ycyl(sx * POCKET_SCREW_X, POCKET_SCREW_Z, WALL_OUT_Y - 1, WALL_OUT_Y + POCKET_FLANGE_T + 1,
                       M3_CLEAR))
    s = s.cut(xcyl(BEAM_Y, BEAM_Z, -xo - 1, xo + 1, 5.5))                          # beam lens holes
    s = s.cut(box(-xo - 1, xo + 1, y0 - 1, HY + 0.3, z0 - 1, FLOOR_TOP))           # sits on the floor sheet there
    return s


if __name__ == "__main__":
    s = make().val()
    bb = s.BoundingBox()
    print(s.isValid(), round(s.Volume()), round(bb.xlen, 1), round(bb.ylen, 1), round(bb.zlen, 1))
