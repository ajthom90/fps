#!/usr/bin/env python3
"""Cinder Yard blockout: one table of shapes, drawn to SVG and checked for sightlines.

    python3 cinderyard.py           writes cinder-yard-parked.svg, cinder-yard-hauled.svg, cinder-yard-section.svg
    python3 cinderyard.py --check   longest clear line per zone, and spawn screening

Map space is metres, x west->east (0..160), y north->south (0..110). The map is
mirrored across x = 80, the Haul Line. Shapes are listed for the West half (anything
on the centre line is listed as its west half); the East twin is added automatically.
See ../maplib.py for conventions and ../CINDERYARD.md for the design.
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from maplib import Map, R, C, P

PARKED, HAULED = "parked", "hauled"
m = Map("CINDER YARD", 160, 110, sym="mirror", scale=6, out=os.path.dirname(os.path.abspath(__file__)),
        note="Metres (ticks every 10 m). Mirrored across the Haul Line (x = 80). West / East crew halls. Boxcars are 4 m tall with hooded roofs (not walkable).")
m.level("P", "-2.5 m", "#86b9b5", "Steam Trench")
m.level("G", "0 m", "#d8d2c4", "yard ground / halls")
m.level("H", "+4 m", "#c3aee6", "enclosed bridges")
m.state(PARKED, "PARKED (before the Shift)")
m.state(HAULED, "HAULED (after Core Haul)")
m.band("N", "#6d5f55", "NORTH: geothermal field, steam vents (out of bounds)")
m.band("S", "#6d5f55", "SOUTH: the steam plant (out of bounds); the haul line runs on to its core furnace")

# ---------------------------------------------------------------- areas
YARD = R(14, 22, 66, 72)
HALL = R(0, 45, 14, 20)
ROUND_W = R(46, 0, 25.5, 22)            # West Stall Hall
SHED = R(71.5, 0, 8.5, 21)                     # the hauler shed between the two stall halls (out of bounds)
TOWER = R(72, 94, 6.4, 16)
TRENCH = R(54, 55.5, 26, 5)
CORE_ROOM = R(74, 53.5, 6, 9)
GALLERY = R(47, 16, 33, 5)
TBRIDGE = R(72, 105.5, 8, 4)
m.area(YARD, "G")
m.label(20, 25, "West Yard", 10)
m.area(HALL, "G", "West\nCrew Hall", at=(3, 47.3))
m.area(ROUND_W, "G")
m.label(56, 13, "West Stall Hall\n(roundhouse)", 8)
m.solid(SHED, "-", kind="bldg", lvl="G")
m.label(80, 1.8, "hauler shed", 7, twin=False)
m.area(TOWER, "G")
m.label(80, 96.2, "CONTROL TOWER", 8, bold=True, twin=False, fill="#fff")
m.area(TRENCH, "P")
m.area(CORE_ROOM, "P")
m.overlay(TRENCH, "trench", lvl="G")
m.overlay(CORE_ROOM, "trench", lvl="G")                                        # drawn over the yard: the trench cuts under the tracks
m.label(66, 58, "Steam Trench (-2.5)", 7, twin=False)
m.area(GALLERY, "H")
m.label(60, 18.5, "Roundhouse Gallery +4 (enclosed)", 7)
m.area(TBRIDGE, "H")

for x in (27.6, 45.6, 63.6):                     # side tracks (W1, W2, W3) and their East twins
    m.overlay(R(x - 0.5, 22, 1, 72), "track", lvl="G")
m.overlay(R(79.5, 0, 1, 110), "track", twin=False)

# ---------------------------------------------------------------- the haul line train
CAR_CALM = [R(78.4, 26, 1.6, 20.5), R(78.4, 52, 1.6, 10), R(78.4, 68, 1.6, 11)]   # coupled pair (y 26-46.5), single cars (52-62, 68-79)
for s in CAR_CALM: m.solid(s, "G", states={PARKED}, kind="box")
m.solid(R(78.4, 3, 1.6, 12), "-", states={PARKED}, kind="machine", lvl="G")   # the hauler, waiting in its shed
m.solid(R(78.4, 40.5, 1.6, 12), "G", states={HAULED}, kind="machine")  # hauler, stopped at the head of the train
m.solid(R(78.4, 52.5, 1.6, 41.5), "G", states={HAULED}, kind="box")  # the four cars, coupled nose to tail up to the furnace gate
m.label(80, 6.5, "hauler", 7, twin=False, states={PARKED}, fill="#fff")
m.label(80, 46, "hauler", 7, twin=False, states={HAULED}, fill="#fff")
m.overlay(R(78.4, 46.5, 1.6, 5.5), "hazard", states={PARKED})   # Coupler Gap: the crossing between the parked cars

# ---------------------------------------------------------------- rolling stock on the side tracks (full cover)
STOCK = [
    R(26, 25, 3.2, 19), R(26, 52, 3.2, 18), R(26, 78, 3.2, 13),            # W1: gaps y 22-25, 44-52, 70-78, 91-94
    R(44, 22, 3.2, 14), R(44, 42, 3.2, 16), R(44, 64, 3.2, 20),            # W2: gaps y 36-42, 58-64, 84-94
    R(62, 22, 3.2, 8), R(62, 36, 3.2, 14), R(62, 56, 3.2, 20), R(62, 82, 3.2, 12),   # W3: gaps 30-36, 50-56, 76-82
]
for s in STOCK: m.solid(s, "G", kind="box")
YARD_SOLIDS = [                                                            # aisle blocks alternate sides, each touching a car string or edge
    R(14, 26, 7, 4), R(19, 37, 7, 4), R(19, 53, 7, 4), R(14, 74, 7, 4), R(19, 86, 7, 4),      # west aisle: crate stacks, ash bin, aisle screens
    R(29.2, 30, 9, 4), R(35, 44, 9, 4), R(29.2, 58, 9, 4), R(35, 72, 9, 4), R(29.2, 86, 9, 4),  # aisle A: sand towers, switch huts
    R(47.2, 26, 9, 4), R(53, 40, 9, 4), R(47.2, 63, 9, 4), R(53, 74, 9, 4), R(47.2, 86, 9, 4),  # aisle B: signal cabins, ash hoppers
    R(65.2, 30, 8, 4), R(70.4, 40, 8, 4), R(65.2, 63, 8, 4), R(70.4, 74, 8, 4), R(65.2, 86, 8, 4),  # aisle C: pump houses, coal tenders
]
YARD_SOLIDS += [R(57.2, 48.6, 3, 6), R(69.5, 33.8, 3, 3), R(66.9, 50.8, 3, 3), R(72.1, 78.2, 3, 4.6), R(33.5, 42.5, 3, 3),
                R(72.4, 67.9, 3, 3), R(33.8, 67.8, 3, 3), R(17.4, 56.7, 3, 3), R(22.8, 67, 3, 3),
                R(39.7, 62.1, 3, 3), R(29.5, 75.7, 3, 3), R(38.7, 38.5, 3, 3), R(47.3, 43.2, 3, 3), R(53.8, 80, 3, 3),
                R(73, 50, 3, 3)]   # buffer stop at the Coupler Gap's mouth   # crate stacks and signal relay boxes
for s in YARD_SOLIDS: m.solid(s, "G")
for s in (R(22, 46, 3, 1.2), R(40, 52, 1.2, 3), R(58, 32, 1.2, 3), R(56, 69, 3, 1.2), R(40, 90, 3, 1.2), R(58, 91, 1.2, 2.5)):
    m.low(s, "G")                                                          # rail sleepers stacks, drums
for s in (C(31, 50, 1.4), C(50, 30, 1.4), C(68, 78, 1.4)):                  # steam vents (cosmetic; never across a sightline)
    m.overlay(s, "mist", lvl="G")

# ---------------------------------------------------------------- roundhouse
ROUND_SOLIDS = [
    R(45.5, 0, 1, 21.5),                                                   # west wall
    R(46, 21, 6, 1), R(58, 21, 4, 1), R(68, 21, 10.4, 1),                  # south wall: doors x 52-58, 62-68
    R(50, 0, 1, 5.5), R(58, 0, 1, 17.5), R(66, 0, 1, 9),                        # engine stall dividers (the first is short: the way round to the gallery stair)
    R(52, 1, 5, 5.5), R(60, 1, 5, 7),                                        # parked locomotives
    R(60, 12, 3, 3), R(51.5, 11.5, 3, 3),                                  # sand hopper columns
    R(70.5, 0, 1, 21.5),                                                   # shed wall: the stall halls don't see each other
]
for s in ROUND_SOLIDS: m.solid(s, "G")
m.door(R(78.4, 21, 1.6, 1), open_in=set())                                  # track door: open only during the haul
m.label(80, 23.5, "track door", 7, twin=False)

# ---------------------------------------------------------------- control tower
TOWER_SOLIDS = [R(72, 93.5, 1, 1), R(76, 93.5, 2.4, 1), R(78.4, 94, 1.6, 16), R(71.5, 94, 1, 16)]
for s in TOWER_SOLIDS: m.solid(s, "G")
m.label(80, 101, "track\ntunnel", 7, twin=False, fill="#fff")

# ---------------------------------------------------------------- crew hall (spawn)
HALL_SOLIDS = [R(13.5, 45, 1, 1), R(13.5, 49, 1, 12), R(13.5, 64, 1, 1),         # east wall: doors y 46-49 and 61-64
               R(9, 45, 1, 8.5), R(9, 56.5, 1, 8.5),                              # baffle, gap y 53.5-56.5 (faces the wall between the doors)
               R(5.5, 49, 1, 12),                                                 # return screen
               R(14.5, 44.5, 5.5, 1), R(14.5, 64.5, 5.5, 1),                      # porch wing walls
               R(19, 45.5, 1, 5)]                                                 # north porch return: screens the north door from W1's gap
for s in HALL_SOLIDS: m.solid(s, "G")
for y in (46, 61): m.door(R(13.6, y, 0.8, 3))
m.door(R(52, 21.1, 6, 0.8)); m.door(R(62, 21.1, 6, 0.8)); m.door(R(73, 93.6, 3, 0.8))

# ---------------------------------------------------------------- trench and bridges
for s in (R(64, 55.5, 2, 2.6), R(70, 57.9, 2, 2.6)):                      # valve housings: a double jog on each side
    m.solid(s, "P", kind="machine")
m.solid(R(78.5, 56.5, 1.5, 3), "P", kind="machine")                        # island housing in the core room (3 m passes both sides)
for s in (R(73.5, 16, 1.5, 2.5), R(78.5, 18.5, 1.5, 2.5)):                 # gallery chicane over the shed (2.5 m passes)
    m.solid(s, "H", kind="machine")
m.stair(R(50, 56, 4, 4), "0>-2.5", lvls="GP", ends="lo")   # trench stair: down eastward into the trench
m.stair(R(70, 51.5, 3, 4), "-2.5>0", lvls="GP")             # Aisle C stair: up northward out of the trench
m.stair(R(47, 8.3, 3, 7.7), "0>+4", lvls="GH")                               # roundhouse gallery stairs
m.stair(R(73.5, 97.8, 3, 7.7), "0>+4")                                        # tower stair: up southward to the bridge

# ---------------------------------------------------------------- spawns, modes, sightlines
m.spawnpts(R(0.5, 51, 4.5, 8))
m.overlay(C(80, 55, 1.2), "core", twin=False)
m.label(80, 52.6, "core", 7, twin=False, bold=True, fill="#7a5230")
m.overlay(C(23, 81, 1.2), "core")                                           # core sockets (West delivers to the East one)
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="#6b5440"/>', "boxcar / tank car (4 m)")
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="#4a4f57"/>', "hauler / machinery")
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="url(#hazard)" stroke="#c99400"/>', "Coupler Gap (crossing)")
m.legend('<circle cx="{x9}" cy="{y7}" r="7" fill="#e8a400" stroke="#7a5230"/>', "core / sockets")
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="#86b9b5" stroke="#4d7f7b"/>', "Steam Trench (-2.5, covered culvert)")

# Key sightlines (CINDERYARD.md §3.2), each confirmed clear by the check's ray tracer.
m.sight((42.9, 93.4), (64.7, 50.6), "S1 48 m", at=(50, 80))
m.sight((14.6, 93.1), (61.4, 89.9), "S2 47 m", at=(34, 92.2))
m.sight((54.6, 60.0), (85.4, 55.4), "S3 31 m", at=(66, 62.2))
m.sight((82.4, 73.4), (96.3, 30.6), "S4 45 m", at=(91, 40))
m.sight((65.8, 48), (94.2, 48), "S5 28 m", states={PARKED}, at=(70, 46.4))
m.sight((65.9, 29.4), (113.0, 16.3), "S6 49 m", at=(88, 25.5))

# ---------------------------------------------------------------- sight zones
GROUND = [YARD, HALL, ROUND_W, TOWER]
DAMAGE = [HALL, R(14, 44, 3, 22)]
m.zone("yard ground 0 (Parked)", GROUND, states={PARKED}, tags="G",
       spawn=[R(0.5, 51, 4.5, 8), R(9, 53.5, 1, 3)], damage=DAMAGE)
m.zone("yard ground 0 (Hauled)", GROUND, states={HAULED}, tags="G",
       spawn=[R(0.5, 51, 4.5, 8), R(9, 53.5, 1, 3)], damage=DAMAGE)
m.zone("Steam Trench -2.5 (with its stairwells)", [TRENCH, CORE_ROOM, R(50, 56, 4, 4), R(70, 51.5, 3, 4)], tags="P")
m.zone("enclosed bridges +4", [GALLERY, TBRIDGE], tags="H")

# ---------------------------------------------------------------- section along the Haul Line (x = 80)
SEC = [
    ("slab", 0, 110, 0, "#d8d2c4", ""),
    ("block", 0, 21, 0, 9, "#a59c8e", "", "#222"), ("text", 10.5, 9.8, "hauler shed (roundhouse)"),
    ("slab", 16, 21, 4, "#c3aee6", ""), ("text", 18.5, 5.4, "gallery +4"),
    ("block", 3, 15, 0, 3.4, "#4a4f57", "hauler (Parked)", "#fff"),
    ("block", 26, 46.5, 0, 4, "#6b5440", "cars (Parked)", "#fff"),
    ("block", 52, 62, 0, 4, "#6b5440", "car", "#fff"), ("block", 68, 79, 0, 4, "#6b5440", "car", "#fff"),
    ("outline", 40.5, 94, 0, 4.4, ""), ("text", 67, 5.0, "Hauled: hauler + 4 cars, y 40.5-94"),
    ("band", 53.5, 62.5, -2.5, 0, "#86b9b5", 0.8, ""), ("text", 58, -3.4, "core room, Steam Trench -2.5"),
    ("block", 94, 110, 0, 14, "#a59c8e", "control tower", "#222"),
    ("slab", 105.5, 109.5, 4, "#c3aee6", ""), ("text", 104, 5.4, "bridge +4"),
]
m.section("cinder-yard-section.svg", "CINDER YARD — section along the Haul Line (x = 80), north on the left",
          110, -4, 15, SEC, left="N", right="S", levels=[-2.5, 0, 4], sx=8, sz=14)

if __name__ == "__main__":
    m.main()
