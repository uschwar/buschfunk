#!/usr/bin/env python3
"""Buschfunk desk enclosure: a small wooden body milled on a 3-axis CNC router, a 3.5 mm plywood
lid, and the nest in which the inside of the body is milled.

Form
  The outer edges are 81 x 50 x 30 mm. The measures of the visible layout come from one series
  in which each number is the sum of the two before it: 5, 7, 12, 19, 31, 50, 81. Neighbours in
  that series are in the golden ratio (81/50 = 1.62, 50/31 = 1.61). Three measures were moved
  off the series by 1 mm after the first finished body: the height (30), the distance of the
  buttons from the front edge (11) and the display window (at the real display).
    top     display at the back left; two buttons in front on the right, 12 mm from the right
            and 11 mm from the front edge, 19 mm apart (key pitch), "OK" outermost for the
            right hand; antenna 12 mm from the back right corner.
    front   sound holes: 19 holes in two rings around a centre hole, at x = 31, 12 mm below the top.
    left    USB cable.  right: on/off switch in the centre of the face, between OK and antenna.

Inside
  Two storeys instead of rooms side by side: the battery lies on the lid, the board above it with
  the display against the top. The lower storey is one open room (battery, wires), 9.4 mm high
  above the lid. In the upper storey a rib, 5 mm thick and 14 mm tall, hangs from the top and
  frames the board; in front of it sit buzzer and buttons, to the right switch and antenna jack.
  Three posts carry the lid screws. The two strips between the rib and the posts in front of it
  (front left, middle) are solid in the upper storey. The rib is 5 mm thick except at the nut
  room of the Menu button, which cuts 1.3 mm into it. The lid lies in a rebate that is 0.1 mm
  deeper than the plywood is thick.

Parts, written as STL into enclosure/out/ (in the orientation of use unless said otherwise);
--step also writes them as STEP with true arcs and cylinders:
  1_body      the finished body.
  1_body_outside  the solid block with the finished outer form and all openings, but no rooms.
              Each opening is 1 mm deeper than the top (3 mm) or the wall (4 mm) it goes through.
  1_body_inside  the body with the finished outer form, lid rebate, both storeys and pilot
              holes, but no opening in the top or in the sides.
  2_lid       3.5 mm plywood, sits in the rebate (modelled where it sits), 3 small wood screws.
  3_nest      piece of 100 x 58 x 37 mm with a pocket that takes the whole body upside down, the
              body's bottom face flush with the nest's top. Modelled as it lies on the machine,
              pocket open upwards: the nest's top face is z = 0, x and y are those of the body's
              outline (0..81, 0..50). The body is turned about its long axis: x stays, y is
              mirrored (body y -> 50 - y), so the body's FRONT lies at the nest's back. Two holes
              through the floor to push the body out; they sit under the rib, where the top is
              backed by wood (positions: L["nest_push"], nest coordinates). The corners of the
              pocket are tighter than those of the body (nest_corner_r), so the block also
              fits lying on its back or standing on end for the openings in the sides.

Milling: outside first, everything outside is cut while the block is still solid:
  1. the block is screwed from below onto a base plywood, three screws in wood that is milled
     away later (positions: L["hold_screws"], at most 20 mm into the block): window, button
     holes, antenna hole, bevel, outer contour, round-over (model: 1_body_outside);
  2. openings in the sides, into the solid block: the block is wedged in 3_nest, lying on its
     back for the front, standing on end for left and right (model: 1_body_outside);
  3. upside down in 3_nest (turned about its long axis, front at the nest's back), held down by
     a plywood with a window: lid rebate, both storeys, pilot holes (model: 1_body_inside).

Coordinates: x to the right and y towards the back, seen from the FRONT; z up from the bottom
face (z = 0). Sizes in mm. Check the values marked MEASURE against your parts before milling.

Needs: Python 3 and manifold3d (pip install manifold3d). Usage: python3 enclosure/make_enclosure.py
(options: see --help). --preview also writes preview.png and drawing.png (needs matplotlib).
--step also writes the parts as .step (needs cadquery-ocp-novtk, which needs the system
library libGL) and checks each against its STL.
"""

import argparse
import math
import os
import re
import struct

# ---------------------------------------------------------------------------
# Parameters
# ---------------------------------------------------------------------------
P = dict(
    tool_d=3.175,        # router bit diameter (1/8 inch)
    inside_r=2.0,        # radius of every inside corner that is milled: larger than tool_d / 2, so
                         # the CAM can follow it and need not round a corner any further

    # Outer form
    width=81.0,
    depth=50.0,          # front to back
    height=30.0,
    corner_r=6.5,        # vertical corners, seen from above (edge_r x 1.62)
    edge_r=4.0,          # round-over of the top edges (round-over bit)
    base_chamfer=1.0,    # chamfer of the bottom edge (broken by hand after milling)
    wall=4.0,            # side walls
    top=3.0,             # wood above the rooms

    # Heltec WiFi LoRa 32 V2: PCB 50.2 x 25.5 x 1.6 mm, display up, USB end at the left wall,
    # long edge at the back wall
    pcb_l=50.2,
    pcb_w=25.5,
    pcb_t=1.6,
    pcb_clear=0.4,
    oled_h=5.0,          # MEASURE: PCB top face to the display glass (the glass touches the top)
    oled_cx=31.8,        # centre of the lit display area from the USB end (set on the first
                         # finished body)
    oled_cy=2.3,         # offset of that centre from the PCB centre line (+ = back; set likewise)
    glass_w=27.3,        # display glass; its border rests on the rim of the window
    glass_h=18.6,
    win_w=25.0,          # display window: lit area measured 24 x 12 mm plus 1 mm
    win_h=13.0,
    win_chamfer=2.5,     # 45 degree bevel around the window: frame 30 x 18 mm
    usb_w=12.0,          # opening for the Micro-USB plug body in the left wall (y)
    usb_h=8.0,           # (z)
    usb_dz=1.5,          # MEASURE: centre of the USB socket above the PCB top face
    rib=5.0,             # rib between the board and the front room (a 3 mm rib chipped off)

    # Lower storey: flat LiPo on the lid, under the board
    basin_h=9.4,         # height of the lower storey above the rebate floor; the rib ends here,
                         # 13 mm above the bottom face (lid_t + lid_recess + basin_h)
    bat_l=32.0,          # battery 803132, measured 32 x 32 x 9 mm (x); only used for the check and
    bat_w=32.0,          # (y) the preview; the room takes up to 50 x 34 x 9.5 mm
    bat_t=9.0,           # (z)

    # Two panel buttons (PBS-110, 7 mm, M7 nut) in the top
    button_d=7.0,
    button_nut_d=9.5,    # widest part of the button under the top (measured)
    button_well_d=10.0,  # room for it under the top
    button_edge=12.0,    # "OK": distance from the right edge
    button_front=11.0,   # both buttons: distance from the front edge
    button_pitch=19.0,   # "Menu" sits this far to the left of "OK"

    # Antenna: SMA bulkhead jack straight up through the top
    sma_d=6.6,
    sma_edge=12.0,       # distance from the right and from the back edge

    # On/off toggle switch (M6 thread) in the centre of the right wall, lever to the front = on.
    # Measured: the body is 13 x 8 mm and reaches 13 mm into the box (without the
    # larger washer). Its space is taken as 13 x 13 mm, so it fits either way round.
    switch_d=6.2,
    switch_body=13.0,    # (y and z)
    switch_len=13.0,     # from the inside face of the right wall

    # Passive buzzer, up to 17 mm, standing behind the front wall
    piezo_d=17.0,        # measured: 17 mm across, 4 mm thick
    piezo_t=4.0,
    sound_x=31.0,        # centre of the sound holes in the front face
    sound_z=18.0,        # 12 mm below the top
    sound_hole_d=2.0,    # 1 + 6 + 12 holes
    sound_pitch=3.4,     # distance between the rings

    # Lid
    lid_t=3.5,           # thickness of the plywood
    lid_recess=0.1,      # the rebate is this much deeper, so a plate that is a little too thick
                         # never stands proud of the bottom face
    lid_rim=3.0,         # wood around the rebate
    lid_clear=0.2,
    post_r=3.0,          # wood around a lid screw
    screw_pilot_d=1.6,   # for 2.2 mm wood screws
    screw_pilot_len=8.0,
    screw_hole_d=2.6,

    # Nest: a piece of 100 x 58 x 37 mm with a pocket for the whole body
    nest_l=100.0,
    nest_w=58.0,
    nest_h=37.0,
    nest_clear=0.1,      # gap between body and pocket on each side
    nest_corner_r=2.0,   # corners of the pocket: the tightest the bit cuts (inside_r), so the
                         # block also goes into them with its rounded top edges and its bottom edge
    nest_push_d=8.0,     # two holes through the floor to push the body out from below
    nest_push_x1=16.0,   # their x; in y they sit under the middle of the rib's long leg
    nest_push_x2=40.0,
    hold_clear=4.0,      # wood that must stay between the axis of a holding screw and every wall,
                         # rib and post
)

SEG_LEN = 0.3            # chord length for arcs and circles in the STL


# ---------------------------------------------------------------------------
# 2D outlines as point lists (counter-clockwise)
# ---------------------------------------------------------------------------

def _unit(v):
    n = math.hypot(v[0], v[1])
    return (v[0] / n, v[1] / n)


def _arc(c, r, a1, a2, ccw):
    if ccw:
        while a2 <= a1:
            a2 += 2 * math.pi
    else:
        while a2 >= a1:
            a2 -= 2 * math.pi
    n = max(2, int(abs(a2 - a1) * r / SEG_LEN) + 1)
    return [(c[0] + r * math.cos(a1 + (a2 - a1) * i / n), c[1] + r * math.sin(a1 + (a2 - a1) * i / n))
            for i in range(n + 1)]


