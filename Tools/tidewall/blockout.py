#!/usr/bin/env python3
"""Tidewall graybox: turns the layout in docs/maps/TIDEWALL.md into 3D blockout boxes.

The top-down shapes come from docs/maps/tidewall/make_diagrams.py where that table has them
(solids, cover, drums); heights, walls, stairs and the Shift's moving parts are added here from
the doc's text (section 2.3 callouts, 6.1 sequence, 7.1 metrics). Output is
Content/Data/Blockout/Tidewall.json, which USGBlockoutSubsystem builds at runtime on the
Tidewall map, identically on the server and every client.

Map space is metres: x west->east (0..140), y north (ocean) -> south (city), z up, 0 = hall floor.
Unreal: X = x * 100, Y = y * 100, Z = z * 100 (so facing east from the West spawn, the ocean is on
the left). West-half pieces are listed once and mirrored across x = 70.

    python3 Tools/tidewall/blockout.py          # writes the JSON
    python3 Tools/tidewall/blockout.py --stats  # also prints counts per kind
"""
import importlib.util
import json
import math
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "Content", "Data", "Blockout", "Tidewall.json")
W = 140.0

spec = importlib.util.spec_from_file_location(
    "tidewall_diagrams", os.path.join(ROOT, "docs", "maps", "tidewall", "make_diagrams.py"))
D = importlib.util.module_from_spec(spec)
spec.loader.exec_module(D)

# Level heights (doc 2.2).
U, G, F, DOCK, S, T, L, BR = 7.0, 3.5, 0.0, -2.0, -1.5, -4.0, -2.5, -1.0
SLAB = 0.3      # floor thickness
WALL_T = 0.5    # wall thickness, centred on its line
PARAPET = 1.0

# Colours per level, as in the layout diagrams (doc 2.1), plus movers and water.
COLOR = {
    "U": "#9cc0e6", "G": "#c3aee6", "F": "#dcdcdc", "D": "#b9d3a8", "S": "#ecd49e", "T": "#86b9b5",
    "L": "#6fa7a2", "wall": "#b8b4aa", "solid": "#8f8b82", "cover": "#a58f6b", "stair": "#e0e0d4",
    "roof": "#c9c5bb", "mover": "#e8a33d", "water": "#2f6fb0", "landmark": "#5a6470",
}

boxes = []      # every piece; see emit()
openings = []   # every wall opening: (axis, plane, a, b, z_bottom, z_top, wall_z0, wall_z1); see add_structure_details()
points = {}     # named route points (metres)


def mirror_x(x, w):
    return W - x - w


def emit(kind, x, y, z0, w, h, z1, color, mirror, name="", mover=None, shape="box", collide=True, ramp=None,
         station=None, surface=None):
    """Add a box (and its mirror twin). x, y, w, h in metres; z0..z1 bottom..top."""
    def one(xx, side, mv, rp):
        b = {"kind": kind, "x": xx, "y": y, "w": w, "h": h, "z0": z0, "z1": z1, "color": color,
             "shape": shape, "collide": collide, "side": side}
        if name:
            b["name"] = name + ("" if side == "C" else ("_W" if side == "W" else "_E"))
        if mv:
            b["mover"] = mv
        if rp:
            b["ramp"] = rp
        if station:
            b["station"] = station
        if surface:
            b["surface"] = surface
        boxes.append(b)
    if mirror:
        one(x, "W", mover, ramp)
        mr = None
        if ramp:
            mr = dict(ramp)
            mr["rise"] = {"+x": "-x", "-x": "+x"}.get(ramp["rise"], ramp["rise"])
        mv = None
        if mover:
            mv = dict(mover)
            mv["offset"] = [-mover["offset"][0], mover["offset"][1], mover["offset"][2]]
        one(mirror_x(x, w), "E", mv, mr)
    else:
        one(x, "C", mover, ramp)


def floor(x, y, w, h, z, lvl, mirror=True, holes=(), **kw):
    for (rx, ry, rw, rh) in subtract([(x, y, w, h)], holes):
        emit("roof" if lvl == "roof" else "floor", rx, ry, z - SLAB, rw, rh, z, COLOR[lvl], mirror, **kw)


def block(x, y, w, h, z0, z1, color, mirror=True, kind="solid", **kw):
    emit(kind, x, y, z0, w, h, z1, color, mirror, **kw)


def subtract(rects, holes):
    """Axis-aligned rectangle difference, 2D: (x, y, w, h) lists."""
    out = list(rects)
    for (hx, hy, hw, hh) in holes:
        nxt = []
        for (x, y, w, h) in out:
            x1, y1, hx1, hy1 = x + w, y + h, hx + hw, hy + hh
            if hx >= x1 or hx1 <= x or hy >= y1 or hy1 <= y:
                nxt.append((x, y, w, h))
                continue
            if hy > y:
                nxt.append((x, y, w, hy - y))
            if hy1 < y1:
                nxt.append((x, hy1, w, y1 - hy1))
            my0, my1 = max(y, hy), min(y1, hy1)
            if hx > x:
                nxt.append((x, my0, hx - x, my1 - my0))
            if hx1 < x1:
                nxt.append((hx1, my0, x1 - hx1, my1 - my0))
        out = [r for r in nxt if r[2] > 1e-6 and r[3] > 1e-6]
    return out


def wall_x(x, y0, y1, z0, z1, gaps=(), mirror=True, color=COLOR["wall"], kind="wall"):
    """Wall in the plane x = const from y0..y1; gaps are (ya, yb, za, zb) openings."""
    for (a, b, c, d) in gaps:
        for xx in ([x, W - x] if mirror else [x]):
            openings.append(("x", xx, a, b, c, d, z0, z1))
    for (yy, zz, ww, hh) in subtract([(y0, z0, y1 - y0, z1 - z0)], [(a, c, b - a, d - c) for (a, b, c, d) in gaps]):
        emit(kind, x - WALL_T / 2, yy, zz, WALL_T, ww, zz + hh, color, mirror)


def wall_y(y, x0, x1, z0, z1, gaps=(), mirror=True, color=COLOR["wall"], kind="wall"):
    """Wall in the plane y = const from x0..x1; gaps are (xa, xb, za, zb) openings."""
    for (a, b, c, d) in gaps:
        for (aa, bb) in ([(a, b), (W - b, W - a)] if mirror else [(a, b)]):
            openings.append(("y", y, aa, bb, c, d, z0, z1))
    for (xx, zz, ww, hh) in subtract([(x0, z0, x1 - x0, z1 - z0)], [(a, c, b - a, d - c) for (a, b, c, d) in gaps]):
        emit(kind, xx, y - WALL_T / 2, zz, ww, WALL_T, zz + hh, color, mirror)


def ramp(x, y, w, h, z_low, z_high, rise, mirror=True, color=COLOR["stair"], **kw):
    """Stair or ramp as a tilted slab. rise: direction the surface climbs ('+x', '-x', '+y', '-y')."""
    run = w if rise in ("+x", "-x") else h
    slope = math.degrees(math.atan2(z_high - z_low, run))
    assert slope <= 40.0, f"ramp at ({x}, {y}) is {slope:.1f} deg; the walkable limit is 44"
    emit("ramp", x, y, z_low, w, h, z_high, color, mirror,
         ramp={"rise": rise, "thickness": SLAB, "slopeDeg": round(slope, 2)}, **kw)


