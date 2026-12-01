# Lanternfall: Level Design Document v0.1

> Map 4 of 8 (DESIGN.md §5.4). Modes: **Skirmish, Free-for-all, Duel**. Shift: **Blackout**. Status: **paper design, ready for graybox** (planned for M2 with Glasshouse, DESIGN.md §6). Every number is a blockout starting value that playtests will change. Where this conflicts with DESIGN.md, DESIGN.md wins. Shared conventions (movement metrics, capsule, stair rules, spawn scoring) follow [TIDEWALL.md](TIDEWALL.md) unless this document says otherwise.

---

## 1. Summary

A small, tight map in a stacked night-market district of a monsoon city: a lantern-hung square, noodle stalls, a fish market, laundry yards, a karaoke house and two sunken canals. Two teams start at opposite corners (West: **West Tea House**, East: **East Tea House**). The map has four levels and many short routes:

| Level | Height | Space | Fight range | Role |
|---|---|---|---|---|
| **Rooftops and Lantern Gantry** | +7 m | Two roofs joined over the square by a gantry (Lit only) | 6–26 m | Height over the square; the gantry is the only centre crossing up high |
| **Balconies** | +3.5 m | Narrow galleries along the buildings | 5–28 m | Fast links from spawn to the yard, the roof and a perch over the square |
| **Streets and halls** | 0 m | Lanes, the square, two market halls, two yards | 3–38 m | Most of the fighting |
| **Canals** | −3 m | Two sunken canals along the north and south edges | 8–36 m | Flank routes from each spawn into the enemy's yard |

The map is **point-symmetric** (rotated 180° about the centre, 36, 30), not mirrored. Every route one team has, the other has turned around, so both teams take the same corners with the same hand. That removes the peek-side bias a mirrored map has (TIDEWALL.md §3), which matters on a map that is almost all corners.

**The Shift, in one line:** Blackout cuts the district's power. The Great Lantern and the centre of the gantry it hangs from fall into the square, the Karaoke Houses' maglocked fire doors fail open, and the neon goes dark except for emergency light pools. The high route over the square closes, a covered route through each Karaoke House opens, and the square is split in two.

---

## 2. Layout

### 2.1 Diagrams

The diagrams are generated from one table of blockout shapes in [`lanternfall/lanternfall.py`](lanternfall/lanternfall.py), using the shared [`maplib.py`](maplib.py). Change the table and rerun the script; `--check` measures the longest clear line in every zone against the 55 m cap and confirms the spawns are screened (§3). It takes about ten seconds.

**Lit (before the Shift):**

![Lanternfall top-down, Lit](lanternfall/lanternfall-lit.svg)

**Blackout (after the Shift):**

![Lanternfall top-down, Blackout](lanternfall/lanternfall-blackout.svg)

**Cross-section through the centre (x = 36), north on the left:**

![Lanternfall cross-section](lanternfall/lanternfall-section.svg)

### 2.2 Coordinates and footprint

- Map space is in metres. **x** runs west to east (0–72) and **y** runs north to south (0–60). In Unreal, 1 m = 100 uu, and the origin is the north-west corner at street height (z = 0).
- Playable footprint: **72 × 60 m**. Walkable heights: −3 (canals), 0 (streets and halls), +3.5 (balconies), +7 (rooftops and gantry).
- Spawn door to spawn door is about 58 m of running through the square.
- **Symmetry:** each West shape at (x, y, w, h) has an East twin at (72 − x − w, 60 − y − h). The script lists the West half and adds the twins.

### 2.3 Areas and callouts

West names are listed. The East twin uses the same name with "East"; the square, gantry and canals are shared.