class Path(list):
    """Outline as a point list. segs holds the same outline as true lines, arcs and circles
    (("line", a, b), ("arc", a, mid, b), ("circle", centre, r)) for the STEP export."""
    segs = ()


def filleted_polygon(pts, r):
    """Closed polygon with every corner rounded by radius r; a point (x, y, r) has its own radius."""
    radii = [q[2] if len(q) > 2 else r for q in pts]
    pts = [(q[0], q[1]) for q in pts]
    out, corners = Path(), []
    n = len(pts)
    for i in range(n):
        rr = radii[i]
        p0, p1, p2 = pts[i - 1], pts[i], pts[(i + 1) % n]
        d1 = _unit((p0[0] - p1[0], p0[1] - p1[1]))
        d2 = _unit((p2[0] - p1[0], p2[1] - p1[1]))
        half = math.acos(max(-1.0, min(1.0, d1[0] * d2[0] + d1[1] * d2[1]))) / 2
        if rr <= 0 or half < 1e-6 or abs(half - math.pi / 2) < 1e-9:
            out.append(p1)
            corners.append((p1, None, p1))
            continue
        dist = rr / math.tan(half)
        t1 = (p1[0] + d1[0] * dist, p1[1] + d1[1] * dist)
        t2 = (p1[0] + d2[0] * dist, p1[1] + d2[1] * dist)
        bis = _unit((d1[0] + d2[0], d1[1] + d2[1]))
        c = (p1[0] + bis[0] * rr / math.sin(half), p1[1] + bis[1] * rr / math.sin(half))
        ccw = (p1[0] - p0[0]) * (p2[1] - p1[1]) - (p1[1] - p0[1]) * (p2[0] - p1[0]) > 0
        out += _arc(c, rr, math.atan2(t1[1] - c[1], t1[0] - c[0]), math.atan2(t2[1] - c[1], t2[0] - c[0]), ccw)
        corners.append((t1, (c[0] - bis[0] * rr, c[1] - bis[1] * rr), t2))
    segs = []
    for i, (t1, mid, t2) in enumerate(corners):
        if mid:
            segs.append(("arc", t1, mid, t2))
        nxt = corners[(i + 1) % n][0]
        if math.hypot(nxt[0] - t2[0], nxt[1] - t2[1]) > 1e-9:
            segs.append(("line", t2, nxt))
    out.segs = segs
    return out


def rect(x, y, w, h, r):
    return filleted_polygon([(x, y), (x + w, y), (x + w, y + h), (x, y + h)], r)


def circle(x, y, d):
    out = Path(_arc((x, y), d / 2, 0.0, 2 * math.pi - 1e-9, True)[:-1])
    out.segs = [("circle", (x, y), d / 2)]
    return out


# ---------------------------------------------------------------------------
# Layout: every position is derived here, for the solids, the checks and the drawing
# ---------------------------------------------------------------------------

def layout(p):
    W, D, H, wl = p["width"], p["depth"], p["height"], p["wall"]
    L = dict(W=W, D=D, H=H)
    L["x0"], L["x1"], L["y0"], L["y1"] = wl, W - wl, wl, D - wl      # inside faces of the walls
    L["zc"] = H - p["top"]                                           # ceiling
    L["z_lid"] = p["lid_t"] + p["lid_recess"]                        # floor of the rebate: the lid lies against it
    L["z_rib"] = L["z_lid"] + p["basin_h"]                           # lower end of the rib

    # board room: back left, against the left wall (USB) and the back wall
    c = p["pcb_clear"]
    L["bx0"], L["bx1"] = wl, wl + p["pcb_l"] + 2 * c
    L["by1"] = D - wl
    L["by0"] = L["by1"] - p["pcb_w"] - 2 * c
    L["pcb_x"], L["pcb_y"] = L["bx0"] + c, L["by0"] + c
    L["pcb_top"] = L["zc"] - p["oled_h"]
    L["glass"] = (L["pcb_x"] + p["oled_cx"], L["pcb_y"] + p["pcb_w"] / 2)
    L["oled"] = (L["glass"][0], L["glass"][1] + p["oled_cy"])
    L["usb"] = (L["pcb_y"] + p["pcb_w"] / 2, L["pcb_top"] + p["usb_dz"])          # (y, z)

    # rib: along the front edge of the board, with a short return at its right end
    L["rib_y0"] = L["by0"] - p["rib"]
    L["rib_x1"] = L["bx1"] + p["rib"]
    L["stub_y1"] = D / 2

    # controls
    L["ok"] = (W - p["button_edge"], p["button_front"])
    L["menu"] = (L["ok"][0] - p["button_pitch"], L["ok"][1])
    L["sma"] = (W - p["sma_edge"], D - p["sma_edge"])
    L["switch"] = (D / 2, H / 2)                                                  # (y, z)

    # sound holes (x, z): centre, ring of 6, ring of 12 (turned by 15 degrees: no hole at the very top)
    polar = [(0.0, 0.0)] + [(p["sound_pitch"], 60.0 * k) for k in range(6)] \
        + [(2 * p["sound_pitch"], 15.0 + 30.0 * k) for k in range(12)]
    L["sound"] = [(p["sound_x"] + r * math.cos(math.radians(a)), p["sound_z"] + r * math.sin(math.radians(a)))
                  for r, a in polar]

    # lid screws: front left corner, and front and back between the buttons and beside the board
    q = wl + p["post_r"] + 0.5
    mid = (L["menu"][0] + L["ok"][0]) / 2
    L["screws"] = [(q, q), (mid, q), (mid, D - q)]

    # battery: under the board, behind the front left post
    L["bat"] = (L["x0"] + 0.5, L["y1"] - 0.5 - p["bat_w"])

    # milling step 1: the block is screwed from below onto a base plywood. The screws sit
    # in wood that is milled away in the last step (upper storey): one in the board room at the
    # back left, one in the front room, one in the room on the right. Rounded to 0.5 mm.
    def half(v):
        return round(2 * v) / 2
    L["hold_screws"] = [(half(L["bx0"] + 8), half(L["by1"] - 8)),
                        (half((L["screws"][0][0] + L["screws"][1][0]) / 2), half((L["y0"] + L["rib_y0"]) / 2)),
                        (half((L["rib_x1"] + L["x1"]) / 2), half(D / 2))]

    # nest, push-out holes in NEST coordinates. The body lies in the nest upside down, turned
    # about its long axis: x stays, y is mirrored (body y -> D - y), the body's front lies at the
    # nest's back. The holes sit under the middle of the rib's long leg: there the top is backed
    # by the full height of the rib.
    L["nest_push"] = [(x, D - (L["rib_y0"] + L["by0"]) / 2) for x in (p["nest_push_x1"], p["nest_push_x2"])]
    return L


def check(p, L):
    """Plausibility checks of the layout; returns a list of problems."""
    errs = []
    D, H = L["D"], L["H"]
    front_room = L["rib_y0"] - L["y0"]
    if front_room < p["piezo_t"] + 1:
        errs.append("buzzer does not fit in front of the board: depth too small or piezo_t too large")
    if L["rib_y0"] - (L["menu"][1] + p["button_well_d"] / 2) < -p["rib"] + 1.2:
        errs.append("button nut cuts through the rib: move the buttons forward (button_front)")
    if L["menu"][0] - p["button_well_d"] / 2 < p["sound_x"] + p["piezo_d"] / 2 + 1:
        errs.append("buzzer and the left button collide")
    if L["rib_x1"] > L["x1"] - p["button_well_d"]:
        errs.append("no room to the right of the board: width too small")
    if p["edge_r"] >= p["corner_r"]:
        errs.append("edge_r must be smaller than corner_r")
    if p["inside_r"] < p["tool_d"] / 2 + 0.2:
        errs.append("inside_r must be at least 0.2 mm larger than the radius of the router bit")
    if min(p["nest_l"] - L["W"], p["nest_w"] - D) / 2 - p["nest_clear"] < 3:
        errs.append("nest too small: 3 mm of wood must remain around the pocket (nest_l, nest_w)")
    if p["nest_h"] - H < 4:
        errs.append("nest too low: 4 mm of floor must remain under the pocket (nest_h)")
    if not p["inside_r"] <= p["nest_corner_r"] <= p["corner_r"] + p["nest_clear"]:
        errs.append("nest_corner_r must lie between inside_r and corner_r + nest_clear")
    if p["nest_push_d"] < p["tool_d"] + 1:
        errs.append("nest_push_d is too small for the router bit")

    # stack: battery, foam, board
    if L["z_lid"] + p["bat_t"] > L["z_rib"]:
        errs.append("battery is higher than the lower storey: raise basin_h")
    if L["pcb_top"] - p["pcb_t"] - 3.5 - L["z_rib"] < 2:
        errs.append("no room for foam between battery and board: raise height")
    if p["bat_l"] > L["bx1"] - L["x0"] - 1:
        errs.append("battery too long for the room under the board")
    if p["bat_w"] > L["y1"] - L["screws"][0][1] - p["post_r"] - 1:
        errs.append("battery too wide: it would sit on the front left post")

    # display window: glass must rest on the rim, the bevel must stay on the flat top
    gx, gy = L["glass"]
    ox, oy = L["oled"]
    rim = min(gx + p["glass_w"] / 2 - ox - p["win_w"] / 2, ox - p["win_w"] / 2 - gx + p["glass_w"] / 2,
              gy + p["glass_h"] / 2 - oy - p["win_h"] / 2, oy - p["win_h"] / 2 - gy + p["glass_h"] / 2)
    # 0.4 mm: the glass overlaps the back edge of the window by 0.5 mm only. It is held by the
    # board, not by the rim.
    if rim < 0.4:
        errs.append("display glass does not rest on the rim of the window (%.1f mm): reduce win_w / win_h" % rim)
    if p["win_chamfer"] > p["top"] - 0.5:
        errs.append("win_chamfer must leave 0.5 mm of the top")
    if oy + p["win_h"] / 2 + p["win_chamfer"] > D - p["edge_r"] - 0.5:
        errs.append("display frame runs into the rounded back edge")

    # openings in the walls
    uy, uz = L["usb"]
    if uz + p["usb_h"] / 2 > H - 2 or uz - p["usb_h"] / 2 < L["z_rib"]:
        errs.append("USB opening too close to the top or below the board")
    sy, sz = L["switch"]
    sw = p["switch_body"] / 2
    if not (L["z_lid"] + sw < sz < L["zc"] - sw):
        errs.append("switch does not fit between lid and top")
    if L["sma"][1] - 5.5 < sy + sw or L["ok"][1] + p["button_well_d"] / 2 > sy - sw:
        errs.append("switch collides with the antenna jack or the OK button")
    hole_r = p["sound_hole_d"] / 2
    if min(z for x, z in L["sound"]) - hole_r < L["z_lid"] + 1 or \
            max(z for x, z in L["sound"]) + hole_r > min(L["zc"], H - p["edge_r"]):
        errs.append("sound holes leave the flat part of the front or do not open into the front room")
    web = min(math.hypot(a[0] - b[0], a[1] - b[1]) for i, a in enumerate(L["sound"])
              for b in L["sound"][:i]) - p["sound_hole_d"]
    if web < 1.2:
        errs.append("sound holes too close together (%.1f mm of wood): raise sound_pitch" % web)
    return errs


