#!/usr/bin/env python3
"""Saltreach blockout: one table of shapes, drawn to SVG and checked for sightlines.

    python3 saltreach.py           writes saltreach-still.svg, saltreach-flash.svg, saltreach-section.svg
    python3 saltreach.py --check   longest clear line per zone, spawn screening, stair clearance

Map space is metres, x west->east (0..200), y north->south (0..128). The map is mirrored
across x = 100, the fallen tower's spine. Shapes are listed for the West half (anything on
the centre line is listed as its west half); the East twin is added automatically.
See ../maplib.py for conventions and ../SALTREACH.md for the design.
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from maplib import Map, R, C, P

STILL, FLASH = "still", "flash"
m = Map("SALTREACH", 200, 128, sym="mirror", scale=5, out=os.path.dirname(os.path.abspath(__file__)),
        note="Metres (ticks every 10 m). Mirrored across the tower's spine (x = 100). West / East depots.")
m.level("G", "0 m", "#efece4", "salt flat / tower floor")
m.state(STILL, "STILL (before the Shift)")
m.state(FLASH, "MIRROR FLASH (after the Shift; one glare band lit at a time)")
m.band("N", "#b9b2a3", "NORTH: open salt flat (out of bounds for 6v6; Landfall space)")
m.band("S", "#b9b2a3", "SOUTH: evaporation ponds (out of bounds)")

# ---------------------------------------------------------------- areas
FLAT = R(14, 8, 80, 112)
DEPOT = R(0, 54, 14, 20)
TUBE = R(94, 24, 6, 80)
ROOT = R(94, 8, 6, 16)
CROWN = R(94, 104, 6, 16)
m.area(FLAT, "G")
m.area(DEPOT, "G", "West\nDepot", at=(3, 56.3))
m.area(TUBE, "G")
m.area(ROOT, "G")
m.area(CROWN, "G")
for x, side in ((26, "WEST"), (174, "EAST")):
    m.label(x, 11.5, f"{side} SALT WORKS", 9, bold=True, twin=False)
    m.label(x, 118.5, f"{side} SOLAR FIELD", 9, bold=True, twin=False)
m.label(100, 18, "THE ROOT", 8, bold=True, twin=False)
m.label(100, 124, "THE CROWN", 8, bold=True, twin=False)

# ---------------------------------------------------------------- the fallen tower
SHELL = [R(94, 23, 1, 7), R(94, 34, 1, 11), R(94, 49, 1, 14), R(94, 66, 1, 13), R(94, 83, 1, 11), R(94, 98, 1, 7)]   # breaches y 30-34, 45-49, 63-66, 79-83, 94-98
SHELL += [R(94, 23, 4, 1), R(94, 104, 4, 1)]                       # end walls, gates x 98-102 at each end
BULK = [R(95, 39, 3.75, 1), R(97.5, 55, 2.5, 1), R(95, 72, 3.75, 1), R(95, 88, 3.75, 1)]   # old floor decks, now bulkheads
for s in SHELL + BULK: m.solid(s, "G", kind="bldg")
m.solid(R(98, 60.5, 2, 7), "G", kind="machine")                     # governor housing in the Core Chamber
m.solid(R(98, 29, 2, 6), "G", kind="machine")                       # a fallen hoist frame
m.solid(R(98, 93, 2, 6), "G", kind="machine")                       # the crown's drive housing
m.solid(R(98, 44.5, 2, 5), "G", kind="machine")                       # the tower's stair core, lying on its side
m.solid(R(98, 77, 2, 7), "G", kind="machine")                       # the lift shaft, lying on its side
for y, t in ((31.5, "Root\nChamber"), (43, "Stair\nChamber"), (70, "Core"), (85, "Lift\nChamber"), (96.5, "Crown\nChamber")):
    if t: m.label(100, y, t, 6, twin=False)

# ---------------------------------------------------------------- depot (spawn)
HALL = [R(13.5, 54, 1, 1), R(13.5, 58, 1, 12), R(13.5, 73, 1, 1),
        R(9, 54, 1, 8.5), R(9, 65.5, 1, 8.5), R(5.5, 58, 1, 12),
        R(14.5, 53.5, 5.5, 1), R(14.5, 73.5, 5.5, 1),
        R(19, 54.5, 1, 8), R(19, 66.5, 1, 7)]                           # porch returns: one 4 m porch mouth facing the wall between the doors
for s in HALL: m.solid(s, "G")
for y in (55, 70): m.door(R(13.6, y, 0.8, 3))
m.spawnpts(R(0.5, 60, 4.5, 8))

# ---------------------------------------------------------------- the flat: three bands of open fields, split by two long dividers
# The salt conveyor (y 44-46) and the panel wall (y 82-84) cut each half into three bands; each band is a wide-open West field
# (x 14-50) and a busier tower flank (x 60-94), joined around one large structure. Gaps in the dividers sit behind baffles,
# so no line runs from one band through a gap and on across the next.
CONVEYOR = [R(14, 44, 18, 2), R(38, 44, 32, 2), R(76, 44, 18, 2)]        # gaps x 32-38 and 70-76
PANELWALL = [R(14, 82, 26, 2), R(46, 82, 18, 2), R(70, 82, 20, 2)]       # gaps x 40-46 and 64-70
for s_ in CONVEYOR: m.solid(s_, "G", kind="machine")
for s_ in PANELWALL: m.solid(s_, "G", kind="box")
SPINE = [R(50, 8, 10, 28),        # pump house (north band; the band's two sides join south of it, y 36-44)
         R(50, 46, 10, 28),       # panel stacks (middle band; joined south of them, y 74-82)
         R(50, 84, 10, 18), R(50, 108, 10, 12)]   # inverter hall and inverter annex (gap y 102-108: the Solar Field's second way in)
for s_ in SPINE: m.solid(s_, "G", kind="machine")
BAFFLES = [R(29, 49, 12, 4), R(69, 49, 11, 4),       # salt-bag stacks behind the conveyor gaps
           R(36, 87, 11, 4), R(63, 90, 8, 4),         # panel crates behind the panel-wall gaps
           R(75, 84, 5, 6),                           # cable reel against the panel wall
           R(63, 99, 3, 12)]                          # baffle east of the inverter gap
for s_ in BAFFLES: m.solid(s_, "G", kind="box")
FIELD = [R(26, 56, 6, 20),        # the Screen: salt-bag wall 3.5 m tall in front of the depot porch
         R(36, 74, 4, 8),         # brine tank against the panel wall
         R(20, 88, 6, 6),         # socket shed
         R(64, 32, 6, 12),        # conveyor head
         R(64, 62, 6, 12),        # transformer
         R(70, 74, 6, 8),         # switch house
         R(80, 100, 8, 14)]       # cable-drum stack by the Crown
for s_ in FIELD: m.solid(s_, "G", kind="machine")
MOUNDS = [C(24, 20, 6), C(79, 21, 6)]                     # salt mounds (6 m tall, steep: blocking collision)
for s_ in MOUNDS: m.solid(s_, "G", kind="box")
FLANK = [R(80, 27, 6, 10), R(80, 46, 6, 10), R(80, 60, 6, 10), R(80, 70, 6, 12), R(80, 88, 6, 8),   # tower flank: wreckage in front of the breaches
         R(90, 37, 4, 7), R(90, 55, 4, 5), R(90, 70, 4, 5), R(90, 86.5, 4, 4),                     # shell fragments against the tube between them
         R(88, 21, 6, 3)]                                                                          # anchor block at the tube's north corner
for s_ in FLANK: m.solid(s_, "G", kind="bldg")
# solar panel rows: low cover (1.1 m) in the open fields; rows inside a lit glare band retract (SALTREACH.md section 6)
PANELS = [R(22, 28, 6, 1.5), R(38, 28, 6, 1.5), R(38, 37, 6, 1.5), R(69, 22, 1.5, 6),           # band N
          R(36, 66, 8, 1.5), R(74.5, 64, 1.5, 6),                                                # band M
          R(40, 96, 6, 1.5), R(66, 100, 8, 1.5),                                                 # band S
          R(28, 104, 8, 1.5), R(18, 112, 8, 1.5), R(38, 108, 8, 1.5), R(66, 110, 8, 1.5)]                                                # south of the bands: never retract
for s_ in PANELS: m.low(s_, "G")
# ---------------------------------------------------------------- the Root (tower base stump) and the Crown (mirror array)
m.solid(R(96, 8, 4, 10), "G", kind="bldg")                          # the stump: torn foundation of the tower's base
m.solid(C(100, 113, 3), "G", kind="machine", twin=False)              # the Crown's hub
for s_ in (R(91, 108, 5, 1.2), R(91, 113, 1.2, 7), R(95, 116, 5, 4)):   # mirror frames (4 m, on actuators)
    m.solid(s_, "G", kind="glass")

# ---------------------------------------------------------------- Mirror Flash: three glare bands, one lit at a time (SALTREACH.md §6)
for y0, name in ((24, "N"), (54, "M"), (84, "S")):
    m.overlay(R(14, y0, 80, 20), "glare", states={FLASH}, lvl="G")
    m.label(17, y0 + 2.4, f"glare band {name}", 7, states={FLASH}, fill="#8a6d00")

# ---------------------------------------------------------------- modes
for s_ in (R(21, 32, 2, 8), R(14, 32, 7, 1.5)):                            # L screen round the Salt Works cluster
    m.solid(s_, "G", kind="box")
m.spawnpts(R(15, 34, 5, 5), "fwd")                                          # forward cluster (Salt Works only)
m.relay("A", 46, 64, states={STILL}); m.relay("C", 154, 64, states={STILL}); m.relay("B", 100, 58, states={STILL})
m.relay("A", 66, 78, states={FLASH}); m.relay("C", 134, 78, states={FLASH}); m.relay("B", 100, 20.5, states={FLASH})
m.overlay(C(100, 58, 1.2), "core", twin=False, states={STILL})
m.overlay(C(23, 97, 1.2), "core")                                           # core sockets (West delivers to the East one)
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="#fff3b0" stroke="#e0b000" stroke-dasharray="6 3"/>', "glare band (Mirror Flash)")
m.legend('<circle cx="{x9}" cy="{y7}" r="7" fill="#e8a400" stroke="#7a5230"/>', "core / sockets")

# Key sightlines (SALTREACH.md §3.2), each confirmed clear by the check's ray tracer.
m.sight((14.5, 23.1), (63.4, 43.4), "S1 53 m", at=(36, 30.5))
m.sight((95.9, 24.9), (139.4, 54.2), "S2 52 m", at=(124, 42))
m.sight((22.9, 46.9), (57.4, 81.4), "S3 49 m", at=(44, 70.5))
m.sight((83.9, 8.9), (118.4, 43.4), "S4 49 m", at=(84, 13))
m.sight((65.9, 74.9), (81.2, 119.4), "S5 47 m", at=(70, 108))

# ---------------------------------------------------------------- zones
GROUND = [FLAT, DEPOT, TUBE, ROOT, CROWN]
DAMAGE = [DEPOT, R(14, 46, 18, 36)]                 # the depot, its porch, the lane behind the Screen and both lane ends
for st in (STILL, FLASH):
    m.zone(f"salt flat 0 ({st})", GROUND, states={st}, tags="G",
           spawn=[R(0.5, 60, 4.5, 8), R(9, 62.5, 1, 3)], damage=DAMAGE)

# ---------------------------------------------------------------- section along the tower's spine (x = 100)
SEC = [
    ("slab", 0, 128, 0, "#efece4", ""),
    ("block", 8, 18, 0, 9, "#a59c8e", "stump", "#222"), ("text", 13, 10, "the Root"),
    ("outline", 23, 105, 0, 12, ""), ("text", 64, 13, "the fallen tower: a hollow tube 12 m across, lying on its side"),
    ("block", 39, 40, 2.4, 12, "#a59c8e", "", "#222"), ("block", 55, 56, 0, 12, "#a59c8e", "", "#222"),
    ("block", 72, 73, 2.4, 12, "#a59c8e", "", "#222"), ("block", 88, 89, 2.4, 12, "#a59c8e", "", "#222"),
    ("text", 47.5, 6.5, "bulkheads (old floors)"), ("text", 47.5, 5.3, "hatches 2.4 m tall"),
    ("block", 29, 35, 0, 4, "#4a4f57", "hoist", "#fff"), ("block", 44.5, 49.5, 0, 3, "#4a4f57", "", "#fff"), ("block", 60.5, 67.5, 0, 3.5, "#4a4f57", "governor", "#fff"),
    ("block", 77, 84, 0, 3, "#4a4f57", "lift", "#fff"), ("block", 93, 99, 0, 4, "#4a4f57", "drive", "#fff"),
    ("block", 110, 116, 0, 6, "#4a4f57", "hub", "#fff"), ("block", 116, 120, 0, 4, "#4a4f57", "", "#fff"), ("text", 113, 7, "the Crown (mirrors 4 m)"),
    ("band", 24, 44, 0, 8, "#fff3b0", 0.7, ""), ("band", 54, 74, 0, 8, "#fff3b0", 0.7, ""), ("band", 84, 104, 0, 8, "#fff3b0", 0.7, ""),
    ("text", 34, -1.2, "glare band N"), ("text", 64, -1.2, "band M"), ("text", 94, -1.2, "band S"),
]
m.section("saltreach-section.svg", "SALTREACH — section along the tower's spine (x = 100), north on the left; glare bands shown as they lie beside the tube",
          128, -3, 16, SEC, left="N", right="S", levels=[0, 12], sx=7, sz=14)

if __name__ == "__main__":
    m.main()
