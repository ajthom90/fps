# Tidewall: Level Design Document v0.5

> Map 1 of 8 and the vertical-slice map (DESIGN.md §5.1, §6 M1). Modes: **Skirmish, Relay, Groundstrike**. Shift: **Turbine Surge**. Status: **paper design, ready for graybox.** Every number here is a blockout starting value that playtests will change. Where this conflicts with DESIGN.md, DESIGN.md wins. v0.2 and v0.3 apply two rounds of independent review. v0.4 adds the Annex dock doors and resizes the Winch Stair tower after graybox route measurements. v0.5 adds the map's first crew station, the South Door chain (§11; DESIGN.md §4.2 pillar 5). The station is built in the graybox and §11.4 holds its measured timings.

---

## 1. Summary

A medium three-lane map set on a section of a working sea wall. The ocean lies to the north and the drowned city to the south. Two teams start at opposite ends of the wall (West: **Gatehouse**, East: **Intake**). The three lanes run along the wall, one above the other:

| Lane | Level | Space | Fight range | Role |
|---|---|---|---|---|
| **Upper: Gantry** | +7 m catwalks, with a −2 m container dock underneath | Open air, ocean side | 15–53 m | Long sightlines and the marksman lane. The dock below is a close-range route to the enemy Winch. |
| **Mid: Pump Hall** | 0 m hall floor (+3.5 m gallery after the Shift) | Indoor, 60 × 28 m | 5–40 m | Close quarters, the main fight in Calm |
| **Lower: Spillway** | −4 m tunnels and an open outfall basin | Covered tunnels, open basin | 8–54 m | Flank lane: fast in Calm, slow in Surge |

The map is **mirrored** across its north–south centre line, so West and East are equal in Skirmish and Relay. Groundstrike uses the same geometry with defenders in the East.

**The crew station, in one line:** any player can shut or reopen the hall's South Door by hand, cutting or restoring the centre link between the middle and lower lanes (§11).

**The Shift, in one line:** Turbine Surge seals the two hall Main Doors, opens the turbine gallery above the hall floor, floods the spillway to waist height and lowers a gantry bridge across the basin. Mid moves **up**, and the flank becomes a choice between **slow and hidden** (wading) or **fast and exposed** (ledges and bridge).

---

## 2. Layout

### 2.1 Diagrams

The diagrams are generated from one table of blockout shapes in [`tidewall/make_diagrams.py`](tidewall/make_diagrams.py). Change the table and rerun the script; `--check` measures the longest clear sightline in every zone against the 55 m cap and confirms the spawns are screened (§3). It takes about fifteen minutes.

**Calm (before the Shift):**

![Tidewall top-down, Calm](tidewall/tidewall-calm.svg)

**Surge (after Turbine Surge):**

![Tidewall top-down, Surge](tidewall/tidewall-surge.svg)

**Cross-section through the centre line:**

![Tidewall cross-section](tidewall/tidewall-section.svg)

### 2.2 Coordinates and footprint

- Map space is in metres. **x** runs west to east (0–140) and **y** runs north (ocean) to south (city) (0–80). In Unreal, 1 m = 100 uu, and the origin is the north-west corner at hall-floor height (z = 0).
- Playable footprint: **140 × 80 m**. Walkable heights are −4 (tunnel and basin floor), −2.5 (tunnel ledges), −2 (dock), −1.5 (sluice rooms), −1 (bridge), 0 (ground and hall), +3.5 (mezzanines and gallery) and +7 (catwalks and crane deck). The hall roof is at +12 m.
- Spawn edge to spawn edge is 108 m, or about 110 m of running by the shortest lane.
- **Mirror line:** x = 70. Each west-side shape at x has an east twin at 140 − x − width.

### 2.3 Areas and callouts

Callouts are named so a player can say them in one breath. West names are listed; the east twin uses the same name with "East" (for example "East Winch").

