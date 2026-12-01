#!/usr/bin/env python3
"""Glasshouse blockout: one table of shapes, drawn to SVG and checked for sightlines.

    python3 glasshouse.py           writes glasshouse-calm.svg, glasshouse-mist.svg, glasshouse-section.svg
    python3 glasshouse.py --check   longest clear line per zone, and spawn screening

Map space is metres, x west->east (0..100), y north->south (0..100). The map is
mirrored across x = 50: shapes are listed for the West half (and anything that
straddles the centre line is listed as its west part); the East twin is added
automatically. North (the moisture inlet) and south (the orchards) differ.
See ../maplib.py for conventions and ../GLASSHOUSE.md for the design.
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from maplib import Map, R, C, P

CALM, MIST = "calm", "mist"
m = Map("GLASSHOUSE", 100, 100, sym="mirror", scale=8,
        note="Metres (ticks every 10 m). Mirrored across x = 50. Teams: West / East airlocks. A stepped bowl: floor 0 at the centre, rising to +15 at the crown.")
m.level("A", "0 m", "#b9d3a8", "atrium floor")
m.level("L", "+5 m", "#dcdcdc", "Lab Ring")
m.level("T", "+10 m", "#ecd49e", "terraces / airlocks")
m.level("K", "+15 m", "#9cc0e6", "crown walks")
m.state(CALM, "CALM (before the Shift)")
m.state(MIST, "MIST (after Condensation Vent)")
m.band("N", "#5b86b0", "NORTH: the feeding Stormglass tower and its moisture line")
m.band("S", "#7d8f5a", "SOUTH: terraced hills and the old orchards (out of bounds)")

DOME = P((30, 0), (70, 0), (100, 30), (100, 70), (70, 100), (30, 100), (0, 70), (0, 30))
m.backdrop(DOME, "#fbfaf6")

# ---------------------------------------------------------------- shapes by level (West half)
ATRIUM = R(36, 36, 14, 28)
LAB_W, LAB_N, LAB_S = R(30, 30, 6, 40), R(36, 30, 14, 6), R(36, 64, 14, 6)
BAND_W = R(14, 22, 16, 56)
CORNER_NW = P((14, 22), (22, 14), (30, 14), (30, 22))
CORNER_SW = P((14, 78), (30, 78), (30, 86), (22, 86))
BAND_N, BAND_S = R(30, 14, 20, 16), R(30, 70, 20, 16)
AIRLOCK = R(0, 40, 14, 20)
CROWN_N_STUB, CROWN_N_SPAN = R(30, 8, 12, 6), R(42, 8, 8, 6)
CROWN_S_STUB, CROWN_S_SPAN = R(30, 86, 12, 6), R(42, 86, 8, 6)

m.area(ATRIUM, "A")
m.label(50, 40.5, "ATRIUM (0)", 10, bold=True, twin=False)
for s in (LAB_W, LAB_N, LAB_S): m.area(s, "L")
m.label(33, 34, "West\nLab Ring", 8)
for s in (BAND_W, CORNER_NW, CORNER_SW, BAND_N, BAND_S): m.area(s, "T")
m.label(19, 30, "West Inlet\nTerrace", 8); m.label(19, 70, "West Orchard\nTerrace", 8)
m.label(38, 24.5, "Inlet\nTerrace", 8, twin=False); m.label(38, 78, "Orchard\nTerrace", 8, twin=False)
m.area(AIRLOCK, "T", "West\nAirlock", at=(3.5, 42))
m.area(CROWN_N_STUB, "K"); m.area(CROWN_S_STUB, "K")
m.area(CROWN_N_SPAN, "K", ghost={CALM}); m.area(CROWN_S_SPAN, "K", ghost={CALM})
m.label(50, 6.5, "North Crown Walk +15 (centre span extends in Mist)", 8, twin=False)
m.label(50, 93.5, "South Crown Walk +15", 8, twin=False)

# ---------------------------------------------------------------- solids
# the Moisture Column: full height; its condenser crown (r 20, +12..+20) blocks crown-walk lines only
m.solid(C(50, 50, 4), "ALTK", twin=False, kind="machine")
m.label(50, 50, "Moisture\nColumn", 8, twin=False, fill="#fff")
m.overlay(C(50, 50, 20), "track", twin=False)
m.label(50, 72.5, "condenser crown overhead (r 20 m, +12 to +20)", 7, twin=False, fill="#7a5230")
m.solid(C(50, 50, 20), "K", twin=False, kind="none")
m.solid(R(48, 36, 2, 4), "ALTK", kind="machine")          # north lift shaft (x 48-52)
m.solid(R(48, 60, 2, 4), "ALTK", kind="machine")          # south lift shaft
m.solid(C(42, 50, 2), "ALT", kind="wall")                 # vine pillars (full height, wrapped in vines)
for c in (C(39, 45, 3), C(39, 55, 3)):                    # hanging gardens: planters hung from the condenser, +9 to +13
    m.solid(c, "T", kind="none"); m.overlay(c, "ice", lvl="T")
A_SOLIDS = [R(39, 45, 3, 1.2), R(39, 54, 3, 3), R(44, 41, 2, 2)]
m.low(A_SOLIDS[0], "A"); m.solid(A_SOLIDS[1], "A", kind="box"); m.solid(A_SOLIDS[2], "A", kind="box")
# Lab Ring: lab pods and the atrium-side rail breaks
L_SOLIDS = [R(30, 41, 4, 3), R(32, 56, 4, 3), R(40, 30, 3, 4), R(40, 66, 3, 4)]
for s in L_SOLIDS: m.solid(s, "L")
# terraces: hydroponic racks along the inner edge (2.5 m, block sight), bay walls, inlet machinery
T_SOLIDS = [
    # the terraces' inner wall (glass curtain wall, frosted): the bowl is seen only through overlooks
    R(29, 22, 1, 15), R(29, 40, 1, 20), R(29, 63, 1, 15),                       # west wall; overlooks y 37-40, 60-63
    R(30, 29, 20, 1),                                                            # north wall (solid)
    R(30, 70, 20, 1),                                                            # south wall (solid)
    R(14, 47, 9, 1), R(21, 54, 9, 1),                                            # west band bay walls
    R(44, 14, 6, 7), R(44, 26, 6, 3), R(48, 21, 2, 3),                          # Inlet pumps: the crossing jogs under the centre pump
    R(35, 77, 3, 3), R(41, 82, 3, 3), R(46, 73, 4, 10),                         # orchard tree tubs; Orchard Pavilion (x 46-54)
    R(29.5, 14, 1, 4), R(29.5, 21, 1, 1),                                        # NW corner / north band wall, door y 18-21
    R(29.5, 78, 1, 2), R(29.5, 83, 1, 3),                                        # SW corner / south band wall, door y 80-83
]
for s in T_SOLIDS: m.solid(s, "T")
for s in (R(18, 30, 3, 1.2), R(22, 64, 3, 1.2), R(33, 20, 1.2, 3), R(33, 74, 4, 1.2), R(40, 83, 1.2, 3)):
    m.low(s, "T")
# airlock: baffle and return screen
AIR_SOLIDS = [R(13.5, 43.5, 1, 5), R(13.5, 51.5, 1, 5),                         # airlock east wall: doors y 40.5-43.5, 48.5-51.5, 56.5-59.5
              R(13.5, 40, 1, 0.5), R(13.5, 59.5, 1, 0.5),
              R(9, 40, 1, 8.5), R(9, 51.5, 1, 8.5),                               # baffle wall, gap y 48.5-51.5
              R(5.5, 44, 1, 12)]                                                  # return screen in front of the spawn points
for s in AIR_SOLIDS: m.solid(s, "T")
m.door(R(13.6, 40.5, 0.8, 3)); m.door(R(13.6, 48.5, 0.8, 3)); m.door(R(13.6, 56.5, 0.8, 3))
# crown walk: condenser fins
m.solid(R(36, 8, 1.5, 2.5), "K", kind="machine")

# ---------------------------------------------------------------- stairs, lifts, vines
m.stair(R(36.5, 40.5, 9.5, 3), "0>+5")        # atrium -> Lab Ring (west, north)
m.stair(R(36.5, 56.5, 9.5, 3), "0>+5")
m.stair(R(38, 20.5, 3, 9.5), "+5>+10")        # Lab Ring -> Inlet Terrace (north band)
m.stair(R(20.5, 59, 9.5, 3), "+5>+10")        # Lab Ring -> west band (south bay)
m.stair(R(40, 70.5, 3, 9.5), "+5>+10")        # Lab Ring -> Orchard Terrace
m.stair(R(31, 14, 3, 9.5), "+10>+15")         # Inlet Terrace -> North Crown Walk
m.stair(R(31, 76.5, 3, 9.5), "+10>+15")       # Orchard Terrace -> South Crown Walk
m.overlay(R(48, 37, 2, 2.6), "hazard")          # lifts (optional): 0 <-> +5, inside solid shafts
m.overlay(R(48, 60.4, 2, 2.6), "hazard")
m.label(50, 34.8, "lift", 7, twin=False); m.label(50, 65.4, "lift", 7, twin=False)
for s in (R(30.2, 37, 0.6, 3), R(30.2, 60, 0.6, 3)):  # vine walls: optional climbs from the Lab Ring (+5) up to the overlooks (+10)
    m.overlay(s, "light", lvl="T")
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="#ffe680" stroke="#d4a900"/>', "vine wall (optional climb)")
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="url(#hazard)" stroke="#c99400"/>', "lift (optional)")
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="url(#mist)" stroke="#8aa0b0"/>', "mist (Mist state)")
m.legend('<circle cx="{x9}" cy="{y7}" r="7" fill="#dff3ff" stroke="#6aa9d8"/>', "hanging garden (+9 to +13)")

# ---------------------------------------------------------------- mist (fills 0 and +5 up to +7.5 m)
for s in (ATRIUM, LAB_W, LAB_N, LAB_S):
    m.overlay(s, "mist", states={MIST}, lvl="K")

# ---------------------------------------------------------------- spawns, modes
m.spawnpts(R(0.5, 46, 4.5, 8))
m.site("SEED VAULT", R(64, 30, 6, 12), twin=False)
m.site("ORCHARD", R(74, 72, 12, 10), twin=False)
m.relay("A", 33, 50, states={CALM}); m.relay("B", 50, 43.5, states={CALM}); m.relay("C", 67, 50, states={CALM})
m.relay("A", 22, 26, states={MIST}); m.relay("B", 50, 11, states={MIST}); m.relay("C", 78, 26, states={MIST})
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="none" stroke="#b0006a" stroke-width="2.5" stroke-dasharray="5 3"/>', "Groundstrike site (def. East)")
m.legend('<circle cx="{x9}" cy="{y7}" r="7" fill="#e8a400" stroke="#7a5230"/>', "Core Rush core / sockets")
m.label(50, 46.4, "CORE", 7, twin=False, bold=True, fill="#7a5230")
m.overlay(C(50, 45.2, 1), "light", twin=False)
m.overlay(C(76, 50, 1.2), "light")                      # core sockets on each team's Porch (West delivers to the East socket)

# ---------------------------------------------------------------- sight zones
WALK_T = [BAND_W, CORNER_NW, CORNER_SW, BAND_N, BAND_S, AIRLOCK]
VOID = [ATRIUM, LAB_W, LAB_N, LAB_S]
m.zone("atrium 0", [ATRIUM], tags="A")
m.zone("Lab Ring +5 (sees across the atrium)", [LAB_W, LAB_N, LAB_S], region=[LAB_W, LAB_N, LAB_S, ATRIUM], tags="L")
m.zone("terraces and airlocks +10 (sees across the bowl)", WALK_T, region=WALK_T + VOID, tags="T",
       spawn=[R(0.5, 46, 4.5, 8)], damage=[AIRLOCK, R(14, 39, 3, 22)])
m.zone("crown walks +15 (Calm, stubs)", [CROWN_N_STUB, CROWN_S_STUB], states={CALM},
       region=[CROWN_N_STUB, CROWN_S_STUB, R(30, 14, 20, 72)], tags="K")
m.zone("crown walks +15 (Mist, spans out)", [CROWN_N_STUB, CROWN_N_SPAN, CROWN_S_STUB, CROWN_S_SPAN], states={MIST},
       region=[CROWN_N_STUB, CROWN_N_SPAN, CROWN_S_STUB, CROWN_S_SPAN, R(30, 14, 20, 72)], tags="K")

# ---------------------------------------------------------------- section through x = 50, north on the left
SEC = [
    ("slab", 8, 14, 15, "#9cc0e6", "crown span +15"), ("slab", 86, 92, 15, "#9cc0e6", "crown span +15"),
    ("text", 11, 17.6, "(Mist only)"), ("text", 89, 17.6, "(Mist only)"),
    ("slab", 14, 30, 10, "#ecd49e", "Inlet Terrace +10"), ("slab", 70, 86, 10, "#ecd49e", "Orchard Terrace +10"),
    ("slab", 30, 36, 5, "#dcdcdc", "Lab +5"), ("slab", 64, 70, 5, "#dcdcdc", "Lab +5"),
    ("slab", 36, 64, 0, "#b9d3a8", ""), ("text", 41, -1.2, "atrium floor 0"),
    ("block", 46, 54, 0, 22, "#4a4f57", "Moisture\nColumn", "#fff"),
    ("block", 30, 70, 12, 14, "#4a4f57", "condenser crown (+12 to +20)", "#fff"),
    ("block", 36, 40, 0, 22, "#4a4f57", "lift", "#fff"), ("block", 60, 64, 0, 22, "#4a4f57", "lift", "#fff"),
    ("band", 30, 70, 0, 7.5, "#8aa0b0", 0.35, "mist to +7.5 (Mist state)"),
    ("block", 14, 21, 10, 14, "#4a4f57", "inlet", "#fff"), ("block", 21, 24, 10, 13, "#4a4f57", "pump", "#fff"),
    ("block", 26, 29, 10, 14, "#4a4f57", "", "#fff"), ("text", 25, 8.8, "lane"),
    ("block", 73, 83, 10, 14, "#6b5440", "pavilion", "#fff"),
    ("outline", 8, 92, 0, 24, ""),
]
m.section("glasshouse-section.svg", "GLASSHOUSE — cross-section through the centre (x = 50), north on the left",
          100, -2, 25, SEC, left="N", right="S", levels=[0, 5, 7.5, 10, 15], sx=9, sz=14)

if __name__ == "__main__":
    m.main()