def mover(group, offset, t0, duration):
    """A piece the Shift moves: Calm position as given, Surge position = + offset (metres).
    t0 and duration are seconds relative to the Shift (T 0), doc 6.1."""
    return {"group": group, "offset": offset, "t0": t0, "duration": duration}


# ---------------------------------------------------------------------------
# Floors
# West half (mirrored).
floor(0, 22, 16, 36, F, "F", name="SpawnHall")                       # Gatehouse / Intake
floor(16, 36, 4, 6, F, "F")                                           # spawn -> Annex door passage
floor(16, 26, 3, 2, F, "F")                                           # dock-steps landing
floor(20, 20, 20, 32, F, "F", holes=[(32, 48, 4, 4)], name="Annex")   # hole: Annex stair down to Sluice Room
floor(40, 20, 28, 4, F, "F")                                          # dead strip behind the hall's north wall
floor(22, 22, 18, 12, G, "G", name="Mezz")
floor(10, 9, 52, 3, U, "U", name="Catwalk")
floor(34, 3, 8, 6, U, "U", name="WinchHouse")
floor(34, 12, 10, 6, U, "U", name="Apron")
# Winch Stair landings. The tower is 8.5 m deep (y 0.5-9) so each landing is 1.65 m clear of the walls;
# at 8 m they were 1.35 m and the player-sized navmesh could not turn on them.
floor(42, 0.5, 6, 1.9, 1.0, "U")
floor(42, 7.1, 6, 1.9, 4.0, "U")
floor(42, 0.5, 6, 1.9, U, "U")
floor(42, 2.4, 3, 3.1, U, "U")                                        # top landing to the Winch House door
wall_y(5.5, 42, 44.75, U, U + PARAPET)                                # its open edge over flight 2
floor(61, 17, 2, 7, G, "G")                                           # North Stairs +3.5 landing
floor(28, 52, 14, 10, S, "S", name="SluiceRoom")
floor(14, 62, 18, 10, T, "T")                                         # tunnel segment 1
floor(32, 65, 20, 10, T, "T")                                         # tunnel segment 2
# -2.5 m walkways are solid down to the channel floor.
for (x, y, w, h) in [(14, 70, 18, 2), (32, 73, 20, 2), (31, 70, 3, 5), (10, 62, 4, 10), (36, 65, 4, 2)]:
    block(x, y, w, h, T, L, COLOR["L"], kind="floor")
block(54, 59.1, 3, 1.8, T, DOCK, COLOR["T"], kind="floor")            # basin stair landing (-2)
# Centre (listed once).
floor(16, 0, 108, 20, DOCK, "D", mirror=False, holes=[(64, 9, 12, 7)], name="Dock")
floor(68, 20, 4, 4, F, "F", mirror=False)                             # North Door foyer
floor(68.5, 17, 3, 3, U, "U", mirror=False)                           # North Stairs top landing
floor(40, 24, 60, 28, F, "F", mirror=False, name="PumpHall")
floor(52, 52, 36, 4, F, "F", mirror=False, name="BasinRim")
floor(52, 56, 36, 24, T, "T", mirror=False, name="Basin")
floor(40, 24, 60, 3.4, G, "G", mirror=False, name="Gallery")
floor(66, 27.4, 8, 2.6, G, "G", mirror=False, name="Booth")
floor(62, 2, 16, 15, U, "U", mirror=False, holes=[(64, 7, 12, 6)], name="CraneDeck")

# ---------------------------------------------------------------------------
# Stairs and ramps (doc 2.3, 7.1). All flights 3 m or wider.
ramp(12, 19, 3, 5.5, F, 3.5, "-y")                                    # Gatehouse Stair, flight 1
floor(12, 17.5, 3, 1.5, 3.5, "U")                                     #   landing
ramp(12, 12, 3, 5.5, 3.5, U, "-y")                                    #   flight 2, onto the catwalk
ramp(16, 20, 3, 6, DOCK, F, "+y")                                     # dock steps
ramp(20.5, 16.5, 4, 3.5, DOCK, F, "+y")                               # Annex dock door steps (doc 9, Q5)
# Fill under those steps (tops just below the ramp surface) so nobody can crawl beneath them.
for (fy, fh, ftop) in [(17.5, 1.0, -1.5), (18.5, 1.0, -0.9), (19.5, 0.5, -0.35)]:
    block(20.5, fy, 4, fh, DOCK, ftop, COLOR["stair"])
ramp(28, 12, 3, 10, G, U, "-y")                                       # Mezz Stair
ramp(23, 34, 3, 6, F, G, "-y")                                        # Annex stair up to the Mezz
ramp(32, 48, 4, 4, S, F, "-y")                                        # Annex stair down to the Sluice Room
ramp(36, 62, 4, 3, L, S, "-y")                                        # Sluice Room down to the Sluice Landing
ramp(36, 67, 4, 2.6, T, L, "-y")                                      # Sluice Landing steps into the channel
ramp(10, 58, 4, 4, L, F, "-y")                                        # Culvert Stair
ramp(19.5, 67.4, 3, 2.6, T, L, "+y")                                  # Ledge steps into the channel, segment 1 (between pillars)
ramp(45.5, 70.4, 3, 2.6, T, L, "+y")                                  # segment 2
ramp(54, 56, 3, 3.1, DOCK, F, "-y")                                   # basin stair, upper flight
ramp(54, 60.9, 3, 3.1, T, DOCK, "-y")                                 # basin stair, lower flight
ramp(42, 53, 10, 3, S, F, "+x")                                       # Rim Passage
ramp(45, 2.4, 3, 4.7, DOCK, 1.0, "-y")                                # Winch Stair flight 1 (from the dock)
ramp(42, 2.4, 3, 4.7, 1.0, 4.0, "+y")                                 #   flight 2
ramp(45, 2.4, 3, 4.7, 4.0, U, "-y")                                   #   flight 3, to the Winch House
ramp(63, 17, 5.5, 3, G, U, "+x")                                      # North Stairs upper flight
ramp(63, 20.5, 5.5, 3, F, G, "-x")                                    # North Stairs lower flight
ramp(66.5, 30, 3.5, 5.5, F, G, "-y")                                  # gallery stairs, Plaza -> Booth

