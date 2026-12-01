#!/usr/bin/env python3
"""Meridian Spire blockout: one table of shapes, drawn to SVG and checked for sightlines.

    python3 meridian.py           writes meridian-spire-steady.svg, meridian-spire-discharge.svg, meridian-spire-section.svg
    python3 meridian.py --check   longest clear line per zone, spawn screening, stair clearance

Map space is metres, x west->east (0..120), y north->south (0..120). The tower stands at (60, 60).
The map is mirrored across x = 60. Shapes are listed for the West half; the East twin is added
automatically (shapes centred on the mirror line are listed once, twin=False).
See ../maplib.py for conventions and ../MERIDIANSPIRE.md for the design.
"""
import math, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from maplib import Map, R, C, P

STEADY, DIS = "steady", "discharge"
CX = CY = 60.0
m = Map("MERIDIAN SPIRE", 120, 120, sym="mirror", scale=7, out=os.path.dirname(os.path.abspath(__file__)),
        note="Metres (ticks every 10 m). Mirrored across x = 60. The tower stands at the centre.")
m.level("G", "0 m", "#e4e1da", "tower yard")
m.level("H", "+6 m", "#c3aee6", "maintenance ring")
m.state(STEADY, "STEADY (before the Shift)")
m.state(DIS, "DISCHARGE (after the Shift)")

def pt(r, a): return (CX + r * math.cos(math.radians(a)), CY - r * math.sin(math.radians(a)))
def arc(r0, r1, a0, a1, n=None):
    """Annular sector between radii r0 and r1, angles a0..a1 (degrees, counter-clockwise from east; north is 90)."""
    n = n or max(2, int(abs(a1 - a0) / 5))
    outer = [pt(r1, a0 + (a1 - a0) * i / n) for i in range(n + 1)]
    inner = [pt(r0, a1 - (a1 - a0) * i / n) for i in range(n + 1)] if r0 > 0 else [(CX, CY)]
    return P(*(outer + inner))

# ---------------------------------------------------------------- areas
YARD = arc(0, 46, 90, 270, 36)          # the tower yard: a disc of radius 46 m (West half)
HALL = R(0, 50, 14, 20)                  # West gate hall (spawn)
PORCH = R(14, 46.5, 7, 27)               # floor between the hall and the yard's edge, wing wall to wing wall
RING = arc(30, 34, 90, 270, 36)          # maintenance ring, +6, radius 30-34 (West half)
CHAMBER = arc(0, 11, 90, 270, 18)        # core chamber floor (open in Discharge)
m.area(YARD, "G"); m.area(HALL, "G", "West\nGate", at=(3, 52.3)); m.area(PORCH, "G")
m.area(CHAMBER, "G", states={DIS}, ghost={STEADY})
m.area(RING, "H")
m.label(60, 20.5, "NORTH CONTROL", 7, bold=True, twin=False)
m.label(60, 101, "SOUTH CONTROL", 7, bold=True, twin=False)
m.label(60, 40.6, "THE TOWER", 8, bold=True, twin=False)

# ---------------------------------------------------------------- the tower and its core chamber
m.solid(C(CX, CY, 13), "H", kind="none", twin=False)                       # the tower above the chamber blocks the ring's lines
m.solid(C(CX, CY, 13), "G", kind="bldg", twin=False, states={STEADY})      # chamber sealed before the Shift
for a0, a1 in ((90, 170), (190, 270)):                                     # chamber wall, doors west (and east) at 170-190
    m.solid(arc(11, 13, a0, a1), "G", kind="wall", states={DIS})
m.door(R(46.5, 57.5, 2.5, 5), open_in={DIS}, kind="shutter", tags="G")
m.solid(C(CX, CY, 4), "GH", kind="machine", twin=False)                    # the Stormglass core column

