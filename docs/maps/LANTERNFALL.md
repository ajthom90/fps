# Lanternfall: Level Design Document v0.3

> Map 4 of 8 (DESIGN.md §5.4). Modes: **Skirmish, Free-for-all, Duel**. Shift: **Blackout**. Status: **paper design, ready for graybox** (planned for M2 with Glasshouse, DESIGN.md §6). Every number is a blockout starting value that playtests will change. Where this conflicts with DESIGN.md, DESIGN.md wins. Shared conventions (movement metrics, capsule, stair rules, spawn scoring) follow [TIDEWALL.md](TIDEWALL.md) unless this document says otherwise.

---

## 1. Summary

A small, tight map in a stacked night-market district of a monsoon city: a lantern-hung square, noodle stalls, a fish market, laundry yards, a karaoke house and two sunken canals. Two teams start at opposite corners (West: **West Tea House**, East: **East Tea House**). The map has four levels and many short routes:

| Level | Height | Space | Fight range | Role |
|---|---|---|---|---|
| **Rooftops and Lantern Gantry** | +7 m | Two roofs joined over the square by a gantry (centre span Lit only) | 5–22 m | Height over the square; the gantry is the only centre crossing up high |
| **Balconies** | +3.5 m | Narrow galleries along the buildings | 5–30 m | Fast links from spawn to the yard, the roof and a perch over the square |
| **Streets and halls** | 0 m | Lanes, the square, two market halls, two yards | 3–37 m | Most of the fighting |
| **Canals** | −3 m | Two sunken canals along the north and south edges | 5–33 m | Flank routes from each spawn into the enemy's yard |

The map is **point-symmetric** (rotated 180° about the centre, 36, 30), not mirrored. Every route one team has, the other has turned around, so both teams take the same corners with the same hand. That removes the peek-side bias a mirrored map has (TIDEWALL.md §3), which matters on a map that is almost all corners.

**The Shift, in one line:** Blackout cuts the district's power. The neon dies and fixed emergency light pools come on, the hoist lowers the Great Lantern and the gantry's centre span into the square, and the Karaoke Houses' maglocked fire doors fail open. The high route over the square closes, a covered route through each Karaoke House opens, and the square is split in two. Darkness is enforced by the server, not only drawn (§6.3).

---

## 2. Layout

### 2.1 Diagrams

