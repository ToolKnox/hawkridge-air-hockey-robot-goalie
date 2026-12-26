"""Sensor bridge half (x4): an open channel under the playfield that holds a perfboard strip with six TCRT5000
facing up; a leg at the wall end and a bolting flange at x = 0 stand on the floor sheet. The channel walls carry the
sheet (row A also carries the seam of the two playfield sheets). Canonical: row A (y = 0), right half; the left half
is rz180, row B is translated to y = ROW_B_Y. Printed top down.
"""
from params import *
from geom import box, xcyl, hex_along


def make():
    x0, x1 = END_GAP, WALL_IN_X - END_GAP
    xf = x0 + BR_FLANGE_T
    xl = x1 - BR_LEG_T
    zb = STRIP_BOT - BR_FLOOR_T
    hw, hi = BR_W / 2, BR_IN_W / 2
    s = box(xf - 0.5, xl + 0.5, hi, hw, zb, SEAT_Z).union(box(xf - 0.5, xl + 0.5, -hw, -hi, zb, SEAT_Z))
    s = s.union(box(xf - 0.5, xl + 0.5, hi - BR_LEDGE, hi + 0.5, zb, STRIP_BOT))
    s = s.union(box(xf - 0.5, xl + 0.5, -hi - 0.5, -hi + BR_LEDGE, zb, STRIP_BOT))
    s = s.union(box(x0, xf, -hw, hw, FLOOR_TOP, SEAT_Z))                       # flange
    s = s.union(box(xl, x1, -hw, hw, FLOOR_TOP, SEAT_Z))                       # leg
    # strip end stops
    s = s.union(box(xf - 0.5, STRIP_X0 - 0.2, -hi - 0.5, hi + 0.5, zb, STRIP_BOT + 3.0))
    xe = STRIP_X0 + STRIP_L + 0.2
    s = s.union(box(xe, xe + BR_STOP, -hi - 0.5, hi + 0.5, zb, STRIP_BOT + 3.0))
    for yb in BR_BOLT_Y:
        s = s.cut(xcyl(yb, BR_BOLT_ZC, x0 - 1, xf + 1, M3_CLEAR))
    # nut pocket for the bolt whose head sits on the other half (y = BR_BOLT_Y[0]), opening on the outer face
    s = s.cut(hex_along((xf - M3_NUT_H, BR_BOLT_Y[0], BR_BOLT_ZC), (1, 0, 0), M3_NUT_H + 1.0, M3_NUT_POCKET))
    return s


if __name__ == "__main__":
    s = make().val()
    print(s.isValid(), round(s.Volume()), s.BoundingBox().zmin, s.BoundingBox().zmax)
