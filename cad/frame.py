"""Shared profile builders for the table frame (walls and rails), built in 'side orientation':
u = distance across the frame member (x for the side members), s = along it (y), z up.
End members are built the same way and swapped onto the ends with swap_xy() (reflection in the plane x = y).
"""
import cadquery as cq
from params import *
from geom import box, zcyl


def swap_xy(shape):
    """Reflect in the plane x = y: (x, y, z) -> (y, x, z)."""
    return shape.mirror(mirrorPlane=(1, -1, 0), basePointVector=(0, 0, 0))


def wall(u_in, u_out, u_edge, s0, s1, boss_u, boss_s, end_ribs=True):
    """Hollow U wall: deck (sheet seat on top at SEAT_Z), inner skin on the floor sheet, outer skin to the desk,
    ribs at both ends and through every boss; the ribs step down to the desk outside the floor-sheet edge."""
    s = box(u_in, u_out, s0, s1, DECK_Z0, SEAT_Z)
    s = s.union(box(u_in, u_in + SKIN, s0, s1, FLOOR_TOP, DECK_Z0 + 0.5))
    s = s.union(box(u_out - SKIN, u_out, s0, s1, DESK_Z, DECK_Z0 + 0.5))

    def rib(a, b):
        r = box(u_in, u_edge + 0.6, a, b, FLOOR_TOP, DECK_Z0 + 0.5)
        return r.union(box(u_edge + 0.6 - 0.5, u_out - SKIN + 0.5, a, b, DESK_Z, DECK_Z0 + 0.5))
    if end_ribs:
        s = s.union(rib(s0, s0 + SKIN)).union(rib(s1 - SKIN, s1))
    for sb in boss_s:
        s = s.union(rib(sb - SKIN / 2, sb + SKIN / 2))
        s = s.union(zcyl(boss_u, sb, DECK_Z0 - BOSS_DEPTH, DECK_Z0 + 0.5, BOSS_D))
    for sb in boss_s:
        s = s.cut(zcyl(boss_u, sb, SEAT_Z - M3_INSERT_DEPTH, SEAT_Z, M3_INSERT_HOLE))
    return s


def rail(u_in, u_step, u_out, s0, s1, screw_s, screw_u, insert_s=(), insert_u=None, solid_s=(), hollow=True):
    """Rail on the sheet edge: lip over the sheet (underside RAIL_LIP_Z) and an outer part on the deck (SEAT_Z),
    hollowed from below between solid bosses; M3 clearance + 4 mm counterbore at screw_s, insert pilots at insert_s."""
    step = u_step
    s = box(u_in, step, s0, s1, RAIL_LIP_Z, RAIL_H).union(box(step, u_out, s0, s1, SEAT_Z, RAIL_H))
    if hollow:
        pocket = box(u_in + 4.0, u_out - RAIL_HOLLOW_WALL, s0 + RAIL_HOLLOW_WALL, s1 - RAIL_HOLLOW_WALL,
                     SEAT_Z - 1.0, RAIL_H - 3.0)
        for a, b in solid_s:
            pocket = pocket.cut(box(u_in, u_out, a, b, SEAT_Z - 1.0, RAIL_H))
        s = s.cut(pocket)
        for sb in screw_s:
            s = s.union(zcyl(screw_u, sb, SEAT_Z, RAIL_H, 8.0).intersect(box(step, u_out, s0, s1, SEAT_Z, RAIL_H)))
        for sb in insert_s:
            s = s.union(zcyl(insert_u, sb, RAIL_LIP_Z, RAIL_H, 8.5).intersect(box(u_in, step, s0, s1, RAIL_LIP_Z,
                                                                                    RAIL_H)))
    for sb in screw_s:
        s = s.cut(zcyl(screw_u, sb, SEAT_Z - 1, RAIL_H, M3_CLEAR)).cut(zcyl(screw_u, sb, RAIL_H - 4.0, RAIL_H, M3_CBORE))
    for sb in insert_s:
        s = s.cut(zcyl(insert_u, sb, RAIL_H - M3_INSERT_DEPTH, RAIL_H, M3_INSERT_HOLE))
    return s
