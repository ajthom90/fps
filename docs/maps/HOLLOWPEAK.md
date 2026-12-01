# Hollow Peak: Level Design Document v0.2

> Map 6 of 8 (DESIGN.md §5.6). Modes: **Groundstrike, Relay**. Shift: **Ice Line**. Status: **paper design, ready for graybox** (planned for M3, DESIGN.md §6). Every number is a blockout starting value that playtests will change. Where this conflicts with DESIGN.md, DESIGN.md wins. Shared conventions (movement metrics, capsule, stair rules, spawn scoring, fall damage) follow [TIDEWALL.md](TIDEWALL.md) unless this document says otherwise.

**What changed in v0.2.** Fable's review of v0.1 found that the Dock had one foot approach and a 16 s defender head start; that defenders could drop the bridge before any attacker reached it; that the cable car's numbers contradicted each other and its "fair first dock" was not fair; and that the platforms saw 77 m across the far plateau through a gap the 2D check could not see. v0.2 staggers the Groundstrike barrier by 8 s, locks the bridge winches for the first 25 s, respecifies the cable car (20 m between docking edges, a 14 m run, a catch-up rule on ties), adds a second station stair and dock-edge screens, moves relay B on the floor into an ice grotto in the North Needle's foot, adds berth piers, removes the buttress, pins building heights, and fixes a pinch, a narrow door, a dead-end pocket and the forward clusters. A 2.5D probe (eye 1.65 m) now checks every line between levels (§3.3).

---

## 1. Summary

A medium map on a mountain summit split by a chasm. On the west rim stands an old **observatory**; on the east rim, a **research station**. A waterfall pours into the chasm from the upper peak to the north, and a river runs along its floor 10 m below the rim. Three things cross the chasm: a **rope bridge** in the north, a **service tunnel** through the rock that closes the chasm's south end, and a **cable car** that runs between two stations 6 m above the rim. Two rock spires, the **Needles**, rise out of the chasm to +12; the North Needle's foot hides an ice grotto on the floor.

| Space | Where | Fight range | Role |
|---|---|---|---|
| **The plateau** | Each half, x 14–60 (and twin), y 6–96 | 5–35 m, lines to 53 m | Each team's side of the summit: buildings, yards and lanes. The fighting is close-to-mid range, round buildings. |
| **The chasm** | x 60–80, y 6–76 | 25–53 m across | 20 m wide. Everything that crosses it is exposed: the bridge, the cable car, and (after the Shift) the floor. |
| **The crossings** | Bridge y 22–25; tunnel y 79.5–86.5; cable car on y 59 at +6 | close inside the tunnel, long on the bridge and the cable | The three ways to the other side in Flow; Ice Line adds the chasm floor. |

The map is **mirrored** across the middle of the chasm (x = 70). West is the observatory side, East the research station side; the layouts are the same.

Height: the plateau is at 0. The cable stations' platforms are at +6. The chasm floor is at −10. The Needles reach +12 and block sight at every level.

**The Shift, in one line:** in Ice Line, the weather tower on the upper peak freezes the waterfall and the river. Shutters at the head of each team's ice stair open, and the chasm floor becomes a fourth crossing: a sunken lane 10 m below both rims, between the Needles. The rope bridge can be cut once per round in Groundstrike (not in the first 25 s), and in Relay it re-rigs 45 s after a cut.

**Peek side.** On a mirrored map one team gets right-hand corners where the other gets left-hand ones (TIDEWALL.md §3). The crossings are straight and the tunnel's two junction boxes are staggered, so each team meets one on the left and one on the right. The objectives are entered from both hands (§5). §9 asks whether either side wins more fights at the tunnel.

---

## 2. Layout

### 2.1 Diagrams

The diagrams are generated from one table of blockout shapes in [`hollowpeak/hollowpeak.py`](hollowpeak/hollowpeak.py), using the shared [`maplib.py`](maplib.py). `--check` measures the longest clear line in every zone against the 55 m cap, confirms the spawns are screened, and checks every stair's run and approaches (§3).

**Flow (before the Shift):**

![Hollow Peak top-down, Flow](hollowpeak/hollow-peak-flow.svg)

**Ice Line (after the Shift):**

![Hollow Peak top-down, Ice Line](hollowpeak/hollow-peak-ice.svg)