# ---------------------------------------------------------------------------
# Walls, parapets and roofs. (x/y of the wall line, extent, z range, openings.)
# Spawn hall (roofed loading hall, 5 m).
wall_y(22, 0, 16, F, 5, gaps=[(12, 15, F, 5)])                        # north; Gatehouse Stair leaves here
wall_y(58, 0, 16, F, 5, gaps=[(10, 14, F, 5)])                        # south; Culvert Stair
wall_x(0, 22, 58, F, 5)
wall_x(16, 22, 58, F, 5, gaps=[(26, 28, F, 3), (36, 42, F, 3)])      # dock-steps door, Annex passage
floor(0, 22, 16, 36, 5.3, "roof")
# Gatehouse Stair tower outside the hall.
wall_x(12, 12, 22, F, 10)
wall_x(15, 12, 22, F, 10)
floor(12, 12, 3, 10, 10.3, "roof")
# Annex passage and dock-steps landing.
wall_y(36, 16, 20, F, 3.5)
wall_y(42, 16, 20, F, 3.5)
floor(16, 36, 4, 6, 3.8, "roof")
wall_y(28, 16, 19, F, 3)
wall_x(19, 20, 28, DOCK, 3)
wall_x(16, 20, 26, DOCK, F)
wall_x(16, 20, 22, F, 3)
# Annex (two storeys, roof at +7.5).
wall_y(20, 20, 40, F, 7.5, gaps=[(28, 31, G, 7.5), (20.5, 24.5, F, 3)])   # Mezz Stair leaves here; Annex dock door
wall_x(20, 20, 52, F, 7.5, gaps=[(36, 42, F, 3)])
wall_y(52, 20, 40, F, 7.5, gaps=[(32, 36, F, 2.5)])
floor(20, 20, 20, 32, 7.8, "roof")
wall_y(22, 22, 40, G, G + PARAPET, gaps=[(28, 31, G, G + PARAPET)])   # Mezz parapets
wall_y(34, 22, 40, G, G + PARAPET, gaps=[(23, 26, G, G + PARAPET)])
wall_x(22, 22, 34, G, G + PARAPET)
# Annex / hall wall with the Main Door and the Mezz door into the gallery.
wall_x(40, 20, 52, F, 12, gaps=[(35, 41, F, 3), (24, 27.4, G, 6.5)])
# Mezz Stair side walls (outdoor).
wall_x(28, 12, 20, G, U + PARAPET)
wall_x(31, 12, 20, G, U + PARAPET)
# Catwalk and Apron parapets.
wall_y(9, 10, 62, U, U + PARAPET, gaps=[(34, 42, U, U + PARAPET), (42, 48, U, U + PARAPET)])
wall_y(12, 10, 62, U, U + PARAPET, gaps=[(12, 15, U, U + PARAPET), (28, 31, U, U + PARAPET), (34, 44, U, U + PARAPET)])
wall_x(10, 9, 12, U, U + PARAPET)
wall_x(34, 12, 18, U, U + PARAPET)
wall_x(44, 12, 18, U, U + PARAPET)
wall_y(18, 34, 44, U, U + PARAPET)
# Winch House: door to the catwalk, window toward the Apron, door to the Winch Stair.
wall_y(3, 34, 42, U, 10)
wall_x(34, 3, 9, U, 10)
wall_y(9, 34, 42, U, 10, gaps=[(37.5, 39.5, U, 9.5), (35, 37, 8.0, 9.3)])
wall_x(42, 0.5, 9, DOCK, 10, gaps=[(3.25, 5.25, U, 9.5)])             # 2 m door, clear of the house's north wall
floor(34, 3, 8, 6, 10.3, "roof")
# Winch Stair tower (switchback, three flights).
wall_x(48, 0.5, 9, DOCK, 10)
wall_y(0.5, 42, 48, DOCK, 10)
wall_y(9, 42, 48, DOCK, 10, gaps=[(45, 48, DOCK, 1.0)])
wall_x(45, 2.4, 7.1, DOCK, 10)
floor(42, 0.5, 6, 8.5, 10.3, "roof")
# North Stairs.
wall_y(20.25, 63, 68.5, F, 8)                                       # between the North Stairs flights
wall_y(17, 61, 63, G, U)
wall_x(61, 17, 24, F, U)
# Sluice Room and its passages.
wall_y(52, 28, 42, S, 2.0, gaps=[(32, 36, S, 2.0)])
wall_y(62, 28, 42, S, 2.0, gaps=[(36, 40, S, 2.0)])
wall_x(28, 52, 62, S, 2.0)
wall_x(42, 52, 62, S, 2.0, gaps=[(53, 56, S, 2.0)])
floor(28, 52, 14, 10, 2.3, "roof")
wall_y(53, 42, 52, S, 2.5)
wall_y(56, 42, 52, S, 2.5)
floor(42, 53, 10, 3, 2.8, "roof")
wall_x(36, 62, 65, L, 0.5)
wall_x(40, 62, 65, L, 0.5)
floor(36, 62, 4, 3, 0.8, "roof")
# Culvert Stair and landing.
wall_x(10, 58, 62, L, 3)
wall_x(14, 58, 62, L, 3)
floor(10, 58, 4, 4, 3.3, "roof")
wall_x(10, 62, 72, T, 0)
wall_y(72, 10, 14, T, 0)
# Spillway tunnels (3.8 m ceiling).
wall_y(62, 14, 32, T, 0)
wall_y(72, 14, 31, T, 0)
wall_x(31, 72, 75, T, 0)
wall_x(32, 62, 65, T, 0)
wall_y(65, 32, 52, T, 0, gaps=[(36, 40, L, 0)])
wall_y(75, 31, 52, T, 0)
floor(10, 62, 22, 10, 0.1, "roof")
floor(32, 65, 20, 10, 0.1, "roof")
# Basin outer walls (west; the centre south wall is below).
wall_x(52, 56, 65, T, F)
wall_x(52, 75, 80, T, F)
# Dock edges.
wall_x(16, 0, 20, DOCK, 6.7)
# Centre walls.
wall_y(0, 16, 124, DOCK, DOCK + 1.2, mirror=False)                    # sea-wall parapet
wall_y(20, 16, 124, DOCK, 0.5, mirror=False, gaps=[(16, 19, DOCK, 0.5), (121, 124, DOCK, 0.5),
                                                     (20.5, 24.5, -0.5, 0.5), (115.5, 119.5, -0.5, 0.5)])   # Annex dock doors
wall_y(20, 68, 72, F, G, mirror=False)                                # foyer walled off from the dock
wall_y(20, 68.5, 71.5, U, U + PARAPET, mirror=False)                  # top landing parapet
wall_y(23.75, 40, 100, F, 12, mirror=False,  # outside the hall line so the gallery keeps its full 3.4 m
       gaps=[(68, 72, F, 3), (61, 63, G, 6.5), (77, 79, G, 6.5)])     # hall north wall: North Door, landing doors
wall_y(52, 40, 100, F, 12, mirror=False, gaps=[(68, 72, F, 3)])       # hall south wall: South Door
floor(40, 24, 60, 28, 12.3, "roof", mirror=False)
wall_y(80, 52, 88, T, 2, mirror=False)
wall_y(2, 62, 78, U, U + PARAPET, mirror=False)                       # Crane Deck parapets
wall_y(17, 62, 78, U, U + PARAPET, mirror=False, gaps=[(68.5, 71.5, U, U + PARAPET)])
wall_x(62, 2, 17, U, U + PARAPET, mirror=False, gaps=[(9, 12, U, U + PARAPET)])
wall_x(78, 2, 17, U, U + PARAPET, mirror=False, gaps=[(9, 12, U, U + PARAPET)])

