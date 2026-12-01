# Saltreach: Level Design Document v0.3

> Map 5 of 8 (DESIGN.md §5.5). Modes: **Relay, Core Rush** (later Landfall). Shift: **Mirror Flash**. Status: **paper design, ready for graybox** (planned for M3, DESIGN.md §6). Every number is a blockout starting value that playtests will change. Where this conflicts with DESIGN.md, DESIGN.md wins. Shared conventions (movement metrics, capsule, spawn scoring) follow [TIDEWALL.md](TIDEWALL.md) unless this document says otherwise.

---

## 1. Summary

A large map on a white salt flat. A Stormglass tower has fallen across the middle of a half-dismantled solar farm and lies there as a hollow steel tube 12 m across and 82 m long, with its torn base (**the Root**) at the north end and its mirror array (**the Crown**) at the south. Two teams start in maintenance depots on the flat's west and east edges.

It is the game's long-range map. The 55 m cap still holds (TIDEWALL.md §3), so "long range" here means wide-open fields where fights happen at 25–53 m across low cover, closed off at their edges by a few large structures so that no line runs past the cap. The tube and the wreckage around it are the close-range centre.

| Space | Where | Fight range | Role |
|---|---|---|---|
| **The fields** | Each half, x 14–50 (and twin), in three bands | 15–53 m | The long-range game: three open fields (Salt Works, the Yard, the Solar Field) with salt mounds and solar panel rows as cover. |
| **The spine** | x 50–60 | — | One large structure per band (pump house, panel stacks, inverter hall) splits each field from the tower flank. |
| **The tower flank** | x 60–94 | 5–50 m | Busier ground in front of the tube: wreckage blocks, a transformer, a switch house. Mid-range, with the breaches' approaches. |
| **The tube** | x 94–106, y 23–105, on the centre line | 3–31 m inside | The fallen tower: five chambers joined by hatches, each with a breach in each side. The close-range centre, the core and the Still centre relay. |
| **The Root and the Crown** | The tube's two ends, y 8–23 and 104–120 | 5–49 m | The two places to cross the centre outside the tube. |

The map is **mirrored** across the tower's spine (x = 100). The salt conveyor (y 44–46) and a wall of stacked panels (y 82–84) cut each half into three bands that play differently. The north is the **Salt Works**: salt mounds, a pump house and the conveyor head. The middle is **the Yard**, in front of the depot, with the panel stacks and a transformer. The south is the **Solar Field**: the inverter hall, cable drums and the rows of panels that give low cover.

**Peek side.** On a mirrored map one team gets right-hand corners where the other gets left-hand ones (TIDEWALL.md §3). Three of the four divider gaps are Ts, with a pass on each side of the baffle behind them, though the conveyor's field gap is effectively one-handed for an attacker, because its west pass lies inside the defenders' spawn damage zone and leads only to the porch. The fourth, the conveyor's flank gap (x 70–76), turns only west, because the wreckage closes its east side, so West and East take it on opposite hands. It is not an objective. The corners that matter most are the tube's breaches. Each breach is reached along the 4 m wreckage lane from both the north and the south, so it can be entered from either hand, except the Stair Chamber's, which the conveyor closes from the north. §9 asks whether either side wins more fights there.

The map is flat: everything is at ground level. Height comes only from cover: blocks of 3–9 m, mounds of 6 m, and the tube itself.

**What changed in v0.2.** v0.1 broke the flat into a lattice of 10 m corridors with three columns of structures and 20 small crates. Fable's review measured it as a corridor map (about 4% of its visible area lay beyond 30 m; by the openness measure in §3.1, 1.5% of sight rays ran 30 m or more), and two of the three conveyor crossings it listed were blocked. v0.2 rebuilt the flat as open fields with fewer, larger blockers and no plug crates. The longest line is about the same (52.9 m against 52.8 m), but 4.4% of rays now run 30 m or more (about three times as many, and 7% in the fields), and the mean ray on the flat is about 10.5 m instead of 8.0 m. By the review's own measure, the share of visible area beyond 30 m rose from about 4% to 7%.

**What changed in v0.3.** The second review found that the Yard's field and flank, the carry and most timings ran through 2 m squeezes, plus a handful of other gaps under 2.4 m, a one-door Solar Field and exposed forward spawns. v0.3 widens every required pass to at least 2.4 m (§2.4), opens a second way into the Solar Field through the inverter hall, screens the forward cluster, extends the spawn damage zone to both ends of the lane behind the Screen, and moves Mirror Flash relay B to the Root, which brings the Salt Works into the objective game.