| Callout | Where (x, y) | Level | What it is |
|---|---|---|---|
| **West Tea House** | 0–10, 34–54 | 0 | Spawn: a roofed tea hall. A baffle wall (x 7–8) with one 3 m gap (y 43–46) and a return screen (x 4–5, y 40–50) keep the spawn points (x 0.5–3.5) out of sight. Exits: the Lane door (y 37–40), the Row door (y 49–52), the north door to the Tea Steps, the south door to the West Canal. |
| **Tea Steps** | 1–4, 27–34 | 0 → +3.5 | Straight stair from the spawn's north door to the Tea Balcony. |
| **Tea Balcony / Karaoke Gallery** | 0–27, 21–27 | +3.5 | Balcony along the spawn block and the Karaoke House's north face. Stairs down to the Laundry Yard and up to the Signal Roof; it ends at the **square balcony** (27–29.5, 21–30), a perch over the square's west side. |
| **Lantern Lane** | 10–27, 36–40 | 0 | 4 m lane from the spawn's Lane door to the square. One laundry sheet hangs across its north half. |
| **Noodle Row** | 10–30, 47–53 | 0 | 6 m market street from the Row door, with three stalls (low cover). Bends north into the West Gate. A stair drops to the West Canal. |
| **Pawnshop** | 10–30, 40–47 | — | Solid block between Lane and Row (out of bounds). |
| **West Gate** | 30–36, 39–53 | 0 | Gate passage from Noodle Row into the square under a two-pillar arch. Its east wall has a 3 m opening (y 48–51) into the **East Fish Market**, the enemy's flank hall. |
| **Lantern Court** (the square) | 27–45, 21–39 | 0 | 18 × 18 m square. In Lit, a shrine plinth (3 × 3 m) stands at the centre under the hanging Great Lantern, with stalls and crate stacks around it. In Blackout the fallen Lantern lies across the middle, east to west (30–42, 28.5–31.5). Entrances: Lantern Lane (west), West Gate (south-west), the Fish Door (north-west), and their East twins. |
| **West Fish Market** | 27–36, 6–21 | 0 | Covered hall with counters (low cover) and an ice chest. Doors: the **Fish Door** into the square (x 27–30), a 3 m opening into the Laundry Yard (y 16–19), a 3 m opening into the **East Gate** (y 9–12), and a stair down to the East Canal. |
| **West Laundry Yard** | 10–27, 6–24 (plus the nook 10–20, 0–6) | 0 | Open yard with two lines of laundry (sight blockers, §3.3), a crate stack and a handcart. Exits: the stair up to the Karaoke Gallery, the Fish Market opening, the **Yard Steps** down into the East Canal, and (Blackout) the Karaoke House's north fire door. |
| **West Karaoke House** | 11–27, 24–36 | 0 | Two-door building between the Yard and Lantern Lane. **Locked in Lit** (solid). **Open in Blackout**: maglocked fire doors at the north (x 17–20) and south (x 20–23) fail open; inside are booths and a bar counter. |
| **West Signal Roof** | 11–27, 24–36 | +7 | The Karaoke House roof, with a water tank and the big neon sign. Reached by the gallery stair. It looks down on the Yard, the Lane and the square. |
| **Lantern Gantry** | 27–45, 28–32 | +7 | Hoist gantry joining the two Signal Roofs over the square, 4 m wide. Two staggered hoist housings make a chicane with 1.6 m lanes in the middle. **The centre span (31–41) exists only in Lit.** In Blackout two 4 m stubs remain. |
| **West Canal** | 6–52, 54–60 | −3 | Sunken canal along the south edge, 0.4 m of water. A moored sampan, a lock wall and two mooring posts give cover. Entrances: the spawn stair (west end), the Noodle Row stair, and at the east end the **East Yard Steps** into the East Laundry Yard. The **East Canal** (20–66, 0–6) is its twin. |

### 2.4 How the routes connect

