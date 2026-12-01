#!/usr/bin/env python3
"""Undertow blockout: one table of shapes, drawn to SVG and checked for sightlines.

    python3 undertow.py           writes undertow-intact.svg, undertow-breach-n.svg, undertow-breach-s.svg, undertow-breach-hub.svg
    python3 undertow.py --check   longest clear line per zone, spawn screening, stair clearance

Map space is metres, x west->east (0..110), y north->south (0..92). The map is mirrored
across x = 55, the habitat's spine. Shapes are listed for the West half (anything on the
centre line is listed as its west half); the East twin is added automatically.
See ../maplib.py for conventions and ../UNDERTOW.md for the design.
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from maplib import Map, R, C, P

INTACT, BN, BS, BH = "intact", "breach-n", "breach-s", "breach-hub"
ALL = {INTACT, BN, BS, BH}
m = Map("UNDERTOW", 110, 92, sym="mirror", scale=8, out=os.path.dirname(os.path.abspath(__file__)),
        note="Metres (ticks every 10 m). Mirrored across the habitat's spine (x = 55). West / East locks.")
m.level("G", "0 m", "#e3e7ea", "habitat deck")
m.state(INTACT, "INTACT (before the Shift)")
m.state(BN, "HULL BREACH: MOON POOL (rotation 1)")
m.state(BS, "HULL BREACH: SUB DOCK (rotation 2)")
m.state(BH, "HULL BREACH: REACTOR HUB (rotation 3)")
m.band("N", "#5d7f95", "NORTH: open seabed and kelp (outside the hull)")
m.band("S", "#5d7f95", "SOUTH: the trench edge (outside the hull)")

# ---------------------------------------------------------------- modules (West half; centre-line modules listed as west halves)
LOCK = R(0, 34, 14, 24)             # spawn lock
COMMONS = R(14, 34, 24, 24)         # the West Commons, in front of the lock
HYDRO = R(14, 4, 24, 24)            # Hydroponics (north-west)
LABS = R(14, 64, 24, 24)            # Labs (south-west)
POOL_FLOOR = [R(44, 2, 11, 6), R(44, 16, 11, 7), R(44, 8, 6, 8)]     # Moon Pool deck round the pool
POOL = R(50, 8, 5, 8)               # the moon pool itself (open water, 10 x 8 with its twin)
DOCK_FLOOR = [R(44, 69, 11, 11), R(44, 80, 4, 10)]                    # Sub Dock deck and west quay
BASIN = R(48, 80, 7, 10)            # dock basin (open water; the submarine lies in it)
HUB = R(42, 34, 13, 24)             # the Reactor Hub
CORR = [R(30, 28, 4, 6),            # Commons - Hydroponics
        R(30, 58, 4, 6),            # Commons - Labs
        R(38, 12, 6, 4),            # Hydroponics - Moon Pool
        R(38, 72, 6, 4),            # Labs - Sub Dock
        R(38, 44, 4, 4),            # Commons - Hub (spoke)
        R(53, 23, 2, 11),           # Moon Pool - Hub (spoke, on the spine)
        R(53, 58, 2, 11)]           # Hub - Sub Dock (spoke, on the spine)
HATCH_N = [R(38, 24, 8, 4), R(42, 28, 4, 6)]    # service hatch: Hydroponics - Hub, an L-shaped tube under the Moon Pool deck
HATCH_S = [R(42, 58, 4, 6), R(38, 64, 8, 4)]    # service hatch: Hub - Labs
# Which state floods which pieces. A breached module seals: shutters close at both ends of every
# corridor touching it, so the module and those corridors leave the walkable deck for that state.
FLOODS = {BN: POOL_FLOOR + [CORR[2], CORR[5]],
          BS: DOCK_FLOOR + [CORR[3], CORR[6]],
          BH: [HUB, CORR[4], CORR[5], CORR[6]] + HATCH_N + HATCH_S}
def flooded_in(s): return {st for st, lst in FLOODS.items() if s in lst} or None
for s in (LOCK, COMMONS, HYDRO, LABS, HUB) + tuple(POOL_FLOOR + DOCK_FLOOR + CORR + HATCH_N + HATCH_S):
    m.area(s, "G", ghost=flooded_in(s))
m.overlay(POOL, "water"); m.overlay(BASIN, "water")
for st, lst in FLOODS.items():
    for s in lst: m.overlay(s, "water", states={st})
# Bulkhead shutters: each closes in the states that flood either side of it (tags G: a closed shutter blocks sight).
SHUT = [(R(37.6, 12, 0.8, 4), {BN}), (R(43.6, 12, 0.8, 4), {BN}),    # Hydroponics - Moon Pool corridor
        (R(37.6, 72, 0.8, 4), {BS}), (R(43.6, 72, 0.8, 4), {BS}),    # Labs - Sub Dock corridor
        (R(37.6, 44, 0.8, 4), {BH}), (R(41.6, 44, 0.8, 4), {BH}),    # Commons - Hub spoke
        (R(53, 22.6, 2, 0.8), {BN, BH}), (R(53, 33.6, 2, 0.8), {BN, BH}),   # Moon Pool - Hub spoke (spine)
        (R(53, 57.6, 2, 0.8), {BS, BH}), (R(53, 68.6, 2, 0.8), {BS, BH}),
        (R(37.6, 24, 0.8, 4), {BH}), (R(42, 33.6, 4, 0.8), {BH}),     # north service hatch
        (R(37.6, 64, 0.8, 4), {BH}), (R(42, 57.6, 4, 0.8), {BH})]     # south service hatch   # Hub - Sub Dock spoke (spine)
for s_, shut in SHUT: m.door(s_, open_in=ALL - shut, kind="shutter", tags="G")

m.label(7, 37, "West\nLock", 8)
m.label(26, 37.2, "COMMONS", 7, bold=True)
m.label(26, 7.2, "HYDROPONICS", 7, bold=True)
m.label(26, 67.2, "LABS", 7, bold=True)
m.label(55, 4.6, "MOON POOL", 8, bold=True, twin=False)
m.label(55, 69, "SUB DOCK", 8, bold=True, twin=False)
m.label(55, 36.6, "REACTOR HUB", 8, bold=True, twin=False)

# ---------------------------------------------------------------- lock (spawn), porch pocket with one mouth
LOCKW = [R(13.5, 34, 1, 5), R(13.5, 42, 1, 8), R(13.5, 53, 1, 5),          # east wall, doors y 39-42 and 50-53
         R(9, 34, 1, 10.5), R(9, 47.5, 1, 10.5), R(5, 40, 1, 12),         # baffle (gap y 44.5-47.5) and return screen
         R(14.5, 37.5, 5.5, 1), R(14.5, 53.5, 5.5, 1),                      # porch wing walls
         R(19, 38.5, 1, 4.5), R(19, 49, 1, 4.5)]                            # porch returns: one 6 m mouth, y 43-49
for s_ in LOCKW: m.solid(s_, "G")
for y in (39, 50): m.door(R(13.6, y, 0.8, 3))
m.spawnpts(R(0.5, 42, 4.5, 8))

# ---------------------------------------------------------------- commons: lockers screen the porch from the hub spoke
m.solid(R(28, 42, 6, 8), "G", kind="machine")                      # locker bank
m.low(R(20, 36.5, 5, 2), "G"); m.low(R(20, 53.5, 5, 2), "G")       # mess tables
for s_ in (R(14.5, 34, 5.5, 3.5), R(14.5, 54.5, 5.5, 3.5)):           # locker banks filling the corners beside the porch wing walls
    m.solid(s_, "G", kind="box")
for s_ in (R(29, 37, 6, 1.5), R(28.5, 53.5, 6.5, 1.5)):                  # serving counters in front of the Hydroponics and Labs corridors (full height)
    m.solid(s_, "G", kind="machine")

# ---------------------------------------------------------------- hydroponics: grow racks (2.6 m, solid)
for s_ in (R(18, 8, 2, 10), R(23, 14, 2, 10), R(30, 8, 2, 11), R(35, 18, 3, 2)):
    m.solid(s_, "G", kind="box")
# ---------------------------------------------------------------- labs: clean room and benches
m.solid(R(20, 70, 9, 7), "G", kind="machine")                      # clean room
m.solid(R(31, 80, 2, 5), "G", kind="box")                          # sample freezers (open at both ends)
m.low(R(18, 82, 8, 1.5), "G"); m.low(R(32, 68, 1.5, 6), "G")       # benches

# ---------------------------------------------------------------- moon pool: the dive bell hangs in the pool
m.solid(C(55, 12, 3), "G", kind="machine", twin=False)
m.solid(R(44, 20, 4, 3), "G", kind="box")                          # dive gear racks
# ---------------------------------------------------------------- sub dock: the submarine lies in the basin
m.solid(R(51, 81, 4, 9), "G", kind="bldg")
m.solid(R(47, 72, 3, 5), "G", kind="box")                          # cargo stack inside the dock's west door
# ---------------------------------------------------------------- reactor hub
m.solid(C(55, 46, 4), "G", kind="machine", twin=False)             # the reactor
for s_ in (C(46.5, 40.5, 2), C(46.5, 51.5, 2)):                        # coolant pumps
    m.solid(s_, "G", kind="machine")
for s_ in (C(52, 37, 1.2), C(52, 55, 1.2), R(50.8, 34, 2.4, 3), R(50.8, 55, 2.4, 3)):   # (with housings back to the wall: no slot)                    # valve columns either side of each spine spoke's mouth (5 m apart)
    m.solid(s_, "G", kind="machine")

# ---------------------------------------------------------------- modes
# No forward spawn clusters: the map is small (enemy lock door 16.7 s from spawn), so Skirmish uses the lock only.
m.site("GREENHOUSE", R(81, 5, 4, 6), twin=False)                # Groundstrike sites (defenders East)
m.site("LAB", R(91, 77, 4, 4), twin=False)
# grounding pads: one full and two low cover pieces each (East only)
m.solid(R(86, 7, 1.5, 2), "G", kind="box", twin=False); m.low(R(81, 12.5, 3, 1), "G", twin=False); m.low(R(86, 4, 2, 1), "G", twin=False)
m.solid(R(94, 74, 2, 1.5), "G", kind="box", twin=False); m.low(R(95.2, 78, 0.8, 2), "G", twin=False)   # Lab pad: crate, cart; the bench to its south is its other low cover
m.legend('<circle cx="{x9}" cy="{y7}" r="7" fill="none" stroke="#b0006a" stroke-width="2"/>', "Groundstrike site (East defends)")

# Key sightlines (UNDERTOW.md section 3.2), each a clear line measured by the check's ray tracer.
m.sight((19.5, 27.5), (58.9, 2.9), "S1 46 m", states={INTACT, BS, BH}, at=(30, 26))
m.sight((22.6, 4.5), (38.9, 46.9), "S2 45 m", states={INTACT, BN, BS}, at=(21, 31))
m.sight((32.9, 14.9), (77.5, 15.7), "S3 45 m", states={INTACT, BS, BH}, at=(70, 18.5))
m.sight((41.9, 24.9), (44.8, 67.4), "S4 43 m", states={INTACT, BN, BS}, at=(40.5, 62))
m.sight((70.9, 75.9), (89.9, 38.4), "S5 42 m", states={INTACT, BN, BH}, at=(84, 62))
m.sight((53.9, 67.9), (95.4, 86.4), "S6 45 m", states={INTACT, BN}, at=(78, 86))

# ---------------------------------------------------------------- zones
GROUND = [LOCK, COMMONS, HYDRO, LABS, HUB] + POOL_FLOOR + DOCK_FLOOR + CORR + HATCH_N + HATCH_S
REGION = GROUND + [POOL, BASIN]
DAMAGE = [LOCK, R(14, 37, 6, 18)]
for st in (INTACT, BN, BS, BH):
    wet = FLOODS.get(st, [])
    m.zone(f"deck 0 ({st})", [g for g in GROUND if g not in wet], states={st},
           region=[g for g in REGION if g not in wet], tags="G",
           spawn=[R(0.5, 42, 4.5, 8), R(9, 44.5, 1, 3)], damage=DAMAGE)

# ---------------------------------------------------------------- section west to east through both locks, the Commons and the hub (y = 46)
WALL, GLASS = "#4a4f57", "#9cc3d8"
SEC = [("slab", 0, 110, 0, "#e3e7ea", ""), ("band", 0, 110, -2, 0, "#8d8676", 1, ""), ("text", 55, -1.2, "seabed, 40 m down"),
       ("band", 0, 110, 9.6, 13, "#6aa9d8", 0.35, ""), ("text", 55, 12.4, "open water outside the hull"),
       ("outline", 0, 14, 0, 4.5, "West Lock"), ("outline", 96, 110, 0, 4.5, "East Lock"),
       ("outline", 14, 38, 0, 4.5, "Commons"), ("outline", 72, 96, 0, 4.5, "Commons"),
       ("band", 38, 42, 0, 3, GLASS, 0.6, ""), ("band", 68, 72, 0, 3, GLASS, 0.6, ""), ("text", 40, 3.6, "glass spoke"), ("text", 70, 3.6, "glass spoke"),
       ("outline", 42, 68, 0, 8, "Reactor Hub (domed, 8 m)"),
       ("block", 51, 59, 0, 7, WALL, "reactor", "#fff"),
       ("block", 13.5, 14.5, 0, 4.5, WALL, "", "#fff"), ("block", 95.5, 96.5, 0, 4.5, WALL, "", "#fff"),
       ("block", 5.5, 6.5, 0, 3, WALL, "", "#fff"), ("block", 103.5, 104.5, 0, 3, WALL, "", "#fff"),
       ("block", 28, 34, 0, 2.6, WALL, "lockers", "#fff"), ("block", 76, 82, 0, 2.6, WALL, "lockers", "#fff"),
       ("block", 37.6, 38.4, 0, 3, "#c0392b", "", "#fff"), ("block", 41.6, 42.4, 0, 3, "#c0392b", "", "#fff"),
       ("block", 67.6, 68.4, 0, 3, "#c0392b", "", "#fff"), ("block", 71.6, 72.4, 0, 3, "#c0392b", "", "#fff"),
       ("text", 55, 9.0, "red: bulkhead shutters, shut in Reactor Hub breach")]
m.section("undertow-section.svg", "UNDERTOW — section west to east through the locks, the Commons and the hub (y = 46)",
          110, -3, 14, SEC, left="W", right="E", levels=[0], sx=8, sz=16)

if __name__ == "__main__":
    m.main()
