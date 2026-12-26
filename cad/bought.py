"""Bought-part stand-ins from datasheet dimensions (docs/sources.md) and typical masses (g).

Every function returns a cq.Workplane in the assembly frame: envelopes plus the holes the assembly check needs.
"""
import cadquery as cq
from params import *
from geom import box, zcyl, ycyl, xcyl, cyl, hex_along

MASS_G = dict(nema=280.0, lm8uu=17.0, pulley=8.0, idler=6.0, rod=138.0, mallet_screws=2.0)


# ---------- oriented helpers (axis-aligned unit vectors) ----------
def _pt(o, U, V, W, u, v, w):
    return tuple(o[i] + u * U[i] + v * V[i] + w * W[i] for i in range(3))


def obox(o, U, V, W, u0, u1, v0, v1, w0, w1):
    a = _pt(o, U, V, W, u0, v0, w0)
    b = _pt(o, U, V, W, u1, v1, w1)
    return box(a[0], b[0], a[1], b[1], a[2], b[2])


def ocyl(o, U, V, W, u, v, w0, w1, d):
    p = _pt(o, U, V, W, u, v, w0)
    return cyl(p, W, w1 - w0, d)


# ---------- fasteners ----------
def screw(p_seat, d, L, dia, head_d, head_h):
    """Socket head screw: head behind p_seat (opposite d), shank from p_seat along d."""
    back = tuple(-v for v in d)
    return cyl(p_seat, back, head_h, head_d).union(cyl(p_seat, d, L, dia))


def insert(p_face, d):
    """M3 heat-set insert from the face point into the part along d (melt-in fit, declared)."""
    return cyl(p_face, d, M3_INSERT_L, M3_INSERT_OD).cut(cyl(p_face, d, M3_INSERT_L, 2.5))


def nut(p, d, af, h, hole):
    return hex_along(p, d, h, af).cut(cyl(p, d, h, hole))


# ---------- sheets ----------
def sheet(x0, x1, y0, y1, z0):
    return box(x0, x1, y0, y1, z0, z0 + SHEET_T)


# ---------- motion ----------
def rod(axis_pt, d_axis, L):
    return cyl(axis_pt, d_axis, L, ROD_D)


def lm8uu(c, d_axis):
    p = tuple(c[i] - d_axis[i] * LM_L / 2 for i in range(3))
    return cyl(p, d_axis, LM_L, LM_D).cut(cyl(p, d_axis, LM_L, ROD_D))


def nema(face_c, S, rot_axes):
    """NEMA17 40 mm (S16): face centre face_c, shaft direction S, rot_axes = the two axes across the face.
    Returns (body with boss, shaft)."""
    A, B = rot_axes
    back = tuple(-v for v in S)
    body = obox(face_c, A, B, back, -NEMA / 2, NEMA / 2, -NEMA / 2, NEMA / 2, 0, NEMA_L)
    for i in (-1, 1):
        for j in (-1, 1):
            body = body.cut(ocyl(face_c, A, B, back, i * NEMA_HOLE / 2, j * NEMA_HOLE / 2, 0, 4.5, 2.5))
    boss = cyl(face_c, S, NEMA_BOSS_H, NEMA_BOSS_D)
    return body.union(boss), cyl(face_c, S, NEMA_SHAFT_L, NEMA_SHAFT_D)


def pulley(hub_end, S):
    """GT2 20T pulley (S14), hub first from hub_end along S."""
    hub_l = PUL_L - PUL_FLW
    p = cyl(hub_end, S, hub_l, PUL_HUB_D)
    q = tuple(hub_end[i] + S[i] * hub_l for i in range(3))
    p = p.union(cyl(q, S, 1.0, PUL_FL))
    q1 = tuple(q[i] + S[i] * 1.0 for i in range(3))
    p = p.union(cyl(q1, S, PUL_FLW - 2.0, PUL_OD))
    q2 = tuple(q[i] + S[i] * (PUL_FLW - 1.0) for i in range(3))
    p = p.union(cyl(q2, S, 1.0, PUL_FL))
    return p.cut(cyl(hub_end, S, PUL_L, NEMA_SHAFT_D))