**The Shift, in one line:** in Mirror Flash, the Crown's surviving mirrors swing round and throw a band of glare 20 m wide across the flat. The band moves between three fixed positions on a published cycle. Nobody can see into or through the lit band past a few metres, and the solar panels inside it fold flat. A moving wall of glare now cuts the long lanes, and the safe way across changes every half-minute.

---

## 2. Layout

### 2.1 Diagrams

The diagrams are generated from one table of blockout shapes in [`saltreach/saltreach.py`](saltreach/saltreach.py), using the shared [`maplib.py`](maplib.py). `--check` measures the longest clear line against the 55 m cap and confirms the spawn and its baffle gap are screened (§3).

**Still (before the Shift):**

![Saltreach top-down, Still](saltreach/saltreach-still.svg)

**Mirror Flash (after the Shift; all three band positions shown, one is lit at a time):**

![Saltreach top-down, Mirror Flash](saltreach/saltreach-flash.svg)

**Section along the tower's spine (x = 100), north on the left:**

![Saltreach section](saltreach/saltreach-section.svg)

### 2.2 Coordinates and footprint

- Map space is in metres. **x** runs west to east (0–200) and **y** runs north to south (0–128). The origin is the north-west corner at flat height (z = 0). In Unreal, 1 m = 100 uu.
- The playable area is the flat (x 14–186, y 8–120), the two depots (x 0–14 and 186–200, y 54–74), and the Root and Crown between the halves. North of y 8 is open flat, out of bounds for 6v6 and kept for Landfall (§7.4). South of y 120 are the evaporation ponds, also out of bounds.
- The two sets of spawn points are 195 m apart in a straight line. The running route from spawn to the enemy depot's door is about 238 m (36 s).
- **Mirror line:** x = 100. Each West shape at x has an East twin at 200 − x − width. Shapes on the centre line (the tube's interior blocks, the Root's stump, the Crown's hub) are listed as their west halves.

### 2.3 Areas and callouts

West names are listed; East twins use "East". The tube, the Root and the Crown are shared.

| Callout | Where (x, y) | What it is |
|---|---|---|
| **West Depot** | 0–14, 54–74 | Spawn: a roofed maintenance depot, the same pattern as the Glasshouse airlock and the Cinder Yard crew hall. Two doors in its east wall (y 55–58 and 70–73) open into a **porch pocket** (x 14.5–19) closed by wing walls (y 53.5–54.5 and 73.5–74.5) and two **porch returns** (x 19–20, y 54.5–62.5 and 66.5–73.5). The pocket has one 4 m **mouth** (y 62.5–66.5) that faces the depot's solid wall between the doors. Inside, a baffle (x 9–10) has one gap (y 62.5–65.5), and a return screen (x 5.5–6.5, y 58–70) hides the spawn points (x 0.5–5, y 60–68). |
| **The Screen** | 26–32, 56–76 | A salt-bag wall 3.5 m tall, 6 m in front of the porch. The porch mouth opens into a 6 m lane between the Screen and the porch, which leads north into the Yard (y 53–56) and south-east past the Screen's south end (y 76–82). It hides the doors and the mouth from the fields. |
| **Salt conveyor** | y 44–46: x 14–32, 38–70, 76–94 | The divider between the Salt Works and the Yard. Gaps at **x 32–38** (the field gap) and **x 70–76** (the flank gap). |
| **Panel wall** | y 82–84: x 14–40, 46–64, 70–90 | The divider between the Yard and the Solar Field. Gaps at **x 40–46** (the field gap) and **x 64–70** (the flank gap). x 90–94 is open beside the tube's shell. |
| **Baffles** | behind each gap | Salt-bag stacks (29–41, 49–53) and (69–80, 49–53) south of the conveyor's gaps; panel crates (36–47, 87–91) and (63–71, 90–94) south of the panel wall's gaps; a cable reel (75–80, 84–90) against the panel wall; a panel crate (63–66, 99–111) east of the inverter gap. Three divider gaps are Ts: through the gap, then left or right round the baffle. The conveyor's flank gap turns only west (the baffle meets the wreckage). |
| **The spine** | x 50–60 | **Pump house** (y 8–36), **panel stacks** (y 46–74, flush to the conveyor), **inverter hall** (y 84–102, flush to the panel wall) and **inverter annex** (y 108–120, flush to the south edge). A band's field and flank join round the spine's free end: south of the pump house (y 36–44) and south of the panel stacks (y 74–82). The Solar Field's field and flank join through the **inverter gap** (y 102–108). |
| **Salt Works field** | 14–50, 8–44 | The north field: a salt mound (24, 20, radius 6), solar rows, the forward cluster behind an L-shaped salt-bag screen (21–23, 32–40 and 14–21, 32–33.5). The longest lines on the map cross it (§3.2). |
| **The Yard** | 32–50, 46–82 | The middle field, in front of the depot: relay A (Still), a solar row, a brine tank (36–40, 74–82) against the panel wall. |
| **Solar Field** | 14–50, 84–120 | The south field: the **socket shed** (20–26, 88–94), the West **core socket** (23, 97) and four solar rows (two more stand on the flank). Entered through the panel wall's field gap or the inverter gap. |
| **Tower flank** | 60–94 | North: the **conveyor head** (64–70, 32–44) and a salt mound (79, 21, radius 6). Middle: the **transformer** (64–70, 62–74) and the **switch house** (70–76, 74–82, against the transformer's corner). South: the **cable-drum stack** (80–88, 100–114). |
| **Wreckage** | x 80–86 and 90–94 | Tower debris in front of the breaches: blocks at x 80–86 (y 27–37, 46–56, 60–70, 70–82, 88–96) and shell fragments against the tube between the breaches (x 90–94: y 37–44, 55–60, 70–75, 86.5–90.5). A 4 m lane runs between them (x 86–90) from the Root to the conveyor and from the conveyor to the Crown; it reaches every breach. |
| **Solar rows** | in all three fields | Low cover (1.1 m): the panel rows the solar farm still has, 6–8 m long. In Mirror Flash, rows inside the lit band fold flat (§6.2). |
| **The tube** | 94–106, 23–105 | The fallen tower, lying north–south. The shell is 1 m thick and full height (the tube is 12 m tall). Inside, the tower's old floors stand as **bulkheads** at y 39, 55, 72 and 88. Each has a 2.4 m tall hatch: central (x 98.75–101.25) in three of them, and one hatch on each side (x 95–97.5 and twin) in the bulkhead at y 55. They divide the tube into five **chambers**. Each chamber has a 3–4 m **breach** in each side of the shell. |
| **Chambers** | north to south | **Root Chamber** (y 24–39, breach y 30–34, a fallen hoist frame in the middle), **Stair Chamber** (40–55, breach 45–49, the tower's stair core lying on its side across y 44.5–49.5), **Core Chamber** (56–72, breach 63–66 facing the **governor**, a 4 × 7 m housing), **Lift Chamber** (73–88, breach 79–83, the lift shaft), **Crown Chamber** (89–104, breach 94–98, the crown's drive housing). Every chamber's centre piece covers its breaches' full width, so no line runs straight across the tube from breach to breach. Diagonals through one breach, a hatch and the opposite breach are possible; they are capped by the wreckage outside. |
| **The Root** | 94–106, 8–23 | The torn base at the tube's north end. The **stump** (96–104, 8–18) runs to the north edge, so the Root has one pass (y 18–23, 5 m) in front of the tube's north **gate** (x 98–102). **Anchor blocks** (88–94 and twin, y 21–24) close the corners. |
| **The Crown** | 94–106, 104–120 | The mirror array at the tube's south end: a **hub** (radius 3 m at (100, 113)) and mirror frames on actuators (4 m tall), around the tube's south gate. Frames (91–96, 108–109.2) and (91–92.2, 113–120), and twins, close the Crown's sides; the south frame (95–105, 116–120) meets the hub and closes the south edge, so the Crown's crossing runs between the gate and the hub (y 105–110). |

**Heights.** The spine and the flank's structures are 5–8 m, baffles 3 m, the Screen 3.5 m, divider segments 3 m: none can be climbed (mantle tops out at 1.6 m). Salt mounds are 6 m tall on a 5–6 m radius; their slopes use blocking collision (no standing on them), so they block sight like the 2D check assumes. Solar rows are 1.1 m. The tube's shell is 12 m; the bulkheads' hatches are 2.4 m tall. The depot is roofed at +4; the porch returns and wing walls are 4 m. The Root's stump is 9 m.

### 2.4 How the map connects

| From → To | Route |
|---|---|
| Depot ↔ Yard | Two doors into the porch pocket, the one 4 m mouth, then the 6 m lane behind the Screen, out north or south |
| Field ↔ flank, in a band | Round the spine's free end: south of the pump house (8 m, narrowing to 4 m beside the conveyor head), south of the panel stacks (8 m, then a 4 m pass between the panel stacks and the transformer). In the Solar Field, the inverter gap (6 m), round its baffle |
| Salt Works ↔ Yard | The conveyor's field gap (x 32–38) and flank gap (x 70–76), each round its baffle |
| Yard ↔ Solar Field | The panel wall's field gap (x 40–46) and flank gap (x 64–70), each round its baffle, and the 4 m lane by the tube (x 90–94) |
| West ↔ East | Through the tube (any breach, then through the chambers and out the far breach), round the Root's pass, or round the Crown |

There are no stairs; the whole map is at ground level. Narrowest required points are 2.5 m: the bulkhead hatches. The chamber passes beside the centre pieces are 3 m; the baffle passes, the wreckage lane and the porch mouth are 3–4 m; the divider gaps are 6 m. Every route in §5 and §6.5 was also timed for a body 2.4 m wide (a 1.2 m radius instead of the capsule's 0.42 m). The routes stay the same and grow only by the corners: from the porch mouth, the core takes 17.3 s instead of 15.8 s and the Root 16.7 s instead of 16.0 s, and the carry takes 18 s instead of 16.7 s. No route depends on a gap under 2.4 m.

---

## 3. Sightlines

### 3.1 Check results

`saltreach.py --check` (0.5 m grid, 720 rays per point, 0.42 m capsule inset; a result within 1 m of the cap fails). The zone includes the tube, the Root, the Crown and the depots, so lines through breaches, gates and doors are tested.

| Check | Still | Mirror Flash | Longest line |
|---|---|---|---|
| The flat and the tube (0) | 52.9 m | 52.9 m (geometry) | From the Salt Works field's west edge, past the mound, to the gap south of the pump house (S1) |
| Openness | 4.4% | 4.4% | Share of all sight rays, from every standable point, that run 30 m or more (v0.1: 1.5%). In the three fields alone it is about 7%; on the tower flank about 2% |
| Spawn screening | none | none | No clear line from outside the depot's damage zone to its spawn points **or to its baffle gap** |

The Mirror Flash number is geometry only: the lit band cuts lines further (§6.3). `--check` now prints the openness figure for every map. For comparison, Cinder Yard's ground is 0.4%: it is a close-range map.

**Also checked (scratch tools, not part of `--check`):**
- **Spawn doors.** The doors are seen from about 30 m at most, both from the far side of the Screen at steep angles through the mouth, and the porch mouth from about 22 m. Every one of those viewers is inside the damage zone. No standable point inside the depot sees the team's own socket.
- **Connectivity.** All walkable ground is one piece. With a 1.2 m radius (a 2.4 m wide pinch) it is still one piece outside the depots, and the timed routes keep their shape (§2.4).
- **Fixes from the v0.1 review kept:** the Stair Chamber's stair core now covers its breaches fully (y 44.5–49.5), so no line runs straight across the tube at the Stair Chamber. The Crown's west mirror frames (x 91) now close the Crown's side down to the south edge, so there is no lane south of the Crown.

**How long the lines are.** About 73% of standable points on the flat have a line of 30 m or more, and 6% have one of 45 m or more. The forward cluster's L screen trimmed the Salt Works (7.6% of its rays reach 30 m, against 10.1% before), so the Solar Field (9.8%) is now the most open field, though the single longest line (S1) is still in the Salt Works. The long lines are in the fields:
- **Salt Works:** the whole field sees across to the pump-house gap, 48–53 m.
- **The Yard:** from the conveyor's south face down to the panel stacks' south end, 49 m; the field is 18 m wide, so it is a long north–south lane.
- **Solar Field:** a 36 m square with only low cover inside, so every point sees most of it. Next to it, the flank line S5 reaches 47 m through the panel wall's flank gap.
- **Out of the tube:** 47–52 m from the breaches across the far half's flank.

The tower flank is mid-range (most lines 15–35 m), and the tube is close range: the longest line that stays inside is 31 m, from the Core Chamber through one side hatch into the Stair Chamber.

### 3.2 Key sightlines

| # | Sightline | Length | State | Notes and counters |
|---|---|---|---|---|
| S1 | The Salt Works field, from its west edge past the mound to the gap south of the pump house | 53 m | Both; cut while band N is lit | The longest line. It watches the north band's crossing from field to flank. The mound and the solar rows give the crossing cover. |
| S2 | From inside the Root Chamber, out of its east breach, across the East Salt Works flank | 52 m | Both; cut while band N is lit | The tube looks out as well as in: a player in a breach controls a wedge of the far half's flank. The wreckage limits the wedge. |
| S3 | From the lane north of the porch, across the Yard to the panel stacks' south end | 49 m | Both; cut while band M is lit | The depot's flank, north–south. The Screen hides the porch from it. |
| S4 | From the West Salt Works flank through the tube's north gate and the Root Chamber, out of the east Root breach to the East conveyor | 49 m | Both; cut while band N is lit | The northern crossing's lane. The stump stops anything further north. |
| S5 | From the transformer's south face through the panel wall's flank gap down the Solar Field's flank | 47 m | Both; cut while band S is lit | Covers the south route to the Crown. |

---

## 4. Spawns

### 4.1 Relay and Core Rush (respawn)

- **Home spawn:** 12 points in the depot, behind the baffle and return screen. Always valid.
- **Damage zone:** the depot, its porch pocket, the lane behind the Screen and both of the lane's ends (x 14–32, y 46–82). Enemies inside get a 3 s warning, then rising damage. Nobody outside it sees the doors, the pocket or the mouth. The lane itself is seen from the Salt Works through the conveyor's field gap, at up to 40 m, but a player there can't see the mouth.
- **Forward cluster** (scored as on Tidewall, TIDEWALL.md §4.1): **Salt Works** (4 points at 15–20, 34–39), behind an L-shaped salt-bag screen. It is seen from 36 m at most (it has one 4 m exit, 9 m from the conveyor's field gap), from the Yard's north-east corner through the conveyor's field gap, and it lies in band N. v0.2's second cluster, south of the porch, was 7 s from spawn and inside the damage zone, so v0.3 drops it.
- **Relay:** owning your home relay (A for West, C for East) adds a 4-point cluster beside it. B never adds spawns.
- **Core Rush:** the forward cluster switches off while an enemy carrier is within 25 m of your socket.
- **Spawn protection:** 1.5 s, as on Tidewall.

### 4.2 Why the porch is shaped this way

Cinder Yard's review found its spawn doors watchable from 30–48 m. On a long-range map that would be worse, so both doors open into a closed porch pocket with one mouth, and v0.2 adds the **Screen**, a salt-bag wall 6 m in front of the mouth. Lines reach the doors only at steep angles through the mouth, from about 30 m at most, and the mouth itself from about 22 m, all from inside the damage zone. The mouth opens into the lane behind the Screen, which has two exits (north into the Yard, south-east round the Screen's end), so one player can't hold both. The lane and both its ends are inside the damage zone. The cost is about 1.5 s on every route out of the depot.

---

## 5. Objectives by mode

### 5.1 Relay (6v6, first to 200; relays relocate at the Shift)

| Relay | Still | Mirror Flash |
|---|---|---|
| **A** (West home) | The Yard (46, 64) | The never-lit strip between bands M and S, beside the switch house (66, 78) |
| **B** (centre) | Core Chamber, north of the governor (100, 58) | The Root's pass, in front of the tube's north gate (100, 20.5) |
| **C** (East home) | (154, 64) | (134, 78) |

- **Timing, Still:** a team reaches its own home relay in 10 s and the enemy's in about 30 s. Both teams reach B in 20.5 s, through any breach.
- **Timing, Mirror Flash:** A and C move about 24 m forward, onto the tower flank, so the home relay takes about 13.5 s and the enemy's about 26.5 s. B moves to the Root, which both teams reach in 21 s. It is seen from 43 m at most.
- **Why A and C are home relays:** this is a large map, so a team's home relay is a base to hold, and the fight for the third point decides the match. In Still that point is B, in the tube's close quarters. In Mirror Flash it moves into the open at the Root, and A and C move forward onto the flank, into the strip between bands M and S (y 74–84), so the glare never holds on them. The band does sweep across them for about 3.3 s on each move between M and S (about 6.7 s per 120 s cycle); a relay under a sweeping band can still be captured and contested, since the glare only hides. The strip is not a lane across the half: the Screen, the brine tank and the switch house break it.
- **Why B goes to the Root:** in Still the Salt Works holds no objective, so the long-range north field is off the objective path for half the match. In Mirror Flash, B at the Root pulls both teams north through it. The relay itself sits in the Root's pass, never lit, where the stump and the anchor blocks keep lines to it under 43 m; the field's 53 m lines cover the approach, not the point.
- **Score, trigger and relocation timing** as on Tidewall (TIDEWALL.md §5.2): the warning comes at 100 points or half time; the old relays lock at T 0; the new relays go live and neutral at T+10 s.

### 5.2 Core Rush (6v6)

- **Core:** spawns in the Core Chamber at (100, 58). Both teams reach it in about 20.5 s. A teammate's core marker is always visible; the carrier is marked to everyone, including through glare.
- **Sockets:** each team's socket is in its own Solar Field, at (23, 97) and (177, 97), just south of the socket shed, 33 m south of the porch mouth and out of line with the depot. Defenders reach their own socket in about 14 s from spawn. The Solar Field has two ways in: the panel wall's field gap from the Yard, and the inverter gap from the flank. A team scores by carrying the core into the **enemy** socket.
- **Carry:** the carrier moves at 90% speed and can't mantle. From the core to the enemy socket is about 99 m of path, about 16.7 s (18 s for a 2.4 m wide body). That is long, and it is meant to be: the carry crosses the open half under long lines, and teammates have to escort it.
- **Carry routes:** out of an east breach, round the panel stacks' south end into the enemy Yard, then through the panel wall's field gap into the Solar Field; or down the flank (through the flank gap or the lane by the tube), then west through the inverter gap and round its baffle to the socket. In Mirror Flash the carrier can wait for the glare and cross under it: the marker shows through the glare, but the pawn does not.
- **Shift trigger:** 20 s warning when either team reaches half the score limit or half the time passes.
- **Reset:** a dropped core returns to the Core Chamber after 15 s untouched.

---

## 6. Mirror Flash

### 6.1 Sequence (respawn modes)

| Time | Event | Players see and hear |
|---|---|---|
| T−20 s | Warning | The Crown's actuators groan; the mirrors start to stand up. HUD banner "MIRROR FLASH IN 20". In Relay, new relay positions appear as ghost markers. |
| T−10 s | Band marked | Amber light outlines band M's edges on the salt. |
| T 0 | Flash | Band M lights. Old relays lock. |
| T+10 s | New relays live | Relay mode only. |
| T+25 s | Next band marked | Band N's edges light amber; a chime sounds. |
| T+30 s | Sweep | The glare slides from M to N over 5 s (6 m/s), then holds N. |

After the flash the band follows a 120 s cycle: **M → N → M → S → M →** … The first hold of M lasts 30 s (T 0 to T+30 s); after that each position is held for 25 s with a 5 s sweep between, and each move is marked 5 s before it starts. The cycle is fixed and shown on the HUD's minimap, so the glare is a timing to learn, not a surprise.

| Band | y range | What it covers |
|---|---|---|
| **N** | 24–44 | The Salt Works field's south half (S1's far end, four solar rows, the north forward cluster), the pump-house gap, the conveyor head |
| **M** | 54–74 | The Yard (relay A in Still, one solar row), the Screen, the porch mouth, the transformer, one flank row |
| **S** | 84–104 | The Solar Field's north half (the socket shed, the sockets, two solar rows), the panel-wall baffles |

The strips y 8–24 (the Root's pass and Mirror Flash relay B), 44–54 (the conveyor), 74–84 (the panel wall and the Mirror Flash relays A and C) and 104–120 (the Crown) are never held. The band crosses the two middle strips while it sweeps between positions. A solar row folds while any part of it is inside the band, so the row at (69, 22–28), which straddles band N's edge, folds with band N.

### 6.2 What the glare does

- **It hides.** The glare cuts lines that pass through it (§6.3). A lit band is a moving wall across the half: lines can't cross it, and inside it fights are close range.
- **It removes low cover.** Solar panel rows inside the lit band fold flat over 2 s and stand again when the band leaves. Players behind a row in the band lose it.
- **It doesn't enter the tube, the depots, the Root or the Crown.** The tube's shell shades its inside. The bands run from x 14 to the shell (and twin).
- **It doesn't hurt.** No damage, no blindness effect beyond the visual: the rule is about what can be seen, not a punishment for standing in it.

### 6.3 Glare rules (server-enforced)

The glare is a gameplay volume first and a visual second (DESIGN.md §3.3), handled exactly like Glasshouse's mist (GLASSHOUSE.md §6.3):
- **The volume:** the lit band, full height. It slides during a sweep.
- **Visual:** a bright analytic volume, identical on every tier, that whites out a target at **8 m** of path through it. Exposure and bloom are clamped (§8), so no tier or setting sees further.
- **Server culling:** for each viewer and target, the server measures the path through the lit band from the viewer's eye to the target's head, chest and feet, and uses the **shortest**. Over 12 m, the target is not replicated; it is restored below 11 m. Predicted positions are used for both the target and the band, so a sweeping band never pops a player in late.
- **Exceptions:**
  - Teammates are always replicated.
  - The Core Rush carrier's marker is always sent.
  - A shooter who damages a viewer is replicated to that viewer for 2 s.
  - Sounds of culled targets play as positional events.
- **Thermal optic:** no effect. Glare is light, not fog, so the thermal sight doesn't see through it. This keeps Saltreach's Shift different from Glasshouse's.
- **Cost:** 12 players means at most 72 enemy pairs per tick, against one moving box: cheap. Profile the churn while the band sweeps.

### 6.4 How routes change

| Route | Still | Mirror Flash | Net effect |
|---|---|---|---|
| The fields' long lines | Open to 53 m lines | Cut where they cross the lit band; the band covers each field's half for 25–30 s at a time | Each field's north–south lines are cut in turn; the east–west lines inside an unlit part of a field stay open. |
| The band you're in | — | Close range, no low cover | A way to cross a field unseen from range, at the cost of close fights inside it. |
| The tube | The close-range centre, relay B, the core | Unchanged; the shaded crossing | Its inside is never lit, but the Root, Core and Crown breaches open into bands N, M and S; only the Stair and Lift breaches open into strips the band only sweeps. |
| The Crown and the Root | Long open crossings | Never lit; relay B is at the Root | The north becomes the centre fight in Relay. |

### 6.5 Timings from spawn (sprint, ideal path)

| Route (West spawn) | Time |
|---|---|
| Out of the depot (spawn point → porch mouth) | about 5 s |
| To your forward cluster | 11.5 s (Salt Works) |
| To your own socket (Core Rush) | 14 s |
| To relay A, Still (46, 64) | 10 s (West); about 30 s for East |
| To relay A, Mirror Flash (66, 78) | 13.5 s (West); about 26.5 s for East |
| To the tube's breaches | 18.5–20 s |
| To the core or relay B, Still | 20.5 s (both teams) |
| To relay B, Mirror Flash (the Root) | 21 s (both teams) |
| To the Crown's crossing | about 20 s |
| Carrying the core to the enemy socket | about 16.7 s (99 m at 90% speed) |
| To the enemy depot's door | about 36 s |

Path lengths measured on a 0.25 m grid round every solid, at 6.6 m/s, for the 0.42 m capsule. §2.4 gives the same routes for a 2.4 m wide body.

---

## 7. Blockout guide

### 7.1 Metrics

Same as TIDEWALL.md §7.1. Map-specific: fields 18–36 m across; the spine 10 m wide, 28–36 m long; divider gaps 6 m, baffle passes 3–4 m; dividers 2 m thick and 3 m tall; the tube 12 m across with a 1 m shell, 10 m inside, bulkhead hatches 2.5 × 2.4 m; breaches 3–4 m wide and full height.

### 7.2 Build order (M3 graybox)

1. **Skeleton:** the flat, the depots, the tube with its bulkheads and breaches, the Root and the Crown. Walk every route in §6.5.
2. **Sight blockers:** the spine, the dividers and their baffles, the Screen, the flank's structures and wreckage, the mounds, the tube's centre pieces. Check every line in §3 with a debug trace.
3. **Shift actors:** the glare volume (one replicated box and a cycle time drive both the visual and the server's culling), the Crown's mirrors, and the folding panel rows, all driven by the Shift controller (`ASGShiftDirector`).
4. **Glare culling:** the server-side relevancy rule in §6.3. Share Glasshouse's mist code: it is the same rule with a different volume.
5. **Mode data:** relay positions per state, core and sockets, the band cycle in data assets.
6. **Navigation:** bots treat the lit band as low visibility and time their crossings to the cycle.
7. **Playtest, then art.** The fallen tower, the Root and the Crown are original landmark assets (DESIGN.md §7).

**Level structure:** one persistent level with One File Per Actor, plus Still and Flash lighting scenarios.

### 7.3 Readability

- The West half is dressed with orange crawlers and signage; the East with teal. The depots take their team's colour.
- The north (Salt Works) is white mounds, rusted tanks and conveyors; the south (Solar Field) is blue-black panels and the grey inverter hall and annex. The spine's structures carry big painted numbers on their field faces.
- The fallen tower is the landmark from everywhere: its shell rises above every structure on the flat. The Crown's mirrors flash in the low sun before the Shift as a tell.
- Glare bands are outlined in amber on the ground 5 s before they light, and the cycle is on the minimap.

### 7.4 Landfall (later)

DESIGN.md lists Saltreach for the future 16v16 Landfall mode with light vehicles. The flat north of y 8, out of bounds for 6v6, is kept clear of anything that would stop it opening later: vehicle lanes and more objectives go there. Nothing in this layout depends on that.

---

## 8. Mobile and tvOS notes

Collision, cover, sightlines, glare culling and Shift timing are **identical on every tier** (DESIGN.md §3.4).

| Topic | Mobile (A15+) and TV (Apple TV 4K) |
|---|---|
| **The white flat** | Auto-exposure is fixed per scenario (no eye adaptation), and the salt's albedo is kept below 0.8, so players stay readable against it on every display. Player outlines use the standard team rim light. |
| **Glare** | The same analytic volume on every tier, opaque at 8 m of path. Bloom is clamped and identical everywhere; the server's culling, not the visual, decides what is hidden. |
| **Draw distance** | Lines stop at 53 m, but the sky and the tube are visible from everywhere. HLOD per band and per half; the tube's interior is its own cell. Budget ≤ 1,200 draw calls in view on A15, measured in M3. |
| **Lighting** | Baked Still and Flash scenarios; the moving band is a volume, not a light. |
| **Visibility-parity reference spots** | 1. A player at S1's far end (53 m) against the white salt. 2. A player at the edge of the lit band. 3. A player inside a breach against the tube's dark interior. 4. A player against the Crown's mirrors. |
| **Touch** | Interaction areas for relays, core and sockets are 1.5 m wider for touch. Aim assist ranges are tuned to the 53 m lines. |
| **tvOS** | Controller only; no tvOS-specific geometry. |

---

## 9. Telemetry and playtest questions

Collect per state: kills by range band (under 10 m, 10–30 m, 30–55 m), time in the tube, crossing routes, relay hold times, core carry routes and times, kills inside the lit band, and kills just outside it.

1. Is the map long-range in play? If fewer than 30% of kills in the fields are over 30 m, thin the solar rows first; if the fields are too exposed to cross (more than 40% of deaths there come from over 30 m with no return fire), add rows.
2. Is the tube a meat grinder? If more than 40% of Still deaths are inside it, widen the breaches to 5 m.
3. Does anyone sit in the lit band? If kills inside it are rare, it is only a wall; consider narrowing it to 15 m so it is crossed, not avoided.
4. Is the Mirror Flash relay B at the Root too easy to hold from the tube's north gate? If one team holds it for more than 70% of the state, move it 4 m west or east of the gate's line.
5. Is the Core Rush carry (16.7 s) too hard to finish? If fewer than one carry in four scores, widen the inverter gap to 8 m, and check the cap.
6. Do spawn exits get camped at the Screen's two ends? If deaths within 5 s of spawning are over 10%, widen the lane behind the Screen to 8 m.
7. Is the Salt Works used? If less than 15% of time alive in Still is spent north of the conveyor, add a Still objective there (a Core Rush core spawn at the Root, alternating with the Core Chamber).
8. Do players die at the forward cluster's exit? If more than 10% of spawns there die within 3 s, open a second exit on the screen's north side and check the cap. Log Mirror Flash relay B hold times by team from the first playtest.
9. Does either team win more fights at the conveyor's flank gap (the one-handed corner)? If one side's win rate there differs by more than 5 points, open a second pass east of the baffle. Shortening the baffle by 2 m fails the sightline check (54.8 m), so the pass needs a new blocker beside it.

---

## 10. Originality

Salt flats and fallen megastructures both appear in other games, so Saltreach's identity rests on what is specific to it: a Stormglass tower lying across a half-dismantled solar farm, its hollow chambers formed from the tower's own floors, and a Shift in which the tower's last mirrors sweep a band of glare across the flat on a fixed cycle. No existing map was used as a model. Keep the tube, the Crown and the glare cycle prominent in art and marketing. Before public use, run the name check in DESIGN.md §5.