# ---------------------------------------------------------------------------
# Solids and cover from the diagram table, with heights from the doc.
def solid_height(x, y, w, h, tag):
    if (x, y) in [(39.5, 20), (39.5, 41)]:
        return None                                   # Annex / hall wall: built above with its openings
    if tag == "D":
        if (x, y, w, h) == (58, 9, 2, 3):
            return (DOCK, U - SLAB)                   # catwalk pier under the buffer gap
        if (x, y, w, h) in [(64, 9, 12, 7)]:
            return (DOCK, U - SLAB)                   # crane pit, solid up to the deck
        two_high = (x, y) in [(24, 14), (46, 13), (16, 3)]
        return (DOCK, DOCK + (5.2 if two_high else 2.6))   # containers (doc: one- and two-high)
    if tag == "UD":
        return (DOCK, 10.0)                           # rail buffer towers, crane corner posts
    if tag == "U":
        if (x, y, w, h) == (58, 12, 2, 3):
            return (U, U + 2.0)                       # screen above the dock passage
        if (x, y, w, h) == (64, 7, 12, 6):
            return (U, 12.0)                          # crane machinery house
        return (U, U + 2.0)                           # apron crate stack
    if tag == "F":
        if (x, y) in [(44, 30), (44, 46)]:
            return (F, 2.0)                           # crates
        if w == 3 or w == 1.5 and h == 7.5:
            return (F, 12.0)                          # pipe banks, full height
        if (x, y) == (29, 30):
            return (F, G - SLAB)                      # loading counter, up to the Mezz
        return (F, 5.0)                               # spawn baffle and return screen
    if tag == "G":
        return (G, 7.0)                               # gallery duct housings
    if tag == "R":
        return (F, 4.0)                               # Rim pump housings
    if tag == "T":
        return (T, -0.2)                              # culvert pillars, gate post, pier
    if tag == "B":
        return (BR, 2.0)                              # hoist housings in the Valve Tower gate
    raise ValueError(tag)


for (x, y, w, h, tag) in D.SOLIDS_WEST:
    zz = solid_height(x, y, w, h, tag)
    if zz == (F, 12.0) and y < 27.4:
        # North-aisle pipe bank: the gallery (y < 27.4, +3.5) runs over its end, so that part stops
        # under the gallery floor.
        block(x, y, w, 27.4 - y, F, G - SLAB, COLOR["solid"])
        block(x, 27.4, w, y + h - 27.4, F, 12.0, COLOR["solid"])
        continue
    if zz:
        block(x, y, w, h, zz[0], zz[1], COLOR["solid"])
for (x, y, w, h, tag) in D.SOLIDS_CENTRE:
    if (x, y) == (68, 60):
        # Valve Tower, with the bridge gate cut through it (y 72.3-75.7, -1..+2).
        block(68, 60, 4, 12.3, T, 6, COLOR["solid"], mirror=False)
        block(68, 75.7, 4, 4.3, T, 6, COLOR["solid"], mirror=False)
        block(68, 72.3, 4, 3.4, T, BR - SLAB - 0.05, COLOR["solid"], mirror=False)
        block(68, 72.3, 4, 3.4, 2, 6, COLOR["solid"], mirror=False)
        continue
    zz = solid_height(x, y, w, h, tag)
    block(x, y, w, h, zz[0], zz[1], COLOR["solid"], mirror=False)
for (x, y, w, h) in D.LOWCOVER_WEST:
    z0 = T if y > 50 else U
    block(x, y, w, h, z0, z0 + (1.2 if z0 == T else 1.0), COLOR["cover"], kind="cover")
for (x, y, w, h) in D.LOWCOVER_CENTRE:
    block(x, y, w, h, F, 1.0, COLOR["cover"], mirror=False, kind="cover")
for (cx, cy) in D.DRUMS_WEST:
    emit("solid", cx - 3, cy - 3, F, 6, 6, 5.0, COLOR["solid"], True, shape="cylinder")

# ---------------------------------------------------------------------------
# Turbine Surge (doc 6.1). Calm positions; offsets give the Surge positions.
# Main Doors: slid open into the wall in Calm, close over T-5..T0.
block(39.75, 29, 0.5, 6, F, 3, COLOR["mover"], name="MainDoor",
      mover=mover("MainDoors", [0, 6, 0], -5, 5))
# Gallery shutters: closed in Calm, lift into the roof space over 2 s at T0.
shut = mover("GalleryShutters", [0, 0, 5], 0, 2)
block(40.25, 27.15, 25.75, 0.5, G, 7.0, COLOR["mover"], name="ShutterRun", mover=shut)
block(66, 29.75, 8, 0.5, G, 7.0, COLOR["mover"], mirror=False, name="ShutterBooth", mover=shut)
block(65.75, 27.4, 0.5, 2.6, G, 7.0, COLOR["mover"], name="ShutterBoothSide", mover=shut)
block(39.75, 24, 0.5, 3.4, G, 6.5, COLOR["mover"], name="ShutterMezzDoor", mover=shut)
block(61, 23.75, 2, 0.5, G, 6.5, COLOR["mover"], name="ShutterLandingDoor", mover=shut)
block(66.5, 35.25, 7, 0.5, F, 3, COLOR["mover"], mirror=False, name="GalleryStairGate",
      mover=mover("GalleryStairGates", [0, 0, 6], 0, 2))
# Bridge: stowed overhead in Calm (+5 m), lowered over 6 s from T0.
bridge = mover("Bridge", [0, 0, -5], 0, 6)
ramp(52, 72.3, 5, 3.4, L + 5, BR + 5, "+x", color=COLOR["mover"], name="BridgeRamp", mover=bridge)
block(57, 72.3, 26, 3.4, BR + 5 - SLAB, BR + 5, COLOR["mover"], mirror=False, kind="floor",
      name="BridgeDeck", mover=bridge)
# Water: 0.15 m puddles in Calm, 1.1 m over T0..T+8. Visual only; depth rules live in code.
WATER_CALM, WATER_SURGE = T + 0.15, T + 1.1
water = mover("Water", [0, 0, WATER_SURGE - WATER_CALM], 0, 8)
water_rects = [(14, 62, 18, 10), (32, 65, 20, 10)]
for (x, y, w, h) in water_rects:
    block(x, y, w, h, WATER_CALM - 1.0, WATER_CALM, COLOR["water"], kind="water", collide=False,
          name=f"Water{x}", mover=water)
block(52, 56, 36, 24, WATER_CALM - 1.0, WATER_CALM, COLOR["water"], mirror=False, kind="water",
      collide=False, name="WaterBasin", mover=water)

