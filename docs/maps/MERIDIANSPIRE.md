# Meridian Spire: Level Design Document v0.1

> Map 8 of 8 (DESIGN.md §5.8). Modes: **Core Rush, Relay, Skirmish**. Shift: **Discharge**. Status: **paper design, ready for graybox** (planned for M3, DESIGN.md §6). Every number is a blockout starting value that playtests will change. Where this conflicts with DESIGN.md, DESIGN.md wins. Shared conventions (movement metrics, capsule, stair rules, spawn scoring) follow [TIDEWALL.md](TIDEWALL.md) unless this document says otherwise.

---

## 1. Summary

A medium, circular map at the foot of an intact Stormglass tower. The tower stands in the middle of a round yard 92 m across, with its sealed **core chamber** at ground level. An elevated **maintenance ring** circles the tower at +6, standing on a solid **plinth** wall that splits the yard into an **inner court** round the tower and an **outer band** round the edge. Eight narrow **arches** through the plinth are the only ways between the two. Turbine houses, capacitor stacks, switch houses and two control rooms fill the yard. Two teams start in gate halls on the yard's west and east edges.

| Level | Height | Space | Fight range | Role |
|---|---|---|---|---|
| **Maintenance ring** | +6 m | A 4 m wide walkway round the tower, radius 30–34 m, with rails on both edges | 10–53.5 m | The map's long-range seat: it looks down into both the court and the band, and everyone can see it. |
| **Inner court** | 0 m | The ground between the tower (r 13) and the plinth (r 31), with the four turbine houses and the capacitor stacks | 3–35 m | Close fighting round the tower; the ring stairs land here. |
| **Outer band** | 0 m | The ground between the plinth (r 33) and the yard's edge (r 46), with the control rooms and switch houses | 5–48 m | The flanks, the gate porches and the Core Rush sockets. |
| **Core chamber** | 0 m | Inside the tower, round the core column (r 4–11) | 3–15 m | Sealed before the Shift; afterwards the shortcut through the middle and the objective. |

The map is **mirrored** across x = 60. North and south are near twins too (the North and South stairs and the core site break the symmetry), so the map reads as a clock face: the gates at 9 and 3 o'clock, the control rooms at 12 and 6.

**Peek side.** On a mirrored map one team gets right-hand corners where the other gets left-hand ones (TIDEWALL.md §3). Every arch is a double turn with a screen on each side (§2.3), so both teams turn both ways through every arch. The chamber's doors face west and east, straight on. §9 asks whether either side wins more fights at the arches.

**The Shift, in one line:** in Discharge, the tower vents its charge. The core chamber's shutters open for the rest of the match, making a shortcut under the tower from court to court, and the ring's metal decking goes live in a fixed, visible pattern: half of the ring at a time, a few seconds at a time.

---

## 2. Layout

### 2.1 Diagrams

The diagrams are generated from one table of blockout shapes in [`meridian/meridian.py`](meridian/meridian.py), using the shared [`maplib.py`](maplib.py). `--check` measures the longest clear line in every zone against the 55 m cap, confirms the spawn and its baffle gap are screened, and checks that every stair has a clear run and clear approaches (§3).

**Steady (before the Shift):**

![Meridian Spire top-down, Steady](meridian/meridian-spire-steady.svg)

**Discharge (after the Shift; ring set A drawn live):**

![Meridian Spire top-down, Discharge](meridian/meridian-spire-discharge.svg)

**Section west to east through the tower (y = 60):**

![Meridian Spire section](meridian/meridian-spire-section.svg)

### 2.2 Coordinates and footprint