def idler(end, S):
    """GT2 20T toothed idler, 3 mm bore, flanges 18 x 1, overall 8.5 (S15)."""
    p = cyl(end, S, 1.0, IDL_FL)
    q1 = tuple(end[i] + S[i] * 1.0 for i in range(3))
    p = p.union(cyl(q1, S, IDL_W - 2.0, IDL_OD))
    q2 = tuple(end[i] + S[i] * (IDL_W - 1.0) for i in range(3))
    p = p.union(cyl(q2, S, 1.0, IDL_FL))
    return p.cut(cyl(end, S, IDL_W, IDL_BORE))


# ---------- switches, sensors ----------
SW_L, SW_H, SW_T = 19.8, 10.2, 6.4          # Omron SS-5GL body (S6)
SW_HOLES_U, SW_HOLE_V, SW_HOLE_D = (5.1, 14.6), 2.8, 2.35
SW_LEVER_FP, SW_LEVER_OP = 3.0, 1.5         # lever plane beyond the body face, free / operating (ASSUMED)


def microswitch(o, U, V, W):
    """Body corner o; U along the length, V towards the lever side, W through the mounting holes."""
    s = obox(o, U, V, W, 0, SW_L, 0, SW_H, 0, SW_T)
    for u in SW_HOLES_U:
        s = s.cut(ocyl(o, U, V, W, u, SW_HOLE_V, 0, SW_T, SW_HOLE_D))
    return s


def microswitch_lever(o, U, V, W, pos=SW_LEVER_FP):
    return obox(o, U, V, W, 1.5, SW_L - 1.5, SW_H + pos - 0.5, SW_H + pos, 1.2, SW_T - 1.2)


def tcrt5000(x, y, z_top):
    """TCRT5000 (S40): body 10.2 (x) x 5.8 (y), top at z_top, 7.0 tall from the reference plane, clips 1.5 below,
    4 leads 0.5 square at +-2.325 / +-1.27, 3.5 below the reference plane."""
    zr = z_top - TC_H
    body = box(x - TC_L / 2, x + TC_L / 2, y - TC_W / 2, y + TC_W / 2, zr, z_top)
    clip = box(x - 0.6, x + 0.6, y - 1.0, y + 1.0, zr - TC_CLIP, zr)
    leads = None
    for i in (-1, 1):
        for j in (-1, 1):
            l = box(x + i * TC_LEAD_X / 2 - 0.25, x + i * TC_LEAD_X / 2 + 0.25, y + j * TC_LEAD_Y / 2 - 0.25,
                    y + j * TC_LEAD_Y / 2 + 0.25, zr - 3.5, zr)
            leads = l if leads is None else leads.union(l)
    return body.union(clip), leads


def perf_strip(x0, x1, yc, z_top):
    return box(x0, x1, yc - STRIP_W / 2, yc + STRIP_W / 2, z_top - PERF_T, z_top)


def ir_beam_half(face_pt, n_out):
    """IR break-beam half (S7: 20 x 10 x 8 housing) against the outer face of a pocket side wall; n_out = +-1 (x).
    Its 5 mm lens points into the wall hole along -n_out."""
    x = face_pt[0]
    h = box(x, x + n_out * 8.0, face_pt[1] - 10.0, face_pt[1] + 10.0, face_pt[2] - 5.0, face_pt[2] + 5.0)
    return h