# ---------------------------------------------------------------------------
# Crew stations (doc 11): machinery any player works by hand. A station's pieces carry "station":
# they sit where drawn while it is open and move by "offset" (metres) as it shuts. Nothing here is
# moved by the Shift, and nothing a player works is ever kind "detail" (those are client-only).
#
# The South Door: a steel door that drops in a slot in the hall's south wall. Open, it is out of
# sight in the wall above the doorway. A hand chain hangs at each jamb on both faces.
DOOR_T = 0.3
CHAIN_OFF = WALL_T / 2 + 0.05          # chain centre, off the wall face
door_chains = [(x, 52 + side * CHAIN_OFF) for side in (-1, 1) for x in (67.6, 72.4)]
stations = [{
    "id": "south_door", "label": "South Door",
    "holdSeconds": 4, "travelSeconds": 1, "lockoutSeconds": 6, "abortLockoutSeconds": 3,
    "reach": 1.6, "audible": 30,
    "chains": [[x, y, F + 1.2] for (x, y) in door_chains],
    "doorway": [[68, 52 - DOOR_T / 2, F], [72, 52 + DOOR_T / 2, F + 3]],
}]
block(68, 52 - DOOR_T / 2, 4, DOOR_T, F + 3, F + 6, COLOR["mover"], mirror=False, name="SouthDoor",
      station={"id": "south_door", "offset": [0, 0, -3]})
for i, (x, y) in enumerate(door_chains):
    # The chain loop (two falls), its wall bracket and the yellow pull handle. No collision.
    for dx in (-0.04, 0.04):
        block(x + dx - 0.01, y - 0.01, 0.02, 0.02, F + 0.9, F + 2.9, COLOR["solid"], mirror=False, collide=False,
              name=f"SouthDoorChain{i}", surface="MachineSteel")
    block(x - 0.1, y - 0.05, 0.2, 0.1, F + 2.9, F + 3.0, COLOR["solid"], mirror=False, collide=False,
          name=f"SouthDoorChainBracket{i}", surface="MachineSteel")
    block(x - 0.07, y - 0.02, 0.14, 0.04, F + 1.1, F + 1.3, COLOR["mover"], mirror=False, collide=False,
          name=f"SouthDoorChainHandle{i}", surface="HazardSteel")
# Canopy over the Rim side of the doorway at door-head height (doc 11.3): it cuts the line from
# the Crane Deck and the Booth down onto a player working a Rim-side chain.
block(66, 52 + WALL_T / 2, 8, 54 - (52 + WALL_T / 2), F + 3.0, F + 3.0 + SLAB, COLOR["roof"], mirror=False, kind="roof",
      name="SouthDoorCanopy")

# ---------------------------------------------------------------------------
# Landmarks (visual only): the offshore tower marks north; a strip of sea.
block(66, -70, 8, 8, -10, 60, COLOR["landmark"], mirror=False, kind="landmark", collide=False)
# The sea reaches the horizon on every side (the drowned city to the south is under it too).
block(-2930, -2960, 6000, 6000, -6.2, -6.0, COLOR["water"], mirror=False, kind="landmark", collide=False, name="Sea")

# ---------------------------------------------------------------------------
# Spawns (doc 4.1): behind each baffle, x < 6. Tags interleave West/East so join order alternates.
starts = []
for i, y in enumerate([28, 34, 40, 46, 52, 37]):
    sx = 3.0 if i < 5 else 4.5
    starts.append({"x": sx, "y": y, "z": F, "yaw": 0.0, "team": "West"})
    starts.append({"x": W - sx, "y": y, "z": F, "yaw": 180.0, "team": "East"})

# Route points (doc 4.2, 5.2, 5.3, 6.4). z is the floor the point stands on.
points.update({
    "WestSpawn": (3, 40, F), "EastSpawn": (137, 40, F),
    "Plaza": (70, 38, F), "CraneDeck": (70, 15, U), "Booth": (70, 26, G),
    "WestMouth": (51.5, 74, L), "EastMouth": (88.5, 74, L),
    "EastWinch": (101, 15, U), "EastSluice": (105, 57, S),
    "NorthFoyer": (70, 22, F),
    "EastWinchStairFoot": (93.5, 10.5, DOCK), "EastAnnexDockDoor": (117.5, 21, F), "NorthStairsTop": (70, 18.5, U), "NorthStairsLanding": (62, 20.5, G), "HallSouthDoor": (70, 50, F), "Rim": (84, 54, F),
    "SouthDoorHallChain": (67.6, 51.1, F), "SouthDoorRimChain": (67.6, 52.9, F),
})
routes = [
    # (name, waypoints, doc time Calm, doc time Surge, note)
    ("West spawn -> Plaza", ["WestSpawn", "Plaza"], 13, None, "doc 6.4"),
    ("West spawn -> Crane Deck", ["WestSpawn", "CraneDeck"], 13, 13, "doc 6.4"),
    ("West spawn -> West Mouth", ["WestSpawn", "WestMouth"], 11, 11, "doc 6.4 (Surge: Ledge)"),
    ("West spawn -> Booth", ["WestSpawn", "Booth"], None, 12, "doc 6.4"),
    ("Defender spawn -> Winch", ["EastSpawn", "EastWinch"], 9, 9, "doc 4.2"),
    ("Defender spawn -> Sluice", ["EastSpawn", "EastSluice"], 7, 7, "doc 4.2"),
    ("Attacker spawn -> Winch", ["WestSpawn", "EastWinch"], None, None, ""),
    ("Attacker spawn -> Sluice", ["WestSpawn", "EastSluice"], 20, 22, "doc 6.4"),
    ("Rotation Winch -> Sluice, shortest (defenders' Annex)", ["EastWinch", "EastSluice"], 9, 9, "doc 5.3"),
    ("Rotation Sluice -> Winch, shortest", ["EastSluice", "EastWinch"], 9, 9, "doc 5.3"),
    ("Rotation Winch -> Sluice, through the centre", ["EastWinch", "CraneDeck", "NorthFoyer", "HallSouthDoor", "Rim", "EastSluice"], 17, 17, "doc 5.3"),
    ("Rotation Sluice -> Winch, through the centre", ["EastSluice", "Rim", "HallSouthDoor", "NorthFoyer", "CraneDeck", "EastWinch"], 17, 17, "doc 5.3"),
    # Attackers' rotation through the Annex dock door: Winch House, Winch Stair, dock, door, Annex ground floor,
    # Annex stair. It avoids the defenders' Mezz and Mezz Stair (doc 9, Q5).
    ("Rotation Winch -> Sluice, Winch Stair and Annex dock door", ["EastWinch", "EastWinchStairFoot", "EastAnnexDockDoor", "EastSluice"], None, None, "doc 9 Q5"),
    # Crew station (doc 11.4): time to reach a South Door chain, and (in the stations-shut pass) the way round.
    ("West spawn -> South Door, hall-side chain", ["WestSpawn", "SouthDoorHallChain"], 12, 16.5, "doc 11.4"),
    ("West spawn -> South Door, Rim-side chain", ["WestSpawn", "SouthDoorRimChain"], 12.5, 12.5, "doc 11.4"),
    ("South Door, hall side -> Rim side", ["HallSouthDoor", "SouthDoorRimChain"], None, None, "doc 11.4: the detour when shut"),
    ("Rotation Sluice -> Winch, Annex dock door and Winch Stair", ["EastSluice", "EastAnnexDockDoor", "EastWinchStairFoot", "EastWinch"], None, None, "doc 9 Q5"),
]