# ---------------------------------------------------------------------------
# Geometry kernels: build() describes the parts once; MeshKernel turns that into triangle meshes
# (STL, checks, pictures), StepKernel into exact solids with true arcs and cylinders (STEP)
# ---------------------------------------------------------------------------

class MeshKernel:
    def __init__(self):
        import manifold3d
        import numpy as np
        self.m3, self.np = manifold3d, np

    @staticmethod
    def segs(d):
        return max(24, int(math.pi * d / SEG_LEN))

    # 2D
    def shape(self, path):
        return self.m3.CrossSection([self.np.array(path, dtype=float)])

    def add(self, *shapes):
        return self.m3.CrossSection.batch_boolean(list(shapes), self.m3.OpType.Add)

    def sub(self, a, b):
        return a - b

    def common(self, a, b):
        return a ^ b

    def offset(self, shape, d):
        return shape.offset(d, self.m3.JoinType.Round, 2.0, self.segs(2 * abs(d)))

    # 3D
    def prism(self, shape, z0, z1):
        return shape.extrude(z1 - z0).translate((0, 0, z0))

    def prism_x(self, path, x0, x1):
        """Outline given in (y, z), extruded along x."""
        to_x = self.np.array([[0, 0, 1, 0], [1, 0, 0, 0], [0, 1, 0, 0]], dtype=float)   # (u, v, w) -> (w, u, v)
        return self.prism(self.shape(path), x0, x1).transform(to_x)

    def frustum(self, path0, z0, path1, z1):
        t = 0.01
        return self.m3.Manifold.batch_hull([self.prism(self.shape(path0), z0 - t, z0),
                                            self.prism(self.shape(path1), z1, z1 + t)])

    def cyl_z(self, x, y, d, z0, z1, n=0):
        return self.m3.Manifold.cylinder(z1 - z0, d / 2, d / 2, n or self.segs(d)).translate((x, y, z0))

    def cyl_x(self, y, z, d, x0, x1):
        return self.m3.Manifold.cylinder(x1 - x0, d / 2, d / 2, self.segs(d)).rotate((0, 90, 0)).translate((x0, y, z))

    def cyl_y(self, x, z, d, y0, y1):
        return self.m3.Manifold.cylinder(y1 - y0, d / 2, d / 2, self.segs(d)).rotate((-90, 0, 0)).translate((x, y0, z))

    def box(self, x0, y0, z0, x1, y1, z1):
        return self.m3.Manifold.cube((x1 - x0, y1 - y0, z1 - z0)).translate((x0, y0, z0))

    def shell(self, W, D, H, R, Rt, ch):
        """Block with rounded vertical corners, rounded top edges and a chamfered bottom edge:
        hull of four corner pieces (chamfered foot, cylinder, torus quarter)."""
        M, n = self.m3.Manifold, self.segs(2 * R)
        ring = self.m3.CrossSection.circle(Rt, n).translate((R - Rt, 0)).revolve(n)
        pieces = []
        for cx, cy in ((R, R), (W - R, R), (W - R, D - R), (R, D - R)):
            c = M.cylinder(ch, R - ch, R, n) + M.cylinder(H - Rt - ch, R, R, n).translate((0, 0, ch)) \
                + ring.translate((0, 0, H - Rt))
            pieces.append(c.translate((cx, cy, 0)))
        return M.batch_hull(pieces)

    def union(self, solids):
        return self.m3.Manifold.batch_boolean(list(solids), self.m3.OpType.Add)

    def cut(self, solid, tools):
        return solid - self.union(tools)