# ---------- air ----------
def blower():
    """9733 blower lying flat (S41 Delta BFB1012EH drawing): outlet face at x = BL_OUT_X facing +x, u = -x from the
    outlet, v = +y, thickness from BL_Z0 up. Returns (body, outlet opening keep-out)."""
    cx = BL_OUT_X - BL_CU
    x0, x1 = BL_OUT_X - BL_W, BL_OUT_X
    y0, y1 = BL_YC + BL_BOT_V, BL_YC + BL_TOP_V
    body = box(x0, x1, y0, y1, BL_Z0, BL_Z0 + BL_T)
    body = body.cut(box(x1 - 14.0, x1 + 1, y0 - 1, BL_YC - 12.0, BL_Z0 - 1, BL_Z0 + BL_T + 1))   # scroll (ASSUMED)
    body = body.cut(box(x1 - 6.0, x1, BL_YC + BL_OUT_V[0], BL_YC + BL_OUT_V[1], BL_Z0 + BL_OUT_WALL,
                        BL_Z0 + BL_T - BL_OUT_WALL))          # outlet mouth
    body = body.cut(zcyl(cx, BL_YC, BL_Z0 + BL_T - 3.0, BL_Z0 + BL_T, BL_INLET_D))   # inlet ring (recess)
    for u, v in BL_HOLES:
        body = body.cut(zcyl(cx - u, BL_YC + v, BL_Z0, BL_Z0 + BL_T, BL_HOLE_D))
    return body


def blower_hole_xy():
    cx = BL_OUT_X - BL_CU
    return [(cx - u, BL_YC + v) for u, v in BL_HOLES]


# ---------- electronics (pod) ----------
def board(x0, y0, z0, L, W, T, holes=(), hole_d=3.0):
    s = box(x0, x0 + L, y0, y0 + W, z0, z0 + T)
    for hx, hy in holes:
        s = s.cut(zcyl(x0 + hx, y0 + hy, z0, z0 + T, hole_d))
    return s


def esp32_devkit(x0, y0, z_pcb):
    """ESP32-S3-DevKitC-1 v1.1 (S17) on female headers: PCB + module/antenna + USB envelope."""
    pcb = box(x0, x0 + ESP_L, y0, y0 + ESP_W, z_pcb, z_pcb + ESP_PCB_T)
    mod = box(x0 + 4.0, x0 + 4.0 + 25.5, y0 + 3.0, y0 + ESP_W - 3.0, z_pcb + ESP_PCB_T, z_pcb + ESP_PCB_T + 3.2)
    usb = box(x0 + ESP_L - 7.0, x0 + ESP_L + 1.0, y0 + 2.0, y0 + 11.0, z_pcb + ESP_PCB_T, z_pcb + ESP_PCB_T + 3.3)
    hdr = box(x0 + 6.0, x0 + ESP_L - 2.0, y0 + 0.2, y0 + 2.6, z_pcb - 8.5, z_pcb).union(
        box(x0 + 6.0, x0 + ESP_L - 2.0, y0 + ESP_W - 2.6, y0 + ESP_W - 0.2, z_pcb - 8.5, z_pcb))
    return pcb.union(mod).union(usb).union(hdr)


def dc_jack(x_face, y, z, n_out):
    """Panel DC jack in an x-facing wall (outer face at x_face, outside = +n_out)."""
    flange = xcyl(y, z, x_face, x_face + n_out * 2.0, 15.0)
    barrel = xcyl(y, z, x_face - n_out * (POD_WALL + 14.0), x_face, 11.5)
    return flange.union(barrel)


def rocker(x_face, y, z, n_out):
    """KCD11 mini rocker (S8) in an x-facing wall."""
    bezel = box(x_face, x_face + n_out * 3.0, y - 7.5, y + 7.5, z - 6.25, z + 6.25)
    body = box(x_face - n_out * 16.0, x_face, y - (ROCKER_CUT[0] - 0.4) / 2, y + (ROCKER_CUT[0] - 0.4) / 2,
               z - (ROCKER_CUT[1] - 0.4) / 2, z + (ROCKER_CUT[1] - 0.4) / 2)
    return bezel.union(body)


def push_button(x, y, z_top_face):
    """PBS-110 7 mm push button (S9) in a horizontal panel whose top is z_top_face."""
    cap = zcyl(x, y, z_top_face, z_top_face + 6.0, 9.5)
    body = zcyl(x, y, z_top_face - POD_LID_T - 10.0, z_top_face, 6.8)
    return cap.union(body)