| From → To | Own-side link | Shared or enemy-side link |
|---|---|---|
| Spawn ↔ square | Lantern Lane; Noodle Row → West Gate | — |
| Spawn ↔ balconies and roof | Tea Steps → Tea Balcony → Karaoke Gallery → roof stair | Lantern Gantry (Lit) to the East roof |
| Spawn ↔ Laundry Yard | Tea Steps → Gallery → yard stair; Blackout: Lantern Lane → Karaoke House | East Canal → Yard Steps (this is the East team's flank into the West Yard) |
| Square ↔ Fish Market | Fish Door | East Gate opening (the West team's flank into East's main street) |
| Street ↔ canal | Spawn stair; Noodle Row stair | Fish Market stair and Yard Steps lead into the enemy's canal |

Each team's canal runs from its own spawn to the enemy's Laundry Yard. Each team's Fish Market opens onto the enemy's gate passage. So every flank lands next to the enemy's spawn-side routes, and each team has to watch its yard and its gate.

No route needs a jump. Every stair is at least 3 m wide; the narrowest points are the gantry chicane (1.6 m), the Fish Door, the market openings and the Karaoke fire doors (3 m). Mantles are optional shortcuts only (crate stacks, stalls).

---

## 3. Sightlines

### 3.1 Check results

Ranges use the DESIGN.md weapon classes: CQ < 10 m, mid 10–30 m, long 30–55 m. **No sightline is longer than 55 m.** Lanternfall stays well under it: it is a close-quarters map with a handful of mid-range lanes.

`lanternfall.py --check` (0.5 m grid, 720 rays per point, 0.42 m capsule inset):

| Zone | Lit | Blackout | Longest line |
|---|---|---|---|
| Streets and halls (0) | 38.0 m | 36.0 m | Lit: East Lane mouth, diagonally across the square, through the West Gate into Noodle Row. Blackout: East Fish Market opening across the West Fish Market and Yard. |
| Balconies (+3.5) | 28.5 m | 28.5 m | Along the Karaoke Gallery and Tea Balcony |
| Rooftops and gantry (+7) | 25.9 m | 20.0 m | Lit: gantry centre to the far roof. Blackout: roof diagonal to the stub. |
| Canals (−3) | 35.8 m | 35.8 m | Along the canal past the sampan |
| Spawn screening | none | none | No clear line from outside a damage zone to the spawn points |

The check is 2D. Lines between levels are listed below.

### 3.2 Key sightlines

| # | Sightline | Length | State | Notes and counters |
|---|---|---|---|---|
| S1 | Lantern Lane, full length, to the square's east wall | 34 m | Both | The map's main mid-range lane. The laundry sheet hides the lane's north half; stalls in the square give cover at the far end. |
| S2 | Noodle Row through the West Gate into the East Fish Market | 34 m | Both | Lets the Row see the East team's flank arriving through the market opening. |
| S3 | East Lane mouth → across the square → West Gate → Noodle Row | 38 m | Lit | The longest line on the map. **The fallen Lantern cuts it in Blackout.** |
| S4 | Along the West Canal's south edge | 28 m | Both | The sampan and mooring posts break the canal into 10–28 m pockets. |
| S5 | Gantry centre to the far Signal Roof | 26 m | Lit | Whoever holds the gantry pressures both roofs. The chicane stops a roof-to-roof line. |
| S6 | Signal Roof → square floor | 8–25 m, 7 m above | Lit | The roofs and gantry own the square in Lit. In Blackout the fallen Lantern gives the floor cover from them, and the roofs lose the gantry. |
| S7 | Square balcony → square floor | 3–22 m, 3.5 m above | Both | A short perch; anyone on it can drop to the floor (3.5 m, no fall damage). |

### 3.3 Laundry: sight-only cover

Laundry sheets (in the Yards and across Lantern Lane) **block sight but not bullets**. They hang 0.4–2.4 m above the ground: a standing or crouching player can't be seen through them, and anyone can shoot through them. They are static collision volumes for sight and for the bot AI, with cosmetic sway inside the volume only, so they look and behave the same on every tier (DESIGN.md §3.4). Penetration rules: bullets pass with no damage loss; grenades and the recon drone pass too. The check treats them as walls.

### 3.4 Spawns are blind

No line from any enemy-reachable spot at street level sees the spawn points (§4.1). The roofs and balconies can't see into the Tea Houses: they are roofed, and the Tea Balcony faces away from the spawn's doors.

---

## 4. Spawns

### 4.1 Skirmish (respawn, 6v6)

- **Home spawn:** 12 points inside the Tea House, behind the baffle and return screen (x 0.5–3.5). Always valid.
- **Damage zone:** the Tea House, the first 3 m of Lantern Lane and Noodle Row outside its doors, the Tea Steps, and the spawn canal stair. Enemies inside get a 3 s warning, then rising damage, as on Tidewall.
- **Forward clusters**, used only when they score as safe (TIDEWALL.md §4.1 scoring, with 15 m instead of 18 m for the enemy distance because the map is small): **Noodle Row** (4 points at x 12–18) and **Laundry Yard** (4 points at x 12–20, y 7–12). Never in the enemy half.
- **Spawn protection:** 1.5 s, ending when the player fires or moves 3 m.

### 4.2 Free-for-all (8–10 players)

- 24 spawn points spread over the map: 4 in each Tea House, 2 in each Laundry Yard, 2 in each Fish Market, 2 in each canal (near the stairs), 1 on each Signal Roof and 1 on each Tea Balcony. No points in the square or on the gantry.
- Scoring: no enemy within 12 m, no enemy line of sight, then the farthest point from the nearest enemy wins. The damage zones are off in FFA.
- Spawn protection: 1.5 s, as above.

### 4.3 Duel (1v1 / 2v2, best of 9 rounds)

The Duel arena is the heart of the map: **Lantern Court, both Lantern Lanes, both gate passages and the two square balconies.** Shutters close the Fish Doors, the market openings, Noodle Row at x 26 (and its twin), and the Lanes at x 16 (and twin). Roofs, gantry, canals and markets are out.

- Spawns: West at the Lane shutter (x 16–18, y 37–39), East at its twin. Both are about 21 m from the square's centre.
- Round state schedule (Duel is a round mode; DESIGN.md §4.2): **rounds 1–4 Lit, 5–9 Blackout.** The state is set before the round starts. No side swap: the two sides are identical by rotation.

---

## 5. Objectives by mode

Lanternfall has no objective modes; fights concentrate where the routes meet.

| Mode | Where fights happen (Lit) | Where fights happen (Blackout) | Shift trigger |
|---|---|---|---|
| **Skirmish** (first to 75) | The square and the gantry; the roofs over the square | The two halves of the square, the Karaoke Houses, the Laundry Yards | 20 s warning when either team reaches 38 kills or half the time limit passes, whichever comes first |
| **Free-for-all** (first to 30) | Everywhere; the square is a crossroads to pass through, not hold | Dark corridors and the light pools | 20 s warning when the leader reaches 15 kills or half the time limit passes |
| **Duel** | The square | The square, split by the Lantern | By round (§4.3) |

---

## 6. Blackout

### 6.1 Sequence (respawn modes)

The server runs the sequence from the match clock.

| Time | Event | Players see and hear |
|---|---|---|
| T−20 s | Warning | The Stormglass tower to the north flares and the district hums. HUD banner "BLACKOUT IN 20". Neon starts flickering. |
| T−10 s | Brownout | Lights dim and stutter. The Great Lantern's hoist creaks and sparks. |
| T−5 s | Gantry alarm | Strobes and a klaxon on the gantry's centre span. |
| T 0 | Blackout | All neon and street light dies. Emergency light pools switch on (§6.3). The Karaoke fire doors swing open. Players still on the gantry's centre span are moved to the nearest stub (like Tidewall's door push; nobody falls), then the span and the Lantern drop. |
| T+3 s | Lantern down | The Lantern and the span land in the square over 3 s. Players under them are pushed out sideways; nothing crushes. |