class StepKernel:
    """The same operations on exact solids (OpenCascade through the package cadquery-ocp)."""

    def __init__(self):
        import importlib
        self._mods = {}
        self._import = importlib.import_module

    def __getattr__(self, name):
        # OpenCascade classes by name: BRepAlgoAPI_Cut lives in OCP.BRepAlgoAPI, gp_Pnt in OCP.gp
        if name.startswith("_"):
            raise AttributeError(name)
        mod = "OCP." + name.split("_")[0]
        if mod not in self._mods:
            self._mods[mod] = self._import(mod)
        return getattr(self._mods[mod], name)

    def _wire(self, path, to3d=lambda u, v: (u, v, 0.0)):
        def pnt(q):
            return self.gp_Pnt(*to3d(q[0], q[1]))

        def arc(a, m, b):
            return self.BRepBuilderAPI_MakeEdge(self.GC_MakeArcOfCircle(pnt(a), pnt(m), pnt(b)).Value()).Edge()

        mk = self.BRepBuilderAPI_MakeWire()
        for seg in path.segs:
            if seg[0] == "line":
                mk.Add(self.BRepBuilderAPI_MakeEdge(pnt(seg[1]), pnt(seg[2])).Edge())
            elif seg[0] == "arc":
                mk.Add(arc(*seg[1:]))
            else:
                (cx, cy), r = seg[1:]
                mk.Add(arc((cx + r, cy), (cx, cy + r), (cx - r, cy)))
                mk.Add(arc((cx - r, cy), (cx, cy - r), (cx + r, cy)))
        return mk.Wire()

    def _face(self, wire, origin=(0.0, 0.0, 0.0), normal=(0.0, 0.0, 1.0)):
        """Face inside the wire on the given plane, whichever way round the wire runs."""
        plane = self.gp_Pln(self.gp_Pnt(*origin), self.gp_Dir(*normal))
        face = self.BRepBuilderAPI_MakeFace(plane, wire, True).Face()
        if self._area(face) < 0:
            face = self.BRepBuilderAPI_MakeFace(plane, self.TopoDS.Wire(wire.Reversed()), True).Face()
        return face

    def _area(self, shape):
        props = self.GProp_GProps()
        self.BRepGProp.SurfaceProperties_s(shape, props)
        return props.Mass()

    def _sub_shapes(self, shape, kind):
        out, ex = [], self.TopExp_Explorer(shape, kind)
        while ex.More():
            out.append(ex.Current())
            ex.Next()
        return out

    def _faces(self, shape):
        return [self.TopoDS.Face(q) for q in self._sub_shapes(shape, self.TopAbs_ShapeEnum.TopAbs_FACE)]

    def _edges(self, shape):
        out = []
        for q in self._sub_shapes(shape, self.TopAbs_ShapeEnum.TopAbs_EDGE):
            if not any(q.IsSame(o) for o in out):      # every edge is listed once per face
                out.append(self.TopoDS.Edge(q))
        return out

    def _ends(self, edge):
        return [self.BRep_Tool.Pnt_s(self.TopoDS.Vertex(v))
                for v in self._sub_shapes(edge, self.TopAbs_ShapeEnum.TopAbs_VERTEX)]

    def _clean(self, shape):
        u = self.ShapeUpgrade_UnifySameDomain(shape, True, True, True)
        u.Build()
        return u.Shape()

    def _op(self, op, a, b):
        r = op(a, b)
        r.Build()
        if not r.IsDone():
            raise SystemExit("STEP: boolean operation failed")
        return r.Shape()

    # 2D
    def shape(self, path):
        return self._face(self._wire(path))

    def add(self, *shapes):
        out = shapes[0]
        for q in shapes[1:]:
            out = self._op(self.BRepAlgoAPI_Fuse, out, q)
        return self._clean(out)

    def sub(self, a, b):
        return self._clean(self._op(self.BRepAlgoAPI_Cut, a, b))

    def common(self, a, b):
        return self._clean(self._op(self.BRepAlgoAPI_Common, a, b))

    def offset(self, shape, d):
        out = []
        for face in self._faces(shape):
            if len(self._sub_shapes(face, self.TopAbs_ShapeEnum.TopAbs_WIRE)) != 1:
                raise SystemExit("STEP: outline with a hole cannot be offset")
            mo = self.BRepOffsetAPI_MakeOffset(face, self.GeomAbs_JoinType.GeomAbs_Arc)
            mo.Perform(d)
            if not mo.IsDone():
                raise SystemExit("STEP: offset failed")
            out += [self._face(self.TopoDS.Wire(w))
                    for w in self._sub_shapes(mo.Shape(), self.TopAbs_ShapeEnum.TopAbs_WIRE)]
        if not out:
            raise SystemExit("STEP: outline vanished in the offset")
        return self.add(*out)

    # 3D
    def prism(self, shape, z0, z1):
        tr = self.gp_Trsf()
        tr.SetTranslation(self.gp_Vec(0, 0, z0))
        base = self.BRepBuilderAPI_Transform(shape, tr, True).Shape()
        return self.BRepPrimAPI_MakePrism(base, self.gp_Vec(0, 0, z1 - z0)).Shape()

    def prism_x(self, path, x0, x1):
        face = self._face(self._wire(path, lambda u, v: (x0, u, v)), (x0, 0.0, 0.0), (1.0, 0.0, 0.0))
        return self.BRepPrimAPI_MakePrism(face, self.gp_Vec(x1 - x0, 0, 0)).Shape()

    def frustum(self, path0, z0, path1, z1):
        ts = self.BRepOffsetAPI_ThruSections(True, True)
        ts.AddWire(self._wire(path0, lambda u, v: (u, v, z0)))
        ts.AddWire(self._wire(path1, lambda u, v: (u, v, z1)))
        ts.Build()
        return ts.Shape()

    def _cyl(self, origin, direction, d, length):
        ax = self.gp_Ax2(self.gp_Pnt(*origin), self.gp_Dir(*direction))
        return self.BRepPrimAPI_MakeCylinder(ax, d / 2, length).Shape()

    def cyl_z(self, x, y, d, z0, z1):
        return self._cyl((x, y, z0), (0, 0, 1), d, z1 - z0)

    def cyl_x(self, y, z, d, x0, x1):
        return self._cyl((x0, y, z), (1, 0, 0), d, x1 - x0)

    def cyl_y(self, x, z, d, y0, y1):
        return self._cyl((x, y0, z), (0, 1, 0), d, y1 - y0)

    def shell(self, W, D, H, R, Rt, ch):
        out = self.prism(self.shape(rect(0, 0, W, D, R)), 0, H)
        for z, make, size in ((H, self.BRepFilletAPI_MakeFillet, Rt), (0.0, self.BRepFilletAPI_MakeChamfer, ch)):
            mk = make(out)
            for edge in self._edges(out):
                if all(abs(q.Z() - z) < 1e-6 for q in self._ends(edge)):
                    mk.Add(size, edge)
            mk.Build()
            if not mk.IsDone():
                raise SystemExit("STEP: rounding the outer edges failed")
            out = mk.Shape()
        return out

    def union(self, solids):
        out = solids[0]
        for q in solids[1:]:
            out = self._op(self.BRepAlgoAPI_Fuse, out, q)
        return self._clean(out)

    def cut(self, solid, tools):
        for q in tools:
            solid = self._op(self.BRepAlgoAPI_Cut, solid, q)
        return self._clean(solid)

    # checks and output
    def problems(self, shape):
        """Empty if the shape is one valid solid."""
        n = len(self._sub_shapes(shape, self.TopAbs_ShapeEnum.TopAbs_SOLID))
        if n != 1:
            return "%d solids" % n
        return "" if self.BRepCheck_Analyzer(shape).IsValid() else "invalid solid"

    def volume(self, shape):
        props = self.GProp_GProps()
        self.BRepGProp.VolumeProperties_s(shape, props)
        return props.Mass()

    def to_mesh(self, shape, mk):
        """Triangles of the exact solid as a mesh solid of the MeshKernel mk (for the comparison)."""
        np = mk.np
        self.BRepMesh_IncrementalMesh(shape, 0.004, False, 0.05, True)
        index, verts, tris = {}, [], []
        for face in self._faces(shape):
            loc = self.TopLoc_Location()
            tri = self.BRep_Tool.Triangulation_s(face, loc)
            if tri is None:
                raise SystemExit("STEP: face without triangles")
            trsf = loc.Transformation()
            ids = []
            for i in range(1, tri.NbNodes() + 1):
                q = tri.Node(i).Transformed(trsf)
                key = (round(q.X(), 5), round(q.Y(), 5), round(q.Z(), 5))
                if key not in index:
                    index[key] = len(verts)
                    verts.append(key)
                ids.append(index[key])
            flip = face.Orientation() == self.TopAbs_Orientation.TopAbs_REVERSED
            for i in range(1, tri.NbTriangles() + 1):
                a, b, c = (ids[k - 1] for k in tri.Triangle(i).Get())
                if len({a, b, c}) == 3:
                    tris.append((a, c, b) if flip else (a, b, c))
        g = mk.m3.Mesh(vert_properties=np.array(verts, dtype=np.float32), tri_verts=np.array(tris, dtype=np.uint32))
        return mk.m3.Manifold(g)

    def write_step(self, path, shape, name):
        for printer in self.Message.DefaultMessenger_s().Printers():     # no transfer statistics
            printer.SetTraceLevel(self.Message_Gravity.Message_Fail)
        self.Interface_Static.SetCVal_s("write.step.product.name", name)
        w = self.STEPControl_Writer()
        w.Transfer(shape, self.STEPControl_StepModelType.STEPControl_AsIs)
        if w.Write(path) != self.IFSelect_ReturnStatus.IFSelect_RetDone:
            raise SystemExit("STEP: could not write " + path)
        # same input, same file: drop the time stamp from the header
        with open(path) as fh:
            text = fh.read()
        text = re.sub(r"(FILE_NAME\('[^']*',\s*')[^']*'", r"\g<1>2026-01-01T00:00:00'", text, count=1)
        with open(path, "w") as fh:
            fh.write(text)


def differences(a, b):
    """Compares two mesh solids of the same part. Returns (volume that differs, thickness of the
    thickest differing piece). Arcs cut into different chords leave skins a few 1/100 mm thick; a
    feature that is missing or misplaced leaves a thick piece."""
    vol, thick = 0.0, 0.0
    for d in (a - b, b - a):
        for piece in d.decompose():
            v, area = piece.volume(), piece.surface_area()
            vol += v
            if area > 0 and v > 0.02:
                thick = max(thick, 2 * v / area)
    return vol, thick


# ---------------------------------------------------------------------------
# Solids
# ---------------------------------------------------------------------------

def build(p, L, K):
    """Returns (parts, plan): the parts to make in the order of NAMES, and the outlines of the
    two storeys (upper_milled: the upper storey without the reliefs for the PCB corners)."""
    W, D, H, e = L["W"], L["D"], L["H"], 0.5
    R, Rt, ch = p["corner_r"], p["edge_r"], p["base_chamfer"]
    ri = p["inside_r"]
    zc, zr, zl = L["zc"], L["z_rib"], L["z_lid"]

    def reachable(shape):
        """The pocket outline with every inside corner rounded to the radius ri."""
        return K.offset(K.offset(shape, -ri), ri)

    def prism(path, z0, z1):
        return K.prism(K.shape(path), z0, z1)

    shell = K.shell(W, D, H, R, Rt, ch)

    # --- rooms (milled from below, in the nest)
    x0, x1, y0, y1 = L["x0"], L["x1"], L["y0"], L["y1"]
    inner = K.shape(rect(x0, y0, x1 - x0, y1 - y0, R - p["wall"]))
    pr = p["post_r"]
    (ax, ay), (bx, by), (cx, cy) = L["screws"]
    posts = K.add(
        K.shape(filleted_polygon([(0, 0), (ax + pr, 0), (ax + pr, ay + pr, pr), (0, ay + pr)], 0)),
        K.shape(filleted_polygon([(bx - pr, 0), (bx + pr, 0), (bx + pr, by + pr, pr), (bx - pr, by + pr, pr)], 0)),
        K.shape(filleted_polygon([(L["bx1"], D), (L["bx1"], cy - pr), (cx + pr, cy - pr, pr), (cx + pr, D)], 0)))
    rr = p["rib"] / 2           # the end of the rib is a half circle
    rib = K.shape(filleted_polygon([(0, L["rib_y0"]), (L["rib_x1"], L["rib_y0"]), (L["rib_x1"], L["stub_y1"], rr),
                                    (L["bx1"], L["stub_y1"], rr), (L["bx1"], L["by0"]), (0, L["by0"])], 0))
    wells = K.add(K.shape(circle(*L["menu"], p["button_well_d"])), K.shape(circle(*L["ok"], p["button_well_d"])))
    # The strips between the rib and the two posts in front of it (front left, middle) are too
    # narrow to be worth milling: in the upper storey they stay wood and join post and rib.
    # Below, the posts stand free as before (the battery lies close to the front left one).
    # The middle strip ends flush with the end of the rib.
    bridge = K.add(K.shape(rect(0, 0, ax + pr, L["rib_y0"], 0)),
                   K.shape(rect(bx - pr, 0, min(bx + pr, L["rib_x1"]) - (bx - pr), L["rib_y0"], 0)))
    lower = reachable(K.sub(inner, posts))
    upper_milled = reachable(K.common(K.add(K.sub(K.sub(K.sub(inner, posts), rib), bridge), wells), inner))
    k = ri / math.sqrt(2)       # relief for the square corners of the PCB
    upper = K.add(upper_milled, *[K.shape(circle(qx + sx * k, qy + sy * k, 2 * ri))
                           for qx, qy, sx, sy in ((L["bx0"], L["by0"], 1, 1), (L["bx1"], L["by0"], -1, 1),
                                                  (L["bx1"], L["by1"], -1, -1), (L["bx0"], L["by1"], 1, -1))])

    m = p["lid_rim"]
    cuts = [K.prism(lower, -e, zr), K.prism(upper, -e, zc),
            prism(rect(m, m, W - 2 * m, D - 2 * m, R - m), -e, zl)]
    for x, y in L["screws"]:
        cuts.append(K.cyl_z(x, y, p["screw_pilot_d"], zl - e, zl + p["screw_pilot_len"]))

    inside = K.cut(shell, cuts)     # outer form and rooms, no openings

    def openings(t):
        """Everything that is cut from outside; t is how far each cut reaches beyond the top or
        the wall it goes through."""
        ox, oy = L["oled"]
        ww, wh, wc = p["win_w"], p["win_h"], p["win_chamfer"]
        win = rect(ox - ww / 2, oy - wh / 2, ww, wh, ri)
        g = wc + e                  # the bevel, continued to e above the top
        # from above
        out = [prism(win, zc - t, H + e),
               K.frustum(win, H - wc, rect(ox - ww / 2 - g, oy - wh / 2 - g, ww + 2 * g, wh + 2 * g, ri + g), H + e),
               K.cyl_z(*L["menu"], p["button_d"], zc - t, H + e), K.cyl_z(*L["ok"], p["button_d"], zc - t, H + e),
               K.cyl_z(*L["sma"], p["sma_d"], zc - t, H + e)]
        # from the sides
        for x, z in L["sound"]:
            out.append(K.cyl_y(x, z, p["sound_hole_d"], -e, p["wall"] + t))
        uy, uz = L["usb"]
        usb = rect(uy - p["usb_w"] / 2, uz - p["usb_h"] / 2, p["usb_w"], p["usb_h"], max(ri, 2.0))
        out.append(K.prism_x(usb, -e, p["wall"] + t))
        out.append(K.cyl_x(*L["switch"], p["switch_d"], W - p["wall"] - t, W + e))
        return out

    body = K.cut(shell, cuts + openings(e))
    # Milling steps 1 and 2: the solid block with the outer form and all openings. Each opening is
    # 1 mm deeper than the wood it goes through, so hollowing the block later breaks through.
    body_outside = K.cut(shell, openings(1.0))

    # --- lid, where it sits: against the floor of the rebate
    c = p["lid_clear"]
    lid = K.cut(prism(rect(m + c, m + c, W - 2 * (m + c), D - 2 * (m + c), R - m - c), zl - p["lid_t"], zl),
                [K.cyl_z(x, y, p["screw_hole_d"], -e, zl + e) for x, y in L["screws"]])

    # --- nest (last milling step): the finished outside goes upside down into the pocket,
    # the bottom face flush with the nest's top, and the inside is milled. The nest's top is
    # z = 0. The body is turned about its long axis: x stays, y is mirrored (body y -> D - y),
    # so the body's front lies at the nest's back (the pocket is symmetric: mark the front).
    # The pocket is a plain prism: the rounded top edges of the body stand on its flat floor.
    # Its corners are tighter than the body's: the walls locate the body, the corners stay free.
    # Two holes through the floor to push the body out, under the rib (see layout()).
    nl, nw, nh, nc = p["nest_l"], p["nest_w"], p["nest_h"], p["nest_clear"]
    nest = K.cut(prism(rect((W - nl) / 2, (D - nw) / 2, nl, nw, 3.0), -nh, 0),
                 [prism(rect(-nc, -nc, W + 2 * nc, D + 2 * nc, p["nest_corner_r"]), -H, e)]
                 + [K.cyl_z(x, y, p["nest_push_d"], -nh - e, -H + e) for x, y in L["nest_push"]])

    return (body, body_outside, inside, lid, nest), dict(lower=lower, upper=upper, upper_milled=upper_milled)