- Map space is in metres. **x** runs west to east (0–120) and **y** runs north to south (0–120). The origin is the north-west corner at yard height (z = 0). In Unreal, 1 m = 100 uu. The tower stands at (60, 60). Angles in this document are measured counter-clockwise from east, so north is 90° and west is 180°.
- The playable area is the yard (a disc of radius 46 m round the tower), the two gate halls (x 0–14 and 106–120, y 50–70) and their porches. Outside the yard are the tower's switchyards and the cliffs: out of bounds.
- The two sets of spawn points are about 115 m apart in a straight line. The running route from spawn to the enemy hall's door is about 137 m (21 s).
- **Mirror line:** x = 60. Each West shape at x has an East twin at 120 − x − width. Shapes on the centre line (the tower, the North and South stairs, the control rooms) are listed once.

### 2.3 Areas and callouts

West names are listed; East twins use "East". Shared spaces are named once.

| Callout | Where (x, y or radius and angle) | Level | What it is |
|---|---|---|---|
| **West Gate** | 0–14, 50–70 | 0 | Spawn: a roofed hall, the same pattern as the Saltreach depot. Two doors in its east wall (y 51–54 and 66–69) open into a **porch pocket** (x 14.5–19) closed by wing walls and two **porch returns** (x 19–20). The pocket has one 6 m **mouth** (y 57–63) and a 4 m roof, and its walls are at least 9 m tall. A **porch screen** (23–24, 51–69) stands 3 m in front of the mouth, so you leave to the north or south. Inside, a baffle (x 9–10, gap y 58.5–61.5) and a return screen (x 5–6, y 54–66) hide the spawn points (x 0.5–5, y 56–64). |
| **The tower** | r 0–13 at (60, 60) | 0 to far above | The Stormglass tower. Blocks sight at every level. Its base is the **core chamber**. |
| **Core chamber** | r 4–11 | 0 | A ring-shaped room round the **core column** (r 4). Walls r 11–13 with a **shutter** west (a 4 m opening, 170–190°) and its twin east. Sealed in Steady; open in Discharge. |
| **Inner court** | r 13–31 | 0 | Round the tower. **Turbine houses** (radius 5 m, centred 17.5 m out at 45°, 135°, 225° and 315°) stand against the tower and divide the court into four quarters. **Capacitor stacks** stand beside each ring stair's foot: North (54.5–58.5, 38–43 and twin), South (54.5–58.5, 77–82 and twin) and West (38–43, 54–58.5). Relay A in both states (36, 64). |
| **Plinth** | r 31–33 | 0 to +6 | The solid wall under the ring. Eight **arches** cut through it, each 9° wide (about 5 m): at 112°, 152°, 208° and 248°, and their twins at 68°, 28°, 332° and 292°. |
| **Arch screens** | inner r 26–27, outer r 37–38 | 0, 6 m tall | Each arch has a **blast screen** inside it (spanning the arch's width plus 10° each side) and another outside it (plus 5° each side), so you turn left or right on both sides of every arch. The passages between screen and plinth are 4 m wide. |
| **Outer band** | r 33–46 | 0 | The ring of ground outside the plinth. |
| **North Control** | 55–65, 14–24 | 0 | The control room at 12 o'clock, at the band's north end. Between it and the north arches' outer screens runs a 3 m **service corridor** (y 24–27), so the band is continuous behind it. Its twin, **South Control** (55–65, 96–106), does the same at the south end. Neither is enterable in v0.1. |
| **Switch houses** | r 33–42 at 126–138° and 222–234° (and twins) | 0 | Built against the plinth, so each leaves one 4 m pass on its outer side. They cut the band into quarters. They rise past the ring's outer rail without cutting into its 4 m deck. |
| **Cable trays** | 16–26, 42–43.5 and 16–26, 76.5–78 | 0 | Tall cable risers north and south of the West porch, running from the yard's edge to the arch screens. With the porch screen they close the apron in front of the porch: the band's west lane is cut at both trays. **Transformer blocks** fill the corners beside them (14.5–20, 43.5–46.5 and 16–27, 38.5–42, and south twins), so there are no dead ends round the porch. |
| **West socket** | 38.5–41.5, 20–23 | 0 | Core Rush: the West team's socket, in the north-west band. |
| **Maintenance ring** | r 30–34 | +6 | The walkway, with 1.1 m rails on both edges and a blocking volume above them to 2.5 m, so no one mantles over. Reached by four stairs (§2.4). In Discharge its decking is split into eight 45° segments in two sets (§6.2). |

**Heights.** The halls are 4 m to the roof slab; the porch walls and porch screen at least 9 m, with the pocket roofed at 4 m. The plinth and the arch screens are 6 m. Every other structure in the yard (the turbine houses, capacitor stacks, switch houses, control rooms and cable trays) is at least 9 m, so the ring never sees over it. None can be climbed (mantle tops out at 1.6 m). The tower rises far above everything.

### 2.4 How the levels connect

| From → To | Route |
|---|---|
| Hall ↔ yard | Two doors into the porch pocket, then the one 6 m mouth into the west band |
| Band ↔ court | Eight arches through the plinth, each a double turn between two screens |
| Court ↔ ring (+6) | Four stairs, all 3 m wide with an 11 m run and open underneath (§2.4): **West** (30–41, 58.5–61.5) and its East twin, rising from the court toward the ring's inner edge; **North** (58.5–61.5, 30–41) and **South** (58.5–61.5, 79–90), rising from the court north and south of the tower |
| West court ↔ East court | Round the tower, through the court's north or south quarter; in Discharge, also through the core chamber (about 30 m door to door, round the core column) |

The narrowest required point is the 2.9 m gap between each arch's outer screen and the switch house beside it (152° and 208°, and twins), on every route out of the apron. Others are 3 m: the stairs, the baffle gap, the hall's inner channel and the service corridors behind the control rooms. The arches are about 5 m wide, the screen passages 4 m, and the passes beside the switch houses 4 m. The tightest corner is between a north or south arch's outer screen and a control room's corner (3 m). With a 1.2 m radius instead of the capsule's 0.42 m, every timed route stays open; routes from the spawn grow by 1.3–2.8 s, about 1.3 s of it inside the hall and porch and the rest from wider turns through the double-turn arches.

**Stairs:** each rises 6 m in an 11 m run, two flights with a mid-landing (TIDEWALL.md §7.1), and lands on the ring's inner edge (r 30), clear of the plinth. All four are **open underneath** wherever the headroom is 2.2 m or more (solid only under the lowest 4 m of the run, with no stringer walls), so their footprints stay walkable: built solid, the North and South stairs would leave 2 m slots against the inner arch screens. The check and the timings treat the footprints as open floor. The stair check (§3.1) confirms every run and approach is clear.

---

## 3. Sightlines

### 3.1 Check results

`meridian.py --check` (0.5 m grid, 720 rays per point, 0.42 m capsule inset; a result within 1 m of the cap fails). The yard zone includes the halls, the porches and, in Discharge, the core chamber. The ring is its own zone at +6 and sees over everything that is only 6 m tall.

| Zone | Steady | Discharge | Openness | Longest line |
|---|---|---|---|---|
| Yard (0) | 53.5 m | 53.5 m | 0.2% | From the East band through the north-east arch, across the north court, out through the north-west arch (a thread; see the cap note in §3.2) |
| Maintenance ring (+6) | 53.5 m | 53.5 m | 12.1% | Across the West court from the ring's north-west to its south-west (S1) |
| Spawn screening | none | none | | No clear line from outside the hall's damage zone to its spawn points **or to its baffle gap** |

Openness is the share of sight rays, from every standable point, that run 30 m or more. The ground is close-range (0.2%, closer than Undertow): the plinth and the screens break almost every ground line within 30 m. The ring is the map's long-range seat (12.1%, more than Saltreach's flat at 4.4%). That is the design: the ring is the place to take long fights from, and it is open to the whole yard in return.