**Section across the chasm along the cable line (y = 59), west on the left:**

![Hollow Peak section](hollowpeak/hollow-peak-section.svg)

### 2.2 Coordinates and footprint

- Map space is in metres. **x** runs west to east (0–140) and **y** runs north to south (0–100). The origin is the north-west corner at plateau height (z = 0). In Unreal, 1 m = 100 uu.
- The playable area is the plateau (x 14–126, y 6–96), the two halls (x 0–14 and 126–140, y 40–60), the crossings and, in Ice Line, the chasm floor (x 60.5–79.5, y 8–76). North of y 6 is the upper peak and the waterfall; south of y 96 are the cliffs. Both are out of bounds.
- The two sets of spawn points are 133 m apart in a straight line. The running route from spawn to the enemy hall's door is about 173 m (26 s), by the bridge.
- **Mirror line:** x = 70. Each West shape at x has an East twin at 140 − x − width. Shapes in the chasm (the Needles, the boulders, the bridge) are listed as their west halves.

### 2.3 Areas and callouts

West names are listed; East twins use "East" (the East observatory is the **research lab**). The chasm, the bridge, the tunnel and the cable car are shared.

| Callout | Where (x, y) | Level | What it is |
|---|---|---|---|
| **West Hall** | 0–14, 40–60 | 0 | Spawn: a roofed hall, the same pattern as Saltreach's depot. Two doors in its east wall (y 41–44 and 56–59) open into a **porch pocket** (x 14.5–19) closed by wing walls and two **porch returns** (x 19–20). The pocket has one 4 m **mouth** (y 48.5–52.5). A **snow fence** (24–25.2, 46–58, at least 3.5 m tall) screens the mouth from the south-east and from the station platform. Inside, a baffle (x 9–10, gap y 48.5–51.5) and a return screen (x 5.5–6.5) hide the spawn points (x 0.5–5, y 46–54). |
| **Observatory** | 24–44, 14–30 | 0 | Walled, with a telescope pier (radius 3 m at (34, 21.5)). Three 3 m doors: west (y 20–23), east (y 24–27, toward the bridge) and south (x 30–33). The **antenna base** (14–24, 23–29) stands clear of the west door. On the East side this is the **research lab**, a Groundstrike site. |
| **Bridgehead** | 49–60, 6–30 | 0 | The rope bridge's west end. Two **anchor towers** (57–60, 6–21.5 and 56.5–60, 25.5–29) frame the bridge's mouth (y 21.5–25.5). The **bridge winch** (49–52, 20–27) stands behind it, where the bridge is cut (§6.3). A rock outcrop (radius 5 m at (52, 10)) closes the north corner. |
| **Rope bridge** | 60–80, 22–25 | 0 | 20 m long, 3 m wide, with rope rails. Shared. |
| **Generator yard** | 24–44, 30–52 | 0 | The **generator shed** (26–36, 34–42), the **weather hut** (36–41, 42–50) and crate stacks. |
| **Winch house** | 52–60, 34.5–50 | 0 | The cable car's tension winch, on the chasm rim, flush with the machine house. A **fuel tank** (radius 3.5 m at (48.5, 44.5)) stands against it. |
| **Ice stair** | 60.5–63.5, 34–53 | 0 → −10 | A stair cut down the chasm wall from the **ledge** (60–63.5, 30–34). In Flow a shutter at its head (y 33.2–34) is shut. Opens at the Shift. The ledge is unrailed. |
| **Cable station** | 47–60, 52–66 | +6 | The West station platform, on top of the **machine house** (50–60, 50–66). Reached by two stairs: the **station stair** from the west (36–47, 57.5–60.5) and the **south stair** from the station yard (49–60, 66–70, climbing east along the machine house and stepping north onto the platform at its south-east corner). The cable car docks at the **berth**, the middle of its east edge (y 57–61). Full-height **dock screens** (to +9) close the rest of that edge (y 52–57 and 61–66), and two steel **berth piers** (60–61.5, y 56.5–57 and 61–61.5) rise from the chasm floor to +9 either side of the berth. |
| **Station yard** | 36–50, 60–72 | 0 | In front of the station stair: relay A in Flow (44, 66). The south stair starts at its east side (x 49). |
| **Bunkhouse** | 23–35, 66–76 | 0 | Between the hall and the south. |
| **Garage** | 38–54, 72–80 | 0 | Snowcat garage, closing the station yard's south side. |
| **Survey hut** | 54–60, 70–78.5 | 0 | On the rim, flush with the tunnel's portal. |
| **South field** | 14–56, 80–96 | 0 | Behind the garage: the **radar dome** (radius 6 m at (32, 88)), the **fuel store** (14–24, 79–85) and crates. Leads to the tunnel. |
| **Service tunnel** | 56–84, 79.5–86.5 | 0 | 28 m through the rock massif (60–80, 76–79.5 and 86.5–100) that closes the chasm's south end. Two **junction boxes** per side (65–66.5 against the north wall, 60–61.5 against the south wall, and twins) stagger the tunnel so no line runs through it; each leaves a 3.25 m pass. |
| **North Needle** | 66–74, 28–46 | to +12 | A rock spire in the chasm, between the bridge and the cable. At floor level its south end is hollowed into the **ice grotto** (67–73, 38–46, roof at −7), open to the south: relay B in Ice Line. |
| **South Needle** | 67–73, 64–74 | to +12 | A spire south of the cable. |
| **Chasm floor** | 60.5–79.5, 8–76 | −10 | A river in Flow (out of bounds). Ice in Ice Line, with **ice-fall boulders** (60.5–65.5, 14–18 and 60.5–66.5, 58–61, and twins) and the Needles' feet as cover. |