def milling_problems(p, L, parts, plan, K, report=None):
    """Checks on the finished mesh solids, level by level as the router sees them: a bit that is
    a little thicker than the real one (half way between tool_d / 2 and inside_r) must reach
    everything that is to be milled away, so no inside corner and no slot is too tight. The
    body must also go into the nest, the openings of 1_body_outside must reach the rooms, and
    the holding screws must sit in wood that is milled away, clear of everything that stays;
    each push-out hole of the nest must lie under the closed top, with wood behind it at its
    centre. Not checked, because they are drilled: sound holes, pilot holes and the holes in the lid."""
    m3, np = K.m3, K.np
    body, body_outside, inside, _, nest = parts
    r = (p["tool_d"] / 2 + p["inside_r"]) / 2
    zc, zr, lt = L["zc"], L["z_rib"], L["z_lid"]      # lt: depth of the rebate
    world = m3.CrossSection.circle(500.0, 720)
    pilots = K.add(*[K.shape(circle(x, y, p["screw_pilot_d"] + 0.2)) for x, y in L["screws"]])
    # body seen from the left: x becomes the height, so the USB opening is sliced like a pocket
    side = body.transform(np.array([[0, 1, 0, 0], [0, 0, 1, 0], [1, 0, 0, 0]], dtype=float))
    wl = p["wall"] + 1.0
    within_walls = K.shape(rect(wl, wl, L["W"] - 2 * wl, L["D"] - 2 * wl, 0))

    def pocket(solid, z):
        """What is milled out of the solid at the height z, inside its outer outline."""
        sl = solid.slice(z)
        return sl.hull() - sl

    levels = [
        ("body, lid rebate", pocket(inside, lt / 2)),
        ("body, lower storey", pocket(inside, (lt + zr) / 2) - pilots),
        ("body, upper storey", pocket(inside, (zr + zc) / 2)),
        ("body, window and holes in the top", pocket(body, zc + 0.2) ^ within_walls),   # not the USB opening
        ("body, USB opening", pocket(side, p["wall"] / 2)),
        ("nest, pocket", pocket(nest, -L["H"] / 2)),
        ("nest, push-out holes", pocket(nest, -(L["H"] + p["nest_h"]) / 2)),
    ]
    errs = []
    for name, away in levels:
        if away.area() < 1:
            errs.append("%s: nothing found to mill (the check itself is broken)" % name)
            continue
        reach = away.offset(-r, m3.JoinType.Round, 2.0, 96).offset(r, m3.JoinType.Round, 2.0, 96)
        spots = [q for q in (away - reach).decompose() if q.area() > 0.01]
        if report is not None:
            report.append("%-34s %7.0f mm2 to mill, %d places out of reach" % (name, away.area(), len(spots)))
        if spots:
            errs.append("%s: the router bit cannot reach %s" % (name, ", ".join(
                "%.2f mm2 at %.1f / %.1f" % (q.area(), (q.bounds()[0] + q.bounds()[2]) / 2,
                                             (q.bounds()[1] + q.bounds()[3]) / 2) for q in spots[:8])))
    in_nest = body_outside.rotate((180, 0, 0)).translate((0, L["D"], 0))     # upside down, bottom face at z = 0
    hit = (nest ^ in_nest).volume()
    if hit > 0.5:
        errs.append("the body collides with the nest (%.1f mm3)" % hit)
    left = ((body_outside ^ inside) - body).volume()      # wood that hollowing the block would leave in an opening
    if left > 0.05:
        errs.append("an opening of 1_body_outside does not reach the rooms (%.2f mm3 left)" % left)
    for x, y in L["hold_screws"]:
        if (K.shape(circle(x, y, 2 * p["hold_clear"])) - plan["upper_milled"]).area() > 0.01:
            errs.append("holding screw at %g / %g is closer than %g mm to a wall, the rib or a post"
                        % (x, y, p["hold_clear"]))
    # Push-out holes of the nest, seen in body coordinates (the body is turned about its long
    # axis: y -> D - y). Each must lie wholly under the flat, closed top (no window, bevel or
    # hole, and 3 mm away from them), and at its centre the top must be backed by wood up from
    # the rooms (rib or wall).
    top_face = body_outside.slice(L["H"] - 0.01)
    for x, yn in L["nest_push"]:
        y = L["D"] - yn
        if (K.shape(circle(x, y, p["nest_push_d"])) - top_face).area() > 0.01:
            errs.append("push-out hole of the nest at %g / %g lies under an opening or the edge of the top" % (x, yn))
        if (K.shape(circle(x, y, 1.0)) ^ plan["upper"]).area() > 0.001:
            errs.append("push-out hole of the nest at %g / %g has no wood behind the top at its centre" % (x, yn))
        air = 0.0
        while air < 10.0 and (K.shape(circle(x, y, p["nest_push_d"] + 2 * (air + 0.05))) - top_face).area() <= 0.01:
            air += 0.05
        if 0 < air < 3.0:
            errs.append("push-out hole of the nest at %g / %g is only %.2f mm from an opening or the edge of the top"
                        % (x, yn, air))
        if report is not None:
            report.append("nest, push-out hole at %g / %g (body %g / %g): %.2f mm to the nearest opening or edge of the flat top"
                          % (x, yn, x, y, air))
    return errs