lights = [  # interior fill lights (clients only): x, y, z, radius m
    (8, 30, 4.2, 14), (8, 50, 4.2, 14), (30, 28, 2.8, 14), (30, 45, 2.8, 14), (30, 28, 6.5, 14),
    (50, 30, 9, 22), (50, 46, 9, 22), (70, 38, 9, 22), (70, 26, 6, 10), (35, 57, 1.5, 12),
    (22, 67, -1, 12), (42, 70, -1, 12), (12, 66, -1, 8), (45, 5, 6, 8), (45, 5, 0, 8),
]


# Screenshot views (metres, degrees): name, x, y, z (eye), pitch, yaw, top-down (roofs hidden).
views = [
    ("top", 70, 40, 230, -90, -90, True),
    ("east_annex_mezz", 116, 47, 1.7, 6, -125, False),
    ("winch_site_from_catwalk", 88, 10.5, 8.7, -4, 8, False),
    ("sluice_site", 99.5, 60.5, 0.2, 4, -35, False),
    ("hall_from_west_main_door", 42.5, 44.5, 1.7, 2, -18, False),
    ("gallery", 42, 25.7, 5.2, -6, 0, False),
    ("spillway_ledge", 16, 71, -0.8, -4, 0, False),
    ("basin_and_bridge", 60, 54.5, 1.7, -16, 55, False),
    ("crane_deck", 63.5, 4.5, 8.7, -2, 0, False),
    ("east_annex_dock_door_from_dock", 119, 9.8, 0.2, -4, 100, False),
    ("east_annex_dock_door_inside", 113, 31, 1.7, -2, -65, False),
    ("south_door_from_hall", 70, 44, 1.7, -2, 90, False),
    ("south_door_from_rim", 63.5, 53.3, 1.7, 0, 0, False),
    # Eye height at player starts: what a player sees first.
    ("fp_west_spawn", 3, 28, 1.7, 0, 40, False),
    ("fp_east_spawn", 137, 28, 1.7, 0, 140, False),
]


# ---------------------------------------------------------------------------
# Look (clients only; gameplay never reads any of this). Surfaces name the materials built by
# Tools/Editor/make_materials.py from the textures of Tools/art/make_textures.py. A surface's
# "scalars" and "tint" are material parameters; a box may carry its own "tint".
def _mat(name):
    return f"/Game/Materials/{name}.{name}"


surfaces = {
    "ConcreteWall": {"material": _mat("MI_SG_ConcreteWall"), "scalars": {"Wetness": 0.45, "MacroContrast": 0.2}},
    "ConcreteFloor": {"material": _mat("MI_SG_ConcreteFloor"), "scalars": {"Wetness": 0.2}},
    "ConcreteFloorOpen": {"material": _mat("MI_SG_ConcreteFloor"), "scalars": {"Wetness": 0.85, "Puddles": 1.0, "PuddleTileMetres": 8.0, "WetDarken": 0.38}},
    # The spillway, basin and dock levels are never dry.
    "ConcreteFloorWet": {"material": _mat("MI_SG_ConcreteFloor"), "scalars": {"Wetness": 1.0, "Puddles": 1.25, "PuddleTileMetres": 8.0, "WetDarken": 0.38}},
    "ConcreteWet": {"material": _mat("MI_SG_ConcreteWall"), "scalars": {"Wetness": 0.6}},
    "HazardSteel": {"material": _mat("MI_SG_PaintedSteel"), "tint": "#d9a21e"},
    "MachineSteel": {"material": _mat("MI_SG_PaintedSteel"), "tint": "#8a9e92", "scalars": {"SideTileMetres": 3.0}},
    "RailSteel": {"material": _mat("MI_SG_PaintedSteel"), "tint": "#b8921f"},
    "TreadPlate": {"material": _mat("MI_SG_TreadPlate"), "scalars": {"Wetness": 0.2}},
    "RoofSheet": {"material": _mat("MI_SG_Corrugated"), "tint": "#8d9496"},
    "Container": {"material": _mat("MI_SG_Corrugated")},
    "Tower": {"material": _mat("MI_SG_ConcreteWall"), "tint": "#6f7780"},
    "Water": {"material": _mat("MI_SG_WaterBasin")},
    "WaterSea": {"material": _mat("MI_SG_WaterSea")},
}
CONTAINER_TINTS = ["#3d6a6c", "#8c4030", "#3f5d86", "#b7a23a"]


def _area_tint(hex_colour, amount=0.16):
    """Floors keep a trace of their diagram colour, as paint worn into the slab, so areas still read."""
    rgb = [int(hex_colour[i:i + 2], 16) / 255.0 for i in (1, 3, 5)]
    return "#" + "".join(f"{int(round(255 * (1 - amount + amount * c))):02x}" for c in rgb)


def covered_fraction(b):
    """Share of a floor's top (sampled every metre) that has something solid above it within 15 m."""
    above = [o for o in boxes if o is not b and o["kind"] in ("floor", "roof", "solid", "wall") and o["z0"] >= b["z1"] + 0.5
             and o["z0"] <= b["z1"] + 15]
    pts = [(b["x"] + (i + 0.5) * b["w"] / nx, b["y"] + (j + 0.5) * b["h"] / ny)
           for nx in [max(1, int(b["w"]))] for ny in [max(1, int(b["h"]))] for i in range(nx) for j in range(ny)]
    hit = sum(1 for (px, py) in pts if any(o["x"] <= px <= o["x"] + o["w"] and o["y"] <= py <= o["y"] + o["h"] for o in above))
    return hit / len(pts)


RISER = 0.18       # doc 7.1 stair riser
RAIL_H = 1.0
RAIL_T = 0.05


def add_stair_details():
    """Draws every stair as steps with handrails. Collision stays the smooth ramp, which is hidden:
    step tops sit within half a riser (9.4 cm at most) of it. Detail pieces never collide or move:
    the game draws them as instances on clients, skips them on the dedicated server, and gives
    them no piece name, so the names the network uses for movement bases do not change."""
    details = []
    for b in boxes:
        rp = b.get("ramp")
        if not rp or "mover" in b or rp["slopeDeg"] < 25.0:
            continue        # shallow ramps stay ramps; the bridge's ramps move
        b["hidden"] = True
        rise, along_x = rp["rise"], rp["rise"].endswith("x")
        up = rise.startswith("+")
        run = b["w"] if along_x else b["h"]
        height = b["z1"] - b["z0"]
        n = max(1, round(height / RISER))
        d, r = run / n, height / n

        def piece(lo, length, across0, across, z0, z1, surface, ramp=None):
            """A box given along the run (lo from the low end) and across the flight."""
            start = (b["x"] if along_x else b["y"])
            a0 = start + lo if up else start + run - lo - length
            c0 = (b["y"] if along_x else b["x"]) + across0
            x, y, w, h = (a0, c0, length, across) if along_x else (c0, a0, across, length)
            p = {"kind": "detail", "x": round(x, 4), "y": round(y, 4), "w": round(w, 4), "h": round(h, 4),
                 "z0": round(z0, 4), "z1": round(z1, 4), "color": b["color"], "shape": "box", "collide": False,
                 "side": b["side"], "surface": surface}
            if ramp:
                p["ramp"] = ramp
            details.append(p)

        width = b["h"] if along_x else b["w"]
        for i in range(n):
            top = b["z0"] + (i + 0.5) * r
            piece(i * d, d, 0.0, width, top - 0.30, top, "TreadPlate")
        for across0 in (0.06, width - 0.06 - RAIL_T):
            piece(0.0, run, across0, RAIL_T, b["z0"] + RAIL_H, b["z1"] + RAIL_H, "RailSteel",
                  ramp={"rise": rise, "thickness": RAIL_T, "slopeDeg": rp["slopeDeg"]})
            posts = max(2, round(run / 1.4) + 1)
            for k in range(posts):
                at = (run - RAIL_T) * k / (posts - 1)
                z = b["z0"] + height * (at + RAIL_T / 2) / run
                piece(at, RAIL_T, across0, RAIL_T, z - 0.1, z + RAIL_H - RAIL_T, "RailSteel")
    boxes.extend(details)


