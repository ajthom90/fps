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
m = Map("GLASSHOUSE", 100, 100, sym="mirror", scale=8, out=os.path.dirname(os.path.abspath(__file__)),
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
CROWN_N_STUB, CROWN_N_SPAN = R(30, 8, 14.5, 6), R(44.5, 8, 5.5, 6)
CROWN_S_STUB, CROWN_S_SPAN = R(30, 86, 14.5, 6), R(44.5, 86, 5.5, 6)
LAND_N, LAND_S = R(41.5, 14, 3, 3), R(41.5, 83, 3, 3)          # +15 landings at the crown stairs' tops

m.area(ATRIUM, "A")
m.label(50, 40.5, "ATRIUM (0)", 10, bold=True, twin=False)
for s in (LAB_W, LAB_N, LAB_S): m.area(s, "L")
m.label(33, 34, "West\nLab Ring", 8)
for s in (BAND_W, CORNER_NW, CORNER_SW, BAND_N, BAND_S): m.area(s, "T")
m.label(21, 35, "West Inlet\nTerrace", 8); m.label(19, 70, "West Orchard\nTerrace", 8)
m.label(44, 23.5, "Inlet\nTerrace", 8); m.label(38, 81.5, "Orchard\nTerrace", 8)
m.area(AIRLOCK, "T", "West\nAirlock", at=(3.5, 42))
m.area(CROWN_N_STUB, "K"); m.area(CROWN_S_STUB, "K"); m.area(LAND_N, "K"); m.area(LAND_S, "K")
m.area(CROWN_N_SPAN, "K", ghost={CALM}); m.area(CROWN_S_SPAN, "K", ghost={CALM})
m.label(50, 6.5, "North Crown Walk +15 (centre span extends in Mist)", 8, twin=False)
m.label(50, 93.5, "South Crown Walk +15", 8, twin=False)

# ---------------------------------------------------------------- solids
# the Moisture Column: full height; its condenser crown (r 20, +12..+20, with a drip skirt to r 21.5) blocks crown-walk lines only
m.solid(C(50, 50, 4), "ALTK", twin=False, kind="machine")
m.label(50, 50, "Moisture\nColumn", 8, twin=False, fill="#fff")
m.overlay(C(50, 50, 20), "track", twin=False)
m.label(50, 67.6, "condenser crown overhead (r 20 m, +12 to +20)", 7, twin=False, fill="#7a5230")
m.solid(C(50, 50, 21.5), "K", twin=False, kind="none")              # drip skirt: closes the stub-to-stub line past the disc
m.solid(C(50, 50, 20), "K", twin=False, kind="none")
m.solid(R(48, 36, 2, 4), "ALTK", kind="machine")          # north condensate downpipe (x 48-52), full height
m.solid(R(48, 60, 2, 4), "ALTK", kind="machine")          # south condensate downpipe
m.solid(C(42, 50, 2), "ALT", kind="wall")                 # vine pillars (full height, wrapped in vines)
for c in (C(39, 45, 3), C(39, 55, 3)):                    # hanging gardens: planters hung from the condenser, +9 to +13
    m.solid(c, "T", kind="none"); m.overlay(c, "ice", lvl="T")
A_SOLIDS = [R(39, 45, 3, 1.2), R(39, 54, 3, 2.5), R(42, 43.5, 2, 2)]   # hydroponic bed (low), crates (clear of the stairs)
m.low(A_SOLIDS[0], "A"); m.solid(A_SOLIDS[1], "A", kind="box"); m.solid(A_SOLIDS[2], "A", kind="box")
# Lab Ring: lab pods against the outer wall (3 m gaps), clear of every stair; planter steps (vine walls) in the light wells
L_SOLIDS = [R(30, 45.5, 3, 3), R(30, 51.5, 3, 3), R(43, 30, 3, 3), R(44, 67, 3, 3)]
for s in L_SOLIDS: m.solid(s, "L")
# terraces: inner walls, bay walls, inlet machinery, orchard
T_SOLIDS = [
    # the terraces' inner wall (glass curtain wall, frosted): the bowl is seen only through overlooks
    R(29, 22, 1, 15), R(29, 40, 1, 20), R(29, 63, 1, 1.5), R(29, 67.5, 1, 10.5), # west wall; overlooks y 37-40, 60-63
    R(30, 29, 8, 1), R(41, 29, 9, 1),                                            # north wall (solid)
    R(30, 70, 10, 1), R(43, 70, 7, 1),                                           # south wall (solid)
    R(14, 47, 12, 1), R(25, 48, 1, 2), R(21, 54, 9, 1),                                            # west band bay walls (to +14)
    R(44, 14, 6, 3.5), R(47, 20.5, 3, 4), R(44, 27.5, 6, 1.5),                   # Inlet pumps (sloped tops): two 3 m lanes, y 17.5-20.5 and 24.5-27.5
    R(35, 24.5, 1.5, 2.5),                                                       # pipe manifold: breaks the south lane's line west of the pumps
    R(24, 17.5, 2, 4), R(24, 79, 2, 4.5),                                       # seed crates in the corners, behind the terrace doors
    R(35, 77, 3, 3), R(46, 74, 4, 9),                                            # orchard tree tub; Orchard Pavilion (x 46-54), lanes 3 m
    R(29.5, 14, 1, 4), R(29.5, 21, 1, 1),                                        # NW corner / Inlet Terrace wall (full height), door y 18-21
    R(29.5, 78, 1, 2), R(29.5, 83, 1, 3),                                        # SW corner / Orchard Terrace wall (full height), door y 80-83
]
for s in T_SOLIDS: m.solid(s, "T")
for s in (R(29, 64.5, 1, 3), R(38, 29, 3, 1), R(40, 70, 3, 1)):                   # the inner wall continues over each stair's lower end
    m.solid(s, "T", over_stair=True)
for s in (R(18, 30, 3, 1.2), R(22, 72, 3, 1.2), R(33, 20.5, 1.2, 3), R(31, 76, 3, 1.2), R(42, 83.5, 1.2, 2.5)):
    m.low(s, "T")
# airlock (roofed, +14): two doors, a baffle whose gap faces solid wall, and a return screen
AIR_SOLIDS = [R(13.5, 40, 1, 1), R(13.5, 44, 1, 12), R(13.5, 59, 1, 1),        # airlock east wall: doors y 41-44 and 56-59
              R(9, 40, 1, 8.5), R(9, 51.5, 1, 8.5),                               # baffle wall, gap y 48.5-51.5 (opposite the wall between the doors)
              R(5.5, 44, 1, 12)]                                                  # return screen in front of the spawn points
AIR_SOLIDS += [R(14.5, 39.5, 5.5, 1), R(14.5, 59.5, 5.5, 1)]                 # porch wing walls: no line through a door reaches the baffle gap
for s in AIR_SOLIDS: m.solid(s, "T")
m.door(R(13.6, 41, 0.8, 3)); m.door(R(13.6, 56, 0.8, 3))
# crown walk: condenser fins; span gates at the stub ends (closed in Calm, open from T+6 s)
m.solid(R(36, 8, 1.5, 2.5), "K", kind="machine")
m.door(R(44.1, 8, 0.8, 6), open_in={MIST}, kind="gate"); m.door(R(44.1, 86, 0.8, 6), open_in={MIST}, kind="gate")
m.solid(R(36, 89.5, 1.5, 2.5), "K", kind="machine")

# ---------------------------------------------------------------- stairs, lifts, vines
m.stair(R(36.5, 40.5, 9.5, 3), "0>+5", lvls="AL")      # atrium -> Lab Ring (west, north)
m.stair(R(36.5, 56.5, 9.5, 3), "0>+5", lvls="AL")
m.stair(R(38, 20.5, 3, 9.5), "+5>+10", lvls="LT")      # Lab Ring -> Inlet Terrace
m.stair(R(20.5, 64.5, 9.5, 3), "+5>+10", lvls="LT")    # Lab Ring -> West Orchard bay: the "band stair"
m.stair(R(40, 70.5, 3, 9.5), "+5>+10", lvls="LT")      # Lab Ring -> Orchard Terrace
m.stair(R(32, 14, 9.5, 3), "+10>+15", lvls="TK", ends="lo")   # Inlet Terrace -> North Crown Walk (rises east, top turns north onto the stub)
m.stair(R(32, 83, 9.5, 3), "+10>+15", lvls="TK", ends="lo")   # Orchard Terrace -> South Crown Walk (rises east, top turns south)
m.label(50, 34.8, "pipe", 7, twin=False); m.label(50, 65.4, "pipe", 7, twin=False)
VINES = [R(30, 37, 3, 3), R(30, 60, 3, 3)]      # vine walls: stepped planters in the light wells (1 m steps at +6.5/+8/+9.5), +5 -> +10
for s in VINES:
    m.solid(s, "L", kind="none"); m.overlay(s, "light", lvl="L")
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="#ffe680" stroke="#d4a900"/>', "vine wall (optional climb)")
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="url(#mist)" stroke="#8aa0b0"/>', "mist (Mist state)")
m.legend('<circle cx="{x9}" cy="{y7}" r="7" fill="#dff3ff" stroke="#6aa9d8"/>', "hanging garden (+9 to +13)")

# ---------------------------------------------------------------- mist (fills 0 and +5 up to +9 m, the Lab Ring ceiling)
for s in (ATRIUM, LAB_W, LAB_N, LAB_S):
    m.overlay(s, "mist", states={MIST}, lvl="K")

# ---------------------------------------------------------------- spawns, modes
m.spawnpts(R(0.5, 46, 4.5, 8))
m.site("SEED VAULT", R(64, 30, 6, 10), twin=False)
m.site("ORCHARD", R(72, 72, 12, 8), twin=False)
m.relay("A", 37, 74, states={CALM}); m.relay("B", 50, 43.5, states={CALM}); m.relay("C", 63, 74, states={CALM})
m.relay("A", 35, 24, states={MIST}); m.relay("B", 50, 89, states={MIST}); m.relay("C", 65, 24, states={MIST})
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="none" stroke="#b0006a" stroke-width="2.5" stroke-dasharray="5 3"/>', "Groundstrike site (def. East)")
m.legend('<circle cx="{x9}" cy="{y7}" r="7" fill="#e8a400" stroke="#7a5230"/>', "Core Rush core / sockets")
m.label(50, 46.6, "CORE", 7, twin=False, bold=True, fill="#7a5230")
m.overlay(C(50, 45, 1), "core", twin=False)
m.overlay(C(78, 76, 1.2), "core")                      # core sockets in each team's Orchard bay (West delivers to the East socket)

# ---------------------------------------------------------------- sight zones
WALK_T = [BAND_W, CORNER_NW, CORNER_SW, BAND_N, BAND_S, AIRLOCK]
VOID = [ATRIUM, LAB_W, LAB_N, LAB_S]
m.zone("atrium 0", [ATRIUM], tags="A")
m.zone("Lab Ring +5 (sees across the atrium)", [LAB_W, LAB_N, LAB_S], region=[LAB_W, LAB_N, LAB_S, ATRIUM], tags="L")
m.zone("terraces and airlocks +10 (sees across the bowl)", WALK_T, region=WALK_T + VOID, tags="T",
       spawn=[R(0.5, 46, 4.5, 8), R(9, 48.5, 1, 3)], damage=[AIRLOCK, R(14, 39, 3, 22)])   # targets: spawn points and the baffle gap
m.zone("crown walks +15 (Calm, stubs)", [CROWN_N_STUB, CROWN_S_STUB, LAND_N, LAND_S], states={CALM},
       region=[CROWN_N_STUB, CROWN_S_STUB, R(30, 14, 20, 72)], tags="K")
m.zone("crown walks +15 (Mist, spans out)", [CROWN_N_STUB, CROWN_N_SPAN, CROWN_S_STUB, CROWN_S_SPAN, LAND_N, LAND_S], states={MIST},
       region=[CROWN_N_STUB, CROWN_N_SPAN, CROWN_S_STUB, CROWN_S_SPAN, R(30, 14, 20, 72)], tags="K")

# ---------------------------------------------------------------- section through x = 50, north on the left
SEC = [
    ("slab", 8, 14, 15, "#9cc0e6", ""), ("slab", 86, 92, 15, "#9cc0e6", ""),
    ("text", 11, 17.4, "crown span +15 (Mist)"), ("text", 89, 17.4, "crown span +15 (Mist)"),
    ("slab", 14, 29, 10, "#ecd49e", ""), ("text", 21, 8.4, "Inlet Terrace +10"),
    ("slab", 71, 86, 10, "#ecd49e", ""), ("text", 78, 8.4, "Orchard Terrace +10"),
    ("block", 29, 30, 10, 15, "#2b2b2b", "", "#fff"), ("block", 70, 71, 10, 15, "#2b2b2b", "", "#fff"),
    ("text", 24, 16.4, "terrace wall +15"),
    ("slab", 30, 36, 5, "#dcdcdc", ""), ("slab", 64, 70, 5, "#dcdcdc", ""),
    ("text", 33, 3.6, "Lab Ring +5"), ("text", 67, 3.6, "Lab Ring +5"),
    ("block", 30, 36, 9, 10, "#bcd3dd", "", "#222"), ("text", 33, 10.8, "roof"),
    ("block", 64, 70, 9, 10, "#bcd3dd", "", "#222"),
    ("block", 35.6, 36, 5, 6, "#2b2b2b", "", "#fff"), ("block", 64, 64.4, 5, 6, "#2b2b2b", "", "#fff"),
    ("slab", 36, 64, 0, "#b9d3a8", ""), ("text", 41, -1.2, "atrium floor 0"),
    ("block", 46, 54, 0, 12, "#4a4f57", "Moisture\nColumn", "#fff"),
    ("block", 28.5, 71.5, 12, 20, "#4a4f57", "condenser crown +12 to +20", "#fff"),
    ("block", 36, 40, 0, 12, "#4a4f57", "pipe", "#fff"), ("block", 60, 64, 0, 12, "#4a4f57", "pipe", "#fff"),
    ("band", 30, 70, 0, 9, "#8aa0b0", 0.35, ""), ("text", 43, 7.6, "mist to +9"),
    ("block", 14, 17.5, 10, 14, "#4a4f57", "", "#fff"), ("block", 20.5, 24.5, 10, 14, "#4a4f57", "pump", "#fff"),
    ("block", 27.5, 29, 10, 13, "#4a4f57", "", "#fff"),
    ("block", 74, 83, 10, 13.5, "#6b5440", "pavilion", "#fff"),
    ("outline", 8, 92, 0, 24, ""),
]
m.section("glasshouse-section.svg", "GLASSHOUSE — cross-section through the centre (x = 50), north on the left",
          100, -2, 25, SEC, left="N", right="S", levels=[0, 5, 9, 10, 15], sx=9, sz=14)

# ---------------------------------------------------------------- section through the North-West Overlook (y = 38.5), west on the left
OVL = [
    ("text", 7, 10.6, "(out of bounds; the airlock is just south)"),
    ("slab", 14, 29, 10, "#ecd49e", ""), ("text", 21.5, 8.6, "West Inlet bay +10"),
    ("block", 14, 29, 14, 14.3, "none", "", "#222"), ("text", 21.5, 14.8, "bay walls to +14; the dome above"),
    ("block", 29, 30, 12.2, 15, "#2b2b2b", "", "#fff"), ("text", 26.2, 15.6, "wall above the overlook"),
    ("outline", 29, 30, 10, 12.2, ""), ("text", 26.4, 12.8, "overlook 3 x 2.2 m"),
    ("text", 32.4, 11.6, "rail, with a 1.5 m gap over the vine wall"),
    ("block", 30, 31, 5, 9.5, "#c8b26a", "", "#222"), ("block", 31, 32, 5, 8, "#c8b26a", "", "#222"),
    ("block", 32, 33, 5, 6.5, "#c8b26a", "", "#222"), ("text", 31.5, 4.0, "vine wall: 1 m steps +6.5 / +8 / +9.5"),
    ("slab", 30, 36, 5, "#dcdcdc", ""), ("text", 34.5, 3.0, "Lab Ring +5"),
    ("outline", 30, 36, 9, 10, ""), ("text", 33, 10.6, "light well (roof open)"),
    ("block", 35.6, 36, 5, 6, "#2b2b2b", "", "#fff"), ("text", 37.4, 6.5, "1 m parapet"),
    ("slab", 36, 50, 0, "#b9d3a8", ""), ("text", 41, -1.2, "atrium floor 0"),
    ("block", 46, 50, 0, 12, "#4a4f57", "Column", "#fff"),
    ("band", 30, 50, 0, 9, "#8aa0b0", 0.35, ""), ("text", 44, 8.4, "mist to +9 (Mist)"),
]
m.section("glasshouse-overlook-section.svg", "GLASSHOUSE — section through the North-West Overlook (y = 38.5), west on the left",
          50, -2, 17, OVL, left="W", right="centre", levels=[0, 5, 9, 10, 15], sx=18, sz=22)

if __name__ == "__main__":
    m.main()