def fittings(p, L, K):
    """Nominal sizes of the parts that go in, as mesh solids: for the collision check and the preview."""
    box, cyl_x, cyl_y, cyl_z, union, Manifold = K.box, K.cyl_x, K.cyl_y, K.cyl_z, K.union, K.m3.Manifold
    W, H, zc = L["W"], L["H"], L["zc"]
    fit = {}
    px, py, pt = L["pcb_x"], L["pcb_y"], L["pcb_top"]
    gx, gy = L["glass"]
    fit["board"] = union([box(px, py, pt - p["pcb_t"], px + p["pcb_l"], py + p["pcb_w"], pt),
                          box(px + 2, py + 2, pt - p["pcb_t"] - 3.5, px + p["pcb_l"] - 2, py + p["pcb_w"] - 2, pt)])
    fit["glass"] = box(gx - p["glass_w"] / 2, gy - p["glass_h"] / 2, pt, gx + p["glass_w"] / 2, gy + p["glass_h"] / 2, zc)
    bx_, by_ = L["bat"]
    fit["battery"] = box(bx_, by_, L["z_lid"], bx_ + p["bat_l"], by_ + p["bat_w"], L["z_lid"] + p["bat_t"])
    fit["buzzer"] = cyl_y(p["sound_x"], p["sound_z"], p["piezo_d"], p["wall"], p["wall"] + p["piezo_t"])
    sy, sz = L["switch"]
    xi = W - p["wall"]
    sw = p["switch_body"] / 2
    fit["switch"] = union([box(xi - p["switch_len"], sy - sw, sz - sw, xi, sy + sw, sz + sw), cyl_x(sy, sz, 6.0, xi, W + 5),
                           Manifold.cylinder(2.0, 4.6, 4.6, 6).rotate((0, 90, 0)).translate((W, sy, sz))])
    lever = Manifold.cylinder(10.5, 1.3, 1.6, 24).rotate((0, 90 - 14, 0)).translate((W + 4.5, sy, sz))
    fit["lever"] = lever
    for name in ("menu", "ok"):
        x, y = L[name]
        fit[name] = union([cyl_z(x, y, 7.0, H - 17.5, H), cyl_z(x, y, p["button_nut_d"], zc - 2.5, zc)])
        fit[name + "_bezel"] = cyl_z(x, y, 9.6, H, H + 1.5)
        fit[name + "_cap"] = cyl_z(x, y, 6.2, H + 1.5, H + 5.0)
    x, y = L["sma"]
    fit["sma"] = union([cyl_z(x, y, 6.35, zc - 2, H + 8.5), cyl_z(x, y, 9.2, zc - 2, zc, 6),
                        cyl_z(x, y, 4.5, zc - 13, zc - 2), cyl_z(x, y, 9.2, H, H + 2.2, 6)])
    fit["antenna"] = union([cyl_z(x, y, 8.0, H + 2.5, H + 12), cyl_z(x, y, 10.0, H + 12, H + 58)])
    return fit


def switch_air(p, L, body, K):
    """Smallest distance between the space of the switch and the wood around it (not the wall
    it is mounted in), to 0.05 mm; 5 if nothing is nearer than that."""
    (sy, sz), xi, sw = L["switch"], L["W"] - p["wall"], p["switch_body"] / 2
    air = 0.0
    while air < 5.0:
        a = air + 0.05
        grown = K.box(xi - p["switch_len"] - a, sy - sw - a, sz - sw - a, xi, sy + sw + a, sz + sw + a)
        if (body ^ grown).volume() > 0.01:
            break
        air = a
    return air


def collisions(body, fit):
    """Volume shared by the wood and a fitting, or by two fittings; all must be empty."""
    hidden = ("board", "glass", "battery", "buzzer", "switch", "menu", "ok", "sma")
    out = []
    for i, a in enumerate(hidden):
        v = (body ^ fit[a]).volume()
        if v > 0.05:
            out.append("%s cuts %.1f mm3 into the wood" % (a, v))
        for b in hidden[:i]:
            v = (fit[a] ^ fit[b]).volume()
            if v > 0.05:
                out.append("%s and %s overlap by %.1f mm3" % (a, b, v))
    return out


def mesh(m):
    g = m.to_mesh()
    return g.vert_properties[:, :3], g.tri_verts


def write_stl(path, m, name):
    v, t = mesh(m)
    with open(path, "wb") as fh:
        fh.write(name.encode().ljust(80, b" ")[:80])
        fh.write(struct.pack("<I", len(t)))
        for a, b, c in t:
            A, B, C = v[a], v[b], v[c]
            u = (B[0] - A[0], B[1] - A[1], B[2] - A[2])
            w = (C[0] - A[0], C[1] - A[1], C[2] - A[2])
            n = (u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0])
            ln = math.sqrt(n[0] ** 2 + n[1] ** 2 + n[2] ** 2) or 1.0
            fh.write(struct.pack("<12fH", n[0] / ln, n[1] / ln, n[2] / ln, *A, *B, *C, 0))


# ---------------------------------------------------------------------------
# Pictures
# ---------------------------------------------------------------------------

