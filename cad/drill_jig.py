"""Drill jig (x1): a strip of 7 x 2 guide holes for the 1.5 mm air holes on the 25 mm grid; two pins on the sheet
side drop into holes already drilled one grid step to the left, so the jig steps along the rows. Printed pins up
(turn it over to use). Not part of the assembled table."""
from params import *
from geom import box, zcyl

JIG_COLS, JIG_ROWS = 7, 2


def make():
    span = (JIG_COLS - 1) * HOLE_PITCH
    x0, x1 = -span / 2 - HOLE_PITCH - 12.5, span / 2 + 12.5
    ys = [HOLE_PITCH * (j - (JIG_ROWS - 1) / 2) for j in range(JIG_ROWS)]
    y0, y1 = ys[0] - 12.5, ys[-1] + 12.5
    s = box(x0, x1, y0, y1, 0, JIG_T)
    for i in range(JIG_COLS):
        for y in ys:
            s = s.cut(zcyl(-span / 2 + HOLE_PITCH * i, y, -1, JIG_T + 1, JIG_GUIDE_D))
    for y in ys:
        s = s.union(zcyl(-span / 2 - HOLE_PITCH, y, JIG_T - 0.5, JIG_T + 3.0, JIG_PIN_D))
    return s


if __name__ == "__main__":
    s = make().val()
    bb = s.BoundingBox()
    print(s.isValid(), round(s.Volume()), round(bb.xlen, 1), round(bb.ylen, 1))