### 6.2 How routes change

| Route | Lit | Blackout | Net effect |
|---|---|---|---|
| Gantry (+7) | Open: the only high crossing; roofs and gantry dominate the square | Centre span gone; each roof keeps a 4 m stub | High ground loses reach. Roofs now cover only their own side of the square. |
| Lantern Court (0) | Open square around a small shrine; long diagonals (S3) | The fallen Lantern (12 × 3 × 3 m) splits it north and south | Each team's entrances face its own half; the fight moves to the Lantern's two ends. |
| Karaoke Houses (0) | Locked | Open: a covered route from Lantern Lane to the Laundry Yard | A dark, fast flank that avoids the square, and a short path to defend the yard from the canal. |
| Lighting | Bright neon; the square is lit by the Lantern | Dark, with fixed emergency light pools | Standing in a pool is a risk; weapon lights matter (§6.3). |

### 6.3 Lighting and fairness

Blackout makes the map darker, never unfair:

- **Minimum brightness is clamped** for every player (DESIGN.md §3.3): gamma and brightness settings can't go below the floor, and enemy outlines follow the visibility-parity gate (DESIGN.md §3.4).
- **Emergency light pools** (yellow on the Blackout diagram) sit at fixed places: the square's entrances, the roof stair heads and the canal stairs. A player in a pool is easy to see from the dark; a player outside one is harder to see but never invisible.
- **Weapon lights:** every weapon has a light, toggled by the player. It lights the target area and shows its beam to everyone who can see the shooter. In Lit it is pointless; in Blackout it is a trade-off.
- Blackout hides nothing from the server or the replication system (unlike Glasshouse's mist, DESIGN.md §5.2): the change is in what players can see, and every tier sees the same.

### 6.4 Movement notes

Movement metrics are Tidewall's (TIDEWALL.md §6.3). Lanternfall adds:

| Item | Value |
|---|---|
| Canal water | 0.4 m: no speed penalty, but loud splashing audible to 20 m |
| Drops | Balcony to street 3.5 m and roof edges have parapets. No fall damage for 4 m or less. |
| Mantles (optional) | Stall roofs, crate stacks (up to 1.6 m) |

### 6.5 Timings from spawn (sprint, ideal path)

| Route (West spawn) | Lit | Blackout |
|---|---|---|
| To the square's west entrance (Lane) | 5 s | 5 s |
| To the square's centre | 7 s | 7 s (to the Lantern's west end) |
| To the West Laundry Yard | 6 s (Tea Steps, gallery stair) | 6 s, or 6 s through the Karaoke House |
| To the West Signal Roof | 7 s | 7 s |
| To the East Laundry Yard (West Canal) | 10 s | 10 s |
| To the East spawn doors (through the square) | 12 s | 12 s (around the Lantern's end) |

Path lengths at 6.6 m/s with stairs at 85%. The Tea House's baffle and return screen add about 2.5 s to every route, the price of spawn safety.

---

## 7. Blockout guide

### 7.1 Metrics

Same as TIDEWALL.md §7.1: 0.42 m capsule, 3 m standard doors and corridors (the gantry chicane's 1.6 m lanes are the narrowest point), 1.0 m solid parapets, 1.0–1.2 m low cover, 2.0 m+ full cover, 0.18 / 0.28 m stair risers and treads. Stair check: Tea Steps 3.5 m rise = 5.4 m flight + landing in 7 m; canal stairs 3 m = 4.7 m in 5 m; roof stair 3.5 m = 5.4 m in 5.5 m. Ceilings: halls 4.5 m, the Karaoke House 3.2 m, the Tea House 4 m.

### 7.2 Build order (M2 graybox)

1. **Skeleton:** floors on each level, building shells, the two canals. Walk every route in §6.5 with a stopwatch.
2. **Sight blockers:** baffles, crate stacks, shrine, laundry volumes, gantry chicane, sampan and lock walls. Check every line in §3 with a debug trace.
3. **Shift actors:** the Lantern and gantry span (one replicated actor, a scripted drop), the Karaoke fire doors, and the lighting switch, all driven by the Shift controller used on Tidewall (`ASGShiftDirector`).
4. **Mode data:** FFA spawn points, Duel shutters and the Duel round schedule in data assets (DESIGN.md §3.1).
5. **Navigation:** nav mesh with modifiers for the fire doors and the fallen Lantern; bot awareness of the laundry (sight-only) volumes.
6. **Playtest, then art.** The Great Lantern and the Stormglass tower glow on the skyline are original landmark assets (DESIGN.md §7).

**Level structure:** one persistent level (no World Partition) with One File Per Actor, plus Lit and Blackout lighting-scenario sublevels, as on Tidewall (TIDEWALL.md §7.2). Blackout's dark state is cheap to bake, which is why this map is a good early mobile map.

### 7.3 Readability

- West is dressed in red neon and paper lanterns; East in green neon and glass lanterns. Shop signs carry the callout names.
- The Stormglass tower glows on the northern skyline and always marks north, including during the Blackout (it is the thing drawing the power).
- In Blackout, emergency light pools sit at callout points, so they double as landmarks.

---

## 8. Mobile and tvOS notes

Collision, cover, sightlines, laundry volumes and Shift timing are **identical on every tier** (DESIGN.md §3.4).

| Topic | Mobile (A15+) and TV (Apple TV 4K) |
|---|---|
| **Lighting** | Baked Lit and Blackout scenarios; neon is emissive. Blackout uses at most 6 movable lights (the light pools nearest the camera); the others are baked. |
| **Darkness** | The Blackout exposure is tuned per tier so enemy contrast at the reference spots matches Epic within the parity tolerance. No tier gets a darker or brighter Blackout. |
| **Weapon lights** | A cheap spotlight with no shadows on Mobile and TV; the beam is a cone mesh, identical everywhere. |
| **Laundry** | Opaque meshes with vertex sway, no cloth simulation. |
| **Rain and steam** | Cosmetic only, never across a sightline. Half counts on Mobile and TV. |
| **Draw calls** | Dense dressing (stalls, signs). Merge stall kits per block; HLODs per block; precomputed visibility. Budget: ≤ 1,000 draw calls in view on A15. |
| **Size** | Small map; Mobile texture set ≤ 300 MB. |
| **Visibility-parity reference spots** | 1. Lantern Lane in Blackout, outside a light pool. 2. A player in a light pool seen from the dark. 3. The square seen from the Signal Roof (Lit). 4. Inside the Karaoke House (Blackout). 5. Canal under the sampan. |
| **Touch** | No required jump or mantle. Weapon-light toggle sits on the HUD in Blackout. Auto-sprint switches off in the Karaoke House (tight turns). |
| **tvOS** | Controller only; no tvOS-specific geometry. |

---

## 9. Telemetry and playtest questions

Collect per state: kills and deaths by area, time spent in light pools, weapon-light use, gantry occupancy (Lit), Karaoke House traffic (Blackout), canal use, and FFA spawn kills.

1. In Lit, does the gantry dominate the square? If so, shorten the chicane lanes' view or add a sign panel on the gantry as cover for the floor.
2. Do players use the canals? If not, move the Yard Steps closer to the enemy's gallery stair so the flank lands somewhere useful.
3. Are the Karaoke Houses a death trap in Blackout? If so, add a second interior route (a back room) or a light pool at one door only.
4. Is S3 (38 m) too strong for a small map in Lit? If so, add a stall stack at the West Gate mouth.
5. In FFA, are players spawning into fights? If so, raise the 12 m enemy distance.
6. Do players turn weapon lights on at all? If never, raise the Blackout darkness one step at the dark reference spots (staying inside the parity tolerance).

---

## 10. Originality

Night markets and power cuts are familiar settings, so Lanternfall's identity rests on what is specific to it: the Great Lantern over the square and its fall, the point-symmetric layout of two tea houses and two canals, the laundry yards with sight-only cover, and the Karaoke fire doors that open in the dark. The review found no map it copies. Keep those elements prominent in art and marketing. Before public use, run the name check in DESIGN.md §5.