# ---------------------------------------------------------------- gate hall (spawn), porch pocket with one mouth
HALLW = [R(13.5, 50, 1, 1), R(13.5, 54, 1, 12), R(13.5, 69, 1, 1),         # east wall, doors y 51-54 and 66-69
         R(9, 50, 1, 8.5), R(9, 61.5, 1, 8.5), R(5, 54, 1, 12),            # baffle (gap y 58.5-61.5) and return screen
         R(14.5, 46.5, 5.5, 1), R(14.5, 72.5, 5.5, 1),                     # porch wing walls
         R(19, 47.5, 1, 9.5), R(19, 63, 1, 9.5),                            # porch returns: one 6 m mouth, y 57-63
         R(23, 51, 1, 18)]                                                 # porch screen 3 m in front of the mouth: you leave to the north or south
for s_ in HALLW: m.solid(s_, "GH")
for y in (51, 66): m.door(R(13.6, y, 0.8, 3))
m.spawnpts(R(0.5, 56, 4.5, 8))

# ---------------------------------------------------------------- the yard
for a in (135, 225):                                                       # turbine houses, tall, standing against the tower
    x, y = pt(17.5, a); m.solid(C(x, y, 5), "GH", kind="machine")
for s_ in (R(54.5, 38, 4, 5), R(54.5, 77, 4, 5), R(38, 54, 5, 4.5)):       # capacitor stacks against the ring stairs, tall
    m.solid(s_, "GH", kind="machine")
m.solid(R(55, 14, 5, 10), "GH", kind="bldg")                               # North control room (twin makes it 10 wide)
m.solid(R(55, 96, 5, 10), "GH", kind="bldg")                               # South control room
for a in (132, 228):                                                       # switch houses in the outer band, tall
    m.solid(arc(33, 42, a - 6, a + 6, 6), "G", kind="bldg")              # built against the plinth (r 33-42): one 4 m pass outside it
    m.solid(arc(34, 42, a - 6, a + 6, 6), "H", kind="none")              # ... and rising past the ring's outer edge (r 34) without cutting into it
for s_ in (R(16, 42, 10, 1.5), R(16, 76.5, 10, 1.5)):                            # cable trays north and south of the gate porch, tall: cut the lane along the yard's west edge
    m.solid(s_, "GH", kind="machine")
for s_ in (R(14.5, 43.5, 5.5, 3), R(14.5, 73.5, 5.5, 3), R(16, 38.5, 11, 3.5), R(16, 78, 11, 3.5)):   # transformer blocks filling the corners either side of the trays (no dead ends)
    m.solid(s_, "GH", kind="machine")
# The ring stands on a plinth wall (ground only, r 31-33) pierced by arches: the yard is an outer band
# (r 33-46) and an inner court (r 13-31), joined only through the arches.
ARCHES = [(112, 9), (152, 9), (208, 9), (248, 9)]                         # (centre angle, angular width) of each arch, West half
edges = [90] + [v for a, w in ARCHES for v in (a - w / 2, a + w / 2)] + [270]
for a0, a1 in zip(edges[0::2], edges[1::2]):
    m.solid(arc(31, 33, a0, a1, max(2, int(a1 - a0))), "G", kind="wall", over_stair=True)   # the stairs land on the ring above it
for a, w in ARCHES:                                                        # blast screen inside each arch: you turn left or right
    m.solid(arc(26, 27, a - w / 2 - 10, a + w / 2 + 10, 12), "G", kind="wall")   # 4 m vestibule between screen and plinth
    m.solid(arc(37, 38, a - w / 2 - 5, a + w / 2 + 5, 12), "G", kind="wall")   # and a screen outside it: each arch is a double turn

# ---------------------------------------------------------------- stairs to the ring
m.stair(R(30, 58.5, 11, 3), "6>0", lvls="GH", ends="hi")                 # West stair: from the ring's inner edge down toward the tower
m.stair(R(58.5, 30, 3, 11), "6>0", lvls="GH", twin=False, ends="hi")                  # North stair (shared)
m.stair(R(58.5, 79, 3, 11), "0>6", lvls="GH", twin=False, ends="lo")                  # South stair (shared)

# ---------------------------------------------------------------- Discharge: ring segments go live in turn (drawn: set A)
# 8 segments of 45 degrees each; set A = 112.5-157.5 and 202.5-247.5 (and twins), set B the rest.
for a0 in (112.5, 202.5):
    m.overlay(arc(30, 34, a0, a0 + 45), "hazard", states={DIS}, lvl="H")