**Heights.** Every building is at least 6 m tall (the halls 4 m to the roof slab, with no roof access): observatory and lab 6 m, generator shed, weather hut, bunkhouse, garage, winch house and survey hut 6 m, the machine house 6 m to the platform. Below 6 m the platforms would see 58 m across their own plateau. The radar dome is 8 m, the fuel tank and outcrop 5 m, crates 3 m: none can be climbed (mantle tops out at 1.6 m). The Needles reach +12, the anchor towers +8. The chasm rim has a 1.1 m rail everywhere except the bridge mouth, the ledge and the berths. The chasm walls overhang the floor by 0.5 m.

### 2.4 How the map connects

| From → To | Route |
|---|---|
| Hall ↔ plateau | Two doors into the porch pocket, then the one 4 m mouth |
| Plateau ↔ station platform (+6) | The station stair from the west and the south stair (3 m and 4 m wide, 11 m runs) |
| West ↔ East | The rope bridge (north, 0); the cable car (y 59, +6, station to station); the service tunnel (south, 0); in Ice Line, down an ice stair, across the chasm floor (−10) and up the other side |

Narrowest required points are 3 m: the station stair, the ice stairs and the observatory doors. The tunnel passes are 3.25 m and the bridge is 3 m. With a 1.2 m radius instead of the capsule's 0.42 m, the walkable ground outside the halls stays one connected piece, and the timed routes keep their shape: from the hall's porch, a 2.4 m body reaches the tunnel in 9.2 s (8.7 s for the capsule) and the Lab in 17.0 s (16.2 s). (v0.1 had a 1.8 m pinch between the garage and the radar dome; the dome moved 2 m south-west.)

**Stairs:** both station stairs rise 6 m in an 11 m run, two flights with a mid-landing (TIDEWALL.md §7.1). The ice stairs drop 10 m in 19 m, three flights cut into the wall with landings. The stair check (§3.1) confirms every run and both 1.5 m approaches are clear.

---

## 3. Sightlines

### 3.1 Check results

`hollowpeak.py --check` (0.5 m grid, 720 rays per point, 0.42 m capsule inset; a result within 1 m of the cap fails). The plateau zone includes the air over the chasm, the halls, the bridge, the tunnel and the ledge, so lines across the chasm and through doors are tested. Each level is its own zone.

| Zone | Flow | Ice Line | Openness | Longest line |
|---|---|---|---|---|
| Plateau and crossings (0) | 53.2 m | 53.2 m | 0.8% | From the south field north past the garage's west end to the generator yard (S6) |
| Cable platforms (+6) | 45.6 m | 45.6 m | 1.0% | Station to station across the chasm, through the berths (S3) |
| Chasm floor (−10) | — | 49.8 m | 1.7% | Along the floor's east side, from the berth's foot to the north boulder (twin of S4) |
| Spawn screening | none | none | | No clear line from outside the hall's damage zone to its spawn points **or to its baffle gap** |

