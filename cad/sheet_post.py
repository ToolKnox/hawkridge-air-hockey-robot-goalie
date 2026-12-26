"""Sheet post (x6): stands on the floor sheet and carries the playfield between the walls and the sensor bridges.
Canonical at x = y = 0 (translated to POSTS). Printed foot down."""
from params import *
from geom import zcyl


def make():
    s = zcyl(0, 0, FLOOR_TOP, FLOOR_TOP + 3.0, POST_FOOT_D)
    s = s.union(zcyl(0, 0, FLOOR_TOP + 2.5, SEAT_Z, POST_D))
    return s.cut(zcyl(0, 0, FLOOR_TOP + 3.0, SEAT_Z - 3.0, POST_D - 2 * 2.4))


if __name__ == "__main__":
    s = make().val()
    print(s.isValid(), round(s.Volume()))