| Callout | Where (x, y) | Level | What it is |
|---|---|---|---|
| **Gatehouse** / **Intake** | 0–16, 22–58 | 0 | Spawn: a roofed loading hall (§4.1). Exits: Gatehouse Stair (up), dock steps, the Annex door passage (16–20, 36–42), and the Culvert Stair (down). Inside, a baffle wall (9–10.5, y 24–56) with a 2 m gap facing the Annex door, plus a return screen behind the gap (6–7.5, 35–45), keeps the spawn points (x < 6) out of sight. |
| **Gatehouse Stair** | 12–15, 12–24.5 | 0 → +7 | Straight stair, two 5.5 m flights with a landing, starting 2.5 m inside the spawn hall and arriving on the catwalk. |
| **Catwalk** | 10–62, 9–12 | +7 | 3 m walkway along the ocean face. Opaque steel floor that blocks bullets; 1.0 m solid parapets. |
| **Winch House** | 34–42, 3–9 | +7 | Room on the seaward side of the catwalk, with a door to the catwalk and a window facing the Apron. |
| **Winch Stair** | 42–48, 0.5–9 | −2 → +7 | Stair tower from the dock to the Winch House: three 3 m flights of 3 m rise, switching back, with 1.65 m landings. A 2 m door (y 3.25–5.25) joins the top landing to the Winch House; a parapet guards the landing's open edge over flight 2. |
| **Apron** | 34–44, 12–18 | +7 | Platform on the landward side of the catwalk opposite the Winch House: one 2 m crate stack and one low-cover piece. Holds the Calm relay and, in the East, the Groundstrike Winch site. |
| **Mezz Stair** | 28–31, 12–22 | +3.5 → +7 | Outdoor stair from the Annex Mezz up to the catwalk beside the Apron. |
| **Dock** | 16–124, 0–20 | −2 | Container yard under the catwalks: one-high (2.6 m) and two-high (5.2 m) stacks, none tall enough to see over a parapet. |
| **Dock steps** | 16–19, 20–28 | 0 → −2 | A door in the spawn's east wall (y 26–28) opens onto a landing; the steps then run north into the dock. |
| **Rail Buffers** | 58–60, 0–20 | −2 to +10 | Massive buffer towers at the end of the crane rails: a wall across the dock and the upper level with two gaps, the catwalk itself (+7, y 9–12) and a 3 m dock passage (−2, y 12–15). A 2 m screen fills the gap above the dock passage at +7. They break the long upper lines. |
| **Crane Deck** | 62–78, 2–17 | +7 | Centre platform under a portal crane. The solid **crane machinery house** (64–76, 7–13) splits it into a seaward path and a landward path. |
| **Crane Pit** | 64–76, 9–16 | −2 | Solid machinery under the deck. Dock traffic passes north or south of it. |
| **North Stairs** | 61–68.5 and 71.5–79, 17–24 | +7 → +3.5 → 0 | Two mirrored switchbacks, flights running east–west. West side: the upper flight (63–68.5, 17–20) runs west from the Crane Deck down to the **+3.5 landing** (61–63, 17–24), which has a door into the turbine gallery (shuttered in Calm). The lower flight (63–68.5, 20.5–23.5) runs back east to the 0 m **foyer** (68–72, 20–24) outside the North Door, shared by both sides and walled off from the dock. Both upper flights start from a +7 **top landing** (68.5–71.5, 17–20) on the Crane Deck's south edge. |
| **Annex** | 20–40, 20–52 | 0 and +3.5 | Each team's two-storey connector between spawn and hall. The **Annex dock door** (x 20.5–24.5 in the north wall) opens onto steps (y 16.5–20) down to the dock, beside the spawn's own dock steps. A full-height loading counter (29–31, 30–46) stops lines from the hall through the Main Door into the Annex and spawn passage. The **Mezz** (22–40, 22–34, +3.5) leads up to the catwalk and, after the Shift, into the gallery. |
| **Pump Hall** | 40–100, 24–52 | 0 | The central hall. Four turbine drums (6 m wide, 5 m tall) at x = 50, 60, 80 and 90 on y = 38. **Pipe banks** (full-height) stand in the aisles at x 54–57 and 65–66.5 (and their mirrors). The **Plaza** (66.5–73.5, 36–40 and the space south of it) is entered from each side through a 3 m opening (y 36.5–39.5) reached by a 2 m lane between the inner drum and the pipe bank, and from the south aisle. A wall with the Main Door in it separates hall and Annex. A 1 m console (68–72) sits south of the Plaza with 1.5 m lanes either side. |
| **Main Doors** | x = 40 and x = 100, y 35–41 | 0 | 6 m blast doors from each Annex into the hall. **Open in Calm, sealed in Surge.** |
| **North Door / South Door** | 68–72, at y = 24 and y = 52 | 0 | 4 m doors in the middle of the hall's long walls. The North Door is always open. The South Door is open by default and is the map's **crew station**: players can close and reopen it by hand (§11). |
| **Turbine Gallery** | 40–100, 24–27.4 | +3.5 | 3.4 m walkway along the inside of the hall's north wall. **Shuttered in Calm** (seen from the floor as a closed walkway; nothing can be seen or shot through it), **open in Surge.** Two staggered, overlapping duct housings on each side (x 46 and 50) make a chicane with 1.6 m lanes. Entrances: both Mezzes, both North Stairs landings, and the two gallery stairs into the Booth. |
| **Booth** | 66–74, 24–30 | +3.5 | The widened centre of the gallery, overlooking the Plaza. Two 3.5 m-wide **gallery stairs** (66.5–70 and 70–73.5, y 30–35.5) climb into it side by side from the Plaza, gated shut in Calm. |
| **Basin Rim** | 52–88, 52–56 | 0 | Walkway along the basin's north edge, outside the South Door. Full-height pump housings (60–62 × 52–54, 66–74 × 54–56 and mirror) break the line along it. Two **basin stairs** (54–57 and 83–86, y 56–64, with a landing) drop to the basin floor. |
| **Rim Passage** | 42–52, 53–56 | 0 → −1.5 | Ramp from the Rim to the Sluice Room. |
| **Sluice Room** | 28–42, 52–62 | −1.5 | Dry control room. Ways in: Annex stair (32–36, 48–52), Rim Passage, and a stair (36–40, 62–65) down to the **Sluice Landing** (36–40, 65–67, −2.5) on the channel's north side, with steps into the channel. |
| **Spillway** (tunnel) | 14–32 × 62–72, then 32–52 × 65–75 | −4 | Covered tunnel in two offset segments with a 3.8 m ceiling. Each has an 8 m channel and a 2 m **Ledge** at −2.5 m along the south wall. Culvert pillars every 6 m stand in the channel beside the Ledge (they never narrow the Ledge), and an old **gate post** (43–44.5, 67–73) that reaches from the Ledge wall into the channel, leaving waders a 2 m lane on the north side, and a full-height pier (14–15, 62–70) so the Culvert Landing opens onto the Ledge only. A **Ledge jog** walkway (31–34, 70–75, −2.5) links the two segments' Ledges, so the Ledge is continuous. |
| **Culvert Stair** | 10–14, 58–62 | 0 → −2.5 | Spawn exit down to the **Culvert Landing** (10–14, 62–72, −2.5), which joins the Ledge directly (steps from the Ledge lead down into the channel). The dry route needs no mantle. |
| **Basin** | 52–88, 56–80 | −4 | Open-sky outfall basin. Four 1.2 m concrete **baffles** give low cover in Calm. |
| **Valve Tower** | 68–72, 60–80 | −4 to +6 | Solid tower in the middle of the basin and the lower lane's landmark. It splits the basin floor into west and east halves, joined only by the 4 m strip along the Rim (y 56–60). |
| **Bridge** | 52–88, 72.3–75.7 | −1 | Gantry bridge. **Stowed overhead in Calm; lowered in Surge.** It joins the two tunnel Ledges via 5 m end ramps and passes through a gate in the Valve Tower, where two staggered, overlapping 1 m hoist housings make a chicane with 1.6 m lanes. |

### 2.4 How the lanes connect

Every lane change a team needs is on its own side, so a team can rotate without crossing the centre. The centre adds the North Stairs and the South Door to Rim link, which anyone can use, and which anyone can shut (§11).

| From → To | Own-side link | Centre link |
|---|---|---|
| Upper ↔ Mid | Mezz Stair (+3.5 ↔ +7) | North Stairs (Crane Deck ↔ North Door foyer; landing ↔ gallery in Surge) |
| Mid ↔ Lower | Annex stair → Sluice Room → Sluice Landing; or spawn → Culvert Stair → Ledge | South Door → Rim → basin stairs, or Rim → Rim Passage → Sluice Room |
| Mid ↔ Dock | Annex dock door, or spawn → dock steps | none |
| Upper ↔ Dock | Winch Stair | none (the dock crosses the centre on its own, through the buffer passage and around the Crane Pit) |
| Spawn ↔ all | Gatehouse Stair, dock steps, Annex, Culvert Stair | — |