m.label(26, 30, "set A\nlive", 7, states={DIS})

# ---------------------------------------------------------------- modes
m.relay("A", 36, 64); m.relay("C", 84, 64)                                  # Relay home points, West and East courts (both states)
m.relay("B", 60, 28, states={STEADY})                                      # B on the ring at the head of the North stair (+6)
m.relay("B", 60, 52, states={DIS})                                         # B in the core chamber, north of the core column
m.site("CORE", R(58, 90.5, 4, 3), states={STEADY}, twin=False, colour="#c0392b")   # Core Rush core spawn: the ring above the South stair (+6)
m.site("CORE", R(58, 64.5, 4, 3), states={DIS}, twin=False, colour="#c0392b")      # ... in Discharge: the chamber, south of the column
m.site("W SOCKET", R(38.5, 20, 3, 3), twin=False, colour="#c0392b")      # Core Rush sockets: each team's own, in the north-west / north-east band
m.site("E SOCKET", R(78.5, 20, 3, 3), twin=False, colour="#c0392b")
for a_, w_ in ARCHES:                                                      # mark the arches under the ring
    x_, y_ = pt(36.5, a_); m.label(x_, y_ + 1, "arch", 6)

# Key sightlines (MERIDIANSPIRE.md section 3.2), each confirmed clear by the check's ray tracer.
m.sight((32.4, 40.4), (47.6, 91.7), "S1 53.5 m +6", twin=False, at=(33, 80))
m.sight((31.9, 35.9), (31.9, 84.1), "S2 48 m", twin=False, at=(25, 88))
m.sight((45.9, 90.9), (92.5, 70.1), "S3 51 m +6", twin=False, at=(88, 82))
m.sight((30.9, 67.4), (49.6, 25.4), "S4 46 m", twin=False, at=(44, 32))

# ---------------------------------------------------------------- zones
GROUND = [YARD, HALL, PORCH]
DAMAGE = [HALL, R(14, 43.5, 13.5, 33)]                                    # hall, porch and the apron out to the porch screen, tray to tray
for st in (STEADY, DIS):
    walk = GROUND + ([CHAMBER] if st == DIS else [])
    m.zone(f"yard 0 ({st})", walk, states={st}, tags="G",
           spawn=[R(0.5, 56, 4.5, 8), R(9, 58.5, 1, 3)], damage=DAMAGE)
m.zone("maintenance ring +6", [RING], region=[YARD], tags="H")

# ---------------------------------------------------------------- section west to east through the tower (y = 60)
SEC = [
    ("slab", 0, 120, 0, "#e6e2da", ""),
    ("block", 0, 14, 0, 4, "#a59c8e", "West Gate", "#222"), ("block", 106, 120, 0, 4, "#a59c8e", "East Gate", "#222"),
    ("block", 27, 29, 0, 6, "#8c8577", "", "#fff"), ("block", 91, 93, 0, 6, "#8c8577", "", "#fff"), ("text", 28, -1.2, "plinth"), ("text", 92, -1.2, "plinth"),
    ("slab", 26, 30, 6, "#c3aee6", ""), ("slab", 90, 94, 6, "#c3aee6", ""), ("text", 28, 7.4, "ring +6"), ("text", 92, 7.4, "ring +6"),
    ("stair", 41, 30, 0, 6), ("stair", 79, 90, 0, 6),
    ("block", 47, 49, 0, 8, "#666", "", "#fff"), ("block", 71, 73, 0, 8, "#666", "", "#fff"),
    ("block", 47, 73, 8, 15, "#4a4f57", "the tower (rises far above)", "#fff"),
    ("block", 56, 64, 0, 8, "#2b2b2b", "core", "#fff"),
    ("text", 52.5, 4, "chamber"), ("text", 67.5, 4, "chamber"),
    ("text", 48, -1.2, "shutter"), ("text", 72, -1.2, "shutter"),
]
m.section("meridian-spire-section.svg", "MERIDIAN SPIRE — section west to east through the tower (y = 60)",
          120, -2.5, 16, SEC, left="W", right="E", levels=[0, 6], sx=7, sz=14)

if __name__ == "__main__":
    m.main()