# Structural detail. All of it is drawn only (kind "detail": no collision, instanced on clients,
# skipped on the dedicated server), so it stays thin: nothing here may look like cover.
FRAME_W = 0.12      # door frame section along the wall
FRAME_OUT = 0.04    # how far frames stand proud of each wall face
PLINTH_H = 0.2
PLINTH_OUT = 0.03
COPING_H = 0.08
COPING_OUT = 0.04
BEAM_W = 0.2
BEAM_SPACING = 4.0
# Openings other threads build into: left without a frame. (axis, plane, a, b)
RESERVED_OPENINGS = [("y", 52, 68, 72)]     # South Door: hand chains, lift door, canopy (TIDEWALL.md 11)


def add_structure_details():
    """Door frames, wall plinths and copings, and roof beams, worked out from the pieces already made."""
    solid = [b for b in boxes if b["kind"] != "detail" and b["kind"] != "water" and "mover" not in b]
    details = []

    def piece(x, y, w, h, z0, z1, surface, like):
        if w <= 0.01 or h <= 0.01 or z1 - z0 <= 0.01:
            return
        details.append({"kind": "detail", "x": round(x, 4), "y": round(y, 4), "w": round(w, 4), "h": round(h, 4),
                        "z0": round(z0, 4), "z1": round(z1, 4), "color": like, "shape": "box", "collide": False,
                        "side": "C", "surface": surface})

    def along(axis, plane, a, b, z0, z1, out, surface, like=COLOR["solid"]):
        """A box on a wall line: a..b along the wall, the wall's thickness plus 'out' on each face."""
        t = WALL_T + 2 * out
        if axis == "x":
            piece(plane - t / 2, a, t, b - a, z0, z1, surface, like)
        else:
            piece(a, plane - t / 2, b - a, t, z0, z1, surface, like)

    # Door and window frames: steel jambs, a lintel where the wall carries on above, a sill under a window.
    for (axis, plane, a, b, c, d, wz0, wz1) in openings:
        if d - c < 1.9 or (axis, plane, a, b) in RESERVED_OPENINGS:
            continue        # parapet gaps and hatches stay bare
        for (lo, hi) in ((a - FRAME_W, a + 0.01), (b - 0.01, b + FRAME_W)):
            along(axis, plane, lo, hi, c, d, FRAME_OUT, "MachineSteel")
        if d < wz1 - 0.01:
            along(axis, plane, a - FRAME_W, b + FRAME_W, d - 0.01, d + FRAME_W, FRAME_OUT, "MachineSteel")
        if c > wz0 + 0.01:
            along(axis, plane, a - FRAME_W, b + FRAME_W, c - FRAME_W, c + 0.01, FRAME_OUT, "MachineSteel")

    def touches(wall, z, lower):
        """Whether a floor, roof or solid meets this wall's footprint at height z (from below or above)."""
        for o in solid:
            if o is wall or o["kind"] == "wall" or "ramp" in o:
                continue
            edge = o["z1"] if lower else o["z0"]
            if abs(edge - z) < 0.06 and o["x"] < wall["x"] + wall["w"] + 0.3 and o["x"] + o["w"] > wall["x"] - 0.3 \
                    and o["y"] < wall["y"] + wall["h"] + 0.3 and o["y"] + o["h"] > wall["y"] - 0.3:
                return True
        return False

    for b in solid:
        if b["kind"] != "wall":
            continue
        along_x = b["w"] > b["h"]
        length = b["w"] if along_x else b["h"]
        if length < 0.6:
            continue
        axis, plane = ("y", b["y"] + b["h"] / 2) if along_x else ("x", b["x"] + b["w"] / 2)
        a0 = (b["x"] if along_x else b["y"]) + 0.005
        a1 = a0 + length - 0.01
        # A damp, darker plinth where a wall stands on a floor.
        over_opening = any(ax == axis and abs(pl - plane) < 0.01 and abs(d - b["z0"]) < 0.01 and lo < a1 and hi > a0
                           for (ax, pl, lo, hi, c, d, wz0, wz1) in openings)
        if b["z1"] - b["z0"] >= 1.5 and not over_opening and touches(b, b["z0"], True):
            along(axis, plane, a0, a1, b["z0"], b["z0"] + PLINTH_H, PLINTH_OUT, "ConcreteWet", b["color"])
        # A coping on every wall top that is open to the sky (parapets, yard walls).
        if not touches(b, b["z1"], False) and not any(
                o["kind"] == "wall" and abs(o["z0"] - b["z1"]) < 0.06 and o["x"] < b["x"] + b["w"] and o["x"] + o["w"] > b["x"]
                and o["y"] < b["y"] + b["h"] and o["y"] + o["h"] > b["y"] for o in solid):
            along(axis, plane, a0, a1, b["z1"] - 0.01, b["z1"] + COPING_H, COPING_OUT, "ConcreteFloor", b["color"])

    # Steel beams under every roof, across the short span.
    for b in solid:
        if b["kind"] != "roof" or min(b["w"], b["h"]) < 3.0:
            continue
        span_x = b["w"] <= b["h"]                   # beams run along x when x is the short side
        span, run = (b["w"], b["h"]) if span_x else (b["h"], b["w"])
        depth = min(0.8, max(0.25, span / 25.0))
        # Beams are drawn only, so they stay out of low rooms where a head could pass through one.
        under = [o["z1"] for o in solid if o["kind"] in ("floor", "ramp") and o["z1"] <= b["z0"] and o["x"] < b["x"] + b["w"]
                 and o["x"] + o["w"] > b["x"] and o["y"] < b["y"] + b["h"] and o["y"] + o["h"] > b["y"]]
        if under and b["z0"] - depth - max(under) < 2.4:
            continue
        n = max(1, round(run / BEAM_SPACING))
        for i in range(n):
            at = run * (i + 0.5) / n - BEAM_W / 2
            if span_x:
                piece(b["x"], b["y"] + at, b["w"], BEAM_W, b["z0"] - depth, b["z0"] + 0.01, "MachineSteel", COLOR["solid"])
            else:
                piece(b["x"] + at, b["y"], BEAM_W, b["h"], b["z0"] - depth, b["z0"] + 0.01, "MachineSteel", COLOR["solid"])
    boxes.extend(details)


