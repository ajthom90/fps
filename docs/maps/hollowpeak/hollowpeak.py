#!/usr/bin/env python3
"""Hollow Peak blockout: one table of shapes, drawn to SVG and checked for sightlines.

    python3 hollowpeak.py           writes hollow-peak-flow.svg, hollow-peak-ice.svg, hollow-peak-section.svg
    python3 hollowpeak.py --check   longest clear line per zone, spawn screening, stair clearance

Map space is metres, x west->east (0..140), y north->south (0..100). The map is mirrored
across x = 70, the middle of the chasm. Shapes are listed for the West (observatory) half;
the East (research station) twin is added automatically.
See ../maplib.py for conventions and ../HOLLOWPEAK.md for the design.
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from maplib import Map, R, C, P

FLOW, ICE = "flow", "ice"
m = Map("HOLLOW PEAK", 140, 100, sym="mirror", scale=7, out=os.path.dirname(os.path.abspath(__file__)),
        note="Metres (ticks every 10 m). Mirrored across the chasm (x = 70). West: the observatory. East: the research station.")
m.level("B", "-10 m", "#bcd7ea", "chasm floor (Ice Line only)")
m.level("G", "0 m", "#e6e2da", "summit plateau / tunnel")
m.level("H", "+6 m", "#c3aee6", "cable-car platforms")
m.state(FLOW, "FLOW (before the Shift)")
m.state(ICE, "ICE LINE (after the Shift)")
m.band("N", "#8fa3b3", "NORTH: the waterfall and the upper peak (out of bounds)")
m.band("S", "#8fa3b3", "SOUTH: cliffs (out of bounds)")

# ---------------------------------------------------------------- areas
PLAT = R(14, 6, 46, 90)                # the summit plateau, West half
HALL = R(0, 40, 14, 20)
CHASM = R(60, 6, 10, 70)               # air over the chasm (West half); the floor is -10
FLOOR = R(60.5, 8, 9.5, 68)            # chasm floor, walkable in ICE
BRIDGE = R(60, 22, 10, 3)              # rope bridge
TUNNEL = R(56, 79.5, 14, 7)             # service tunnel through the rock south of the chasm
PLATFORM = R(47, 52, 13, 14)           # cable-car platform, +6
LEDGE = R(60, 30, 3.5, 4)              # landing at the head of the ice stair, cut into the chasm wall
m.area(PLAT, "G")
m.area(HALL, "G", "West\nHall", at=(3, 42.3))
m.area(FLOOR, "B", states={ICE})
m.overlay(CHASM, "water", states={FLOW})
m.area(BRIDGE, "G")
m.area(TUNNEL, "G")
m.area(LEDGE, "G")
m.area(PLATFORM, "H")
m.label(62, 3, "waterfall", 7, twin=False)
m.label(70, 51.5, "THE CHASM", 8, bold=True, twin=False)
m.label(70, 23.6, "rope bridge", 7, twin=False, fill="#fff")
m.label(70, 82.7, "service tunnel", 7, twin=False, fill="#fff")
m.label(53, 58, "cable\nstation +6", 7)

# rock massif south of the chasm, with the tunnel through it
for s in (R(60, 76, 10, 3.5), R(60, 86.5, 10, 13.5)):
    m.solid(s, "G", kind="bldg")
for s in (R(56, 78.5, 4, 1), R(56, 86.5, 4, 1)):            # tunnel portal walls
    m.solid(s, "G")
for s_ in (R(65, 79.5, 1.5, 3.75), R(60, 82.75, 1.5, 3.75)):  # junction boxes, staggered: break the tunnel's line
    m.solid(s_, "G", kind="machine")

# ---------------------------------------------------------------- hall (spawn), porch pocket with one mouth (as on Saltreach)
HALLW = [R(13.5, 40, 1, 1), R(13.5, 44, 1, 12), R(13.5, 59, 1, 1),
         R(9, 40, 1, 8.5), R(9, 51.5, 1, 8.5), R(5.5, 44, 1, 12),
         R(14.5, 39.5, 5.5, 1), R(14.5, 59.5, 5.5, 1),
         R(19, 40.5, 1, 8), R(19, 52.5, 1, 7)]
HALLW += [R(24, 46, 1.2, 12)]                                                # snow fence: screens the porch mouth from the south-east
for s in HALLW: m.solid(s, "G")
for y in (41, 56): m.door(R(13.6, y, 0.8, 3))
m.spawnpts(R(0.5, 46, 4.5, 8))

# ---------------------------------------------------------------- observatory (West) / research lab (East)
OBS = [R(24, 14, 20, 1), R(24, 29, 6, 1), R(33, 29, 11, 1),        # walls, south door x 30-33
       R(24, 15, 1, 5), R(24, 23, 1, 6),                              # west wall, door y 20-23
       R(43, 15, 1, 9), R(43, 27, 1, 2)]                              # east wall, door y 24-27
for s in OBS: m.solid(s, "G")
m.solid(C(34, 21.5, 3), "G", kind="machine")                          # telescope pier
m.label(34, 16.6, "OBSERVATORY", 7, bold=True, twin=False)
m.label(106, 16.6, "RESEARCH LAB", 7, bold=True, twin=False)

# ---------------------------------------------------------------- rope bridge anchors and cable station
for s in (R(57, 6, 3, 15.5), R(56.5, 25.5, 3.5, 3.5)):                    # bridge anchor towers
    m.solid(s, "GH", kind="bldg")
m.solid(R(50, 50, 10, 16), "G", kind="bldg")                          # station machine house, under the platform
m.stair(R(49, 66, 11, 4), "0>+6", lvls="GH", ends="lo")              # second station stair, from the south yard up to the platform's south edge
for s_ in (R(59.5, 52, 0.5, 5), R(59.5, 61, 0.5, 5)):                    # full-height screens on the dock edge either side of the berth (y 57-61)
    m.solid(s_, "H", kind="wall", lvl="H")
for s_ in (R(60, 56.5, 1.5, 0.5), R(60, 61, 1.5, 0.5)):                # berth piers: steel plates either side of the berth, chasm floor to +9
    m.solid(s_, "GHB", kind="wall")
m.stair(R(36, 57.5, 11, 3), "0>+6", lvls="GH")

# ---------------------------------------------------------------- the Needles: rock spires rising out of the chasm to +12
for s_ in (R(66, 28, 4, 18), R(67, 64, 3, 10)):                    # North and South Needles, to +12
    m.solid(s_, "GH" if s_[2] == 28 else "GHB", kind="bldg")
for s_ in (R(66, 28, 4, 10), R(66, 38, 1, 8)):                       # North Needle at floor level: an ice grotto (x 67-73, y 38-46, roof -7) open to the south
    m.solid(s_, "B", kind="bldg", lvl="B")
m.label(70, 33, "North\nNeedle", 7, twin=False, fill="#fff")
m.overlay(R(67, 38, 6, 8), "trench", states={ICE}, twin=False)   # the ice grotto, drawn over the Needle (roofed at -7)
m.label(70, 39.6, "grotto -10", 6, twin=False, states={ICE})
m.label(70, 69, "South\nNeedle", 7, twin=False, fill="#fff")

# ---------------------------------------------------------------- summit buildings and cover (West half; East twins are the station's)
BLDG = [R(26, 34, 10, 8),               # generator shed
        R(23, 66, 12, 10),              # bunkhouse
        R(38, 72, 16, 8),               # snowcat garage
        R(52, 34.5, 8, 15.5),           # winch house on the chasm edge, flush to the machine house
        R(54, 70, 6, 8.5),              # survey hut on the chasm edge, flush to the tunnel portal
        R(49, 20, 3, 7),                # bridge winch: blocks the line along the bridge
        R(14, 23, 10, 6),               # antenna base
        R(14, 79, 10, 6),               # fuel store
        R(36, 42, 5, 8)]                # weather station hut
CRATES = [R(x, y, 3, 3) for x, y in ((39.9, 54.5), (42, 61), (29.0, 49.0), (24.7, 6), (43.5, 34.5), (47.6, 83.1), (40.9, 33.2), (19.2, 32.5), (31.5, 53.5), (44, 88), (30.5, 63))]
for s_ in CRATES: m.solid(s_, "G", kind="box")
for s_ in BLDG: m.solid(s_, "G", kind="bldg")
for s_ in (C(52, 10, 5), C(48.5, 44.5, 3.5), C(32, 88, 6)):              # rock outcrop, fuel tank, radar dome
    m.solid(s_, "G", kind="machine")

# ---------------------------------------------------------------- ice line access: a stair down the chasm wall (gated until the Shift)
m.stair(R(60.5, 34, 3, 19), "0>-10", lvls="GB")
m.door(R(60.5, 33.2, 3, 0.8), open_in={ICE}, kind="shutter")

# ---------------------------------------------------------------- chasm floor: ice-fall boulders (only matter once the floor is walkable)
for s_ in (R(60.5, 14, 5, 4), R(60.5, 58, 6, 3)):
    m.solid(s_, "B", kind="machine", lvl="B")

# ---------------------------------------------------------------- cable car: one cabin shuttling between the two stations at +6
m.overlay(R(60, 58.9, 20, 0.2), "track", twin=False, lvl="H")
m.label(70, 57.6, "cable car (+6)", 7, twin=False)

# ---------------------------------------------------------------- modes
m.relay("A", 44, 66, states={FLOW}); m.relay("C", 96, 66, states={FLOW}); m.relay("B", 70, 61.5, states={FLOW})   # B rides the cabin
m.relay("A", 30, 32, states={ICE}); m.relay("C", 110, 32, states={ICE}); m.relay("B", 70, 41.5, states={ICE})         # B on the chasm floor
m.spawnpts(R(15, 9, 4, 4), "fwd")                               # forward clusters: north-west corner, south-west corner
m.spawnpts(R(15, 88, 4, 4), "fwd")
m.site("LAB", R(108, 25, 6, 4), twin=False)                    # Groundstrike sites (defenders East)
m.site("DOCK", R(83, 55, 6, 6), twin=False)
m.legend('<circle cx="{x9}" cy="{y7}" r="7" fill="none" stroke="#b0006a" stroke-width="2"/>', "Groundstrike site (East defends)")

# Key sightlines (HOLLOWPEAK.md section 3.2), each confirmed clear by the check's ray tracer.
SIGHTS = [((35.4, 33.4), (87.4, 24.2), "S1 53 m", (52, 33.5)),
          ((14.9, 29.9), (63.5, 30.7), "S2 49 m", (20, 31.6)),
          ((47.6, 52.5), (92.4, 65.4), "S3 47 m +6", (80, 70)),
          ((33.9, 64.9), (56.5, 18.6), "S5 52 m", (45, 30.5)),
          ((39.9, 95.4), (33.4, 42.5), "S6 53 m", (36.5, 94))]
for a_, b_, t_, at_ in SIGHTS: m.sight(a_, b_, t_, at=at_)
m.sight((65.9, 8.0), (65.9, 57.4), "S4 49 m -10", states={ICE}, at=(63, 63))

# ---------------------------------------------------------------- zones
GROUND = [PLAT, HALL, BRIDGE, TUNNEL, LEDGE]
DAMAGE = [HALL, R(14, 39, 6, 22)]
for st in (FLOW, ICE):
    m.zone(f"plateau 0 ({st}, sees across the chasm)", GROUND, states={st}, region=GROUND + [CHASM], tags="G",
           spawn=[R(0.5, 46, 4.5, 8), R(9, 48.5, 1, 3)], damage=DAMAGE)
m.zone("cable platforms +6 (see across the chasm)", [PLATFORM], region=[PLATFORM, CHASM], tags="H")
m.zone("chasm floor -10 (Ice Line)", [FLOOR], states={ICE}, region=[CHASM], tags="B")

# ---------------------------------------------------------------- section across the chasm along the cable line (y = 59)
SEC = [
    ("slab", 0, 60, 0, "#e6e2da", ""), ("slab", 80, 140, 0, "#e6e2da", ""),
    ("block", 0, 14, 0, 4, "#a59c8e", "West Hall", "#222"), ("block", 126, 140, 0, 4, "#a59c8e", "East Hall", "#222"),
    ("stair", 36, 47, 0, 6), ("stair", 104, 93, 0, 6),
    ("block", 50, 60, 0, 6, "#a59c8e", "machine house", "#222"), ("block", 80, 90, 0, 6, "#a59c8e", "machine house", "#222"),
    ("slab", 47, 60, 6, "#c3aee6", ""), ("slab", 80, 93, 6, "#c3aee6", ""), ("text", 53.5, 7.6, "station +6"), ("text", 86.5, 7.6, "station +6"),
    ("block", 53, 87, 10.0, 10.2, "#333", "", "#fff"), ("block", 67, 73, 6.0, 9.0, "#4a4f57", "cabin", "#fff"),
    ("text", 70, 12.2, "cable: 20 m between the docking edges; the cabin travels 14 m"),
    ("slab", 60, 80, -10, "#bcd7ea", ""), ("band", 60, 80, -10, -8.6, "#6aa9d8", 0.6, ""),
    ("text", 70, -11.2, "chasm floor -10: a river in Flow, ice in Ice Line"),
    ("block", 60, 61.5, -10, 9, "#555", "", "#fff"), ("block", 78.5, 80, -10, 9, "#555", "", "#fff"), ("text", 62, -7.6, "berth piers"),
    ("block", 64.5, 66.5, -10, -7, "#8c8577", "", "#fff"), ("block", 73.5, 75.5, -10, -7, "#8c8577", "", "#fff"),
]
m.section("hollow-peak-section.svg", "HOLLOW PEAK — section across the chasm along the cable line (y = 59), west on the left",
          140, -12, 13, SEC, left="W", right="E", levels=[-10, 0, 6], sx=7, sz=14)

if __name__ == "__main__":
    m.main()