No route needs a jump. Every required traversal is a stair, ramp or door, and all stairs are at least 3 m wide, as switchbacks or straight flights with landings; there are no spirals. Mantles are optional shortcuts (§6.3), which keeps touch, controller and bot movement equal.

---

## 3. Sightlines

Ranges use the DESIGN.md weapon classes: CQ < 10 m, mid 10–30 m, long 30–55 m. **No sightline is longer than 55 m.** `make_diagrams.py --check` tests pairs of walkable points in each zone and reports the longest clear line:

| Zone | Longest clear line | Where |
|---|---|---|
| Upper (+7) | 54 m | Gatehouse Stair top to the crane machinery house |
| Dock (−2) | 48 m | West dock to the buffer passage |
| Ground (0): spawn, Annex, spawn passage and hall, Main Doors open | 53 m | North aisle through the East Main Door into the East Annex |
| Rim, Rim Passages and Sluice Rooms (0 / −1.5) | 50 m | Rim to the far Sluice Room |
| Gallery and Mezzes (+3.5, Surge) | 44 m | Duct chicane to duct chicane, through the Booth |
| Spillway, Culvert Landing and Basin (−4) | 53 m | West tunnel to the Valve Tower |
| Ledges and Bridge (Surge) | 40 m | Ledge to the Valve Tower gate |
| Spawn screening | none | No clear line from anywhere outside a spawn hall to its spawn points |

The check samples a 0.5 m grid, 0.42 m (one capsule radius) in from every wall, and tests the longest candidate lines first.

The check is 2D: it ignores lines between levels (for example from the Rim down into the basin). Those are listed below.

| # | Key sightline | Length | State | Notes and counters |
|---|---|---|---|---|
| S1 | Catwalk: Gatehouse Stair top → crane machinery house | 51–54 m | Both | The marksman lane. The crane machinery house stops it at the centre and the Rail Buffers screen the deck paths, so it never reaches the enemy half. Counters: the Winch House and Apron cover, smoke, and the dock route underneath. |
| S2 | East end of the Crane Deck, through the catwalk gap in the buffers → enemy Apron | 18 m | Both | Whoever holds the deck's east end pressures the enemy's upper relay or the Winch site. Both centre approaches to the Winch site pass through this 3 m catwalk gap, so watch for defender bias (§9). |
| S3 | Main Door → hall diagonals | up to 40 m | Calm | Drums and pipe banks break the hall into 15–25 m pockets around the Plaza. |
| S4 | Rim → into the basin | 22–25 m, 4 m above | Both | Height advantage over the basin floor. In Surge it also covers the bridge ends. |
| S5 | Tunnel segment, end to end | 17–18 m | Both | In Surge the Ledge is single-file, so holding it is strong; the culvert pillars give waders cover from it. |
| S6 | Gallery chicane to Booth | 14 m | Surge | Elevated walkway; the chicanes stop a Mezz-to-Mezz line. |
| S7 | Gallery and Booth → hall floor | 5–36 m, 3.5 m above | Surge | Height advantage over the floor. The two gallery stairs let Plaza players push straight up into the Booth. |
| S8 | Ledge → Bridge → Valve Tower gate | 36–40 m | Surge | Fast but exposed, and exposed again to the Rim from above. |

**Annex dock door.** The 2D check tests each level on its own, so it misses lines from the dock up through the Annex dock door. Checked separately (dock, door and Annex as one zone): the longest is about 51 m, from the sea wall to the Annex's south wall. It is under the cap but runs into a team's Annex, so watch it in playtests.

**South Door (§11).** The 2D check treats the hall and the Rim as separate zones, so it never tests a line through the South Door. Checked separately, as for the Annex dock door (hall, door and Rim as one zone, same grid): the longest is about 43 m, from the Rim just outside the door to the hall's north-east corner. Shutting the door only removes lines.

**Spawns are blind:** no line from any enemy-reachable spot sees into a spawn hall (§4.1).

**Peek side.** On a mirrored map one team gets right-hand corners where the other gets left-hand ones, and a right-handed weapon model favours one side slightly. The key corners (Main Doors, Mezz exits, the tunnel jog, the gallery chicanes) are therefore built as **double-sided** doorways or jogs that can be taken from either side.

---

## 4. Spawns

### 4.1 Skirmish and Relay (respawn)

- **Home spawn** (Gatehouse / Intake): 12 spawn points inside a **roofed loading hall**, behind a baffle wall and return screen (x < 6). The **damage zone** (below) covers the hall and its exit stairs and passages. The sightline check confirms that no line from outside the damage zone reaches the spawn points. The home spawn is always valid.
- **Enemies in the damage zone** (spawn hall, Annex passage, dock-steps landing, Gatehouse Stair, Culvert Stair) get a 3 s warning, then take rising damage. This stops spawn camping without one-way doors, which would trap the home team.
- **Annex dock door** (v0.4): deliberately outside the damage zone, though its steps start 1.5 m from the dock steps. It is an enemy way into the Annex in both states (the only ground-level one in Surge), so the Annex and Dock forward clusters rely on the scoring rules below to switch off when enemies come through it.
- **Forward clusters**, used only when they score as safe: **Annex** (6 points on the Annex ground floor) and **Dock** (4 points at x 18–28, under the opaque catwalk).
- **Scoring** (per point): no enemy within 18 m; no enemy line of sight; no teammate killed within 10 m in the last 5 s; bonus for being near living teammates. Ties go to Home.
- **No spawn flip in Skirmish.** Spawns never move into the enemy half (x > 70 for West). If both forward clusters fail, everyone uses Home.
- **Relay:** owning your home-side relay adds a 4-point cluster beside it. The centre relay never adds spawns.
- **Spawn protection:** 1.5 s of invulnerability that ends when the player fires or moves 3 m.

### 4.2 Groundstrike

