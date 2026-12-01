# Undertow: Level Design Document v0.2

> Map 7 of 8 (DESIGN.md §5.7). Modes: **Groundstrike, Skirmish**. Shift: **Hull Breach**. Status: **paper design, ready for graybox** (planned for M3, DESIGN.md §6). Every number is a blockout starting value that playtests will change. Where this conflicts with DESIGN.md, DESIGN.md wins. Shared conventions (movement metrics, capsule, spawn scoring, spawn protection) follow [TIDEWALL.md](TIDEWALL.md) unless this document says otherwise.

---

## 1. Summary

A small-medium map inside a research habitat on the seabed, 40 m down. Ten modules sit in a ring round a central **Reactor Hub**. Each team spawns in a **lock** on its side and fights out through its **Commons**, with **Hydroponics** to the north and **Labs** to the south. The ring closes through two shared modules on the habitat's spine: the **Moon Pool** in the north and the **Sub Dock** in the south. Glass corridors join the modules, and two **service hatches** per side run from Hydroponics and Labs straight to the hub. Bulkhead shutters at both ends of every corridor that touches a spine module or the hub can seal it.

| Space | Where | Fight range | Role |
|---|---|---|---|
| **Home modules** | Commons, Hydroponics, Labs (x 14–38 and twins) | 3–25 m, lines to 47 m | Each team's side: three rooms joined by short glass corridors. |
| **Spine modules** | Moon Pool (y 2–23), Sub Dock (y 69–90), x 44–66 | 5–25 m, lines to 46 m across the pool | The outer crossings. Each has open water in the middle (the pool, the basin), so the fight runs round its edges. |
| **Reactor Hub** | 42–68, 34–58 | 5–20 m, lines to 43 m | The short crossing between the two Commons, round the reactor, with four doors on each side: the spoke from the Commons, the two hatches, and the spine spokes. |

The map is **mirrored** across the habitat's spine (x = 55). West and East are equal in Skirmish. Groundstrike uses the same geometry with defenders in the East.

Everything is one level (deck 0). Ceilings are 4.5 m in the modules, 3 m in the corridors and 8 m under the hub's dome. Nothing can be climbed.

**The Shift, in one line:** in a Hull Breach, one of the three crossing modules (Moon Pool, Sub Dock or Reactor Hub) cracks and floods. Its shutters close, and the map loses that crossing. Which module breaches follows a fixed, published rotation (Moon Pool, then Sub Dock, then Reactor Hub), never a random pick. No module is ever left with a single door.

