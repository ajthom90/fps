#!/usr/bin/env python3
"""Lanternfall blockout: one table of shapes, drawn to SVG and checked for sightlines.

    python3 lanternfall.py           writes lanternfall-lit.svg, lanternfall-blackout.svg, lanternfall-section.svg
    python3 lanternfall.py --check   longest clear line per zone, and spawn screening

Map space is metres, x west->east (0..72), y north->south (0..60). The map is
point-symmetric about (36, 30): every shape below is listed for the West team's half
(x < 36, plus anything straddling the centre) and its rotated twin is added for East.
See ../maplib.py for the shape and zone conventions and ../LANTERNFALL.md for the design.
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from maplib import Map, R, C, P

LIT, DARK = "lit", "blackout"
m = Map("LANTERNFALL", 72, 60, sym="rot", scale=12, out=os.path.dirname(os.path.abspath(__file__)),
        note="Metres (ticks every 10 m). Point-symmetric about the centre (36, 30). West team spawns west, East team east. Stair labels give from>to.")
m.level("C", "-3 m", "#86b9b5", "canals")
m.level("F", "0 m", "#dcdcdc", "streets / halls")
m.level("M", "+3.5 m", "#c3aee6", "balconies")
m.level("R", "+7 m", "#9cc0e6", "rooftops / gantry")
m.state(LIT, "LIT (before the Shift)")
m.state(DARK, "BLACKOUT (after the Shift)")
m.band("N", "#5d6f7a", "monsoon city: tower blocks (out of bounds); the Stormglass tower glows to the north")
m.band("S", "#5d6f7a", "monsoon city: tower blocks (out of bounds)")

# ---------------------------------------------------------------- out of bounds blocks (drawn only)
for s in (R(0, 0, 10, 21), R(3, 27, 7, 7), R(0, 54, 6, 6), R(10, 40, 20, 7), R(27, 39, 3, 1),
          R(10, 53, 10, 1), R(23, 53, 13, 1)):
    m.solid(s, "-", kind="bldg", lvl="C")
m.solid(R(11, 24, 16, 12), "F", kind="bldg", lvl="C", states={LIT})          # Karaoke House, locked in Lit
m.label(20, 43.5, "Pawnshop", 9)

# ---------------------------------------------------------------- canals (-3 m)
CANAL_W = [R(6, 54, 30, 6), R(20, 0, 16, 6)]            # south canal west part; north canal west part
for s in CANAL_W: m.area(s, "C")
m.label(14, 57, "West Canal", 10, bold=False)
CANAL_SOLIDS = [R(29.5, 57, 3.5, 3), R(34, 54, 1, 3), R(16, 58, 1.5, 2), R(22, 2, 2, 2)]   # sampan (moored to the south quay), lock wall, mooring post, crates: all reach street level
for s in CANAL_SOLIDS: m.solid(s, "C", kind="box")
STAIRS_IN_CANAL = [R(6.5, 54, 8, 3), R(20, 54, 8, 3), R(26, 3, 8, 3)]   # 3 m top landing + 4.7 m flight
for s in STAIRS_IN_CANAL: m.solid(s, "C", kind="none")   # a stair is a solid ramp seen from the canal floor

# ---------------------------------------------------------------- street level (0 m)
SPAWN = R(0, 34, 10, 20)
LANE = R(10, 36, 17, 4)
ROW = R(10, 47, 20, 6)
GATE = R(30, 39, 6, 14)
COURT = R(27, 21, 9, 18)
FISH = R(27, 6, 9, 15)
YARD = R(10, 6, 17, 18)
NOOK = R(10, 0, 10, 6)
KARAOKE = R(12, 25, 14, 10)
m.area(SPAWN, "F", "West\nTea House", at=(2, 51.5))
m.area(LANE, "F", "Lantern Lane", at=(18.5, 38))
m.area(ROW, "F", "Noodle Row", at=(17, 50))
m.area(GATE, "F", "West\nGate", at=(33, 45))
m.area(COURT, "F")
m.area(FISH, "F", "West Fish\nMarket", at=(31.5, 12))
m.area(YARD, "F", "West Laundry\nYard", at=(18, 9))
m.area(NOOK, "F")
m.area(KARAOKE, "F", "West Karaoke\nHouse", ghost={LIT}, at=(19, 32.5))
m.label(36, 24.5, "LANTERN COURT", 11, bold=True, twin=False)

F_WALLS = [
    R(9.5, 34, 1, 3), R(9.5, 40, 1, 9), R(9.5, 52, 1, 2),        # spawn east wall; doors y 37-40 and 49-52
    R(6, 34, 1, 9), R(6, 46, 1, 7.5),                            # spawn baffle wall, gap y 43-46; 2.5 m corridor east of it
    R(3, 40, 1, 10),                                             # return screen in front of the spawn points
    R(0, 35.5, 4, 1),                                            # inner screen behind the north (Tea Steps) door
    R(17, 36, 1.5, 1.8),                                         # Lantern Lane: shrine niche (full height)
    R(16, 47, 2, 2.5), R(24.5, 49, 2, 4),                          # Noodle Row: stacked stall crates, staggered
    R(35.5, 6, 1, 3), R(35.5, 12, 1, 9),                         # Fish Market / East Gate wall, opening y 9-12
    R(30, 20.5, 6, 1),                                           # Fish Market / court wall, Fish Door x 27-30
    R(26.5, 6, 1, 10), R(26.5, 19, 1, 5),                        # Yard / Fish Market wall, opening y 16-19
    R(30, 41, 1, 1), R(35, 41, 1, 1),                            # gate arch pillars
    R(27, 23.5, 4, 1.5),                                         # stacked stall crates by the Fish Door (3.5 m clear of the Lantern's corner)
    R(22, 12, 2, 2), R(33, 14, 2, 1.5),                          # yard crate stack, fish-market ice chest
]
for s in F_WALLS: m.solid(s, "F")
KARAOKE_WALLS = [R(11, 24, 6, 1), R(20, 24, 7, 1), R(11, 35, 9, 1), R(23, 35, 4, 1),
                 R(11, 25, 1, 10), R(26, 25, 1, 10), R(15, 29, 6, 1.5)]
for s in KARAOKE_WALLS: m.solid(s, "F", states={DARK})
m.door(R(17, 23.6, 3, 0.8), open_in={DARK}, kind="fire")                  # Karaoke fire doors (maglocked)
m.door(R(20, 35.2, 3, 0.8), open_in={DARK}, kind="fire")
CLOTH = [R(12, 11, 7, 0.3), R(17, 16.5, 8, 0.3), R(13, 37.7, 0.3, 2.3)]  # laundry: blocks sight, not bullets
for s in CLOTH: m.solid(s, "F", kind="cloth")
m.solid(R(34.5, 28.5, 3, 3), "F", twin=False, states={LIT})               # shrine plinth under the lantern
m.solid(R(31.5, 28.5, 9, 3), "F", twin=False, states={DARK}, kind="machine")  # the lowered Great Lantern
m.label(36, 30, "Great\nLantern", 8, twin=False, states={DARK}, fill="#fff")
m.label(36, 30, "shrine", 7, twin=False, states={LIT}, fill="#fff")
for s in (R(13, 47.2, 2.5, 1.2), R(19, 51.6, 2.5, 1.2), R(25, 47.2, 2.5, 1.2),     # noodle stalls
          R(31.5, 23, 3, 1.2), R(29.5, 34.5, 1.2, 3),                               # court stalls
          R(29, 9, 5, 1.2), R(29, 16.5, 4, 1.2), R(15, 20, 3, 1.2)):                # fish counters, yard cart
    m.low(s, "F")
m.door(R(9.6, 37, 0.8, 3)); m.door(R(9.6, 49, 0.8, 3))                   # spawn doors
m.door(R(0, 33.6, 3, 0.8)); m.door(R(6.5, 53.6, 3, 0.8))                   # spawn north (Tea Steps) and south (canal) doors

# ---------------------------------------------------------------- balconies (+3.5 m)
TEA = R(0, 21, 10, 6)
GALLERY = R(10, 21, 17, 3)
CBALC = R(27, 21, 3, 9)
m.area(TEA, "M", "Tea Balcony", at=(5, 25), size=8)
m.area(GALLERY, "M", "Karaoke Gallery", at=(18, 22.5), size=8)
m.area(CBALC, "M")
m.label(28.5, 27, "bal.", 7)

# ---------------------------------------------------------------- rooftops (+7 m)
ROOF = R(11, 24, 16, 12)
GANTRY_STUB = R(27, 28, 4, 4)
GANTRY_MID = R(31, 28, 5, 4)
m.area(ROOF, "R", "West Signal Roof", at=(15, 34.6), size=8)
m.area(GANTRY_STUB, "R")
m.area(GANTRY_MID, "R", states={LIT})
m.solid(R(16, 30, 3, 3), "R")                                            # water tank
m.solid(R(28.5, 28, 1.5, 2.4), "R", kind="machine")                      # hoist housings on the stubs: chicane, 1.6 m lanes
m.solid(R(25.5, 24, 1.5, 4), "R", kind="machine")                      # neon sign frames on the roof's square edge
m.solid(R(25.5, 30, 1.5, 6), "R", kind="machine")
m.overlay(R(31, 28, 5, 4), "void", states={DARK}, lvl="R")
m.label(36, 27.4, "Lantern Gantry +7", 8, twin=False, states={LIT})
m.label(36, 27.4, "centre span lowered", 8, twin=False, states={DARK})

# ---------------------------------------------------------------- stairs
m.stair(R(0, 27, 3, 7), "0>+3.5")          # Tea Steps
m.stair(R(11, 14, 3, 7), "+3.5>0")         # gallery down to the yard
m.stair(R(20, 24, 3, 5.5), "+3.5>+7", lvls="MR")   # gallery up to the roof, built over the Karaoke House
m.stair(R(6.5, 54, 8, 3), "0>-3", ends="hi")   # spawn to canal: 3 m top landing under the spawn door, then the flight east
m.stair(R(20, 54, 8, 3), "0>-3", ends="hi")   # Noodle Row to canal: landing under the 3 m opening, flight east
m.stair(R(26, 3, 8, 3), "-3>0", ends="lo")   # canal to Fish Market: landing (x 31-34) under the market, flight west
m.stair(R(15, 1, 5, 4), "0>-3")            # Yard Steps

# ---------------------------------------------------------------- spawn points, lights, sightlines
m.spawnpts(R(0.5, 37, 2, 15))
for s in (R(30.5, 37.5, 5, 3), R(25, 36, 2.5, 4), R(27, 19.5, 3, 2.5), R(20, 52.5, 3, 2)):
    m.overlay(s, "light", states={DARK})
m.overlay(R(20, 28, 3, 1.5), "light", states={DARK}, lvl="R")            # roof stair head
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="#c9a0d8" stroke="#7a4b8c"/>', "laundry: blocks sight only")
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="#a59c8e"/>', "buildings (out of bounds)")
m.legend('<rect x="{x}" y="{y}" width="18" height="14" fill="#ffe680" stroke="#d4a900"/>', "emergency light pool")

# Key sightlines (S1-S5 in LANTERNFALL.md), each confirmed clear by the check's ray tracer.
m.sight((19, 37), (44.5, 37), "S1 26 m", at=(24, 36.9))
m.sight((24.5, 48), (44.5, 50), "S2 20 m", at=(40, 49.6))
m.sight((24.8, 39.4), (44.9, 7.9), "S3 37 m", states={LIT}, at=(39, 17.2))
m.sight((28.5, 56.5), (51.4, 58.9), "S4 23 m", at=(44, 58.9))
m.sight((32.9, 31.9), (11.5, 25.1), "S5 22 m", at=(14, 26.2), states={LIT})

# ---------------------------------------------------------------- sight zones for --check
STREET = [SPAWN, LANE, ROW, GATE, COURT, FISH, YARD, NOOK]
# A separate spawn-test zone holds the Tea Steps and Tea Balcony, so lines down the stair into the spawn are tested.
TEA_STEPS = R(0, 27, 3, 7)
SPAWN_PTS = [R(0.5, 37, 2, 15)]
HALL = [R(0, 36.5, 6, 17.5)]   # check target: the whole hall west of the baffle and behind the north screen, not only the points
DAMAGE = [SPAWN, TEA_STEPS, R(10, 36, 3, 4), R(10, 47, 3, 6)]
AIR = [R(27, 21, 9, 18)]                                   # open air over the square (twinned)
m.zone("spawn test: Tea Balcony and Tea Steps into the Tea House", [SPAWN, TEA_STEPS, TEA], tags="F",
       spawn=HALL, damage=DAMAGE)
m.zone("street 0 (Lit)", STREET, states={LIT}, tags="F", spawn=HALL, damage=DAMAGE)
m.zone("street 0 (Blackout, Karaoke open)", STREET + [KARAOKE, R(17, 24, 3, 1), R(20, 35, 3, 1)],
       states={DARK}, tags="F", spawn=HALL, damage=DAMAGE)
m.zone("balconies +3.5", [TEA, GALLERY, CBALC], region=[TEA, GALLERY, CBALC] + AIR, tags="M")
m.zone("rooftops +7 (Lit, gantry up)", [ROOF, GANTRY_STUB, GANTRY_MID], region=[ROOF, GANTRY_STUB, GANTRY_MID] + AIR,
       states={LIT}, tags="R")
m.zone("rooftops +7 (Blackout, gantry down)", [ROOF, GANTRY_STUB], region=[ROOF, GANTRY_STUB] + AIR, states={DARK}, tags="R")
m.zone("canals -3", CANAL_W, tags="C")
YARD_STEPS = R(15, 1, 5, 4)
m.zone("canal, Yard Steps and yard (across levels)", CANAL_W + [YARD_STEPS, NOOK, YARD], tags="CF")   # a 2D upper bound for lines up the steps

# ---------------------------------------------------------------- cross-section at x = 36, north on the left
SEC = [
    ("band", 0, 6, -3, -2.6, "#3f7fbf", 0.35, ""),
    ("slab", 0, 6, -3, "#86b9b5", "north canal -3"),
    ("slab", 6, 21, 0, "#dcdcdc", "East Gate 0"),
    ("slab", 21, 39, 0, "#dcdcdc", ""),
    ("text", 24.5, 0.9, "Lantern Court 0"),
    ("slab", 39, 54, 0, "#dcdcdc", "East Fish Market 0"),
    ("block", 39, 54, 5, 5.6, "#a59c8e", "market roof (not walkable)", "#222"),
    ("band", 54, 60, -3, -2.6, "#3f7fbf", 0.35, ""),
    ("slab", 54, 60, -3, "#86b9b5", "south canal -3"),
    ("slab", 28, 32, 7, "#9cc0e6", ""),
    ("text", 30, 8.3, "gantry +7 (centre span: Lit only)"),
    ("outline", 28.5, 31.5, 4, 6.8, "lantern hangs (Lit)"),
    ("block", 28.5, 31.5, 0, 3, "#4a4f57", "lowered", "#fff"),
    ("text", 30, -1.4, "lowered Great Lantern (Blackout): 9 x 3 x 3 m, lies E-W"),
    ("text", 3, -4.6, "water 0.4 m"),
    ("block", 6, 7, 0, 9, "#a59c8e", "", "#222"), ("block", 53, 54, 0, 9, "#a59c8e", "", "#222"),
]
m.section("lanternfall-section.svg", "LANTERNFALL — cross-section through the centre (x = 36), north on the left",
          60, -4, 10, SEC, left="N", right="S", levels=[-3, 0, 3.5, 7], sx=14, sz=18)

if __name__ == "__main__":
    m.main()