The diagrams are generated from one table of blockout shapes in [`lanternfall/lanternfall.py`](lanternfall/lanternfall.py), using the shared [`maplib.py`](maplib.py). Change the table and rerun the script; `--check` measures the longest clear line in every zone against the 55 m cap and confirms the spawns are screened (§3). It takes under 20 seconds.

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
| **West Tea House** | 0–10, 34–54 | 0 | Spawn: a roofed tea hall (4 m ceiling). Doors in the east wall open onto Lantern Lane (y 37–40) and Noodle Row (y 49–52). Behind them a 2.5 m corridor runs to a **baffle wall** (x 6–7) with one 3 m gap (y 43–46), offset from both doors. A **return screen** (x 3–4, y 40–50) stands in front of the spawn points (x 0.5–2.5, y 37–52). The north door (x 0–3, to the Tea Steps) opens behind an inner screen (x 0–4, y 35.5–36.5), so nothing on the steps or the balcony sees past it into the hall. The south door (x 6.5–9.5) opens east of the baffle, onto the canal stair's top landing. |
| **Tea Steps** | 0–3, 27–34 | 0 → +3.5 | Straight stair from the spawn's north door to the Tea Balcony. |
| **Tea Balcony / Karaoke Gallery** | 0–10, 21–27 and 10–27, 21–24 | +3.5 | Balcony along the spawn block and the Karaoke House's north face. A stair goes down to the Laundry Yard (x 11–14) and another up to the Signal Roof (x 20–23). It ends at the **square balcony** (27–30, 21–30), a perch over the square's west side. |
| **Lantern Lane** | 10–27, 36–40 | 0 | 4 m lane from the spawn's Lane door to the square. A full-height shrine niche (x 17–18.5, north side) and one laundry sheet across its south half (x 13) break the lane's length. |
| **Noodle Row** | 10–30, 47–53 | 0 | 6 m market street from the Row door, with three stalls (low cover) and two staggered crate stacks (x 16–18 and 24.5–26.5) so the Row has no straight line from the spawn door. It opens north into the West Gate. A 3 m opening (x 20–23) leads to the canal stair's top landing. |
| **Pawnshop** | 10–30, 40–47 | — | Solid block between Lane and Row (out of bounds). |
| **West Gate** | 30–36, 39–53 | 0 | Gate passage from Noodle Row into the square under a two-pillar arch. Its east wall has a 3 m opening (y 48–51) into the **East Fish Market**, the enemy's flank hall. |
| **Lantern Court** (the square) | 27–45, 21–39 | 0 | 18 × 18 m square. In Lit, a shrine plinth (3 × 3 m) stands at the centre under the hanging Great Lantern, with stalls and crate stacks around it. In Blackout the lowered Lantern (9 × 3 × 3 m) lies across the middle, east to west (x 31.5–40.5, y 28.5–31.5). Each end has 4.5 m to the court wall and at least 3.5 m past the crate stack by the Fish Door (27–31, 23.5–25), which itself leaves a 2 m gap to the Fish Door wall. Entrances: Lantern Lane (west), West Gate (south-west), the Fish Door (north-west), and their East twins. |
| **West Fish Market** | 27–36, 6–21 | 0 | Covered hall (roof +5 m, sloped and not walkable or mantle-able) with counters (low cover) and an ice chest. Doors: the **Fish Door** into the square (x 27–30), a 3 m opening into the Laundry Yard (y 16–19), a 3 m opening into the **East Gate** (y 9–12), and a stair down to the East Canal. |
| **West Laundry Yard** | 10–27, 6–24 (plus the nook 10–20, 0–6) | 0 | Open yard with two lines of laundry (§3.3), a crate stack and a handcart. Exits: the stair up to the Karaoke Gallery, the Fish Market opening, the **Yard Steps** down into the East Canal, and (Blackout) the Karaoke House's north fire door. |
| **West Karaoke House** | 11–27, 24–36 | 0 | Building between the Yard and Lantern Lane. **Locked in Lit** (solid). **Open in Blackout**: maglocked fire doors at the north (x 17–20) and south (x 20–23) fail open; inside are booths and a full-height booth partition (x 15–21) that blocks the straight line between the doors. Ceiling 3.2 m. |
| **West Signal Roof** | 11–27, 24–36 | +7 | The Karaoke House roof, with a water tank. Two neon sign frames stand on its square edge (x 25.5–27, y 24–28 and 30–36); the 2 m gap between them (y 28–30) is the way onto the gantry. Reached by the gallery stair; anyone can drop 3.5 m from its north edge to the Karaoke Gallery (no fall damage). A 0.5 m lip on that edge stops a sprint carrying a player over the 3 m gallery into the yard. |
| **Lantern Gantry** | 27–45, 28–32 | +7 | Hoist gantry joining the two Signal Roofs over the square, 4 m wide. A hoist housing on each 4 m stub (x 28.5–30, y 28–30.4, and its twin) makes a chicane with a 1.6 m lane. **The centre span (x 31–41) exists only in Lit**; in Blackout it has been lowered and two stubs remain. |
| **West Canal** | 6–52, 54–60 | −3 | Sunken canal along the south edge, 0.4 m of water. A sampan moored against the south quay, a lock wall (x 35.5–36.5, leaving a 2.5 m passage beside the sampan) and a mooring post give cover. The sampan cabin and the post reach street level and the lock wall stands 0.5 m above it, so they also block lines from the stairs. Entrances: the spawn stair (west end), the Noodle Row stair, the East Fish Market stair, and at the east end the **East Yard Steps** into the East Laundry Yard. Street edges over the canal have 1 m railings; the canal is entered only by stairs. The **East Canal** (20–66, 0–6) is its twin. |

### 2.4 How the routes connect

