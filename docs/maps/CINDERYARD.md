# Cinder Yard: Level Design Document v0.1

> Map 3 of 8 (DESIGN.md §5.3). Modes: **Skirmish, Core Rush, FFA**. Shift: **Core Haul**. Status: **paper design, ready for graybox** (planned for M3, DESIGN.md §6). Every number is a blockout starting value that playtests will change. Where this conflicts with DESIGN.md, DESIGN.md wins. Shared conventions (movement metrics, capsule, stair rules, spawn scoring) follow [TIDEWALL.md](TIDEWALL.md) unless this document says otherwise.

---

## 1. Summary

A medium-large map in a freight switching yard beside a geothermal steam plant. Four parallel sidings of ash-covered boxcars and tank cars run north to south across the yard, with sand towers, signal cabins and crate stacks in the aisles between them. A **roundhouse** closes the yard to the north and a **control tower** stands over the track at the south end. Down the middle runs the **Haul Line**, the track that feeds the plant's core furnace. Two teams start in crew halls on the yard's west and east edges.

| Level | Height | Space | Fight range | Role |
|---|---|---|---|---|
| **Enclosed bridges** | +4 m | The Roundhouse Gallery (north) and the tower bridge (south), both roofed and walled | 5–37 m | Safe but slow crossings over the Haul Line at either end of the map |
| **Yard ground** | 0 m | The yard's aisles and sidings, the crew halls, the roundhouse's two stall halls, the tower's ground floor | 3–48 m | Almost all of the fighting: aisles, car gaps and the Haul Line crossings |
| **Steam Trench** | −2.5 m | A covered steam culvert under the middle of the yard, 4 m wide | 3–40 m | The core's home, and a crossing under the Haul Line that survives the Shift |

The map is **mirrored** across the Haul Line (x = 80). North and south play differently: the north is the roundhouse and its gallery, the open band in front of it, and long car strings; the south is shorter strings, the control tower and the big gap at the bottom of the Haul Line.