**Also checked (scratch tools, not part of `--check`):**
- **Ring to ground.** A 2.5D probe (ring eye 7.65 m, ground target 1.5 m, 1 m sampling, the ring's decking solid, rails see-through, heights from §2.3) gives a longest line of about 52 m (52.3 m to a head-height target), with none over 54 m. With the arch screens at 3 m instead of 6 m, 80 ring-to-ground pairs ran over 54 m (to 58 m, through the arches), which is why the screens are 6 m tall. Lines from the stairs reach 46.5 m at most.
- **Spawn exits.** The porch is roofed and its walls are at least 9 m, and the porch screen stands in front of the mouth, so nothing outside the damage zone on the ground sees the mouth, the pocket or the door fronts, and the ring sees none of them. The spawn points and the baffle gap are hidden from everywhere. The ring does see into the 3 m lane between the porch returns and the porch screen, mostly near the screen's ends (nearest 8 m, farthest about 21 m).
- **Connectivity.** All walkable ground is one piece in each state, and with a 1.2 m radius every timed route stays open (§2.4).

### 3.2 Key sightlines

| # | Sightline | Length | State | Notes and counters |
|---|---|---|---|---|
| S1 | Along the West ring, from its north-west quarter to its south-west quarter, across the West court | 53.5 m | Both (+6) | The ring watching itself, and the map's longest usable line: a broad lane, not a thread. Anyone on the West stair or at relay A is under it. |
| S2 | From the north-west band in through arch 152, down the West court's outer edge under the West stair, and out through arch 208 | 48 m | Both | A thread through two arches; a step sideways closes it. Shown so the graybox trace can confirm the screens close it in practice. |
| S3 | From the South ring, across the south court over the South stair, to the East ring | 51 m | Both (+6) | The ring's cross-court line. Anyone climbing the South stair is under it. |
| S4 | From the West court beside relay A, north-east across the court and out through arch 112 to the north band near the West socket | 46 m | Both | The court's watch on the socket's approach from the band. |

**Cap figure, not a usable line.** The yard's longest clear line (53.5 m) runs from the East band in through the north-east arch, across the north court past the North stair's foot, and out through the north-west arch, threading four screens; about 1% of endpoint pairs near it are clear. Its twin runs the other way. It is not drawn.

---

## 4. Spawns

### 4.1 Skirmish, Relay and Core Rush (respawn, 6v6)

- **Home spawn:** 12 points in the hall, behind the baffle and return screen. Always valid.
- **Damage zone:** the hall, its porch and the apron in front of it out to the porch screen, tray to tray (x 14–27.5, y 43.5–76.5). The zone is ground-only; the ring's deck above its east edge is not in it. Enemies inside get a 3 s warning, then rising damage.
- **No forward clusters.** The court is 10 s from spawn, the ring 12.5 s and the own socket 12 s. A cluster in the band would be under the ring, and one in the court would sit on the fighting.
- **Spawn protection:** 1.5 s, as on Tidewall. A player leaving the porch turns north or south round the porch screen, out of most of the ring's sight until they near the screen's ends. From the apron the way out is through the outer screen passages of arches 152 and 208, then past the switch house (a 2.9 m gap).

---

## 5. Objectives by mode

### 5.1 Skirmish (6v6, first to 75)

No objectives. In Steady the fights gather on the ring and at the arches; the court is reached only through the arches or down the ring stairs. In Discharge the chamber opens a third way between the courts, and the ring becomes a place you cross quickly rather than hold.

**Shift trigger:** the 20 s warning starts when either team reaches 38 kills or half the time limit passes, whichever comes first.

### 5.2 Relay (6v6, first to 200; relay B moves at the Shift)

| Relay | Steady | Discharge |
|---|---|---|
| **A** (West home) | West court, south of the West stair's foot (36, 64), 0 | The same |
| **B** (centre) | The ring at the head of the North stair (60, 28), +6 | The core chamber, north of the core column (60, 52), 0 |
| **C** (East home) | East court (84, 64), 0 | The same |

- **Timing:** each team reaches its own home relay in 9.5 s and the enemy's in about 17 s. B is about 14.5 s from each spawn in Steady (up the North stair) and 13.5 s in Discharge (through the team's own chamber door).
- **Capture volumes** are cylinders of radius 2.5 m bounded to their own floor: B in Steady to the ring's deck (not the ground under it), A and C to the court floor (not the West or East stair above them).
- **Why:** in Steady, B sits on the ring, the most exposed spot on the map, so holding it means holding the ring. Its fast approach is the shared North stair, which both teams reach at the same moment (12.5 s) from opposite sides of a 3 m channel; the slow one is a team's own West or East stair and a quarter of the ring (about 20 s, in the open). Q5 watches whether the single fast approach decides B. In Discharge it drops into the chamber, out of the ring's sight, with one door from each court: the fight moves from the ring to the doors.
- **Score, trigger and relocation timing** as on Tidewall (TIDEWALL.md §5.2): the warning comes at 100 points or half time; the old B locks at T 0; the new B goes live and neutral at T+10 s.