| From → To | Own-side link | Shared or enemy-side link |
|---|---|---|
| Spawn ↔ square | Lantern Lane; Noodle Row → West Gate | — |
| Spawn ↔ balconies and roof | Tea Steps → Tea Balcony → Karaoke Gallery → roof stair | Lantern Gantry (Lit) to the East roof |
| Spawn ↔ Laundry Yard | Tea Steps → Gallery → yard stair; Blackout: Lantern Lane → Karaoke House | East Canal → Yard Steps (the East team's flank into the West Yard) |
| Square ↔ Fish Market | Fish Door | East Gate opening (the West team's flank into East's main street) |
| Street ↔ canal | Spawn stair; Noodle Row stair | Fish Market stair and Yard Steps lead into the enemy's canal |

Each team's canal runs from its own spawn to the enemy's Laundry Yard. Each team's Fish Market opens onto the enemy's gate passage. So every flank lands next to the enemy's spawn-side routes, and each team has to watch its yard and its gate.

Lantern Lane and the West Gate both enter the square's south-west corner, about 3 m apart. That is deliberate: it is each team's main push corner. The court stall at (28.3, 34.5) sits between the two mouths, so a defender can't hold both from one spot at close range (playtest question 4).

No route needs a jump. Standard doors and corridors are **3 m wide on this map** (Tidewall uses 4 m; Lanternfall is a close-quarters map). The narrowest points are the gantry chicane lane (1.6 m), the Tea House's north-door pocket (1.5 m deep), the roof's sign-frame gap (2 m), the gap between the Fish Door crates and the wall (2 m), the lane between the court stall and the West Gate's corner (2 m), and the canal passage beside the sampan (2.5 m). Mantles are optional shortcuts only (crate stacks, stalls).

---

## 3. Sightlines

### 3.1 Check results

Ranges use the DESIGN.md weapon classes: CQ < 10 m, mid 10–30 m, long 30–55 m. **No sightline is longer than 55 m.** Lanternfall stays well under it: it is a close-quarters map with a handful of mid-range lanes.

`lanternfall.py --check` (0.5 m grid, 720 rays per point, 0.42 m capsule inset; a result within 1 m of the cap would fail):

| Zone | Lit | Blackout | Longest line |
|---|---|---|---|
| Streets and halls (0) | 37.4 m | 36.0 m | Lit: S3. Blackout: from the West Gate through the East Fish Market opening, across the East Fish Market and East Laundry Yard, into the open East Karaoke House. |
| Spawn test (Tea House, Tea Steps, Tea Balcony) | 18.9 m | 18.9 m | From the Tea Balcony down the Tea Steps; this zone exists to test lines down the steps into the hall |
| Balconies (+3.5) | 30.1 m | 30.1 m | Square balcony to the far end of the other team's Karaoke Gallery, across the square |
| Rooftops and gantry (+7) | 22.4 m | 20.5 m | Lit: gantry centre to the far corner of the Signal Roof (S5). Blackout: gantry stub to the same corner. |
| Canals (−3) | 28.4 m | 28.4 m | Along a canal past the lock wall (S4) |
| Canal, Yard Steps and yard (across levels) | 33.0 m | 33.0 m | From the East Canal up the Yard Steps into the nook (X5). A 2D upper bound: it ignores the quay wall. |
| Spawn screening | none | none | No clear line from outside a damage zone to **any point in the hall west of the baffle** (not only the spawn points), in either the street zone or the spawn-test zone |

The check is 2D per level, and the balcony and roof zones include the open air over the square. Lines between levels are listed in §3.2 and were measured by hand.

### 3.2 Key sightlines

Same level (checked):

| # | Sightline | Length | State | Notes and counters |
|---|---|---|---|---|
| S1 | Lantern Lane, from the shrine niche to the square's east wall | 26 m | Both | The main mid-range lane. The niche and the sheet break the lane before it; stalls in the square give cover at the far end. |
| S2 | Noodle Row through the West Gate into the East Fish Market | 20 m | Both | Lets the Row see the East team's flank arriving through the market opening. |
| S3 | West Lane mouth → across the square past the shrine → East Gate → East Noodle Row | 37 m | Lit | The longest line on the map. **The lowered Lantern cuts it in Blackout.** |
| S4 | Along a canal, past the lock wall (drawn on the East Canal) | 28 m | Both | The canal stairs, sampan, lock wall and mooring post make the canal a weave of short pockets. |
| S5 | Gantry centre to the far corner of the West Signal Roof | 22 m | Lit | Whoever holds the gantry pressures both roofs. The hoist housings and sign frames stop a roof-to-roof line. |

Between levels (by hand, eye height 1.65 m):

| # | Sightline | Length | State | Notes |
|---|---|---|---|---|
| X1 | Gantry → square floor | 5–20 m, 7 m above | Lit (stubs only in Blackout) | The gantry owns the square in Lit. In Blackout the Lantern shades half the floor from each stub. |
| X2 | Square balcony → square floor, the far gate mouth, and down the East Lantern Lane | 3–33 m, 3.5 m above | Both | A short perch; anyone on it can drop 3.5 m to the floor. |
| X3 | Signal Roof north edge → Laundry Yard | up to about 27 m, 7 m above | Both | From that height the laundry hides only a player standing right behind a sheet; the roof sees most of the yard. |
| X4 | Karaoke Gallery → Laundry Yard | up to about 25 m, 3.5 m above | Both | Covers the Yard Steps, where the enemy's canal flank arrives. |
| X5 | Canal → Yard Steps → nook | up to 33 m (2D) | Both | The canal props reach street level, so the line is limited to the Steps' own run. |

The Signal Roof sees essentially none of Lantern Lane (1 m parapet, 4 m lane). No line between levels reaches the spawn points: the Tea House is roofed and the Tea Balcony is in the spawn-test zone above.

### 3.3 Laundry: sight-only cover

Laundry sheets (two lines in each Yard, one sheet across Lantern Lane) **block sight but not bullets**:

- They hang from 0.1 m to 2.4 m, so feet don't show under them. Players walk through them (no player collision); they sway only inside their volume.
- Bullets, grenades and the recon drone pass through with no loss. A bullet-only line through the Yard laundry is about 40 m, still under the cap.
- No aim assist, hit markers, drone marks or nameplates through a sheet. Damage numbers still show, so a shot through a sheet is felt but not seen.
- Shadows are disabled on cloth, so a sheet never shows the shape of a player behind it.
- For spawn scoring, sheets count as open: a spawn point behind a sheet is not "safe" because of it.
- They are static volumes for sight and for the bot AI, identical on every tier (DESIGN.md §3.4). The check treats them as walls.

### 3.4 Spawns are blind

No line from any enemy-reachable spot sees the spawn points (§3.1): the doors are offset from the baffle gap, the return screen covers the gap, and the north and south doors open behind inner screens. The Tea House is roofed, so the roofs and balconies can't see in.

---

## 4. Spawns

### 4.1 Skirmish (respawn, 6v6)

- **Home spawn:** 12 points inside the Tea House, behind the baffle and return screen (x 0.5–2.5, y 37–52). Always valid.
- **Damage zone:** the Tea House, the Tea Steps, and the first 3 m of Lantern Lane and Noodle Row outside its doors. Enemies inside get a 3 s warning, then rising damage, as on Tidewall.
- **Forward clusters**, used only when they score as safe (TIDEWALL.md §4.1 scoring, with 15 m instead of 18 m for the enemy distance because the map is small): **Noodle Row** (4 points at x 12–18) and **Laundry Yard** (4 points at x 14.5–17, y 16–19, beside the gallery stair, away from the Yard Steps and the Fish Market opening; switched off in Blackout, when the Karaoke fire door opens nearby). Never in the enemy half.
- **Spawn protection:** 1.5 s, ending when the player fires or moves 3 m.

### 4.2 Free-for-all (8–10 players)

- 20 spawn points spread over the map: 2 in each Tea House, 2 in each Laundry Yard, 2 in each Fish Market, 2 in each canal (near the stairs), 1 on each Signal Roof and 1 on each Tea Balcony. No points in the square or on the gantry.
- Scoring: discard points with an enemy within 12 m or in line of sight, then pick the point **farthest from its nearest enemy**. If every point fails, take the one with the fewest enemies in sight. The damage zones are off in FFA.
- Spawn protection: 1.5 s, as above.

### 4.3 Duel (1v1 / 2v2, best of 9 rounds)

The Duel arena is the heart of the map: **Lantern Court, both Lantern Lanes and both gate passages**, on the street level only. Shutters close the Fish Doors, the market openings, Noodle Row at x 26 (and its twin) and the Lanes at x 13.5 (and twin), just east of the Lane's laundry sheet. The balconies, roofs, gantry, canals and markets are out (the stairs up are shuttered). The Karaoke fire doors stay locked in Duel, even in Blackout rounds.

- Spawns: West at the Lane shutter (x 14–16, y 37–39), East at its twin. Both are about 22 m from the square's centre.
- Round state schedule (Duel is a round mode; DESIGN.md §4.2): **rounds 1–4 Lit, 5–9 Blackout.** The state is set before the round starts. No side swap: the two sides are identical by rotation.
- First to 5 wins, so the shortest match (5–0) ends in round 5, the first Blackout round. Every Duel therefore plays at least one round in each state.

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
| T−10 s | Brownout | Lights dim and stutter. The Great Lantern's hoist creaks. |
| T−5 s | Gantry alarm | Amber beacons and a klaxon on the gantry's centre span. |
| T 0 | Blackout | All neon and street light dies. Emergency light pools switch on (§6.3). The Karaoke fire doors swing open. The hoist starts lowering the Lantern and the centre span. |
| T 0 to T+3 s | Lowering | The span and the Lantern come down together over 3 s, the span settling onto the Lantern's top. Players on the span ride it down. The lowered span forms the Lantern's hood: sloped steeper than 50° with a blocking volume above it, so nobody can stand or mantle onto it, and it can't be used to hop between the square balconies. Riders slide off at the bottom onto the court floor along the Lantern's long sides (never into the end passages). Players under the Lantern are pushed out sideways; nothing crushes. Deployables on the span are destroyed and refunded. |

Fallback if moving-platform replication proves unreliable in the M1 spike (as on Tidewall): the span drops instead of being lowered, and fall damage is waived for anyone on it.

### 6.2 How routes change

| Route | Lit | Blackout | Net effect |
|---|---|---|---|
| Gantry (+7) | Open: the only high crossing; roofs and gantry dominate the square | Centre span lowered; each roof keeps a 4 m stub | High ground loses reach. Roofs now cover only their own side of the square. |
| Lantern Court (0) | Open square around a small shrine; long diagonals (S3) | The lowered Lantern (9 × 3 × 3 m) splits it north and south; each end is 4.5 m from the court wall and at least 3.5 m past the crates | Each team's entrances face its own half; the fight moves to the Lantern's two ends. |
| Karaoke Houses (0) | Locked | Open: a covered route from Lantern Lane to the Laundry Yard | A dark, fast flank that avoids the square, and a short path to defend the yard from the canal. |
| Lighting | Bright neon; the square is lit by the Lantern | Dark, with fixed emergency light pools | Standing in a pool is a risk; weapon lights matter (§6.3). |

### 6.3 Lighting and fairness

Blackout makes the map darker, never unfair. Darkness is a **server rule**, not just a look (DESIGN.md §3.3):

- **Fixed exposure.** Auto-exposure is off in Blackout and exposure is fixed per tier. Gamma and brightness can't go below the clamp, and they can't brighten the scene past it either, so no setting turns Blackout into Lit.
- **Replication culling.** Beyond 25 m, the server does not replicate an enemy who is unlit: not in a light pool, not using a weapon light, not inside someone else's beam, and not having fired in the last 2 s. Within 25 m every enemy is replicated, and enemy contrast at the reference spots is guaranteed on every tier (§8). A tuned client therefore can't see further in the dark than a normal one.
  - Hysteresis: replicate below 25 m, stop above 27 m, so nobody flickers at the edge.
  - Firing replicates the shooter at once (the shot itself arrives with the pawn), so the first shot, its tracer and its sound are never lost. Footsteps of an unreplicated enemy are sent as positional sound events. Grenades and other projectiles are always replicated.
  - The beam test is depth-tested against geometry, and laundry sheets block it, as they block sight.
  - The killcam replays from the server's record; spectators see what the watched player sees.
- **Emergency light pools** (yellow on the Blackout diagram) sit at fixed places: the square's entrances, the roof stair head, the Fish Door and the Noodle Row canal stair. Pools at entrances are deliberate: crossing a doorway is the risk. Pools are baked on every tier.
- **Weapon lights:** every weapon has a light, toggled by the player. The beam is depth-tested, so it never shows through walls. In Lit it is pointless; in Blackout it is a trade-off.
- **Team colours** are West orange-red and East cyan, chosen to stay distinct for the common forms of colour blindness (check them in the colour-blind modes during graybox).
- **No strobing faster than 3 Hz** (the gantry beacons included).
- The Stormglass tower's glow is kept out of eye-level backgrounds, so nobody is silhouetted against it.

### 6.4 Movement notes

Movement metrics are Tidewall's (TIDEWALL.md §6.3). Lanternfall adds:

| Item | Value |
|---|---|
| Canal water | 0.4 m: no speed penalty, but loud splashing audible to 20 m |
| Drops | Balcony to street 3.5 m and roof to gallery 3.5 m: no fall damage (4 m or less). Roof edges over the street (7 m) have 1.0 m parapets. |
| Mantles (optional) | Stalls and crate stacks (up to 1.6 m). The Fish Market roof is not mantle-able. |

### 6.5 Timings from spawn (sprint, ideal path)

| Route (West spawn) | Lit | Blackout |
|---|---|---|
| To the square's west entrance (Lane mouth) | 5 s | 5 s |
| To the square's centre | 7 s | 7 s (to the Lantern's west end) |
| To the West Laundry Yard | 6.5 s (Tea Steps, gallery stair) | 6.5 s, or 6.5 s through the Karaoke House |
| To the West Signal Roof | 7.5 s | 7.5 s |
| To the East Laundry Yard (West Canal) | 11 s | 11 s |
| To the East spawn doors (through the square) | 12 s | 12 s (around the Lantern's end) |

Path lengths at 6.6 m/s with stairs at 85%. The Tea House's baffle adds about 1.5 s to every route, the price of spawn safety.

---

## 7. Blockout guide

### 7.1 Metrics

Same as TIDEWALL.md §7.1, except that standard doors and corridors are 3 m here: 0.42 m capsule, 1.0 m solid parapets, 1.0–1.2 m low cover, 2.0 m+ full cover, 0.18 / 0.28 m stair risers and treads. Stair check: Tea Steps 3.5 m rise = 5.4 m flight + landing in 7 m; canal stairs 3 m = a 3 m top landing (where the door or opening meets it from the side) + a 4.7 m flight, in 8 m; roof stair 3.5 m = 5.4 m in 5.5 m. `--check` confirms every stair's run and approaches are clear.

**Heights that the 2D check relies on:** sign frames and hoist housings opaque to +9.5 (2.5 m above the roof); out-of-bounds blocks at least 12 m and the Pawnshop at least 9 m, so a roof eye can't see over them; canal props: sampan cabin and mooring post up to street level, the lock wall to +0.5 m; laundry 0.1–2.4 m. Ceilings: halls 4.5 m, the Karaoke House 3.2 m, the Tea House 4 m.

### 7.2 Build order (M2 graybox)

1. **Skeleton:** floors on each level, building shells, the two canals. Walk every route in §6.5 with a stopwatch.
2. **Sight blockers:** baffle, screens, crate stacks, shrine, laundry volumes, gantry housings and sign frames, sampan and lock walls. Check every line in §3 with a debug trace.
3. **Shift actors:** the Lantern and gantry span (one replicated actor, lowered by the hoist), the Karaoke fire doors, the lighting switch and the Blackout replication rule, all driven by the Shift controller used on Tidewall (`ASGShiftDirector`).
4. **Mode data:** FFA spawn points, Duel shutters and the Duel round schedule in data assets (DESIGN.md §3.1).
5. **Navigation:** nav mesh with modifiers for the fire doors and the lowered Lantern; bot awareness of the laundry (sight-only) volumes.
6. **Playtest, then art.** The Great Lantern and the Stormglass tower glow on the skyline are original landmark assets (DESIGN.md §7).

**Level structure:** one persistent level (no World Partition) with One File Per Actor, plus Lit and Blackout lighting-scenario sublevels, as on Tidewall (TIDEWALL.md §7.2). Blackout's dark state is cheap to bake, which is why this map is a good early mobile map.

### 7.3 Readability

- West is dressed in orange-red neon and paper lanterns; East in cyan neon and glass lanterns. Shop signs carry the callout names.
- The Stormglass tower glows on the northern skyline and always marks north, including during the Blackout (it is the thing drawing the power).
- In Blackout, emergency light pools sit at callout points, so they double as landmarks.

---

## 8. Mobile and tvOS notes

Collision, cover, sightlines, laundry volumes, Shift timing and the Blackout replication rule are **identical on every tier** (DESIGN.md §3.4).

| Topic | Mobile (A15+) and TV (Apple TV 4K) |
|---|---|
| **Lighting** | Baked Lit and Blackout scenarios; neon is emissive. Light pools are baked on every tier; Blackout adds at most 6 movable lights (the pools nearest the camera) for dynamic shadows on Epic only. |
| **Darkness** | Fixed exposure per tier, tuned so enemy contrast at the reference spots matches Epic within the parity tolerance. No tier gets a darker or brighter Blackout. |
| **Weapon lights** | A cheap spotlight with no shadows on Mobile and TV; the beam is a depth-tested cone mesh, identical everywhere. |
| **Laundry** | Opaque meshes with vertex sway, no cloth simulation, no shadows. |
| **Rain and steam** | Cosmetic only, never across a sightline. Half counts on Mobile and TV. |
| **Draw calls** | Dense dressing (stalls, signs). Merge stall kits per block; HLODs per block; precomputed visibility. Budget: ≤ 1,000 draw calls in view on A15. |
| **Size** | Small map; Mobile texture set ≤ 300 MB. |
| **Visibility-parity reference spots** | 1. Lantern Lane in Blackout, outside a light pool, at 20 m. 2. A player in a light pool seen from the dark. 3. The square seen from the gantry (Lit). 4. Inside the Karaoke House (Blackout). 5. Canal under the sampan. |
| **Touch** | No required jump or mantle. Weapon-light toggle sits on the HUD in Blackout. Auto-sprint switches off in the Karaoke House (tight turns). |
| **tvOS** | Controller only; no tvOS-specific geometry. |

---

## 9. Telemetry and playtest questions

Collect per state: kills and deaths by area, time spent in light pools, weapon-light use, gantry occupancy (Lit), Karaoke House traffic (Blackout), canal use, and FFA spawn kills.

1. In Lit, does the gantry dominate the square? If so, add a sign panel on the gantry as cover for the floor.
2. Do players use the canals? If not, move the Yard Steps closer to the enemy's gallery stair so the flank lands somewhere useful.
3. Are the Karaoke Houses a death trap in Blackout? If so, add a second interior route (a back room) or a light pool at one door only.
4. Can one defender hold both the Lane and Gate mouths? If so, offset the Gate's arch 2 m south so the two mouths can't be watched from one spot.
5. Is S3 (37 m) too strong for a small map in Lit? If so, add a stall stack at the East Gate mouth (and its twin).
6. Do players turn weapon lights on at all? If never, raise the Blackout darkness one step at the dark reference spots (staying inside the parity tolerance).

---

## 10. Originality

Night markets and power cuts are familiar settings, so Lanternfall's identity rests on what is specific to it: the Great Lantern over the square and its lowering, the point-symmetric layout of two tea houses and two canals, the laundry yards with sight-only cover, and the Karaoke fire doors that open in the dark. The nearest familiar neighbour is the night-market stage of Overwatch's Lijiang Tower; Lanternfall shares the setting, not the layout (no control point, a different plan and different levels). Keep the distinctive elements prominent in art and marketing.

Before public use, run the name check in DESIGN.md §5. Note that "Blackout" is also the name of Call of Duty: Black Ops 4's battle-royale mode; it is used here only as the Shift's in-game name and may need changing.