- **Attackers:** West, behind the Gatehouse baffle (x 0–6). One attacker spawns holding the storm core; it can be passed or dropped.
- **Defenders:** East, behind the Intake baffle (x 134–140).
- **Pre-round barrier:** 10 s, dropping for both teams at once. Both spawns are the same depth, so both teams can reach the Plaza in about 13 s; defenders reach the Sluice site in about 7 s and the Winch site in about 9 s.

---

## 5. Objectives by mode

### 5.1 Skirmish (6v6, first to 75)

There are no objectives. Fights concentrate where the lanes meet: the Crane Deck, Plaza and Basin in Calm; the Booth, Rim and Bridge in Surge.

**Shift trigger:** the 20 s warning starts the moment either team reaches **38 kills** (the first score past half of 75) or half the time limit passes, whichever comes first. The Shift itself (T 0) follows 20 s later. Routes start to change at T−5, when the Main Doors begin to close (§6.1).

### 5.2 Relay (6v6, hold three points; points relocate at the Shift)

| Relay | Calm position | Surge position |
|---|---|---|
| **A** (West) | **Apron**, West (+7) | **West Mouth**: centred at (51.5, 74), where the west tunnel meets the basin; covers the Ledge and the channel edge (−2.5 / −4) |
| **B** (centre) | **Plaza**, hall floor between the drums (0) | **Booth**, gallery centre (+3.5) |
| **C** (East) | **East Apron** (+7) | **East Mouth** |

Each relay is a circle 5 m across (2.5 m radius). The Shift moves every relay to a different level, so the team that rotates first after the warning wins the next phase.

- **The outer relays move from the open upper lane down to the tunnel mouths.** The owners arrive along their own dry Ledge in about 11 s. The enemy arrives in about 17 s, across the Bridge and through the tower gate or by wading from the basin stairs. The mouths are close enough to the centre to be contested, so the mode doesn't collapse onto B.
- **The centre relay moves from the floor to the Booth**, which has four fronts: the gallery from the west (fed by the Mezz and North Stairs landing), the gallery from the east, and two stairs straight up from the Plaza. Grenades alone can't lock four fronts.

**Score and trigger:** first to 200 points; the Shift warning starts at 100 points for either team or half the time limit, whichever comes first.

**Relocation timing:** at T 0 the old relays lock. Owners keep the points already scored, and the old relays stop scoring and capturing. New relays activate **neutral at T+10 s**, which is about one rotation's worth of time.

### 5.3 Groundstrike (5v5 ranked, one life, first to 7; defenders East)

The sites are named, not lettered, so they don't clash with Relay's A/B/C.

| Site | Where | Level | Attacker approaches | Defender rotation |
|---|---|---|---|---|
| **Winch** | East Apron, catwalk and Winch House (96–110, 3–18) | +7 | 1. East catwalk from the Crane Deck, with cover at the Rail Buffers. 2. Dock → East Winch Stair. 3. Calm: Main Door → East Annex → Mezz → Mezz Stair. 4. Surge: gallery → East Mezz → Mezz Stair. | Annex → Mezz → Mezz Stair |
| **Sluice** | East Sluice Room (98–112, 52–62) | −1.5 | 1. Tunnel stair from the Spillway. 2. Rim Passage from the Rim or South Door. 3. Surge: Bridge → East Ledge → a 6 m wade across the channel → Sluice Landing. 4. Dock → East Annex dock door → Annex stair. | Annex stair |

- **Grounding zone:** a 6 × 6 m pad at each site with three pieces of cover (one full, two low). The Winch pad sits on the Apron, which has room for it. Grounding and defuse times are set in mode tuning, not here.
- **Rotations:** defenders rotate between sites through their Annex and Mezz in about **10 s**. Attackers can rotate without touching the Mezz in about **18 s**: down the East Winch Stair, along the dock, in through the East Annex dock door and down the Annex stair. Its last 30 m, across the Annex ground floor and down the single Annex stair, is the defenders' rotation too, so it is a race to the same choke that defenders reach first and from above. The centre route (Crane Deck, North Stairs, hall, Rim) takes about 19.5 s. This 8 s gap is the main balance lever. Moving the dock door along the Annex wall towards the Winch Stair (East x 101–105, West x 35–39) would cut it to about 5 s; shortening the attackers' hall crossing is the other lever (§9). Times are measured in the graybox ([tidewall/GRAYBOX.md](tidewall/GRAYBOX.md)).
- **Calm** favours the hall: the Main Doors give attackers a fast mid route that splits to both sites, and the Spillway is the fast Sluice flank.
- **Surge** shifts pressure to the gallery: its east end comes out in the defenders' Mezz, between the two sites. The Sluice gets slower from the tunnel (wading) but gains the Bridge.
- **South Door (§11):** each team may shut it once per round, not in the first 25 s; anyone may reopen it. It does not touch the defenders' rotation or the attackers' dock rotation; it adds 5 s to the attackers' centre rotation and cuts the hall off from the Rim, which only costs the attackers (§11.6).
- **Balance target:** attack round win rate within 45–55% for each site in each state, from telemetry (§9).

### 5.4 Round-mode Shift schedule (Groundstrike)

Round modes never Shift mid-round (DESIGN.md §4.2). Tidewall's published schedule changes state in blocks of three rounds, so teams set up for one state at a time:

| Rounds | 1–3 | 4–6 | *side swap* | 7–9 | 10–12 | 13 (decider) |
|---|---|---|---|---|---|---|
| State | Calm | Surge | | Calm | Surge | Surge |

- Each team attacks three Calm and three Surge rounds.
- The decider stays in Surge so the state doesn't change just before the last round. In round 13, the team that won more first-half rounds picks attack or defence; if the first half was tied, the winner of round 6 picks.
- The state is fixed before the barrier drops: doors, water and bridge are already in place when the round starts.
- This PR amends DESIGN.md §4.2 to say that round modes change state *between* rounds on a fixed published schedule, which covers blocks as well as every-round alternation.

---

## 6. Turbine Surge (respawn modes)

### 6.1 Sequence

The server runs the whole sequence from the match clock, so every client sees the same events at the same moments.