**Peek side.** On a mirrored map one team gets right-hand corners where the other gets left-hand ones (TIDEWALL.md §3). The corridors are straight and 4 m wide, but most meet their module off centre: the Commons corridors sit at x 30–34 (the module's centre is 26), and the spine modules' side doors are 2–4 m off centre. So each mouth has a long side and a short side, and the two teams meet the short side on opposite hands. The hub spoke is centred, and the hatches turn a corner inside the tube. §9 asks whether either side wins more fights at the hub's doors.

**What changed in v0.2.** Fable's review of v0.1 found that a Moon Pool or Sub Dock breach left one Groundstrike site with a single door and turned both Hydroponics or both Labs into dead ends; that several timed routes ran through gaps under 2.4 m; and that the longest line (53.8 m) had 0.2 m of headroom and threaded two corners. v0.2 adds the service hatches, widens every required gap to 2.4 m or more, adds serving counters in the Commons in front of the side corridors (which cuts the long corridor lines to 47 m or less), moves the Lab site's pad, adds the pads' cover to the blockout, drops the forward spawn clusters, and rewrites the breach's push-out rule. A second check then filled the two Commons corners beside the porch with storage lockers, widened the lock's inner channel to 3 m, and lengthened the Labs-side counter to close a 48 m hairline.

---

## 2. Layout

### 2.1 Diagrams

The diagrams are generated from one table of blockout shapes in [`undertow/undertow.py`](undertow/undertow.py), using the shared [`maplib.py`](maplib.py). `--check` measures the longest clear line in every state against the 55 m cap and confirms the spawns are screened (§3). Flooded modules are drawn hatched with water, and closed shutters are drawn as red crosses.

**Intact (before the Shift):**

![Undertow top-down, intact](undertow/undertow-intact.svg)

**Hull Breach: Moon Pool (rotation 1):**

![Undertow top-down, Moon Pool breached](undertow/undertow-breach-n.svg)

**Hull Breach: Sub Dock (rotation 2):**

![Undertow top-down, Sub Dock breached](undertow/undertow-breach-s.svg)

**Hull Breach: Reactor Hub (rotation 3):**

![Undertow top-down, Reactor Hub breached](undertow/undertow-breach-hub.svg)

**Section west to east through the locks, the Commons and the hub (y = 46):**

![Undertow section](undertow/undertow-section.svg)

### 2.2 Coordinates and footprint

- Map space is in metres. **x** runs west to east (0–110) and **y** runs north to south (0–92). The origin is the north-west corner at deck height (z = 0). In Unreal, 1 m = 100 uu.
- The playable area is the inside of the hull: the modules and corridors listed in §2.3. Between the modules is the seabed outside the hull, seen through the glass but out of bounds.
- The two sets of spawn points are 104.5 m apart in a straight line. The running route from spawn to the enemy lock's door is about 110 m (16.7 s) through the hub, and about 134 m (20.2 s) when the hub is breached.
- **Mirror line:** x = 55. Each West shape at x has an East twin at 110 − x − width. Spine shapes (the dive bell, the reactor) are listed once.

### 2.3 Areas and callouts

West names are listed; East twins use "East". The Moon Pool, the Sub Dock and the Reactor Hub are shared.

| Callout | Where (x, y) | What it is |
|---|---|---|
| **West Lock** | 0–14, 34–58 | Spawn: the habitat's west airlock, the same pattern as the Saltreach depot and the Hollow Peak hall. Two doors in its east wall (y 39–42 and 50–53) open into a **porch pocket** (x 14.5–19) closed by wing walls and two **porch returns** (x 19–20). The pocket has one 6 m **mouth** (y 43–49). Inside, a baffle (x 9–10, gap y 44.5–47.5) and a return screen (x 5–6, y 40–52) hide the spawn points (x 0.5–5, y 42–50). |
| **Commons** | 14–38, 34–58 | The crew's mess, in front of the lock. A **locker bank** (28–34, 42–50) stands in the middle, full cover. Two **serving counters** (29–35, 37–38.5 and 28.5–35, 53.5–55, full height) stand 3 m in front of the corridors to Hydroponics and Labs, so you turn left or right out of each corridor. Two **mess tables** (20–25, 36.5–38.5 and 53.5–55.5, against the porch's wing walls) are low cover. **Storage lockers** fill the corners beside the wing walls (14.5–20, 34–37.5 and 54.5–58). Four exits: north to Hydroponics, south to Labs, east down the **hub spoke**, and the lock's mouth. |
| **Hydroponics** | 14–38, 4–28 | Grow racks in rows (18–20, 8–18; 23–25, 14–24; 30–32, 8–19; and the rack end 35–38, 18–20). Three doors: south to the Commons (x 30–34), east to the Moon Pool (y 12–16), and the **north service hatch** in the east wall (y 24–28). The East one is the **Greenhouse** site in Groundstrike. |
| **Labs** | 14–38, 64–88 | A glass **clean room** (20–29, 70–77, full cover), a row of **sample freezers** (31–33, 80–85, open at both ends) and two benches (low cover: 18–26, 82–83.5; 32–33.5, 68–74). Three doors: north to the Commons (x 30–34), east to the Sub Dock (y 72–76), and the **south service hatch** in the east wall (y 64–68). The East one is the **Lab** site. |
| **Moon Pool** | 44–66, 2–23 | A square of open water (50–60, 8–16) with a 1.1 m rail round it. The **dive bell** (radius 3 m at (55, 12)) hangs in the middle of the pool and blocks sight. **Dive racks** (44–48, 20–23 and twin) stand against the south wall. Doors west and east to each team's Hydroponics and south down the **north spine spoke** to the hub. |
| **Sub Dock** | 44–66, 69–90 | A deck (y 69–80) above the **basin** (48–62, 80–90), where a **submarine** (51–59, 81–90) lies moored, and two quays (44–48 and 62–66, y 80–90) beside it. **Cargo stacks** (47–50, 72–77 and twin) stand 3 m inside each west and east door, with 3 m passes north and south of them. Doors to each team's Labs and north up the **south spine spoke** to the hub. |
| **Reactor Hub** | 42–68, 34–58 | The domed centre. The **reactor** (radius 4 m at (55, 46)) splits it. Four **coolant pumps** (radius 2 m at (46.5, 40.5), (46.5, 51.5) and twins) and four **valve columns** (radius 1.2 m at (52, 37), (52, 55) and twins, each with a housing back to the hub wall, beside each spine spoke's mouth, leaving it 3.6 m clear). Doors west and east to each Commons, north and south to the spine modules, and the four hatch mouths at its corners (x 42–46 and 64–68). |
| **Corridors** | Commons–Hydroponics 30–34, 28–34; Commons–Labs 30–34, 58–64; Hydroponics–Moon Pool 38–44, 12–16; Labs–Sub Dock 38–44, 72–76; hub spoke 38–42, 44–48; north spine spoke 53–57, 23–34; south spine spoke 53–57, 58–69 | Glass tubes, 4 m wide and 3 m tall, with the sea outside. The corridors that touch a spine module or the hub have a **bulkhead shutter** at each end (0.8 m thick, closed only in a breach). |
| **Service hatches** | North: 38–46, 24–28 then 42–46, 28–34. South: 42–46, 58–64 then 38–46, 64–68 | L-shaped 4 m tubes from Hydroponics and Labs to the hub's corners, passing 1 m from the Moon Pool and Sub Dock decks without opening into them. Shutters at both ends close only in a Reactor Hub breach. |

**Heights.** Module ceilings are 4.5 m, the hub's dome 8 m, corridors 3 m. The locker bank, racks, counters, clean room and freezers are 2.6–3 m, the reactor 7 m, the pumps and columns full height. None of it can be mantled (mantle tops out at 1.6 m). Low cover is 1.0–1.2 m.

### 2.4 How the map connects

| From → To | Route |
|---|---|
| Lock ↔ Commons | Two doors into the porch pocket, then the one 6 m mouth |
| Commons ↔ Hydroponics, Labs | One corridor each (6 m long), round a serving counter |
| Hydroponics ↔ Moon Pool; Labs ↔ Sub Dock | One corridor each (6 m long), shutters at both ends |
| Hydroponics, Labs ↔ Reactor Hub | The service hatches (14 m along the tube), shutters at both ends |
| Commons ↔ Reactor Hub | The hub spoke (4 m long), shutters at both ends |
| Moon Pool ↔ Hub ↔ Sub Dock | The spine spokes (11 m long), shutters at both ends |
| West ↔ East | Three crossings: the Moon Pool (north), the Reactor Hub (centre), the Sub Dock (south). A breach closes one. |

**Doors per module in each state:**

| Module | Intact | Moon Pool breached | Sub Dock breached | Hub breached |
|---|---|---|---|---|
| Hydroponics | 3 | 2 (Commons, hatch) | 3 | 2 (Commons, Moon Pool) |
| Labs | 3 | 3 | 2 (Commons, hatch) | 2 (Commons, Sub Dock) |
| Commons | 4 | 4 | 4 | 3 (lock, Hydroponics, Labs) |

Narrowest required points are 3.6 m (the spine spoke mouths between the valve columns) and 4 m (the corridors and hatches). The baffle gap in the lock is 3 m, and so is the channel between the baffle and the return screen. Every route in §5 and §6.3 was also timed for a body 2.4 m wide (a 1.2 m radius instead of the capsule's 0.42 m): each keeps its shape and grows by 1.1–2.3 s from the spawn points (about 11–20%), because the wider body takes wider turns, about 0.5 s of it rounding the return screen and baffle inside the lock (measured with the walls inset as well as the solids inflated), so no route depends on a gap under 2.4 m.

There are no stairs.

---

## 3. Sightlines

### 3.1 Check results

`undertow.py --check` (0.5 m grid, 720 rays per point, 0.42 m capsule inset; a result within 1 m of the cap fails). The zone includes the open water of the pool and the basin, so lines across them are tested. A flooded module and its corridors leave the zone in their breach state, and closed shutters block sight.

| State | Longest line | Openness |
|---|---|---|
| Intact | 46.9 m | 0.3% |
| Moon Pool breached | 46.4 m | 0.3% |
| Sub Dock breached | 46.9 m | 0.3% |
| Reactor Hub breached | 46.9 m | 0.2% |
| Spawn screening | No clear line from outside the lock's damage zone to its spawn points **or to its baffle gap**, in every state | |

Openness is the share of sight rays, from every standable point, that run 30 m or more. Undertow is the closest-range map so far (0.2–0.3%, against Cinder Yard's 0.4% and Hollow Peak's plateau at 0.8%). Its longest lines run from Hydroponics out across the Moon Pool (S1 and its twin) and from Hydroponics down into the Commons, and none passes 47 m, so the map has 7 m of headroom under the cap. A hairline of 48.1 m from East Labs up the Commons corridor past the serving counter's corner was closed in v0.2 by lengthening the Labs-side counter by 0.5 m.

**Also checked (scratch tools, not part of `--check`):**
- **Spawn doors.** The north door's centre is seen from at most 28.5 m, the south door's from at most 28.7 m (30.0 m and 29.8 m at the door edges), and the porch mouth's centre from at most 21.0 m. Lines into the lock's antechamber (between the doors and the baffle) reach about 34 m at steep angles through a door; none reaches the baffle gap.
- **Connectivity.** All walkable ground is one piece in every state. With a 1.2 m radius it is still one piece outside the locks, and every module reaches every other (§2.4).
- **Graybox margin.** Every key line runs close past a corner (S2 passes the serving counter's east end by about 0.4 m), so treat their lengths as ±1 m in engine. The map's 7 m of headroom under the cap covers that.

### 3.2 Key sightlines

| # | Sightline | Length | State | Notes and counters |
|---|---|---|---|---|
| S1 | From the south-west corner of Hydroponics, through the Moon Pool corridor, onto the Moon Pool's north deck | 46 m | Not in Moon Pool breach | The longest line, and a thin one: a 0.1 m step sideways at either end closes it, so treat 46 m as the cap figure and expect the lines players actually use here to be a metre or two shorter. It watches the Moon Pool's west door from deep in Hydroponics; the racks break it a step either side. |
| S2 | From the north wall of Hydroponics, down the Commons corridor, past the serving counter's east end to the hub spoke | 45 m | Not in Hub breach | Watches the Commons' east side from Hydroponics. The counter cuts every line that runs straight down the corridor. |
| S3 | From Hydroponics, through both Moon Pool doors, across the pool south of the dive bell, into East Hydroponics | 45 m | Not in Moon Pool breach | The one line that crosses the habitat. It runs across open water past the bell, so the bell and the dive racks are the counters. |
| S4 | From the north hatch's mouth, along the hub's west wall, into the south hatch | 43 m | Not in Hub breach | Ties the two hatch mouths together. The pumps stand off the wall by 2.5 m, so a player running between the hatches is in this line. |
| S5 | From the East Labs–Sub Dock corridor, across East Labs and up the corridor into the East Commons | 42 m | Not in Sub Dock breach | A thin line, like S1: a 0.1 m step sideways closes it, so the usable bundle from the Sub Dock door into the Commons is about 0.2 m wide. Watches the Commons' south corridor from the Sub Dock's door. |
| S6 | From the foot of the south spine spoke, across the Sub Dock deck and through the East Labs door, to the Labs' south-east corner (5.4 m south of the Lab pad) | 45 m | Intact, Moon Pool breach | The line onto the Lab's open door; its twin runs into West Labs. |

### 3.3 Glass

The corridors are glass tubes and the modules have portholes onto the sea, but the habitat's walls never show the inside of another module: the sea is dark beyond 15 m, and the modules are set apart so that no porthole looks into another. Glass never makes a sightline in the check. The clean room's walls are frosted glass and count as full cover.

---

## 4. Spawns

### 4.1 Skirmish (respawn, 6v6)

- **Home spawn:** 12 points in the lock, behind the baffle and return screen. Always valid.
- **Damage zone:** the lock (x 0–14, y 34–58) and its porch pocket (x 14–20, y 37–55). Storage lockers fill the Commons corners either side of the pocket (x 14.5–20, y 34–37.5 and 54.5–58), so there is no corner outside the zone to hide in beside it. Enemies inside get a 3 s warning, then rising damage.
- **No forward clusters.** The map is small: the Commons is 5.4 s from spawn and the enemy lock's door 16.7 s. v0.1's clusters in Hydroponics and Labs were seen from the hatches and the Sub Dock at up to 43 m, so v0.2 drops them.
- **Spawn protection:** 1.5 s, as on Tidewall.

### 4.2 Groundstrike

- **Attackers:** West lock. One attacker spawns holding the storm core. **Defenders:** East lock.
- **Pre-round barrier:** 10 s, dropping for both teams at once. The spawn damage zones are off in Groundstrike (one life; the barrier does their job).

---

## 5. Objectives by mode

### 5.1 Skirmish (6v6, first to 75)

No objectives. In the intact habitat the fights gather at the hub's doors and in the two spine modules. Each breach takes one of the three crossings away and pushes the fight into the other two (§6.2).

### 5.2 Groundstrike (5v5 ranked, one life, first to 7; defenders East)

| Site | Where | Doors | Attacker arrival (Intact / Moon Pool / Sub Dock / Hub breached) | Defender arrival |
|---|---|---|---|---|
| **Greenhouse** | East Hydroponics, between the racks (81–85, 5–11) | South from the East Commons; west from the Moon Pool; the north hatch from the hub | 17.1 / 17.4 / 17.1 / 17.1 s | 11.5 s |
| **Lab** | East Labs, east of the clean room (91–95, 77–81) | North from the East Commons; west from the Sub Dock; the south hatch from the hub | 17.6 / 17.6 / 17.6 / 17.6 s | 10.8 s |

- **Every site keeps at least two doors in every state** (§2.4), and at least two of them can be reached by the attackers without passing through the East Commons.
- **Sight on the sites.** The Greenhouse pad is seen from its south door and the corridor to the East Commons (at up to 40 m), but hardly at all from the Moon Pool (2 of 96 points). The Lab pad is the other way round: it is seen through its west door from the Sub Dock (at up to 43 m, from the foot of the south spine spoke), and not at all from the East Commons. Neither is seen from its hatch. So each site has one door with a long look onto the pad and one blind door.
- **Grounding zone:** a pad at each site with one full and two low cover pieces. Greenhouse: a crate (86–87.5, 7–9) and two low planters (81–84, 12.5–13.5 and 86–88, 4–5). Lab: a crate (94–96, 74–75.5), the bench to the south (84–92, 82–83.5) and a low cart against the east wall (95.2–96, 78–80). All are in the blockout.
- **Rotations:** Greenhouse to Lab for the defenders is about 13 s, through the East Commons, which no breach closes.
- **Round schedule:** each round is played in one state, set before the round and shown in the round intro. Rounds 1–6 run Intact, Moon Pool, Sub Dock, Reactor Hub, Moon Pool, Sub Dock. After the side swap, rounds 7–12 repeat the same order. The decider is Intact. Each spine breach is played four times in twelve rounds, the hub twice and Intact twice.
- **Balance target:** attack round win rate within 45–55% for each site in each state.

---

## 6. Hull Breach

### 6.1 Sequence (Skirmish)

A Skirmish match has **two breaches**: one at a third of the match and one at two thirds. They take the next two modules in the rotation Moon Pool → Sub Dock → Reactor Hub → Moon Pool..., and the server keeps its place in the rotation from match to match. The loading screen and the minimap show both from the start ("This match: Moon Pool, then Sub Dock"). The second breach pumps the first module dry: it reopens 10 s after the new one seals.

**Triggers:** breach 1's warning starts when either team reaches 25 kills or a third of the time limit passes; breach 2's at 50 kills or two thirds of the time limit.

| Time | Event | Players see and hear |
|---|---|---|
| T−20 s | Warning | A crack spreads across the breaching module's window, and water starts to spray in. Red alarm lights inside it; HUD banner "HULL BREACH: MOON POOL IN 20". The module's shutters show on the minimap. |
| T−10 s | Flooding | Water covers the module's floor. The shutters' frames flash amber and a countdown shows above each one. |
| T 0 | Sealed | The shutters drop (1 s). The module and its corridors fill. |
| T+10 s | Pumped out (breach 2 only) | The module breached first is dry again; its shutters rise. |

For 10 s after the second breach two modules are sealed at once. That overlap isn't a checked state, but it is a subset of either breach state for sight and stays connected (each pair of breaches leaves at least one crossing).

**Players caught inside** when the shutters close are moved to the nearest dry floor on their own half of the map (a player standing on the centre line goes to their own side), never into the enemy half. They arrive with 1.5 s of spawn protection and can't fire during it. No damage, and no score for anyone. Every point in a module is within 3.5 s of a shutter, so with a 20 s warning nobody needs the move to get out. **The shutters are indestructible** and don't let sound through.

In Groundstrike the breach doesn't happen during a round: the round starts in its state (§5.2), with the module already flooded.

### 6.2 How routes change

| State | Crossings left | What changes |
|---|---|---|
| Intact | Moon Pool, hub, Sub Dock | The hub is the short way (8.9 s from spawn), the spine modules the long ways (about 12 s). |
| Moon Pool breached | Hub, Sub Dock | The north spine spoke and the Hydroponics–Moon Pool corridors close. Hydroponics keeps its Commons door and its hatch, so the north of the map becomes a side route into the hub, and the fight moves to the hub and the dock. |
| Sub Dock breached | Moon Pool, hub | The mirror of the above: Labs keeps its Commons door and its hatch, and the fight moves north. |
| Reactor Hub breached | Moon Pool, Sub Dock | The centre, its spokes and the hatches close. The only ways across run round the outside of the ring, through both Hydroponics or both Labs. Each Commons becomes a home room with three exits (the lock and its two side corridors). The route to the enemy lock grows from about 110 m to about 134 m. |

### 6.3 Timings from spawn (sprint, ideal path)

Measured on the walk regions at 6.6 m/s for the 0.42 m capsule. For a 2.4 m wide body every route is 1.1–2.3 s longer (about 11–20%), from wider turns; none is blocked.

| To | Intact | Moon Pool breached | Sub Dock breached | Hub breached |
|---|---|---|---|---|
| Own Commons (26, 46) | 5.4 s | 5.4 s | 5.4 s | 5.4 s |
| Reactor Hub, west of the reactor (48, 46) | 8.9 s | 8.9 s | 8.9 s | — |
| Moon Pool, north deck (50, 4) | 12.4 s | — | 12.4 s | 12.4 s |
| Sub Dock, mid deck (52, 74) | 11.4 s | 11.4 s | — | 11.4 s |
| Enemy Commons (84, 46) | 15.1 s | 15.1 s | 15.1 s | 18.6 s |
| Enemy lock door (96, 40.5) | 16.7 s | 16.7 s | 16.7 s | 20.2 s |

---

## 7. Blockout guide

### 7.1 Metrics

| Element | Value |
|---|---|
| Map footprint | 110 × 92 m (playable floor about 4,300 m²) |
| Module | 24 × 24 m, 4.5 m ceiling; hub 26 × 24 m, 8 m dome; spine modules 22 × 21 m |
| Corridor | 4 m wide, 3 m tall; 4–11 m long; hatches 14 m along their L |
| Bulkhead shutter | 4 m wide, 0.8 m thick, drops in 1 s |
| Lock | 14 × 24 m; porch mouth 6 m; baffle gap 3 m |
| Full cover | 2.6 m and up; low cover 1.0–1.2 m |
| Pool and basin rails | 1.1 m |

### 7.2 Build order (M3 graybox)

1. Modules, corridors and hatches as boxes, with the shutters as doors that open and close on a console command.
2. The locks and porches; check the spawn screening in engine with the debug camera.
3. Cover from §2.3. Run the check tables again against the graybox (export the blockout from the level and run `--check` on it).
4. The breach: shutters, the flood volume, the move-out rule and the minimap state.
5. Groundstrike sites, pads and pad cover.
6. Glass, portholes and the dark sea outside.

### 7.3 Readability

- **Module colour.** Each module type has its own light: green for Hydroponics, white for Labs, warm for the Commons, blue for the Moon Pool, amber for the Sub Dock, and the reactor's cyan in the hub. The hatches are lit in the hub's cyan, so a player can tell a hatch from a corridor at a glance.
- **Breach warning.** The breaching module turns red inside, and its corridors' shutters flash amber at both ends, so a player can tell from the corridor whether the module ahead is about to close.
- **Shutters** have a striped yellow frame, and a sealed shutter shows a red "SEALED" sign on both faces.
- **Team sides.** The West half's trim is orange and the East's teal, as on Tidewall.

---

## 8. Mobile and tvOS notes

- **Draw distance is short.** No line is over 47 m, and the sea outside the hull is dark beyond 15 m, so the Mobile tier can use a short far plane and cheap fog for the water outside.
- **Occlusion.** Each module is a closed room joined by short corridors, which suits precomputed visibility: from most points only the module you're in and the ends of its corridors are visible.
- **Glass.** The corridors' glass is a single translucent layer with no refraction on Mobile. The sea outside is a fog volume and a few kelp cards, not a simulated surface.
- **Water in the pool and the basin** is a flat plane with a scrolling normal map on Mobile. The flood in a breached module is a rising plane behind the shutters, so players see it only through the shutter's window.
- **Touch and controller.** Fights are close and fast; aim assist settings from Tidewall apply. The shutters' countdowns are big enough to read on a phone at arm's length.
- **Performance budget** as Tidewall (TIDEWALL.md §8). The reactor's glow and the pumps' movement are the only animated pieces in the hub.

---

## 9. Telemetry and playtest questions

| # | Question | Measure | If it fails |
|---|---|---|---|
| Q1 | Are two breaches in one Skirmish match too busy? | Survey; deaths in the 20 s warnings | One breach at half time instead, with the server's rotation moving one step per match |
| Q2 | Do the hatches make the hub too easy to reach? | Share of hub entries by hatch | Make the hatches one-way-lit or narrow them to 3 m |
| Q3 | Is the hub too strong a crossing while intact? | Share of crossings through the hub | Narrow the hub spoke, or add a pump in front of it |
| Q4 | Do the Groundstrike sites' open doors decide rounds? | Kills on the pad from the Greenhouse's south door and the Lab's west door | Add a planter or screen inside that door |
| Q5 | Peek side at the hub's doors | Win rate of the West and East player in fights at each door | Stagger the valve columns or the counters |
| Q6 | Are the Groundstrike sites balanced in each state? | Attack win rate per site per state | Move the pad, or add or remove a cover piece by the door |
| Q7 | Does the move-out rule feel fair? | Reports; players moved per breach | Make the shutters drop more slowly |
| Q8 | Do players read the breach warning? | Players inside the module at T 0 | Brighter red, louder alarm, a minimap flash |

---

## 10. Originality

Undertow is an original layout. Underwater research bases are a common setting, so the map avoids anything taken from a specific game: the ring of modules, the spine with two open-water modules, the service hatches, the bulkhead seals and the published breach rotation were designed for this project. Names are generic (Commons, Hydroponics, Labs, Moon Pool, Sub Dock, Reactor Hub). The name "Undertow" still needs the name search listed in DESIGN.md §5.