**Peek side.** On a mirrored map one team gets right-hand corners where the other gets left-hand ones (TIDEWALL.md §3). The corners that matter most (the car-string gaps, the Coupler Gap's mouths and the trench stair heads) are open on both sides, so each can be taken from either side.

**The Shift, in one line:** Core Haul sends the core-hauler out of the roundhouse onto the Haul Line, where it pushes the three parked cars south into one 54 m train. The train stays there for the rest of the match. Before the Shift the centre has four ground crossings; after it there is one (the open band in front of the roundhouse), plus the trench underneath and the two bridges above. The yard splits into two halves joined at its edges, and the fight moves to the north band and the trench.

---

## 2. Layout

### 2.1 Diagrams

The diagrams are generated from one table of blockout shapes in [`cinderyard/cinderyard.py`](cinderyard/cinderyard.py), using the shared [`maplib.py`](maplib.py). `--check` measures the longest clear line in every zone against the 55 m cap, confirms the spawn and its baffle gap are screened, and checks that every stair has a clear run and clear approaches (§3).

**Parked (before the Shift):**

![Cinder Yard top-down, Parked](cinderyard/cinder-yard-parked.svg)

**Hauled (after the Shift):**

![Cinder Yard top-down, Hauled](cinderyard/cinder-yard-hauled.svg)

**Section along the Haul Line (x = 80), north on the left:**

![Cinder Yard section](cinderyard/cinder-yard-section.svg)

### 2.2 Coordinates and footprint

- Map space is in metres. **x** runs west to east (0–160) and **y** runs north to south (0–110). The origin is the north-west corner at yard-ground height (z = 0). In Unreal, 1 m = 100 uu.
- The yard itself is x 14–146, y 22–94. The roundhouse is north of it (x 46–114, y 0–22), the crew halls are west and east of it (x 0–14 and 146–160, y 45–65), and the control tower is south of it on the centre line (x 72–88, y 94–110). Everything outside those is out of bounds: the geothermal field to the north, the plant to the south.
- The two sets of spawn points are 154 m apart in a straight line; the running route is about 165–173 m from spawn to the enemy hall door, depending on the state and the route.
- **Mirror line:** x = 80, the Haul Line. Each West shape at x has an East twin at 160 − x − width. Shapes on the centre line (the cars, the hauler, the tower's tunnel wall) are listed as their west halves.

### 2.3 Areas and callouts

West names are listed; East twins use "East". The Haul Line, the Coupler Gap, the Steam Trench's centre, the Roundhouse Gallery and the tower bridge are shared.

| Callout | Where (x, y) | Level | What it is |
|---|---|---|---|
| **West Crew Hall** | 0–14, 45–65 | 0 | Spawn: a roofed crew hall, the same pattern as the Glasshouse airlock. Two doors in its east wall (y 46–49 and 61–64), each with a **porch wing wall** on its outer side (x 14.5–20 at y 44.5–45.5 and 64.5–65.5). Inside, a baffle wall (x 9–10) has one gap (y 53.5–56.5) that faces the solid wall between the doors, and a return screen (x 5.5–6.5, y 49–61) hides the spawn points (x 0.5–5, y 51–59). |
| **West aisle** | 14–26, 22–94 | 0 | The strip between the hall and the first siding. Five aisle blocks alternate sides (crate stacks, an ash bin, and **the Screen**, a block at y 53–57 opposite the hall's middle). The West **core socket** (23, 81) is at its south end. |
| **Sidings W1, W2, W3** | tracks at x 27.6, 45.6, 63.6 | 0 | Strings of boxcars and tank cars, 3.2 m wide and 4 m tall with hooded roofs (not walkable). The gaps between cars are the only ways across a siding: **W1** at y 22–24, 44–52, 70–78 and 92–94; **W2** at y 36–42, 58–64 and 84–94; **W3** at y 30–36, 50–56 and 76–82. Gaps in neighbouring sidings don't line up, except along the yard's south edge (y 92–94), where S2 runs. |
| **Aisles A, B, C** | x 29–44, 47–62, 65–78 | 0 | The aisles between the sidings. Each has five blocks (sand towers and switch huts in A, signal cabins and ash hoppers in B, pump houses and coal tenders in C), alternating between the aisle's west and east sides so each aisle snakes, plus 3 × 3 m crate stacks and relay boxes that break the long diagonals. Low cover (sleeper stacks, drums) sits in the open patches. |
| **Haul Line** | x 78.4–81.6 (the track at 79.5–80.5) | 0 | The centre track. **Parked:** three cars stand on it, a coupled pair (y 26–46.5) and two singles (52–62 and 68–79). The hauler waits in its shed. |
| **Coupler Gap** | 78.4–81.6, 46.5–52 | 0 | The 5.5 m gap between the coupled pair and the middle car: the most direct crossing of the centre in Parked. A **buffer stop** (73–76, 50–53, and twin) stands at each mouth, so the gap is entered at an angle. |
| **Haul Line crossings (Parked)** | y 22–26, 46.5–52, 62–68, 79–94 | 0 | The four ground crossings of the centre: the **north band** in front of the roundhouse, the Coupler Gap, the **mid gap** and the wide **south gap** in front of the tower. |
| **West Stall Hall** | 46–71.5, 0–22 | 0 | The roundhouse's west half: three engine stalls (dividers at x 50, 58 and 66), two parked locomotives, a sand hopper column. Two doors (x 52–58 and 62–68) open south onto the north band. The **gallery stair** (47–50, 8.5–16) climbs south from the west stall to the gallery; it is reached round the end of the short first divider (x 50, y 0–6). |
| **Hauler shed** | 71.5–88.5, 0–21 | — | The middle of the roundhouse, out of bounds, walled off from both stall halls (shed walls at x 70.5–71.5 and twin). The hauler waits here. Its **track door** (78.4–81.6, y 21–22) opens only while the hauler leaves. |
| **Roundhouse Gallery** | 47–113, 16–21 | +4 | An enclosed walkway (solid walls, roof) along the roundhouse's south wall, over the shed and the track door, joining the two stall halls. A **chicane** of two pipe housings over the shed (73.5–75 at y 16–18.5, and the centre block 78.5–81.5 at y 18.5–21) leaves a 2.5 m pass and breaks the gallery's end-to-end line. |
| **Steam Trench** | 53–107, 56–60 | −2.5 | A covered steam culvert (deck at 0 m, 2.5 m headroom) running under Aisle B, siding W3, Aisle C and the Haul Line. The deck is part of the yard floor; the culvert is only reached by its two stairs. The **trench stair** (49–53, 56–60) drops east from Aisle B through a railed stairwell. **Valve housings** (64–66, 56–58.4 and twin; 78.5–81.5, 58.4–60 at the centre) make a chicane. The **core** spawns at (80, 57.2), right under the Haul Line. |
| **Control Tower** | 72–78.4, 94–110 (with East twin) | 0 / +4 | A two-part tower straddling the Haul Line, which runs through a walled tunnel under it (x 78.4–81.6). Each half has a door in its north wall (x 73–76), a stair (73.5–76.5, 98–105.5) climbing south to +4, and the **tower bridge** (72–88, 105.5–109.5), an enclosed bridge over the tunnel to the other half. The control room above is out of bounds. |

**Wall and object heights.** Boxcars and tank cars are 4 m tall with hooded, sloped roofs: not walkable, not mantleable. Aisle blocks are 4–6 m; crate stacks and relay boxes are 3 m (not mantleable: mantle tops out at 1.6 m). Low cover is 1.0–1.2 m. The crew hall is roofed at +4; the gallery and the tower bridge (floors at +4) are roofed at +7. Porch wing walls are 4 m. The roundhouse and the tower are full height.

### 2.4 How the levels connect

| From → To | Own-side link | Shared link |
|---|---|---|
| Crew hall ↔ yard | Two hall doors | — |
| Yard ↔ Steam Trench | The trench stair in Aisle B | — (each team's stair is on its own side) |
| Yard ↔ roundhouse | Two stall hall doors | — |
| Stall hall ↔ gallery (+4) | Gallery stair | — |
| Yard ↔ tower bridge (+4) | Tower door and stair | — |
| West ↔ East at 0 | — | Parked: the north band, Coupler Gap, mid gap and south gap. Hauled: the north band only. |
| West ↔ East at −2.5 | — | The Steam Trench, under the Haul Line (both states) |
| West ↔ East at +4 | — | The Roundhouse Gallery (north) and the tower bridge (south), both states |

Every route is a doorway, a gap or a stair. Stairs are 3–4 m wide: the gallery stair (4 m rise, 7.5 m run), the tower stairs (4 m rise, 7.5 m run, with a 1 m landing onto the bridge) and the trench stair (2.5 m drop, 4 m run). Narrowest required points are 2.4–2.5 m: the trench's centre pass beside the core (2.4 m) and the gallery chicane (2.5 m). The stair check (§3.1) confirms every stair's run and approaches are clear of solids.

---

## 3. Sightlines

### 3.1 Check results

`cinderyard.py --check` (0.5 m grid, 720 rays per point, 0.42 m capsule inset; a result within 1 m of the cap fails).

| Zone | Parked | Hauled | Longest line |
|---|---|---|---|
| Yard ground (0), with the halls, stall halls and tower floor | 48.4 m | 48.4 m | From Aisle B's south-east block (59.9, 64.4) back to the West porch (15.0, 46.3), through W2's and W1's gaps |
| Steam Trench (−2.5) | 39.9 m | 39.9 m | Along the trench past the valve chicane (S3) |
| Enclosed bridges (+4) | 36.9 m | 36.9 m | Along the Roundhouse Gallery, past the chicane |
| Spawn screening | none | none | No clear line from outside a crew hall's damage zone to its spawn points **or to its baffle gap** |
| Stairs | clear | clear | Every stair's run and approaches are free of solids |

Also checked by hand: no standable point inside the crew hall has a clear line to the team's own socket (the south porch wing wall stops it). The trench deck is solid, so there are no lines between the yard and the trench; the bridges are walled, so there are no lines between the bridges and the yard.

### 3.2 Key sightlines

| # | Sightline | Length | State | Notes and counters |
|---|---|---|---|---|
| S1 | South-west to north-east across Aisles A and B, through W2's south gap and W3's middle gap | up to 48 m | Both | The longest line in play. It crosses two aisles at an angle, so a player is in it for less than a second while walking an aisle. |
| S2 | Along the south edge of the West Yard, from the west aisle to W3 | up to 47 m | Both | The southern rail of the yard. W2's south gap (y 84–94) is the hole it runs through; the low cover at (40, 90) breaks it for a crouched player. |
| S3 | Along the Steam Trench, end to end past the valve chicane | up to 40 m | Both | Long for a tunnel, but the chicane means a player is in it only near the culvert's ends. |
| S4 | Along the Haul Line's east side, from the mid gap to Aisle C's north end | up to 45 m | Both | Runs beside the train, not across it. The aisle blocks touching the Haul Line at y 40–44 and 74–78 cut it into pieces for anyone not right against the cars. |
| S5 | Through the Coupler Gap, siding W3 to the East's W3 | 28 m | Parked | The only line that crosses the centre at ground level in Parked. It dies when the train closes the gap. |

The check is 2D. There are no cross-level lines: the trench is covered, and the bridges are walled.

---

## 4. Spawns

### 4.1 Skirmish and Core Rush (respawn)

- **Home spawn:** 12 points in the crew hall, behind the baffle and return screen. Always valid.
- **Damage zone:** the hall and a 3 m strip outside its doors (x 14–17, y 44–66), porches included. Enemies inside get a 3 s warning, then rising damage.
- **Forward clusters** (scored as on Tidewall, TIDEWALL.md §4.1): **North aisle** (4 points at 15–19, 31–36) and **South aisle** (4 points at 15–19, 79–84). Never in the enemy half.
- **Core Rush:** forward clusters switch off while an enemy carrier is within 25 m of your socket. The South aisle cluster sits beside your own socket, so this matters.
- **Spawn protection:** 1.5 s, as on Tidewall.

### 4.2 FFA (8–10 players)

- About 24 spawn points spread over the whole map: the crew halls, the stall halls, the tower floors, and the aisles away from the Haul Line.
- Scoring as on Lanternfall (LANTERNFALL.md §4.2): discard points with an enemy within 12 m or in line of sight, then pick the point farthest from its nearest enemy. The damage zones are off in FFA.
- The Shift runs in FFA too; it divides the map for everyone.

---

## 5. Objectives by mode

### 5.1 Skirmish (6v6, first to 75)

No objectives. In Parked the fights gather at the four Haul Line crossings, most of all the Coupler Gap, and in the trench. In Hauled they gather in the north band and the trench, the only ground-level ways round the train, and on the two bridges.

**Shift trigger:** the 20 s warning starts when either team reaches 38 kills or half the time limit passes, whichever comes first. In FFA it starts at 15 kills by any player or half time.

### 5.2 Core Rush (6v6)

- **Core:** spawns on the trench floor at (80, 57.2), under the Haul Line. Both teams reach it in about 14 s, each down its own trench stair. A teammate's core marker is always visible; the carrier is marked to everyone.
- **Sockets:** each team's socket is in its own west or east aisle, at (23, 81) and (137, 81). A team scores by carrying the core into the **enemy** socket. The socket is 16 m south of the hall's south door and out of line with both doors, behind the porch wing wall.
- **Carry:** the carrier moves at 90% speed and can't mantle. The shortest carry is out of the enemy's trench stair and across their aisles: about 67 m of path, about 11 s. In Parked the carrier can instead surface on their own side and cross at a ground gap, which is longer but avoids the enemy stair head.
- **Shift trigger:** 20 s warning when either team reaches half the score limit or half the time passes. After the Shift the trench is still open but the centre is closed above it, so every carry runs through the trench or round the north band, and the stair heads become the fight.
- **Reset:** a dropped core returns to its spawn after 15 s untouched. A core dropped on the Haul Line in the path of the moving train is moved to the nearest free spot beside the track.

---

## 6. Core Haul

### 6.1 Sequence (respawn modes)

| Time | Event | Players see and hear |
|---|---|---|
| T−20 s | Warning | The plant's furnace stack flares to the south and its whistle sounds. HUD banner "CORE HAUL IN 20". Amber beacons light along the Haul Line. |
| T−10 s | Track door unlocks | The roundhouse's track door shows a countdown; the hauler's engine starts in the shed. Warning bells at every Haul Line crossing. |
| T 0 | Haul starts | The track door rises and the hauler rolls out south at 2 m/s. It closes on the coupled pair, then pushes them into the middle car and then the south car. |
| T+5.5 s | First coupling | The hauler meets the coupled pair (y 26). The north band crossing is briefly narrowed while the hauler passes. |
| T+8 s | Coupler Gap closes | The pair meets the middle car. |
| T+11 s | Mid gap closes | The train meets the south car. |
| T+18.5 s | Train in place | The train stops at the furnace gate under the tower: the hauler at y 40–52, the cars nose to tail at y 52.5–94. The track door closes behind it. The north band (y 22–40) is now the only ground crossing. |

The haul happens once per match and doesn't reverse.

### 6.2 The moving train (rules)

- **It can't be ridden.** Car roofs are hooded and sloped, and the hauler has no standable surface, so no one stands on it. This is DESIGN.md §5.3's fallback, and it means the Shift doesn't depend on the M0 moving-platform spike. If that spike succeeds, a later version could add a riding platform on the hauler.
- **It pushes; it never crushes.** The noses of the hauler and of each car carry a **plough** that pushes a player sideways off the track, not forward along it. A player who can't be pushed sideways (pinned against an aisle block) is moved to the nearest free spot beside the track. Nobody takes damage from the train.
- **It is cover while moving.** The train blocks bullets at all times. Lag compensation rewinds the train with everything else (DESIGN.md §4.2), so a shot that hit a player before the car moved in front of them still lands.
- **It is server-driven.** The train is one replicated mover whose position is a function of time since T 0, so every client places it identically. Clients interpolate it; collision is the same on every tier.
- **Players in the trench** are under the deck and are not affected.

### 6.3 How routes change

| Route | Parked | Hauled | Net effect |
|---|---|---|---|
| Coupler Gap, mid gap, south gap | Ground crossings of the centre | Closed by the train | The middle of the map stops being a crossing. |
| North band (y 22–40) | Narrow crossing (y 22–26) beside the coupled pair | Wide open crossing (18 m) between the train's head and the roundhouse | The one ground route between halves, in front of both stall halls. |
| Steam Trench | A crossing and the core room | The only crossing in the middle | Busier; the stair heads become chokepoints. |
| Gallery and tower bridge | Long, safe flanks | The same, but more used | The bridges reach the far half without passing the north band. |
| S5 (Coupler Gap line) | Open | Gone | The only ground line across the centre disappears. |

### 6.4 Movement notes

Movement metrics are Tidewall's (TIDEWALL.md §6.3). Cinder Yard adds:

| Item | Value |
|---|---|
| Boxcars and tank cars | 4 m with hooded roofs: can't be climbed or stood on. |
| Trench stairwell | Railed on its north and south sides; entered only from its west (yard) end. No drop into the trench from the deck. |
| Haul Line plough | Sideways push at the train's speed (2 m/s); no damage. |
| Gallery | Enclosed; 5 m wide, with a 2.5 m pass at the chicane. |

### 6.5 Timings from spawn (sprint, ideal path)

| Route (West spawn) | Time |
|---|---|
| Out of the crew hall (spawn point → door) | about 4 s |
| To your own socket (Core Rush) | 7.5 s |
| To your forward clusters | 7–8 s |
| To the trench stair head | 9 s |
| To the core (trench floor) | 14 s |
| To the Coupler Gap or the north band crossing | 14–14.5 s |
| To the gallery (top of the stair) | 16 s |
| To the tower bridge | 17.5 s |
| Carrying the core from its spawn to the enemy socket | about 11 s |

Path lengths measured on a 0.25 m grid round every solid, at 6.6 m/s with stairs at 85%. The hall's baffle and screen add about 2 s to every route.

---

## 7. Blockout guide

### 7.1 Metrics

Same as TIDEWALL.md §7.1. Map-specific: sidings 3.2 m wide (cars), aisles 12–15 m wide, cars 4 m tall; the trench is 4 m wide with 2.5 m headroom; the gallery is 5 m wide; stairs as in §2.4.

### 7.2 Build order (M3 graybox)

1. **Skeleton:** the yard floor, the trench, the roundhouse and the tower. Walk every route in §6.5.
2. **Sight blockers:** car strings, aisle blocks, crate stacks, the gallery chicane and the valve housings. Check every line in §3 with a debug trace.
3. **Shift actors:** the hauler and the three Haul Line cars as one server-driven mover (§6.2), the track door, the ploughs, driven by the Shift controller (`ASGShiftDirector`).
4. **Mode data:** core and sockets, forward clusters, FFA points in data assets.
5. **Navigation:** nav mesh with a dynamic obstacle for the train, so bots stop pathing through closed gaps.
6. **Playtest, then art.** The hauler, the roundhouse and the control tower are original landmark assets (DESIGN.md §7).

**Level structure:** one persistent level with One File Per Actor, plus Parked and Hauled lighting scenarios (the Haul Line's beacons stay lit in Hauled).

### 7.3 Readability

- The West yard is rust-red stock and amber signal lamps; the East yard is grey-green stock and blue lamps. The crew halls take their team's colour.
- The north (roundhouse, gallery) is brick and soot; the south (tower, plant) is steel and steam.
- Sidings are numbered on the car ends ("W1", "W2", "W3", "E1" and so on), and each gap has a painted crossing stripe, so "W2 south gap" is a callout everyone can read.
- The plant's furnace stack is visible from everywhere to the south, and the geothermal steam to the north; the control tower marks the south end of the Haul Line.
- Steam vents (cosmetic) never cross a sightline: they are low, thin, and drawn in the open patches.

---

## 8. Mobile and tvOS notes

Collision, cover, sightlines and Shift timing are **identical on every tier** (DESIGN.md §3.4).

| Topic | Mobile (A15+) and TV (Apple TV 4K) |
|---|---|
| **Rolling stock** | About 80 cars share a few meshes: instanced static meshes with per-instance colour, so they are cheap. |
| **The train** | One mover, four meshes; driven by time since T 0, so it is smooth even at low frame rates. |
| **Steam** | Cosmetic only, a few sprite cards per vent on Mobile; no steam ever hides a player. |
| **Lighting** | Baked Parked and Hauled scenarios; signal lamps are emissive. |
| **Draw calls** | The yard is open, so the car strings are the main occluders. HLOD per siding; the trench and the bridges are separate cells. Budget ≤ 1,200 draw calls in view on A15, measured in M3. |
| **Visibility-parity reference spots** | 1. A player in a car gap against the rust-red stock. 2. A player at the far end of S1 (48 m) against the roundhouse. 3. The trench under its deck (darkest spot). 4. A player in the north band against the steam field. |
| **Touch** | Interaction areas for the core and sockets are 1.5 m wider for touch. |
| **tvOS** | Controller only; no tvOS-specific geometry. |

---

## 9. Telemetry and playtest questions

Collect per state: kills and deaths by area (aisle, gap, trench, bridges, north band), crossings of the centre by route, core carry routes and times, and how often a player is pushed by the train.

1. Is the Coupler Gap a meat grinder in Parked? If more than 30% of Parked deaths are within 10 m of it, widen it to 7 m by shortening the coupled pair.
2. After the Shift, does the north band get held by one team? If one team holds it for most of Hauled, add a second crossing: a short footbridge over the train at the mid gap (y 62–68).
3. Is the trench's centre pass (2.4 m beside the core) a choke one player can hold? If so, shrink the centre valve housing.
4. Are the bridges used? If the gallery and tower bridge carry under 10% of crossings, add a forward spawn cluster near each stair foot.
5. Is S1 (48 m) too strong for the aisles? If kills along it dominate, add a crate stack in W2's south gap's mouth.
6. Do carries end too fast after the Shift? If most Core Rush scores in Hauled take under 12 s from pickup, slow the carrier on stairs to 75%.

---

## 10. Originality

Train yards are a common shooter setting, and the nearest well-known map is Counter-Strike's *Train*, which is also a yard of parked cars between two team areas. Cinder Yard differs in what decides play: a mirrored team map with crew-hall spawns rather than a bomb-site layout; a covered steam culvert holding the core; and a Shift that physically moves the centre's cover, pushing three cars into one train that splits the yard for the rest of the match. Its landmarks (the hauler, the roundhouse and its gallery, the control tower over the Haul Line) are original. Keep the moving haul and the mirrored crew halls prominent in art and marketing. Before public use, run the name check in DESIGN.md §5.