| Time | Event | Players see and hear |
|---|---|---|
| T−20 s | Warning | Offshore tower flares, siren, HUD banner "TURBINE SURGE IN 20". In Relay, the new relay positions appear as ghost markers. |
| T−10 s | Hall prepares | Main Door frames flash amber, the gallery grates glow and water starts trickling into the spillway. |
| T−5 s | Main Doors start closing | 5 s slide. Players in a doorway are pushed to the side where most of their capsule is. The doors never crush or kill. |
| T 0 | Shift | Main Doors sealed. Gallery shutters open (2 s), including the North Stairs landing doors. Drums spin up. Water starts rising. Old relays lock. |
| T+6 s | Bridge in place | The bridge lowers over 6 s and is usable from T+6. |
| T+8 s | Water at full depth | 0.15 m → 1.1 m over 8 s. Movement penalties scale with depth (§6.3). |
| T+10 s | New relays live | Relay mode only. |

**Bridge safety:** the bridge's underside stops 2.7 m above the basin floor, and no baffle sits under its path, so no standing player can be crushed. Any overlap pushes the player out sideways.

### 6.2 How routes change

| Lane | Calm | Surge | Net effect |
|---|---|---|---|
| Upper | Catwalks, crane, dock | Unchanged | The steady lane. It gets more traffic in Surge because mid and lower slow down. |
| Mid | Hall floor through the Main Doors; Plaza brawl | Main Doors sealed. The floor is reached only by the North and South Doors (the South Door only while it is open, §11), by the gallery stairs, or by dropping from the gallery. The gallery is the route, with height over the floor. | Mid moves up and gets narrower (3.4 m, with 1.6 m chicane lanes). The Booth is the prize. |
| Lower | Dry channel with ankle-deep puddles, fast. Baffles give cover. No bridge. | Channel and basin flooded to 1.1 m. The Ledge stays dry: fast but single-file. The Bridge crosses the basin. Baffles show only 0.1 m above the water, so they no longer give cover. | The flank becomes a choice: wade slowly with cover from the culvert pillars, or run the Ledge and Bridge, fast and exposed to the Rim. |

### 6.3 Movement metrics (blockout values, tuned in M1)

| Movement | Value |
|---|---|
| Walk / run / sprint | 4.0 / 4.8 / 6.6 m/s |
| Crouch | 2.2 m/s |
| Stairs and ramps | 85% of speed |
| Water 0.5–0.9 m | No sprint, 4.0 m/s |
| Water over 0.9 m (Surge channel and basin) | No sprint, slide or crouch; 3.0 m/s; loud splash footsteps, audible to 30 m |
| Getting out of the water | Waders can mantle the 1.5 m onto the Ledge anywhere (mantle works from water). |
| Baffle tops | Sloped, so nobody can stand on them; they are not dry islands in Surge. |
| Mantle | Up to 1.6 m (optional shortcuts only) |
| Vault | Up to 1.0 m |
| Step-up | 0.45 m |
| Fall damage | None for drops of 4 m or less. The open drops are the Rim into the basin (4 m) and the gallery to the hall floor (3.5 m). Every edge over 4 m (catwalk, Crane Deck, Apron) has a parapet. |

### 6.4 Timings from spawn (sprint, ideal path)

| Route (West spawn) | Calm | Surge |
|---|---|---|
| To the hall Plaza (Annex, Main Door) | 13 s | n/a (doors sealed) |
| To the Booth (Mezz, gallery) | n/a | 12 s |
| To the Crane Deck (Gatehouse Stair, catwalk) | 13 s | 13 s |
| To the West Mouth (Culvert Stair, tunnel) | 11 s | 11 s on the Ledge, about 18 s wading |
| To the enemy Sluice Room | 20 s via hall and Rim, 20 s via tunnel | 22 s via Ledge and Bridge; over 30 s wading the whole lane |

Times are path lengths measured on the tables at sprint speed, with stairs at 85%; the spawn's baffle and the Annex counter add about 3 s to every route, a cost paid for spawn safety. Mirror symmetry means both teams have the same timings in Skirmish and Relay. Wading the whole lower lane is meant to be a bad idea: in Surge the water is for short crossings and for hiding from the Ledge, not for travel.

---

## 7. Blockout guide

### 7.1 Metrics

| Element | Size |
|---|---|
| Player capsule | 0.42 m radius, 1.8 m tall; eye height 1.65 m standing, 1.1 m crouched |
| Doors | 2 m minimum, 4 m standard, 6 m Main Doors; 3 m tall |
| Corridors | 3 m standard; the 1.6 m chicane lanes in the gallery and bridge gate are the narrowest points anywhere |
| Catwalks and gallery | 3 m wide (gallery 3.4 m); opaque floors that block bullets; 1.0 m solid parapets |
| Low cover | 1.0–1.2 m: hides a crouched player, standing players shoot over it |
| Full cover | 2.0 m and up |
| Stairs | 0.18 m risers, 0.28 m treads (about 1.55 m of run per metre of rise), flights at least 3 m wide, a landing at least every 3.5 m of rise. Check: Gatehouse Stair 7 m = two 5.5 m flights + 1.5 m landing = 12.5 m; Winch Stair 9 m = three 4.7 m flights stacked in a 6 × 8.5 m tower with 1.65 m landings; basin stairs 4 m = 6.2 m + landing in 8 m; North Stairs 3.5 m per flight = 5.5 m; Culvert Stair 2.5 m = 3.9 m in 4 m. |
| Ceilings | 3 m minimum indoors; hall roof 12 m; tunnels 3.8 m |
| Grid | 50 cm snap for walls and floors, 25 cm for cover pieces |

### 7.2 Build order (M1 graybox)

1. **Skeleton:** floors on each level, the hall shell and the spawn halls. Walk every route in §6.4 with a stopwatch and adjust lengths until timings fit within ±1 s.
2. **Sightline blockers:** drums, pipe banks, crane machinery house, Rail Buffers, Winch Houses, Valve Tower, gallery chicanes. Check every line in §3 with a debug line trace. The script's 2D check is a guide, not a substitute.
3. **Crew station:** the South Door and its four chains as one replicated, server-authoritative actor (§11.2), built on the same door code as the Main Doors but driven by players, not by the Shift controller.
4. **Shift actors:** Main Doors, gallery shutters, water and bridge as replicated actors driven by one server-side Shift controller (a `SGGameplay` class, for example `ASGShiftDirector`). Test a mid-match Shift with bots in all three modes.
5. **Mode data:** relay positions per state, Groundstrike sites and the round schedule live in data assets (DESIGN.md §3.1), not in the level.
6. **Navigation:** a dynamic nav mesh with runtime modifiers for the water depth, the sealed doors and shutters, the bridge and the South Door (§11). Bot hints for the Ledge, Bridge and gallery stairs.
7. **Playtest, then art.** Marketplace kits are re-textured to the Stormglass palette; the crane, the Valve Tower and the offshore tower are original landmark assets (DESIGN.md §7).

