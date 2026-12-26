"""Electronics pod (x1) beside the right wall at the robot end: open box with lid bosses, perfboard standoffs,
DC jack + rocker in the outer wall, cable slots to the table and along it. Printed floor down."""
from params import *
from geom import box, xcyl, ycyl, zcyl
import joints as JT


def make():
    x0, x1, y0, y1, z0, z1 = POD
    w = POD_WALL
    s = box(x0, x1, y0, y1, z0, z1).cut(box(x0 + w, x1 - w, y0 + w, y1 - w, z0 + POD_FLOOR, z1 + 1))
    zf = z0 + POD_FLOOR
    for x, y in JT.pod_lid_xy():
        s = s.union(zcyl(x, y, zf - 0.5, z1, 8.0))
        s = s.cut(zcyl(x, y, z1 - M3_INSERT_DEPTH, z1 + 1, M3_INSERT_HOLE))
    for x, y in JT.perf_holes():
        s = s.union(zcyl(x, y, zf - 0.5, zf + PERF_STANDOFF, 7.0))
        s = s.cut(zcyl(x, y, zf + PERF_STANDOFF - M3_INSERT_DEPTH, zf + PERF_STANDOFF + 1, M3_INSERT_HOLE))
    for y in POD_SCREWS_Y:
        s = s.cut(xcyl(y, POD_SCREW_Z, x0 - 1, x0 + w + 1, M3_CLEAR))
    cy0, cy1, cz0, cz1 = CABLE_SLOT
    s = s.cut(box(x0 - 1, x0 + w + 1, cy0, cy1, cz0, cz1))
    ex0, ex1, ez0, ez1 = CABLE_SLOT_END
    s = s.cut(box(ex0, ex1, y0 - 1, y0 + w + 1, ez0, ez1))
    s = s.cut(xcyl(DCJACK_YZ[0], DCJACK_YZ[1], x1 - w - 1, x1 + 1, DCJACK_HOLE))
    ry, rz = ROCKER_YZ
    s = s.cut(box(x1 - w - 1, x1 + 1, ry - ROCKER_CUT[0] / 2, ry + ROCKER_CUT[0] / 2, rz - ROCKER_CUT[1] / 2,
                  rz + ROCKER_CUT[1] / 2))
    return s


def make_lid():
    x0, x1, y0, y1, z0, z1 = POD
    s = box(x0, x1, y0, y1, z1, z1 + POD_LID_T)
    for x, y in JT.pod_lid_xy():
        s = s.cut(zcyl(x, y, z1 - 1, z1 + POD_LID_T + 1, M3_CLEAR))
    s = s.cut(zcyl(BUTTON_XY[0], BUTTON_XY[1], z1 - 1, z1 + POD_LID_T + 1, BUTTON_HOLE_D))
    for k in range(6):                                  # vent slots over the driver and buck
        yv = -250.0 + 12.0 * k
        s = s.cut(box(x0 + 20.0, x0 + 80.0, yv, yv + 4.0, z1 - 1, z1 + POD_LID_T + 1))
    return s


if __name__ == "__main__":
    for f in (make, make_lid):
        s = f().val()
        print(f.__name__, s.isValid(), round(s.Volume()))