### 5.3 Core Rush (6v6)

- **Core:** in Steady it spawns on the ring at the head of the South stair (58–62, 90.5–93.5, +6), 14.5 s from each spawn by the shared South stair (or about 20 s by a team's own stair and the ring). In Discharge it spawns in the chamber, south of the core column (58–62, 64.5–67.5), 13 s from each spawn through the team's own chamber door. A teammate's core marker is always visible; the carrier is marked to everyone.
- **Sockets:** each team's socket is in its own north band: West at (40, 21.5), East at (80, 21.5). A team scores by carrying the core into the **enemy** socket. Each team reaches its own socket in 12 s, so the defence is always home first.
- **Carry:** the carrier moves at 90% speed and can't mantle. In Steady the carry is down the South stair, through the court and out through a north arch: about 15.5 s. Round the ring to the East stair is about 18.5 s. In Discharge the carry from the chamber is about 10 s, out of the enemy-side door and through the north-east arch.
- **How the Shift changes it:** the core comes down off the ring into the chamber, and the carry gets about 5 s shorter. In Steady the fight is for the South stair's head, in full view of the ring; in Discharge it is for the chamber's two doors.
- **Shift trigger:** 20 s warning when either team reaches half the score limit or half the time passes.
- **Reset:** a dropped core returns to its spawn after 15 s untouched. A core dropped on a live ring segment stays where it is; the hazard hurts players, not the core. A core being carried at T 0 stays with its carrier; a core lying on the ground at T 0 resets to the chamber.

---

## 6. Discharge

### 6.1 Sequence (respawn modes)

| Time | Event | Players see and hear |
|---|---|---|
| T−20 s | Warning | The tower's crown flickers and a rising hum starts. HUD banner "DISCHARGE IN 20". The chamber shutters' edges glow. |
| T−10 s | Charging | Arcs crawl down the tower's face. The ring's segment strips show the two sets by pattern: chevrons on set A, bars on set B. |
| T 0 | Discharge | The chamber shutters open for the rest of the match. The ring's hazard cycle starts with set A. Old objectives lock. |
| T+10 s | New objectives live | Relay B (or the core) in the chamber. |

### 6.2 The live ring (rules)

- **Segments:** the ring's decking is split into eight 45° segments (each about 25 m long). **Set A** is 112.5–157.5° and 202.5–247.5° and their twins (the four diagonal segments). **Set B** is the four segments at north, south, east and west, which carry the four stair heads.
- **Cycle (12 s, repeating):** set A **charges** for 3 s (its strips turn amber and crackle), is **live** for 3 s (white arcs, a loud hum), then set B charges for 3 s and is live for 3 s. Only one set is ever charging or live, so the other half of the ring is always safe.
- **Live decking** deals damage ticks that kill a full-health player who stays on it for about 2 s. The 3 s charge is enough to sprint off a segment from its middle (12.5 m takes 1.9 s).
- **The stairs** are never live: their treads are not part of the decking. A player on a stair can wait out a set B pulse.
- **It is server-driven.** The cycle is a function of time since T 0, so every client shows the same segment state at the same moment; the damage is applied by the server.

### 6.3 How routes change

| Route | Steady | Discharge | Net effect |
|---|---|---|---|
| Core chamber | Sealed | Open, west door to east door | A short, covered way between the courts, and the objective in Relay and Core Rush. |
| Maintenance ring | Safe; Relay B and the core in Steady | Half of it is dangerous at any moment | You cross the ring in Discharge, timing the pattern. A player can still hold a segment boundary by stepping across it every 6 s; Q2 watches whether that happens. |
| Arches and band | Unchanged | Unchanged | The flanks round the outside. |

### 6.4 Movement notes

Movement metrics are Tidewall's (TIDEWALL.md §6.3). Meridian Spire adds:

| Item | Value |
|---|---|
| Ring rails | 1.1 m on both edges, with a blocking volume to 2.5 m above them: no drop from the ring except down a stair. |
| Arch screens | 6 m, solid; they can't be climbed or seen over from the ground. From the ring you see over them. |
| Live decking | No slow and no knockback; damage only. |

### 6.5 Timings from spawn (sprint, ideal path)

| Route (West spawn) | Time |
|---|---|
| Out of the hall (spawn point → porch mouth) | 5 s |
| To relay A (36, 64) | 9.5 s |
| To the West court (through the west arches) | 10 s |
| To the West stair's foot / the ring by it | 10.5 s / 12.5 s |
| To your own socket | 12 s |
| To the North or South stair's foot | 12.5 s |
| To Relay B on the ring, or the core on the ring (Steady) | 14.5 s |
| To the chamber's west door (Discharge) | 11 s |
| To the core in the chamber (Discharge) | 13 s |
| To the enemy court | 16 s |
| To the enemy socket | 16.5 s |
| To relay C | 17 s |
| To the enemy hall's door | 21 s |
| Carrying the core to the enemy socket | 15.5 s (Steady, by the South stair); 10 s (Discharge, from the chamber) |

Path lengths measured on a 0.25 m grid round every solid, at 6.6 m/s; stairs at 85% speed and the carrier at 90%. The hall's baffle, screen and the porch screen add about 2 s to every route.

---

## 7. Blockout guide

### 7.1 Metrics

Same as TIDEWALL.md §7.1. Map-specific: the yard 92 m across; the tower 26 m across, with the chamber r 4–11; the ring 4 m wide at r 30–34, +6; the plinth 2 m thick with arches about 5 m wide; the stairs open underneath (§2.4); arch screens 1 m thick and 6 m tall; stairs 3 m wide, 6 m in 11 m.

### 7.2 Build order (M3 graybox)

1. **Skeleton:** the yard, the halls, the tower and chamber, the plinth and its arches, the ring and its four stairs. Walk every route in §6.5.
2. **Sight blockers:** the arch screens (at their full 6 m), the turbine houses, capacitor stacks, switch houses, control rooms and cable trays (at least 9 m). Check every line in §3 with a debug trace, including lines from the ring down into the yard.
3. **Shift actors:** the chamber shutters and the ring's segment states, driven by the Shift controller (`ASGShiftDirector`) as a function of time since T 0.
4. **Mode data:** relay positions per state, core spawns per state, sockets.
5. **Navigation:** the ring's segments as dynamic nav cost in Discharge, so bots step off a charging segment.
6. **Playtest, then art.** The tower, its crown and the arches are original landmark assets (DESIGN.md §7).
7. **Fillets:** round off the cusps where the turbine houses meet the tower, and the cable trays' east ends where they meet the arch screens.

**Level structure:** one persistent level with One File Per Actor, plus Steady and Discharge lighting scenarios.

### 7.3 Readability

- The West half is dressed in brass and orange, the East in steel and teal; the halls take their team's colour.
- The arches are numbered on both faces like a clock (I to VIII), so "arch III" is a callout everyone can read. The control rooms carry big N and S letters.
- The ring's segment lights are always visible from the ground: in Discharge, amber means charging and white means live, the same colours on every tier.
- The tower is visible from everywhere and is the map's compass: the crown's beacon faces north.

---

## 8. Mobile and tvOS notes

Collision, cover, sightlines, the ring's cycle and Shift timing are **identical on every tier** (DESIGN.md §3.4).

| Topic | Mobile (A15+) and TV (Apple TV 4K) |
|---|---|
| **The tower** | One hero mesh with an HLOD proxy for its upper part; the crown's arcs are a looping flipbook on Mobile. |
| **The live ring** | Segment state is shown by emissive strips and a decal, not by dynamic lights, so it costs the same on every tier. The pattern's timing is identical everywhere; colour-blind players get a state cue too (the strip pulses slowly while charging and glows solid while live), separate from the chevron and bar patterns that name the sets. |
| **Lighting** | Baked Steady and Discharge scenarios. The arcs in Discharge are emissive cards. |
| **Draw calls** | The yard is round and the tower hides half of it from anywhere on the ground. HLOD per quarter. Budget ≤ 1,100 draw calls in view on A15, measured in M3. |
| **Visibility-parity reference spots** | 1. A player on the far ring (53.5 m) against the tower's face. 2. A player in an arch's screen passage. 3. A player in the chamber against the core column's glow. 4. A player rounding the porch screen, seen from the court. |
| **Touch** | Interaction areas for relays, the core and the sockets are 1.5 m wider for touch. |
| **tvOS** | Controller only; no tvOS-specific geometry. |

---

## 9. Telemetry and playtest questions

Collect per state: kills by level (ring, court, band, chamber) and by range band, arch crossings, ring deaths from the hazard, relay hold times, core carry routes and times.

1. Is the ring too strong in Steady? If more than 35% of Steady kills come from the ring, raise its rails to 1.4 m (cover for a crouching player) or add a screen on its outer rail at the four diagonal segments.
2. Is the ring dead, or camped, in Discharge? If fewer than 5% of Discharge crossings use the ring, shorten the live window to 2 s. If players spend more than 20 s per life on the ring in Discharge (holding segment boundaries), put a tall pylon on the outer rail at each of the eight boundaries.
3. Do the arches favour one team? If either team wins more than 55% of fights in an arch's screen passages, widen the passages to 5 m.
4. Are spawn exits camped or bottled? If deaths within 5 s of spawning are over 10%, or most of them happen at the two outer screen passages beside the porch, lengthen the porch screen by 2 m at each end and widen the gaps beside the switch houses to 4 m.
5. Does the single fast approach decide the shared objectives in Steady? If the team that wins the first fight at the North stair (Relay B) or the South stair (the core) wins that objective more than 65% of the time, add a second, paired stair to the ring on each side of the shared one (moving the capacitor stacks and shortening the inner screens beside them).
6. Are carries too fast in Discharge? If most Discharge scores take under 12 s from pickup, move the sockets 5 m further round the band, away from the north arches.

---

## 10. Originality

Round maps built round a central tower appear in other games, so Meridian Spire's identity rests on what is specific to it: a Stormglass tower with its core chamber at ground level, a raised maintenance ring that splits the yard into a court and a band joined only by double-turn arches, and a Shift that opens the chamber and makes the ring's decking pulse live in a fixed pattern. No existing map was used as a model. Keep the tower, the ring and its segment lights prominent in art and marketing. Before public use, run the name check in DESIGN.md §5.