**Status:** a generated graybox covers most of steps 1 and 4 and part of 6 (route times not yet all within ±1 s; Shift parts are driven from one replicated clock; no bots yet). Measured route times and the rotation result are in [tidewall/GRAYBOX.md](tidewall/GRAYBOX.md).

**Level structure.** A 140 × 80 m map doesn't need World Partition. Plan: one non-World-Partition persistent level with One File Per Actor (DESIGN.md §3.6), plus two **lighting-scenario sublevels** (Calm, Surge) for the baked lighting each state needs (DESIGN.md §3.4). **M1 spike:** swapping lighting scenarios mid-match. Measure the hitch and the extra lightmap memory on A15 and A12. If the swap is too costly, the fallback is one baked scenario with the Surge differences carried by emissives and a few movable lights.

### 7.3 Readability and orientation

A mirrored map is easy to get lost on, so the halves are dressed differently without changing any collision:

- **West** uses rust-orange paint, Gatehouse signage and an old lighthouse lamp on the Winch House. **East** uses teal paint, Intake signage and a navigation beacon on the Winch House.
- The **offshore tower** is visible from every outdoor area and always marks north. The **Valve Tower** marks the centre of the lower lane.
- Callout names (§2.3) are painted on walls at each area's entrances.
- Paint and signage colours pass colour-blind checks, and the team colour is never the only cue.

---

## 8. Mobile and tvOS low-detail notes

Collision, cover, sightlines and Shift timing are **identical on every tier** (DESIGN.md §3.4). Only the look changes.

| Topic | Mobile (A15+) and TV (Apple TV 4K) |
|---|---|
| **Lighting** | Baked only, per §7.2. Surge warning beacons are emissive materials plus at most 4 movable lights. No Lumen or Nanite; use the non-Nanite fallback meshes. |
| **Materials** | No masked (alpha-tested) gameplay surfaces: floors and parapets are opaque on every tier, so no tier sees through something another tier can't. The gallery shutters are solid in Calm on every tier; their grate pattern is a painted texture, not a see-through mask. |
| **Water** | One planar water mesh per area that rises with the server's water level. Simple ripples and fake caustics; no screen-space reflections or refraction. Water is **equally opaque on every tier**: a submerged body is hidden the same way everywhere. Depth and penalties come from the gameplay volume, never the visual. |
| **Turbines** | Spin through material or vertex animation, not skeletal meshes. |
| **Ocean and offshore tower** | Low-poly ocean with flipbook spray; the tower is a distant imposter with an emissive flare for the Shift warning. |
| **Particles** | Spray, mist and rain are cosmetic and **never sit across a sightline on any tier**. Halved counts on Mobile and TV. |
| **Draw calls and culling** | Hall, Annexes, tunnels and Sluice Rooms are enclosed and occlude each other well; use precomputed visibility and HLODs per area. Starting budget: 1,200 draw calls or fewer and 1.2 M triangles or fewer in view on A15, lower on A12 Apple TV. Measured in M1. |
| **Download size** | Tidewall is the likely map shipped inside the iOS/tvOS install (DESIGN.md §3.4, 2 GB or less in total), so its Mobile texture set targets 400 MB or less. |
| **Screen size** | At 50+ m a player is only a few dozen pixels tall on a phone. M1 measures the on-screen size at S1 on an iPhone at default FOV; if it is under 30 px, S1 gets shortened with another screen on the catwalk. Enemy outlines and contrast follow the visibility-parity gate. |
| **Visibility-parity reference spots** | 1. Catwalk with the sky behind (S1). 2. Hall floor under the gallery in Surge (darkest spot). 3. Spillway Ledge. 4. Basin, a player waist-deep in water. 5. Bridge, seen from the Rim. 6. Inside each Sluice Room. 7. The hall's south aisle by the South Door, with the door open and shut, and the Rim strip under the door's canopy seen from the open Rim (§11.5). Contrast is measured at each spot in both states on every tier. |
| **Touch** | Auto-sprint switches off in deep water. Auto-mantle only marks optional shortcuts; no required route needs a mantle or a jump. Interaction prompts (relays, grounding, the South Door chains) have trigger areas 1.5 m wider for touch. The chain needs the same 4 s hold on every input. |
| **tvOS** | Controller only, same as the Controller pool. No tvOS-specific geometry. |

---

## 9. Telemetry and playtest questions

Collect per state (Calm, Surge): deaths and kills by area, time per lane, relay hold time, Groundstrike site picks and win rate per site, and how long players take to reach each Surge relay after T 0.

Questions for the first playtests:

1. Is the catwalk (S1, 51–54 m) too strong in Calm? If so, add a screen on the catwalk, not more cover on the dock.
2. Does anyone use the dock? If it's dead space, shrink it to the area around the Winch Stairs and the buffer passage.
3. In Surge, is the hall floor worth entering? If not, move the gallery stairs closer to the Plaza.
4. Are players trapped in the flooded tunnel? If deaths there are much higher than elsewhere, shorten the wading segments.
5. In Groundstrike, do defenders win too often? The 8 s rotation gap and the single 3 m catwalk gap toward the Winch site both favour them. The Annex dock door (v0.4) is the first fix and was placed to bring the measured gap from 9.4 s back to 8 s. If defenders still win too often, move the door along the Annex wall towards the Winch Stair (about 5 s at East x 101–105, West x 35–39), then shorten the attackers' hall crossing.
6. In Groundstrike, is the gallery's exit into the defenders' Mezz too strong in Surge? Fallback: give defenders a shutter they can close once per round.
7. Are the 10 s for new relays fair to the team that was farther away?
8. Is the South Door chain worth using (§11.7)?

---

## 10. Originality