Openness is the share of sight rays, from every standable point, that run 30 m or more. The plateau is a close-to-mid-range space (0.8%; mean ray about 6 m, close to Cinder Yard's profile): its long lines are the ones across the chasm and the two north–south lanes. The platforms dropped from 6.6% to 1.0% once the dock screens closed their east edges outside the berth. The floor figure counts the ice stairs' footprints as open floor; with them solid it is about 0.5%.

**Also checked (scratch tools, not part of `--check`):**
- **Spawn doors.** The north door is seen from at most 28 m, the south door from at most 22 m, and the porch mouth from at most 29.4 m (from the bunkhouse corner, on the team's own side).
- **Connectivity.** All walkable ground is one piece; with a 1.2 m radius it is still one piece outside the halls (§2.4).
- **Lines between levels.** A 2.5D probe (eye 1.65 m, target 1.5 m, 1 m sampling, parapets and dock screens solid, rim rails see-through, heights from §2.3) covers what the 2D check can't see. Results in §3.3.

### 3.2 Key sightlines

| # | Sightline | Length | State | Notes and counters |
|---|---|---|---|---|
| S1 | From the generator shed across the chasm, past the North Needle's tip, to the East bridge winch | 53 m | Both | It covers the East bridge mouth from the West side, so the bridge is never a free crossing. The anchor towers and the winch break it a step either side. |
| S2 | Along the observatory's south wall, from the antenna base to the ledge | 49 m | Both | Watches the ice stair's head. In Ice Line, anyone going down is seen from the West plateau until they are on the stair. |
| S3 | Station to station across the chasm, at +6, through both berths | 47 m | Both | The cable car rides inside this line. A cabin crossing is seen from both platforms for its whole 13 s run. |
| S4 | The chasm floor's west side, from its north end past the north boulder to the boulder under the West berth | 49 m | Ice Line | The floor's long lane, under the West rim. The North Needle splits the floor into two lanes; the boulders cut each in turn. |
| S5 | From the bunkhouse's north-east corner north past the weather hut to the anchor tower at the bridge mouth | 52 m | Both | The West plateau's long north–south lane, from the station yard to the bridgehead. |
| S6 | From the south field, north past the garage's west end and the bunkhouse, to the generator yard | 53 m | Both | The longest line on the plateau, and a thin one: a step sideways closes it. Treat 53 m as the cap figure. |

### 3.3 Lines between levels

| From → to | Longest | What it means |
|---|---|---|
| Platform → own and far plateau | 49.7 m | The West platform sees into the East station yard through the berth, at most 49.7 m. No line over 54 m. (v0.1: 77 m, through the gap between the East machine house and survey hut, closed by the second stair and the longer machine house.) |
| Platform → platform | 44.7 m | Through the berths. The dock screens close the rest of the edge. |
| Cabin → plateau | 39.9 m | From mid-span onto the bridgeheads. The cabin has 1.1 m solid sides: low cover only. |
| Platform → chasm floor | 30.1 m | The berth piers stop the steep lines along the chasm walls; v0.1 had a 57 m line from the platform past the berth to the north boulder. |
| Cabin → chasm floor | 54.0 m | From the cabin's south side at mid-span, north down to the floor's north end: on the check's fail line. The cabin's 1.1 m sills cut it from most of the cabin; in graybox, if a debug trace still finds it, frost the cabin's lower glazing on its north and south faces. |
| Rim → chasm floor | 53.2 m | From the bridge down to the floor's south end. About 93% of floor points are seen from somewhere on the rim, the bridge or the ledges: the floor is a sunken lane, not a hidden one. |

- **Relay B in Ice Line** sits in the ice grotto, under a roof at −7. No platform, cabin or rim point sees it. Only the tops of the two south stairs (+6, south of the cable) see into the grotto's mouth, onto a few of its points, at 30–32 m. v0.1's B (on the open floor at (70, 52)) was seen whole from both dock edges 16 m above.
- **Cable car.** The cabin is glazed with 1.1 m solid sides. It never blocks a line in the check.
- **Building heights matter.** At 4 m the platform would see 58 m across its own plateau; at 6 m or more the longest is 48.5 m. Hence the 6 m minimum in §2.3.

---

## 4. Spawns

### 4.1 Relay (respawn, 6v6)

- **Home spawn:** 12 points in the hall, behind the baffle and return screen. Always valid.
- **Damage zone:** the hall and its porch pocket (x 14–20, y 39–61). Enemies inside get a 3 s warning, then rising damage.
- **Forward clusters** (scored as on Tidewall, TIDEWALL.md §4.1): **North-west** (4 points in the corner north of the antenna base, 15–19, 9–13) and **South-west** (4 points west of the radar dome, 15–19, 88–92). Never in the enemy half, and never within 18 m of a live relay: the nearest relay is 25 m away (A in Ice Line, from the north-west cluster). Each is seen only from its own half: the north-west cluster at up to 45 m (from the generator yard, through the observatory's south and west doors), the south-west at up to 28 m. They are 7 s from the bridge and 6.5 s from the tunnel respectively. (v0.1's clusters sat inside the observatory and behind the garage: one was 9 m from an Ice Line relay and one was seen from the far ledge.)
- **Relay:** owning your home relay (A for West, C for East) adds a 4-point cluster beside it. B never adds spawns.
- **Spawn protection:** 1.5 s, as on Tidewall.

### 4.2 Groundstrike

- **Attackers:** West hall. One attacker spawns holding the storm core. **Defenders:** East hall (the research station).
- **Pre-round barrier:** 10 s for the attackers; the defenders' barrier drops **8 s later**. Without the stagger the defenders reach both sites 12–16 s ahead of the attackers; with it the gap is about 4 s at the Lab and about 8 s at the Dock (§5.3). The spawn damage zones are off in Groundstrike (one life; the barrier does their job).

---

## 5. Objectives by mode

### 5.1 Relay (6v6, first to 200; relays relocate at the Shift)

| Relay | Flow | Ice Line |
|---|---|---|
| **A** (West home) | Station yard, at the foot of the station stair (44, 66), 0 | Observatory yard, south-west of the observatory (30, 32), 0 |
| **B** (centre) | **The cable car**: the capture zone is the cabin, which keeps moving (§5.2) | The ice grotto in the North Needle's foot (70, 41.5), −10 |
| **C** (East home) | (96, 66) | (110, 32) |

- **Timing, Flow:** a team reaches its own home relay in about 9.5 s and the enemy's in about 23.5 s. Both teams reach their own docking edge in about 11.5 s.
- **Timing, Ice Line:** the home relay takes about 8.5 s and the enemy's about 21.5 s. Both teams reach B in about 19 s, down their own ice stair and in through the grotto's south mouth.
- **Why:** in Flow the centre point is a ride across the exposed cable, so holding B means holding a moving box under S3. In Ice Line it drops into the grotto on the floor: the grotto is covered from above, so B is fought for on the floor, and the rims watch the approaches rather than the point. The home relays move to the observatory yards, clear of S1 (A's worst line is now 36 m, from the West ledge).
- **Bridge cut in Relay:** the bridge re-rigs 45 s after a cut, so a cut delays the enemy rather than reshaping the state (on foot without the bridge, the enemy's home relay in Ice Line moves from 21.5 s to 29 s).
- **Score, trigger and relocation timing** as on Tidewall (TIDEWALL.md §5.2): the warning comes at 100 points or half time; the old relays lock at T 0; the new relays go live and neutral at T+10 s.

### 5.2 The cable car (Relay B in Flow)

- **One cabin**, 6 × 3 m, docking end-on at each station's berth. The docking edges are 20 m apart, so the cabin travels 14 m: 13 s at 1.1 m/s. It is docked for 8 s at each end, so the full cycle is 42 s, shown on the minimap.
- **Capture:** the relay's zone is the cabin floor. While docked it is also reachable from the berth (2 m deep). While crossing, only players aboard can capture or contest it; anyone can shoot into it.
- **Getting off:** players can board or leave only while it is docked. Dropping out mid-crossing is a fall into the river.
- **Start and ties:** when B goes live the cabin waits at mid-span. It moves toward the team that is behind on score; on a tie it holds at mid-span until the first kill of the match, then moves toward the team that suffered it. From mid-span it docks 6.5 s after it starts moving, so whichever team it goes to first, the other team's first dock comes 21 s later. That catch-up is deliberate, and Q1 checks it.
- **Groundstrike:** the cabin starts docked at the West berth and leaves 16 s after the attackers' barrier drops (attackers reach the berth at about 11.5 s), docking East at 29 s. After that it runs the normal cycle.
- **Fallback** if moving-platform replication proves unreliable in the M1 spike (DESIGN.md notes the dependency): in **Relay**, the cabin is parked at mid-span with fixed gangways from both berths, and B is the parked cabin (both teams reach it in about 13 s). In **Groundstrike** there are no gangways and the cabin stays parked out of reach: gangways would be a fourth crossing that puts attackers on the Dock at about 15 s, ahead of the defenders.

### 5.3 Groundstrike (5v5 ranked, one life, first to 7; defenders East)

| Site | Where | Level | Attacker approaches | Attacker arrival | Defender arrival (after their own barrier) |
|---|---|---|---|---|---|
| **Lab** | Inside the research lab, south of the pier (108–114, 25–29) | 0 | 1. Bridge → East bridgehead → the lab's west door. 2. Tunnel → East south field → north past the East station → the lab's south door. 3. Ice Line: down the West ice stair, across the floor, up the East ice stair → the lab's west door. | about **21.5 s** by the bridge (about 27.5 s by the floor in Ice Line) | **17 s** (9 s) |
| **Dock** | The East cable station platform (83–89, 55–61) | +6 | 1. Tunnel or bridge → the East station stair (from the east). 2. Tunnel → the East south stair (from the station yard). 3. The cable car from the West berth. 4. Ice Line: floor → East ice stair → round the winch house to either stair. | about **26.5 s** on foot by either stair; **30 s** by the cable car (it leaves the West berth at 16 s and docks East at 29 s) | **19 s** (11 s) |

- **The stagger.** With the defenders' barrier 8 s behind, attackers arrive about 4 s after the defenders at the Lab and about 7.5 s after at the Dock. Without it the gaps were 12.5 s and 16 s. The Dock gap is the one to watch (Q4).
- **Grounding zone:** a pad at each site with one full and two low cover pieces. At the Dock, the pad sits 3 m back from the berth so a cabin arriving from the West can't ground the core from inside it: the carrier has to step off.
- **Rotations:** Lab to Dock for the defenders is about 9 s, south through the East station yard and up the stair.
- **Cutting the bridge** (§6.3): the winches are locked for the first 25 s after the attackers' barrier drops. By then the first attackers are over (they step off at about 16.5 s), so a cut is a mid-round decision that strands the next wave or a rotation, not an opening reflex.
- **Flow** gives the attackers three crossings, two of them exposed. **Ice Line** adds the floor, which is the most covered way to the Lab but the slowest.
- **Round schedule:** as on Tidewall (TIDEWALL.md §5.4): rounds 1–3 Flow, 4–6 Ice Line, side swap, 7–9 Flow, 10–12 Ice Line, decider in Ice Line.
- **Balance target:** attack round win rate within 45–55% for each site in each state.

---

## 6. Ice Line

### 6.1 Sequence (Relay)

| Time | Event | Players see and hear |
|---|---|---|
| T−20 s | Warning | The weather tower on the upper peak (north, out of bounds) starts to hum; frost climbs the waterfall from the top. HUD banner "ICE LINE IN 20". New relay positions appear as ghost markers. |
| T−10 s | Freezing | The waterfall stops; the river slows and whitens. The shutters at the ice stairs' heads flash amber. |
| T 0 | Ice Line | The river is solid. Both shutters open. Old relays lock. |
| T+10 s | New relays live | Relay B is now on the floor. |

In Groundstrike, rounds are played in one state each (§5.3); the round starts in that state.

### 6.2 How routes change

| Route | Flow | Ice Line | Net effect |
|---|---|---|---|
| Rope bridge | Open (cuttable once per round) | Open (cuttable) | The fastest crossing in both states, and the most watched (S1). |
| Cable car | Relay B; a slow, exposed way onto the far station | Running, no relay | Still a crossing; with B on the floor it becomes a flank onto the far station. |
| Service tunnel | Open | Open | The slow, covered crossing. |
| Chasm floor | River: out of bounds | A sunken lane, 10 m down, 20 m wide, split by the Needles | A fourth crossing that is hidden from most of the plateau. The stair heads (S2) are where it is watched. |

### 6.3 The rope bridge (server-authoritative)

- **Cutting:** a 3 s interaction at either team's bridge winch (49–52, 20–27 and twin) drops the bridge into the chasm. The interaction is on the winch's **chasm-facing (east) side**, so the player cutting stands in the bridge mouth, in S1's view from the far side. The server decides the cut; clients play the fall. Anyone on the bridge when it drops falls with it (in Flow, into the river: death; in Ice Line, onto the ice: fall damage, §6.4).
- **Limits:** in **Groundstrike**, once per round, and not in the first 25 s after the attackers' barrier drops; it is restored between rounds. In **Relay**, the bridge **re-rigs 45 s** after a cut, and can be cut again after that. The Shift also restores it.
- **Tell:** a cut is announced on the HUD for both teams, and the winch sparks for the 3 s it takes, so a cut can be heard and stopped. The re-rig shows a countdown.

### 6.4 Ice rules

- **Footing:** the ice is normal footing (no sliding), so movement metrics are unchanged. It cracks and hisses under footsteps: footsteps on the floor are audible from the rims.
- **Sight:** the floor is shaded by the chasm walls; exposure is clamped (§8) so it is no darker on any tier.
- **Fall damage** (new to this map; Tidewall rails every high edge): none up to 4 m, then 10 per metre. Dropping from the rim, the ledge or the bridge to the floor (10 m) costs 60 damage; from a berth (16 m), 120. The unrailed edges are the bridge mouths, the ledges and the berths.
- **Grotto:** 6 m wide, 8 m deep, roof at −7 (3 m headroom). Its mouth faces south, toward the cable.

### 6.5 Timings from spawn (sprint, ideal path)

| Route (West spawn) | Time |
|---|---|
| Out of the hall (spawn point → porch mouth) | about 5 s |
| To your station stair's foot | 8 s |
| To your docking edge (+6) | about 11.5 s |
| To relay A, Flow (44, 66) | 9.5 s (West); about 23.5 s for East |
| To relay A, Ice Line (30, 32) | 8.5 s (West); about 21.5 s for East |
| To your bridge winch | 11.5 s |
| To the bridge (West end) | 13.5 s; off the East end at 16.5 s |
| To the tunnel (West portal) | 13.5 s |
| To your ice stair's head (Ice Line) | 13 s |
| To relay B in the grotto (Ice Line) | about 19 s |
| Attackers to the Lab (Groundstrike) | about 21.5 s by the bridge |
| To the enemy hall's door | about 26 s (173 m) |

Path lengths measured on a 0.25 m grid round every solid, at 6.6 m/s; stairs at 85% speed.

---

## 7. Blockout guide

### 7.1 Metrics

Same as TIDEWALL.md §7.1. Map-specific: the chasm 20 m wide and 10 m deep; the bridge 3 × 20 m; the tunnel 7 m wide and 28 m long; the cable 20 m between docking edges at +6, the cabin 6 × 3 m with a 14 m run; station stairs 6 m in 11 m; ice stairs 10 m in 19 m.

### 7.2 Build order (M3 graybox)

1. **Skeleton:** the plateau, the halls, the chasm and its floor, the massif and the tunnel, the stations and their stairs, the ice stairs and ledges. Walk every route in §6.5. Fill the two 0.3 m² slivers between the outcrop and the anchor tower (about (56.5, 6.5) and twin).
2. **Sight blockers:** the buildings (at least 6 m), the Needles and the grotto, the dock screens and berth piers, the crates, the junction boxes. Check every line in §3 with a debug trace, including the cross-level lines in §3.3.
3. **Shift actors:** the waterfall and river freeze, the shutters, and the bridge cut, all driven by the Shift controller (`ASGShiftDirector`). The bridge is a server-owned actor with two states.
4. **Cable car:** depends on the moving-platform spike (M1). Build the fallback (§5.2) first, then the moving cabin.
5. **Mode data:** relay positions per state, the cable cycle, Groundstrike sites and round schedule in data assets.
6. **Navigation:** bots use the cable car only while it is docked, and treat the bridge as removable.
7. **Playtest, then art.** The observatory, the research station, the Needles and the frozen waterfall are original landmark assets (DESIGN.md §7).

**Level structure:** one persistent level with One File Per Actor, plus Flow and Ice Line lighting scenarios.

### 7.3 Readability

- The West (observatory) side is dressed in weathered copper and stone with orange team markings; the East (research station) in white panels and teal.
- The waterfall is the landmark to the north; the cable car's towers mark the middle; the tunnel portals have big painted numbers.
- In Ice Line the floor is lit by a cold blue bounce, and the opened shutters carry amber strobes so the new routes read from across the map.

---

## 8. Mobile and tvOS notes

Collision, cover, sightlines, the cable cycle, the bridge cut and Shift timing are **identical on every tier** (DESIGN.md §3.4).

| Topic | Mobile (A15+) and TV (Apple TV 4K) |
|---|---|
| **Snow and ice** | Auto-exposure is fixed per scenario, and snow albedo is kept below 0.8, so players stay readable against it. The chasm floor's exposure is clamped so it is no darker on low tiers. Player outlines use the standard team rim light. |
| **Waterfall** | A flipbook and mesh on mobile instead of a simulated fluid; its freeze is an animated material swap. Identical timing everywhere. |
| **Cable car** | The cabin's movement is server-driven and replicated as a timed path, so every client sees it at the same place. Aim assist treats it as a moving surface. |
| **Draw distance** | Lines stop at 54 m (53 m in the check, 49.7 m between levels); the upper peak and the waterfall are a backdrop. HLOD per half and for the chasm. Budget ≤ 1,100 draw calls in view on A15, measured in M3. |
| **Lighting** | Baked Flow and Ice Line scenarios. |
| **Visibility-parity reference spots** | 1. A player at S1's far end (53 m) against the snow. 2. A player in the grotto's mouth seen from the far south stair's top (30 m). 3. A player in the cabin seen from the far platform. 4. A player in the tunnel against the portal's daylight. |
| **Touch** | Interaction areas for relays, the bridge winch and the sites are 1.5 m wider for touch. The bridge cut needs the same 3 s hold on every input. |
| **tvOS** | Controller only; no tvOS-specific geometry. |

---

## 9. Telemetry and playtest questions

Collect per state: kills by range band (under 10 m, 10–30 m, 30–55 m), crossings used, bridge cuts (when and by whom), cable rides and deaths in the cabin, relay hold times, Groundstrike site picks and round wins.

1. Is anyone riding the cable car, and does the catch-up rule hold? If fewer than one in ten B captures in Flow happen mid-crossing, the cabin is too exposed: add a second 1.1 m panel across the cabin's middle. If the team that gets the first dock wins B's first minute more than 65% of the time, shorten the dock time to 6 s.
2. Is the bridge cut every round? If it is cut in more than 70% of Groundstrike rounds within 10 s of the lock lifting, the cut is a reflex, not a decision: raise it to 5 s.
3. Is the chasm floor a death pit in Ice Line? If more than half of floor deaths come from the rims, add ice-fall boulders along the floor's middle (the overhang is only 0.5 m, so widening it would do little).
4. Is the Dock too hard to attack? If its attack win rate is under 40%, lengthen the defenders' barrier stagger to 10 s before moving the pad.
5. Do spawn exits get camped? If deaths within 5 s of spawning are over 10%, add a second fence panel south of the mouth.
6. Does either team win more fights in the tunnel (the staggered junction boxes)? If one side's win rate there differs by more than 5 points, centre the boxes.
7. Is the plateau too cluttered? It is a close-to-mid-range space (§3.1). If fewer than 15% of plateau kills are over 30 m, remove crates one at a time, checking each with `--check` first: three of them stop lines over the cap ((43.5, 34.5), (40.9, 33.2) and (39.9, 54.5); without any crates the plateau reaches 71 m). Build the first two as permanent structures (a generator housing and a cable drum), not crates.
8. Is the grotto a camping spot? If B in Ice Line is held for more than 70% of its live time by one team, give the grotto a second mouth, but only with a jog or baffle: straight side doors at y 39–42 open a 56 m floor line, and a straight north mouth lines up the whole floor through the grotto.

---

## 10. Originality

Mountain summits, chasms, cable cars and rope bridges all appear in other games, so Hollow Peak's identity rests on what is specific to it: an observatory and a research station facing each other across a chasm, a moving cable cabin as the centre objective, a bridge either team can drop, and a Shift that freezes the waterfall and opens the chasm floor as a new lane. No existing map was used as a model. Keep the Needles, the cable car and the freezing waterfall prominent in art and marketing. Before public use, run the name check in DESIGN.md §5.