def assign_surfaces():
    containers = 0
    for b in boxes:
        if "surface" in b:
            continue
        kind, low = b["kind"], b["z1"] <= S + 0.01
        if kind == "water":
            b["surface"] = "Water"
        elif kind == "landmark":
            b["surface"] = "WaterSea" if b.get("name") == "Sea" else "Tower"
        elif "mover" in b or b["color"] == COLOR["mover"]:
            b["surface"] = "TreadPlate" if kind in ("floor", "ramp") else "HazardSteel"
        elif kind == "ramp":
            b["surface"] = "TreadPlate"
        elif kind == "roof":
            b["surface"] = "RoofSheet"
        elif kind == "floor":
            # Rain reaches the open slabs (puddles); covered floors are only damp.
            b["surface"] = "ConcreteFloorWet" if low else ("ConcreteFloor" if covered_fraction(b) > 0.5 else "ConcreteFloorOpen")
            b["tint"] = _area_tint(b["color"])
        elif kind == "cover":
            if b["z0"] <= T + 0.01:          # the basin's concrete baffles
                b["surface"] = "ConcreteWet"
            else:
                b["surface"] = "Container"
                b["tint"] = CONTAINER_TINTS[(containers // (1 if b["side"] == "C" else 2)) % len(CONTAINER_TINTS)]
                containers += 1
        elif b["shape"] == "cylinder":
            b["surface"] = "MachineSteel"
        else:
            b["surface"] = "ConcreteWet" if low else "ConcreteWall"


# Late afternoon under a storm deck. The sky lights the yard: the sun is a weak, wide source low in
# the south-west that only adds soft shadows (cloudShadowStrength is how much of it the deck stops at
# the map). The air is grey, not blue (little Rayleigh scattering, no ozone, more haze), and the sea
# fades into it. Interiors run on a few cool fittings and an exposure floor: rooms far from a fitting
# stay darker than the yard, but a room with a fitting close by exposes about as bright as the yard. Field meanings are in Source/SGGameplay/Private/SGEnvironment.cpp. Tune here,
# rerun this script, and restart the game.
environment = {
    "sun": {"pitch": -20, "yaw": -38, "lux": 9, "kelvin": 6500, "sourceAngle": 12, "shaftIntensity": 1.5,
            "cloudShadowStrength": 0.5},
    "atmosphere": {"mieScale": 0.035, "mieAnisotropy": 0.8, "aerialPerspective": 2.0, "rayleighScale": 0.004, "otherAbsorptionScale": 0.0,
                   "skyLuminance": "#e6eee2"},
    # Parameters of the engine's m_SimpleVolumetricCloud (numbers are scalars, [r, g, b, a] are vectors):
    # a low, dense, grey deck. Layout_CloudGlobalScale (default 256) is the size of the cloud pattern:
    # smaller puts more shapes in the sky. Its StormClouds switch turns the sky black; leave it at 0.
    # The wind is off so the clouds hold still: every player gets the same light for the whole match.
    "clouds": {"enabled": 1, "bottomKm": 0.6, "heightKm": 5, "params": {
        "Cloud_GlobalCoverage": 0.12, "Cloud_GlobalDensity": 0.03, "Cloud_AlbedoColor": [0.60, 0.62, 0.63, 0.5],
        "Layout_CloudGlobalScale": 100, "Layout_WindControls": [0, 0, 0, 0]}},
    "skyLight": {"intensity": 1.0, "color": "#eef2e8"},
    # Fog is unchanged from the first pass: thin inside the 55 m sightline cap. The far haze comes from
    # the atmosphere's Mie scattering, which works over kilometres.
    "fog": {"baseZ": -6, "density": 0.035, "heightFalloff": 0.06, "startM": 10, "maxOpacity": 0.9, "volumetric": 1,
            "scatteringDistribution": 0.6, "extinctionScale": 1.0, "volumetricDistanceM": 120},
    # lumenSkylightLeaking is a small floor of sky light inside closed rooms.
    "post": {"exposureMinEV": -2.2, "exposureMaxEV": 3.0, "exposureBias": -0.3, "bloom": 0.5, "vignette": 0.3, "grain": 0.15,
             "saturation": 0.85, "contrast": 1.06, "filmToe": 0.55, "whiteTemp": 6500,
             "lumenSceneQuality": 2, "lumenSceneDetail": 2, "lumenFinalGatherQuality": 2, "lumenReflectionQuality": 2, "lumenSkylightLeaking": 0.08},
    # indirect > 1: each fitting bounces more than it should, standing in for the fittings a real station
    # would have. dropM is how far below the tube the light sits (too close and the ceiling burns out).
    "fittings": {"lumens": 260, "indirect": 3.0, "kelvin": 5600, "emissive": 30, "lengthM": 1.2, "shadows": 0, "shaftIntensity": 0.5, "dropM": 0.45},
}


def mirrored_points(pts):
    out = []
    for (x, y, z, r) in pts:
        out.append((x, y, z, r))
        if abs(x - 70) > 1:
            out.append((W - x, y, z, r))
    return out


def main():
    add_stair_details()
    add_structure_details()
    assign_surfaces()
    data = {
        "comment": "Generated by Tools/tidewall/blockout.py from docs/maps/TIDEWALL.md. Do not edit by hand.",
        "units": "metres; Unreal = x100. x east, y south, z up.",
        "boxes": boxes,
        "starts": starts,
        "points": {k: list(v) for k, v in points.items()},
        "routes": [{"name": n, "via": v, "docCalm": c, "docSurge": s, "note": note} for (n, v, c, s, note) in routes],
        "water": {
            "rects": [list(r) for r in water_rects] + [[mirror_x(x, w), y, w, h] for (x, y, w, h) in water_rects]
                     + [[52, 56, 36, 24]],
            "floorZ": T, "calmTop": WATER_CALM, "surgeTop": WATER_SURGE, "t0": 0, "duration": 8,
        },
        "shift": {"warningSeconds": 20},
        "stations": stations,
        "surfaces": surfaces,
        "environment": environment,
        "lights": [list(p) for p in mirrored_points(lights)],
        "navBounds": [[-2, -2, -6], [142, 82, 14]],
        "views": [{"name": n, "x": x, "y": y, "z": z, "pitch": p, "yaw": yw, "top": t} for (n, x, y, z, p, yw, t) in views],
    }
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", newline="\n") as f:
        json.dump(data, f, indent=1)
        f.write("\n")
    print(f"wrote {os.path.relpath(OUT, ROOT)}: {len(boxes)} boxes, {len(starts)} starts, {len(routes)} routes")
    if "--stats" in sys.argv:
        from collections import Counter
        print(Counter(b["kind"] for b in boxes))


if __name__ == "__main__":
    main()