Tidewall's layout, callouts, Shift and landmarks are designed for Stormglass, and the review found nothing that reads as a copy of an existing map. Mid-match flooding as a general idea has appeared in other shooters, so Tidewall's identity rests on what is specific to it: the sea-wall pumping station, the turbine gallery reveal, the Valve Tower, and the choice between wading and the bridge. Keep those prominent in art and marketing. Before public use, run the name check in DESIGN.md §5.

---

## 11. Crew station: the South Door chain

DESIGN.md §4.2 pillar 5 gives every map one or two crew stations: pieces of the site's machinery that any player can work by hand. Tidewall's first is the **South Door**, and it is the station the M1 slice uses to find out whether crew work is fun. It is a paper design; every number is a starting value.

### 11.1 What it is

The South Door (x 68–72, y 52) is the 4 m doorway between the Pump Hall and the Basin Rim, on the map's centre line. In v0.5 it holds a counterweighted steel lift door, worked by a **hand chain**. A chain hangs on each jamb, on both faces of the wall: two inside the hall and two on the Rim.

- **Default: open.** Every match and every round starts with the door open, which is the layout §2 to §6 describe and the graybox measured. Nothing in the default map changes.
- **Shut,** it blocks movement, sight, bullets and grenades, like a wall.
- **Canopy.** The 2 m strip of Rim between the door and the pump housing behind it (66–74, 54–56) gets a roof at door-head height, so little daylight reaches the hall through the doorway whether the door is open or shut (§11.5). It is overhead only and changes no collision or sightline at eye level.
- It is not part of Turbine Surge. The Shift does not move it, open it or reset it, and it does nothing to the Main Doors, shutters, water or bridge.

### 11.2 Operating it

| Rule | Starting value |
|---|---|
| Who | Any player on either team, from any of the four chains. No kit, perk or role. |
| Action | Hold the interact input for **4 s**, facing the chain. The player's weapon is lowered for the whole hold; they can look around but not fire, reload, sprint or use a kit. |
| Movement | The door does not move during the hold. When the hold completes it travels to its new state in **1 s**. |
| Interrupting | If the player lets go, is killed or takes a step away, nothing happens to the door, and that player's team cannot start a hold for **3 s**; the other team can. There are no half-open states. Only one chain can be held at a time: the first hold wins. |
| Sound | A chain rattle for the whole hold (taking up the slack) and a slam (shut) or a clang (open) at the end, audible to **30 m**, the same range as deep-water footsteps (§6.3). It is loud at the Plaza, on the whole Rim, at both basin stairs and in the Booth. |
| Lockout | For **6 s** after the door stops moving, no chain can be used, so two players cannot flap the door. |
| Safety | The door never crushes or kills. A player in the doorway as it shuts is pushed to the side where most of their capsule is (the Main Door rule, §6.1). A dropped storm core is pushed the same way. Deployable cover or any other placed kit in the doorway is destroyed. |
| Breaching | The door cannot be breached or damaged in v0.5. Whether the breaching charge opens it is decided when that kit is designed. |
| Limits | Respawn modes: reversible by anyone, as often as the lockout allows. Groundstrike: limited (§11.6). |
| Map screen | The door's state (open or shut) is shown on the map screen and minimap for both teams at all times. Who operated it is not shown. |
| Authority | The server owns the door's state, the hold timer and the lockouts. Clients predict only the animation of their own hands. |

The chains are on both jambs so that the station is the same for both teams on a mirrored map, and for left and right peeks.

### 11.3 What it changes

The South Door is the centre link between the middle and lower lanes (§2.4). Shutting it leaves each team its own-side link (Annex stair to Sluice Room) and nothing else at the centre.

| | Door open (default) | Door shut |
|---|---|---|
| Hall ↔ Rim at the centre | Through the door | No link. Round by a team's own Annex stair, Sluice Room and Rim Passage, or 5 s to open it (4 s hold, 1 s travel). |
| Ways onto the hall floor, Calm | Two Main Doors, North Door, South Door | Two Main Doors, North Door |
| Ways onto the hall floor, Surge | North Door, South Door, two gallery stairs, drops from the gallery | North Door, two gallery stairs, drops from the gallery |
| Ways onto the Rim | South Door, two Rim Passages, two basin stairs | Two Rim Passages, two basin stairs |

Nobody can be shut in, but the hall floor in Surge gets tight: with the door shut its only exits are the North Door and the two gallery stairs, all within about 12 m of each other under the Booth. That is the state to watch (§11.7).

**Who it helps.** In Skirmish and Relay, whoever shuts it loses the link too, so shutting it is a trade, not a free lock (Groundstrike is different, §11.6):
- A team holding the Plaza shuts it to stop a push from the Basin arriving behind them, and gives up their own quick way down to the Basin.
- A team losing the hall shuts it from the Rim side to stop the enemy following them out, and has 4 s with no weapon up to do it.
- A team that wants the link back has to send someone to stand at a known spot for 4 s while everyone within 30 m hears it.

### 11.4 Timings

Measured in the graybox on 2026-12-02 with `sg.Blockout.Routes`, which now runs a third pass in Calm with the door shut ([tidewall/GRAYBOX.md](tidewall/GRAYBOX.md), "Crew station"). Times are a lone runner at the game's sprint speed, about ±0.5 s; v0.5's estimates are in brackets.