def render(parts, az, el, px_per_mm=4.0, size=(110, 90), smooth=2):
    """Orthographic z-buffer image of the parts (Lambert shading), returns an RGB array."""
    import numpy as np
    a, e = math.radians(az), math.radians(-el)   # el > 0: seen from above
    # view space (left-handed): x right, y up, z away from the camera. The parts (right-handed)
    # use z up and y to the back, so swap y and z: seen from the front at az = 0. The swap mirrors
    # the triangle winding, hence the flipped normal below.
    swap = np.array([[1, 0, 0], [0, 0, 1], [0, 1, 0]])
    ry = np.array([[math.cos(a), 0, math.sin(a)], [0, 1, 0], [-math.sin(a), 0, math.cos(a)]])
    rx = np.array([[1, 0, 0], [0, math.cos(e), -math.sin(e)], [0, math.sin(e), math.cos(e)]])
    rot = rx @ ry @ swap
    s = px_per_mm * smooth
    w, h = int(size[0] * s), int(size[1] * s)
    img = np.ones((h, w, 3))
    zbuf = np.full((h, w), np.inf)
    light = np.array([-0.4, 0.6, -0.7])
    light /= np.linalg.norm(light)
    allv = np.vstack([mesh(m)[0] for m, _ in parts]) @ rot.T
    centre = (allv.min(0) + allv.max(0)) / 2
    for m, colour in parts:
        v, t = mesh(m)
        q = v @ rot.T - centre
        sx = q[:, 0] * s + w / 2
        sy = h / 2 - q[:, 1] * s
        for a_, b_, c_ in t:
            P0, P1, P2 = q[a_], q[b_], q[c_]
            n = np.cross(P1 - P0, P2 - P0)
            ln = np.linalg.norm(n)
            if ln == 0 or n[2] < 0:      # facing away from the camera (mirrored winding)
                continue
            shade = 0.35 + 0.65 * max(0.0, float(np.dot(-n / ln, light)))
            xs = np.array([sx[a_], sx[b_], sx[c_]])
            ys = np.array([sy[a_], sy[b_], sy[c_]])
            x0, x1 = max(int(xs.min()), 0), min(int(xs.max()) + 1, w - 1)
            y0, y1 = max(int(ys.min()), 0), min(int(ys.max()) + 1, h - 1)
            if x1 < x0 or y1 < y0:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            d = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
            if abs(d) < 1e-12:
                continue
            l0 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / d
            l1 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / d
            l2 = 1 - l0 - l1
            inside = (l0 >= -1e-6) & (l1 >= -1e-6) & (l2 >= -1e-6)
            z = l0 * P0[2] + l1 * P1[2] + l2 * P2[2]
            sub = zbuf[y0:y1 + 1, x0:x1 + 1]
            mask = inside & (z < sub)
            sub[mask] = z[mask]
            img[y0:y1 + 1, x0:x1 + 1][mask] = np.array(colour) * shade
    return img.reshape(h // smooth, smooth, w // smooth, smooth, 3).mean(axis=(1, 3))


WOOD, PLY, JIG = (0.80, 0.63, 0.44), (0.72, 0.56, 0.38), (0.78, 0.78, 0.70)
BLACK, STEEL, BRASS = (0.16, 0.16, 0.17), (0.72, 0.73, 0.75), (0.80, 0.66, 0.30)
KEY_RED, KEY_GREEN = (0.80, 0.16, 0.12), (0.15, 0.62, 0.25)
GREEN, BLUE, GREY = (0.20, 0.42, 0.30), (0.45, 0.55, 0.70), (0.55, 0.55, 0.55)


def preview(path, parts, fit):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    body, body_outside, body_inside, lid, nest = parts
    outside = [(body, WOOD), (fit["glass"], BLACK), (fit["menu_bezel"], STEEL), (fit["ok_bezel"], STEEL),
               (fit["menu_cap"], KEY_RED), (fit["ok_cap"], KEY_GREEN), (fit["sma"], BRASS), (fit["antenna"], BLACK),
               (fit["switch"], STEEL), (fit["lever"], STEEL)]
    inside = [(body, WOOD), (fit["board"], GREEN), (fit["glass"], BLACK), (fit["battery"], BLUE),
              (fit["buzzer"], BLACK), (fit["switch"], STEEL), (fit["menu"], GREY), (fit["ok"], GREY),
              (fit["sma"], BRASS)]

    def flip(items):
        return [(m.rotate((0, 180, 0)), c) for m, c in items]

    # the body as it lies in the nest: upside down, turned over about its long axis
    in_nest = body_inside.rotate((180, 0, 0)).translate((0, body.bounding_box()[4], 0))
    views = [("Von vorne rechts", outside, 28, 30, (122, 114), 4.0),
             ("Von vorne links", outside, -32, 22, (122, 114), 4.0),
             ("Von oben", outside, 0, 90, (122, 114), 4.0),
             ("Von hinten rechts", outside, 150, 28, (122, 114), 4.0),
             ("Von unten, leer", flip([(body, WOOD)]), 18, 58, (116, 84), 4.0),
             ("Von unten, eingebaut (ohne Schaumstoff)", flip(inside), 18, 58, (116, 84), 4.0),
             ("Block, aussen fertig (1_body_outside), und Deckel",
              [(body_outside, WOOD), (lid.translate((95, 0, 0)), PLY)], 24, 36, (232, 168), 2.0),
             ("Nest leer und mit Gehäuse, innen gefräst",
              [(nest, JIG), (nest.translate((0, -72, 0)), JIG), (in_nest.translate((0, -72, 0)), WOOD)],
              24, 50, (232, 168), 2.0)]
    fig, axs = plt.subplots(2, 4, figsize=(18, 8), gridspec_kw=dict(height_ratios=[114, 84]))
    for ax, (title, items, az, el, size, scale) in zip(axs.flat, views):
        ax.imshow(render(items, az, el, px_per_mm=scale, size=size))
        ax.set_title(title, fontsize=11)
        ax.set_axis_off()
    fig.tight_layout()
    fig.savefig(path, dpi=100)
    plt.close(fig)


def drawing(path, p, L, plan):
    """Dimensioned views: top, rooms, section through the display, front, right and left."""
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.patches import Circle, Polygon

    W, D, H = L["W"], L["D"], L["H"]
    ink, soft, gold, wood = "#222222", "#888888", "#b8860b", "#dcb98a"
    fig = plt.figure(figsize=(16, 9.6))
    rows = fig.add_gridspec(2, 1, height_ratios=[D + 30, H + 30], hspace=0.10, left=0.02, right=0.98,
                            top=0.95, bottom=0.05)
    upper = rows[0].subgridspec(1, 3, width_ratios=[W + 34, W + 34, D + 64], wspace=0.04)
    lower = rows[1].subgridspec(1, 3, width_ratios=[W + 34, D + 34, D + 34], wspace=0.04)

    def axes(cell, w, h, title, right=17):
        ax = fig.add_subplot(cell)
        ax.set_aspect("equal")
        ax.set_xlim(-17, w + right)
        ax.set_ylim(-17, h + 9)
        ax.set_axis_off()
        ax.set_title(title, fontsize=12)
        return ax

    def poly(ax, pts, **kw):
        kw.setdefault("fill", False)
        kw.setdefault("ec", ink)
        kw.setdefault("lw", 1.4)
        ax.add_patch(Polygon(pts, closed=True, **kw))

    def circ(ax, x, y, d, **kw):
        kw.setdefault("fill", False)
        kw.setdefault("ec", ink)
        kw.setdefault("lw", 1.2)
        ax.add_patch(Circle((x, y), d / 2, **kw))

    def dim(ax, a, b, off, vertical=False):
        """Dimension line between a and b on one axis, at the position off on the other axis."""
        pa, pb = ((off, a), (off, b)) if vertical else ((a, off), (b, off))
        ax.annotate("", pa, pb, arrowprops=dict(arrowstyle="<->", color=soft, lw=0.8, shrinkA=0, shrinkB=0))
        label = ("%.1f" % abs(b - a)).rstrip("0").rstrip(".").replace(".", ",")
        if vertical:
            ax.text(off - 1.2, (a + b) / 2, label, ha="right", va="center", fontsize=9, color=ink, rotation=90)
        else:
            ax.text((a + b) / 2, off + 1.0, label, ha="center", va="bottom", fontsize=9, color=ink)

    def note(ax, text, at, to, **kw):
        kw.setdefault("fontsize", 9)
        kw.setdefault("va", "center")
        ax.annotate(text, at, to, arrowprops=dict(arrowstyle="-", color=soft, lw=0.7), **kw)

    def side_outline(w):
        c, r = p["base_chamfer"], p["edge_r"]
        return filleted_polygon([(c, 0, 0), (w - c, 0, 0), (w, c, 0), (w, H, r), (0, H, r), (0, c, 0)], 0)

    ox, oy = L["oled"]
    c = p["win_chamfer"]
    gxl = L["menu"][0]

    # --- top
    ax = axes(upper[0], W, D, "Von oben")
    poly(ax, rect(0, 0, W, D, p["corner_r"]))
    ax.plot([gxl, gxl], [-3, D + 3], color=gold, lw=1.0, ls="--")
    ax.plot([gxl + 6, W + 3], [D / 2, D / 2], color=gold, lw=1.0, ls="-.")
    poly(ax, rect(ox - p["win_w"] / 2 - c, oy - p["win_h"] / 2 - c, p["win_w"] + 2 * c, p["win_h"] + 2 * c,
                  p["inside_r"] + c), lw=1.0)
    poly(ax, rect(ox - p["win_w"] / 2, oy - p["win_h"] / 2, p["win_w"], p["win_h"], p["inside_r"]),
         fill=True, fc="#333333")
    for name, label in (("menu", "Menü"), ("ok", "OK")):
        circ(ax, *L[name], 9.6)
        circ(ax, *L[name], 6.2, fill=True, fc="#2e9e45" if name == "ok" else "#c8371e")
        ax.text(L[name][0], L[name][1] - 6.0, label, ha="center", va="top", fontsize=9)
    circ(ax, *L["sma"], 9.2)
    circ(ax, *L["sma"], 6.35, fill=True, fc="#c9a84c")
    ax.text(L["sma"][0], L["sma"][1] - 6.0, "Antenne", ha="center", va="top", fontsize=9)
    ax.text(ox + p["win_w"] / 2 + c - 1.5, oy - p["win_h"] / 2 - c - 1.5,
            "Display, Rahmen %g × %g" % (p["win_w"] + 2 * c, p["win_h"] + 2 * c), ha="right", va="top", fontsize=9)
    dim(ax, 0, gxl, -6)
    dim(ax, gxl, L["ok"][0], -6)
    dim(ax, L["ok"][0], W, -6)
    dim(ax, 0, W, -12)
    dim(ax, 0, L["ok"][1], W + 9, vertical=True)
    dim(ax, L["ok"][1], L["sma"][1], W + 9, vertical=True)
    dim(ax, L["sma"][1], D, W + 9, vertical=True)
    dim(ax, 0, D, -5, vertical=True)

    # --- rooms, seen from above through the top
    ax = axes(upper[1], W, D, "Innen (von oben durch die Decke gesehen)")
    poly(ax, rect(0, 0, W, D, p["corner_r"]), fill=True, fc=wood)
    for q in plan["lower"]:
        poly(ax, q, fill=True, fc="#f0dcc0", lw=0.8)
    for q in plan["upper"]:
        poly(ax, q, fill=True, fc="white", lw=1.0)
    px, py = L["pcb_x"], L["pcb_y"]
    poly(ax, rect(px, py, p["pcb_l"], p["pcb_w"], 0), ec="#2f6b4a", lw=1.6)
    bx_, by_ = L["bat"]
    poly(ax, rect(bx_, by_, p["bat_l"], p["bat_w"], 2), ec="#4a6fa5", lw=1.2, ls="--")
    poly(ax, rect(p["sound_x"] - p["piezo_d"] / 2, p["wall"], p["piezo_d"], p["piezo_t"], 0), fill=True, fc="#555555", lw=0.8)
    sy = L["switch"][0]
    poly(ax, rect(W - p["wall"] - p["switch_len"], sy - p["switch_body"] / 2, p["switch_len"], p["switch_body"], 0),
         fill=True, fc="#b8babd", lw=0.8)
    for name in ("menu", "ok", "sma"):
        circ(ax, *L[name], p["button_nut_d"] if name != "sma" else 9.2, lw=0.8)
        circ(ax, *L[name], 7.0 if name != "sma" else 6.35, fill=True, fc="#999999" if name != "sma" else "#c9a84c", lw=0.8)
    for x, y in L["screws"]:
        circ(ax, x, y, p["screw_pilot_d"], fill=True, fc=ink, lw=0.5)
    for x, y in L["hold_screws"]:       # holding screws in wood that is milled away
        ax.plot([x - 1.6, x + 1.6], [y - 1.6, y + 1.6], color="#b03030", lw=1.2)
        ax.plot([x - 1.6, x + 1.6], [y + 1.6, y - 1.6], color="#b03030", lw=1.2)
    ax.text(px + p["pcb_l"] / 2 - 4, py + p["pcb_w"] / 2 + 5, "Board", ha="center", va="center", fontsize=10, color="#2f6b4a")
    ax.text(px + p["pcb_l"] / 2 - 4, py + p["pcb_w"] / 2 - 3, "Akku (darunter)", ha="center", va="center", fontsize=9,
            color="#4a6fa5")
    note(ax, "Summer", (p["sound_x"], p["wall"] + 2), (p["sound_x"] - 16, -9), ha="center")
    note(ax, "Rippe", (22, (L["rib_y0"] + L["by0"]) / 2), (-13, 14), ha="center")
    note(ax, "3 Pfosten\nmit Schraube", (L["screws"][1][0], L["screws"][1][1]), (L["screws"][1][0] - 12, -11), ha="center")
    note(ax, "Schalter", (W - p["wall"] - 4, sy), (W + 3, sy), ha="left")
    note(ax, "Antenne", (L["sma"][0], L["sma"][1] + 3), (W + 3, L["sma"][1] + 6), ha="left")
    note(ax, "USB", (p["wall"], L["usb"][0]), (-13, L["usb"][0]), ha="center")
    note(ax, "Tasten", (L["ok"][0], L["ok"][1] - 4), (W + 3, 3), ha="left")

    # --- section through the display, seen from the right
    ax = axes(upper[2], D, H, "Schnitt durch das Display (vorne ist links)", right=47)
    ax.set_ylim(-17 - (D - H) / 2, H + 9 + (D - H) / 2)
    cut = dict(fill=True, fc=wood, ec=ink, lw=1.2)
    zc, zr, lt, wl = L["zc"], L["z_rib"], L["z_lid"], p["wall"]     # lt: floor of the rebate
    wy0, wy1 = oy - p["win_h"] / 2, oy + p["win_h"] / 2
    r, ch, m = p["edge_r"], p["base_chamfer"], p["lid_rim"]
    front_top = _arc((r, H - r), r, math.pi, math.pi / 2, False)
    back_top = _arc((D - r, H - r), r, math.pi / 2, 0, False)
    poly(ax, [(ch, 0), (m, 0), (m, lt), (wl, lt), (wl, zc), (wy0, zc), (wy0, H - c), (wy0 - c, H)] + front_top[::-1]
         + [(0, ch)], **cut)
    poly(ax, [(D - ch, 0), (D, ch)] + back_top[::-1] + [(wy1 + c, H), (wy1, H - c), (wy1, zc), (D - wl, zc),
                                                         (D - wl, lt), (D - m, lt), (D - m, 0)], **cut)
    poly(ax, [(L["rib_y0"], zr), (L["by0"], zr), (L["by0"], zc), (L["rib_y0"], zc)], **cut)
    lc, lz = m + p["lid_clear"], lt - p["lid_t"]
    poly(ax, [(lc, lz), (D - lc, lz), (D - lc, lt), (lc, lt)], fill=True, fc="#c8a271", ec=ink, lw=1.0)
    pt, gy = L["pcb_top"], L["glass"][1]
    poly(ax, rect(py, pt - p["pcb_t"], p["pcb_w"], p["pcb_t"], 0), fill=True, fc="#2f6b4a", lw=0.8)
    poly(ax, rect(gy - p["glass_h"] / 2, pt + 1.5, p["glass_h"], zc - pt - 1.5, 0), fill=True, fc="#333333", lw=0.8)
    poly(ax, rect(by_, lt, p["bat_w"], p["bat_t"], 0), fill=True, fc="#7f95b8", lw=0.8)
    foam0, foam1 = lt + p["bat_t"], pt - p["pcb_t"] - 3.5
    poly(ax, rect(py + 2, foam0, p["pcb_w"] - 4, foam1 - foam0, 0), fill=True, fc="#e8e2d0", lw=0.6, hatch="...")
    poly(ax, rect(wl, p["sound_z"] - p["piezo_d"] / 2, p["piezo_t"], p["piezo_d"], 0), fill=True, fc="#555555", lw=0.8)
    for z, x, label in ((H - 1.2, D - 3, "Decke %g mm, Fenster mit Fase" % p["top"]), ((pt + 1.5 + zc) / 2, gy + 6, "Display-Glas"),
                        (pt - p["pcb_t"] / 2, D - wl - 2, "Platine"), ((foam0 + foam1) / 2, D - wl - 6, "Schaumstoff"),
                        (lt + p["bat_t"] / 2, D - wl - 2, "Akku"), (lt / 2, D - wl - 2, "Deckel %s mm Sperrholz" % ("%g" % p["lid_t"]).replace(".", ","))):
        note(ax, label, (x, z), (D + 6, z))
    note(ax, "Summer", (wl + p["piezo_t"] / 2, p["sound_z"] - 4), (wl + 2, -9), ha="center")
    note(ax, "Rippe", ((L["rib_y0"] + L["by0"]) / 2, zr + 2), (L["rib_y0"] + 4, -9), ha="center")
    dim(ax, 0, H, -5, vertical=True)
    dim(ax, 0, D, H + 5)

    # --- front
    ax = axes(lower[0], W, H, "Von vorne")
    poly(ax, side_outline(W))
    for x, z in L["sound"]:
        circ(ax, x, z, p["sound_hole_d"], fill=True, fc="#333333", lw=0.5)
    ax.plot([p["sound_x"], p["sound_x"]], [-3, H + 3], color=gold, lw=1.0, ls="--")
    ax.plot([-3, W + 3], [p["sound_z"], p["sound_z"]], color=gold, lw=1.0, ls="--")
    dim(ax, 0, p["sound_x"], -6)
    dim(ax, p["sound_x"], W, -6)
    dim(ax, 0, p["sound_z"], W + 9, vertical=True)
    dim(ax, p["sound_z"], H, W + 9, vertical=True)
    ax.text(p["sound_x"] + 11, p["sound_z"] - 3, "%d Schalllöcher Ø %g" % (len(L["sound"]), p["sound_hole_d"]),
            ha="left", va="top", fontsize=9)

    # --- right (front is on the left)
    ax = axes(lower[1], D, H, "Von rechts (vorne ist links)")
    poly(ax, side_outline(D))
    sy, sz = L["switch"]
    ax.plot([sy, sy], [-3, H + 3], color=gold, lw=1.0, ls="-.")
    circ(ax, sy, sz, 9.2, fill=True, fc="white")
    circ(ax, sy, sz, 6.0, fill=True, fc="#b8babd")
    ax.text(sy, sz - 6.5, "Schalter (Hebel nach vorne = EIN)", ha="center", va="top", fontsize=9)
    dim(ax, 0, sy, -6)
    dim(ax, sy, D, -6)
    dim(ax, 0, sz, D + 9, vertical=True)
    dim(ax, sz, H, D + 9, vertical=True)

    # --- left (front is on the right)
    ax = axes(lower[2], D, H, "Von links (vorne ist rechts)")
    poly(ax, side_outline(D))
    uy, uz = D - L["usb"][0], L["usb"][1]
    poly(ax, rect(uy - p["usb_w"] / 2, uz - p["usb_h"] / 2, p["usb_w"], p["usb_h"], 2.0), fill=True, fc="#333333")
    ax.text(uy, uz - p["usb_h"] / 2 - 1.5, "USB %g × %g" % (p["usb_w"], p["usb_h"]), ha="center", va="top", fontsize=9)
    dim(ax, 0, uy, -6)
    dim(ax, uy, D, -6)
    dim(ax, 0, uz, D + 9, vertical=True)

    fig.text(0.5, 0.012, "Masse in mm.   Gestrichelt: goldener Schnitt (50 | 31 und 19 | 12).   "
             "Strichpunkt: Mitte der rechten Seite, Höhe des Schalters.   "
             "Rote Kreuze (innen): Halteschrauben beim Fräsen.",
             ha="center", fontsize=10, color=gold)
    fig.savefig(path, dpi=100)
    plt.close(fig)


NAMES = ("1_body", "1_body_outside", "1_body_inside", "2_lid", "3_nest")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for k, v in P.items():
        ap.add_argument("--" + k, type=type(v), default=v)
    ap.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "out"))
    ap.add_argument("--preview", action="store_true", help="also write preview.png and drawing.png (needs matplotlib)")
    ap.add_argument("--step", action="store_true", help="also write the parts as .step (needs cadquery-ocp-novtk)")
    a = vars(ap.parse_args())
    out_dir, want_preview, want_step, p = a.pop("out"), a.pop("preview"), a.pop("step"), a
    L = layout(p)
    errs = check(p, L)
    if errs:
        raise SystemExit("layout problem: " + "; ".join(errs))
    os.makedirs(out_dir, exist_ok=True)

    K = MeshKernel()
    parts, plan = build(p, L, K)
    report = []
    errs = milling_problems(p, L, parts, plan, K, report)
    if errs:
        raise SystemExit("cannot be milled: " + "; ".join(errs))
    plan = {k: v.to_polygons() for k, v in plan.items()}
    fit = fittings(p, L, K)
    errs = collisions(parts[0], fit)
    if errs:
        raise SystemExit("parts do not fit: " + "; ".join(errs))
    for m, name in zip(parts, NAMES):
        if m.status().name != "NoError" or m.genus() < 0 or len(m.decompose()) != 1:
            raise SystemExit("%s: invalid solid (%s, %d pieces)" % (name, m.status(), len(m.decompose())))
        write_stl(os.path.join(out_dir, name + ".stl"), m, "Buschfunk " + name)
        x0, y0, z0, x1, y1, z1 = m.bounding_box()
        print("%-14s %5.1f x %5.1f x %5.1f mm, %4.0f cm3, %6d triangles"
              % (name, x1 - x0, y1 - y0, z1 - z0, m.volume() / 1000, m.num_tri()))

    if want_step:
        S = StepKernel()
        for m, solid, name in zip(parts, build(p, L, S)[0], NAMES):
            err = S.problems(solid)
            if err:
                raise SystemExit("%s.step: %s" % (name, err))
            vol, thick = differences(m, S.to_mesh(solid, K))
            if vol > 0.002 * m.volume() or thick > 0.03:
                raise SystemExit("%s.step differs from the STL: %.1f mm3, up to %.2f mm thick" % (name, vol, thick))
            S.write_step(os.path.join(out_dir, name + ".step"), solid, "Buschfunk " + name)
            print("%-14s .step written, %.2f cm3, differs from the STL by %.1f mm3 (skins up to %.3f mm)"
                  % (name, S.volume(solid) / 1000, vol, thick))

    print("edges      %g : %g : %g  (ratios %.3f and %.3f, golden ratio 1.618)"
          % (L["W"], L["D"], L["H"], L["W"] / L["D"], L["D"] / L["H"]))
    print("top        window %.2f / %.2f, menu %g / %g, ok %g / %g, antenna %g / %g"
          % (*L["oled"], *L["menu"], *L["ok"], *L["sma"]))
    print("left       usb y %.2f, z %.2f      right: switch y %g, z %g" % (*L["usb"], *L["switch"]))
    print("lid screws " + ", ".join("%g / %g" % s for s in L["screws"]))
    print("hold screws " + ", ".join("%g / %g" % s for s in L["hold_screws"])
          + "  (from below, at most 20 mm into the block)")
    print("switch     space %g x %g x %g mm behind the right wall, nearest wood %.2f mm away"
          % (p["switch_len"], p["switch_body"], p["switch_body"], switch_air(p, L, parts[0], K)))
    print("sound x/z  " + "  ".join("%.1f/%.1f" % s for s in L["sound"]))
    print("milling    checked with a bit of %.2f mm (real bit %g mm, inside corners R %g):"
          % (p["tool_d"] / 2 + p["inside_r"], p["tool_d"], p["inside_r"]))
    for line in report:
        print("           " + line)
    if want_preview:
        preview(os.path.join(out_dir, "preview.png"), parts, fit)
        drawing(os.path.join(out_dir, "drawing.png"), p, L, plan)
        print("preview.png and drawing.png written")


if __name__ == "__main__":
    main()