| Route | Calm | Surge |
|---|---|---|
| Spawn to a hall-side chain | 11.7 s, 79.4 m (about 12) | 11.9 s, 81.1 m with the door open: along the Rim and in through the doorway (v0.5 guessed 16.5 by the gallery; that route applies only when the door is shut, and is not measured yet) |
| Spawn to a Rim-side chain (Annex stair, Sluice Room, Rim Passage, Rim) | 11.4 s, 77.9 m (about 12.5) | 11.4 s |
| Hall side of the doorway to the Rim side, door open | 0.6 s, 4 m | 0.6 s |
| The same with the door shut, going round | 11.8 s, 80.9 m | not measured |
| Attackers' centre rotation Winch ↔ Sluice, door open | 18.0 s, 124.6 m (19.5 in the doc's model) | 18.0 s |
| The same, opening the shut door on the way (4 s hold + 1 s travel) | 23.0 s (24.5 in the doc's model) | 23.0 s |
| The same, going round the shut door | 25.4–25.6 s, about 176 m (27.6–27.8 in the doc's model) | not measured |
| Attackers' dock rotation (unchanged by the door) | 16.6 s | 16.6 s |
| Defenders' rotation (unchanged by the door) | 8.9 s | 8.9 s |

What the numbers say: both chains are a little under 12 s from spawn, within 0.3 s of each other, so neither side of the door is the "free" one. A shut door costs a lone runner 5 s to open or about 7.5 s to go round, so opening it is the faster choice and the louder one. Nothing else on the map moved between the open and shut passes. Still to measure: Surge with the door shut.

The map is mirrored, so both teams reach the chains at the same moment in every mode. No spawn point, damage zone or forward cluster is within 18 m of the door, so spawn scoring (§4.1) is unaffected.

### 11.5 Sightlines, lighting and parity

- **Sightlines.** With the door open the map is the one described in §3. The one set of lines the 2D check had never covered, hall to Rim through the doorway, was checked for this version: about 43 m at most (§3). Shut, the door only removes lines. No route in §6.4 changes while the door is open.
- **The players on the chains.** A hall-side operator can be seen from the Plaza, along the south aisle and on diagonals across the hall up to about 38 m, and from the Booth in Surge (S7). A Rim-side operator is hidden from the basin floor by the housing behind them (66–74, 54–56) but can be seen past the housings from the far Rim Passage and the far Sluice Room, about 40 m away; the west-jamb chain can be seen from inside the East Sluice site. All four spots are exposed on purpose.
- **Lighting.** A station must not change light (DESIGN.md §4.2), and on tiers with baked lighting (§7.2, §8) the bake cannot follow a door that players move. So the doorway is built not to be a light source: the canopy (§11.1) keeps direct daylight out, and the hall's south aisle is lit by the hall's own lamps. The bake is made with the door open and the shut door is a movable occluder. To prove the two states look the same, the south aisle with the door open and shut is reference spot 7 in §8, together with the shaded Rim strip under the canopy where the Rim-side operators stand, and must pass the visibility-parity tolerance (DESIGN.md §3.4) on every tier before the station ships. If it fails, the canopy is deepened; the rule does not bend.
- The station changes no light, mist or replication rule (DESIGN.md §4.2).

### 11.6 Modes

- **Skirmish (the M1 test).** No extra rules. The door matters most in Calm, when the Plaza and the Basin are the two centre fights and the door is the 14 m between them.
- **Relay.** In Calm the door is one of the four ways to relay B on the Plaza; shut, B has three. In Surge the Booth's four fronts (§5.2) are unchanged, because none of them is the South Door. The door is not reset when the relays relocate. One play to watch: shutting it from the Rim side just before the Shift, as the Main Doors close (T−5), leaves a team on the Plaza with only the North Door and, from T 0, the gallery stairs, and delays its move to the tunnel-mouth relays (§11.7).
- **Groundstrike.** Here shutting the door is not an even trade. The defenders' routes never use the hall-to-Rim link, so a shut door only costs the attackers: it takes away Sluice approach 2's hall branch and their split from mid, and adds 5 s to their centre rotation. (Attackers can still come along the Rim from their own Rim Passage, which the graybox found is their fastest route to the Sluice, and the defenders' rotation and the attackers' dock rotation are untouched, so the 8 s rotation gap in §5.3 does not move.) Because it leans to the defenders on a map that already does (§9, question 5), Groundstrike starts with a version of the Hollow Peak bridge rule: the door starts every round open, **each team may shut it once per round, and nobody may shut it in the first 25 s** after the barrier drops. Reopening is never limited.
- **Bots (M1).** The shut door is a nav link that costs 5 s, not a hole in the nav mesh, so a bot's path can still go through it. A bot uses a chain only to open a shut door on its path, and only when no enemy is in sight. Bots do not shut the door in M1.
- **Campaign.** The station is part of the map, so mission 1 can use it (CAMPAIGN.md principle 4). CAMPAIGN.md is not changed by this version.

### 11.7 Telemetry and what would change the design

Collected per match and per state: how often the door is operated and by which team, how long it spends shut, deaths while on a chain, kills within 5 s of a completed move within 20 m of the door, and (Groundstrike) site win rate with the door open and shut at the moment of grounding.

| If playtests show | Then |
|---|---|
| The door is operated fewer than twice a match on average | First find out why. The South Door only takes a route away, and Skirmish has no objective to protect, so ask players and run the same build in Relay: if it is used there, the station is fine and Skirmish gives no reason to use it; if it is unused in both, the station is the problem. Then shorten the hold to 3 s, and if that doesn't help, try the North Door. |
| The door is shut for more than 70% of the average match | Shutting it has become a chore, not a choice. Add a cost: a longer hold to shut than to open. |
| More than half of all chain attempts end in the operator's death | The chains are too exposed. Move them 1 m back from the jambs into the wall's thickness. |
| Groundstrike attack win rate at the Sluice leaves 45–55% only when the door is shut | The once-per-team limit and the 25 s lock (§11.6) are not enough. Disable shutting in Groundstrike: the door stays open. |
| In Surge, deaths on the hall floor rise sharply while the door is shut, or teams on the Plaza at the Shift reach the tunnel-mouth relays more than 5 s late | The shut door pens players in. Lock the door open from T−20 to T+10 around the Shift (a Shift reset, which DESIGN.md §4.2 allows; §11.1 would be amended to say so). |
| Players report not knowing the door's state | Add a state light above each face of the door before changing anything else. |

### 11.8 Why this station

Other candidates were looked at and set aside for the first station:
- **The Annex dock doors.** Each is on one team's own side, and that team has a second way to the dock through its spawn, so keeping its own door shut would cost it almost nothing. In Groundstrike it would also slow the attackers' dock rotation, the lever that holds the 8 s gap.
- **A new opening from the North Door foyer to the dock.** A good centre link, but the steps it needs would block the dock's passage south of the Crane Pit, which changes the default layout.
- **A gate through the Valve Tower at basin level.** On the tunnels' line it makes a 76 m sightline, over the 55 m cap; off that line it is no shorter than going round.
- Anything on the Main Doors, gallery, water or bridge is the Shift's and is off limits (DESIGN.md §4.2).

Its weakness is that it only takes a route away; a station that opens a new one would be a stronger show of the idea, and none was found that leaves the default layout alone. The South Door needs no new collision, leaves the default map untouched, sits on the centre line where both teams reach it together, and costs the team that shuts it the same link it takes from the enemy.
