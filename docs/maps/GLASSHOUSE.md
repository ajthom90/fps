# Glasshouse: Level Design Document v0.1

> Map 2 of 8 (DESIGN.md §5.2). Modes: **Relay, Core Rush, Groundstrike**. Shift: **Condensation Vent**. Status: **paper design, ready for graybox** (planned for M2 with Lanternfall, DESIGN.md §6). Every number is a blockout starting value that playtests will change. Where this conflicts with DESIGN.md, DESIGN.md wins. Shared conventions (movement metrics, capsule, stair rules, spawn scoring) follow [TIDEWALL.md](TIDEWALL.md) unless this document says otherwise.

---

## 1. Summary

A medium map inside a botanical arcology: a glass dome fed by a Stormglass tower's moisture line. Inside, the dome is a **stepped bowl**. The atrium floor at the centre is the lowest point; a Lab Ring wraps it 5 m up; planted terraces wrap that 10 m up; two crown walks cross the top of the dome at 15 m. Two teams start in airlocks on the dome's west and east edges.

| Level | Height | Space | Fight range | Role |
|---|---|---|---|---|
| **Crown walks** | +15 m | Two narrow walks under the dome glass, north and south | 5–39 m | Exposed high routes. In Calm they are dead-end perches; after the Shift they cross the dome. |
| **Terraces and airlocks** | +10 m | Planted terraces around the bowl, walled off from it except at four overlooks | 5–52 m | The outer ring: spawns, long routes, the Orchard site |
| **Lab Ring** | +5 m | A roofed ring corridor, open to the atrium on its inner side | 5–45 m | The inner ring: fast rotations, the Seed Vault site |
| **Atrium** | 0 m | Open floor around the Moisture Column, with vine pillars and hydroponic beds | 3–30 m | The centre: the core, the Calm centre relay |

The map is **mirrored** across its north–south centre line (x = 50). North and south are deliberately different: the north holds the **Inlet** (the moisture line's pumps) and the south holds the **Orchard** (fruit trees and a pavilion), so the two halves of each team's side play differently.

**The Shift, in one line:** Condensation Vent floods the bowl with mist up to 7.5 m, burying the atrium and the Lab Ring, and extends the crown walks' centre spans so they cross the dome. Control moves **up**: the clear terraces and crown walks become the routes that matter, and the misty centre becomes a close-range brawl where thermal sights pay off.

---

## 2. Layout

### 2.1 Diagrams

The diagrams are generated from one table of blockout shapes in [`glasshouse/glasshouse.py`](glasshouse/glasshouse.py), using the shared [`maplib.py`](maplib.py). `--check` measures the longest clear line in every zone against the 55 m cap and confirms the spawns are screened (§3). It takes about thirty seconds.

**Calm (before the Shift):**

![Glasshouse top-down, Calm](glasshouse/glasshouse-calm.svg)

**Mist (after Condensation Vent):**

![Glasshouse top-down, Mist](glasshouse/glasshouse-mist.svg)

**Cross-section through the centre (x = 50), north on the left:**

![Glasshouse cross-section](glasshouse/glasshouse-section.svg)

### 2.2 Coordinates and footprint

- Map space is in metres. **x** runs west to east (0–100) and **y** runs north to south (0–100). The origin is the north-west corner at atrium-floor height (z = 0). In Unreal, 1 m = 100 uu.
- The dome is an octagon 100 m across. Walkable heights: 0 (atrium), +5 (Lab Ring), +10 (terraces, airlocks), +15 (crown walks). The Moisture Column and the lift shafts rise to the **condenser crown**, a disc 20 m in radius hung at +12 to +20 around the Column.
- Spawn to spawn is about 86 m in a straight line, and 110–130 m of running.
- **Mirror line:** x = 50. Each West shape at x has an East twin at 100 − x − width.

### 2.3 Areas and callouts

West names are listed; the East twin uses "East". The atrium, Inlet Terrace, Orchard Terrace and crown walks are shared.

| Callout | Where (x, y) | Level | What it is |
|---|---|---|---|
| **West Airlock** | 0–14, 40–60 | +10 | Spawn: a decontamination hall. A baffle wall (x 9–10) with one gap (y 48.5–51.5) and a return screen (x 5.5–6.5, y 44–56) hide the spawn points (x 0.5–5, y 46–54). Three doors in its east wall (y 40.5–43.5, 48.5–51.5, 56.5–59.5) open onto the West terrace. |
| **West Porch** | 14–30, 47–55 | +10 | The terrace bay outside the airlock's middle door, between two staggered bay walls. Holds the West **core socket** (24, 50). |
| **West Inlet Terrace** | 14–30, 14–47 (with the NW corner) | +10 | North bay of the West terrace. A door (y 18–21) leads east into the Inlet Terrace. The **North-West Overlook** (x 29–30, y 37–40) is a window into the bowl. |
| **West Orchard Terrace** | 14–30, 55–86 (with the SW corner) | +10 | South bay. A door (y 80–83) leads into the Orchard Terrace. The **South-West Overlook** (y 60–63) is beside the stair down to the Lab Ring. |
| **Overlooks** | x 29–30, y 37–40 and 60–63 (and East twins) | +10 | The only windows from the terraces into the bowl. A planter ledge at +7 inside each makes the drop to the Lab Ring two short steps (no fall damage). A **vine wall** under each is the optional climb back up (a chain of mantles). |
| **Inlet Terrace** | 30–70, 14–30 | +10 | The north terrace, around the Inlet pumps (44–56). It crosses the centre line only through the **Pump Jog**, a 2 m lane (y 24–26) under the centre pump. Stairs: down to the Lab Ring (x 38–41 and twin) and up to the North Crown Walk (x 31–34 and twin). |
| **Orchard Terrace** | 30–70, 70–86 | +10 | The south terrace: tree tubs and the **Orchard Pavilion** (46–54, 73–83), with a lane north (y 71–73) and south (y 83–86) of it. Stairs down to the Lab Ring (x 40–43 and twin) and up to the South Crown Walk. |
| **North / South Crown Walk** | 30–70, 8–14 and 86–92 | +15 | Narrow walks under the dome glass, with condenser fins. **Calm:** two 12 m stubs on each walk (x 30–42 and 58–70). **Mist:** the 16 m centre span extends and the walk crosses the dome. |
| **West Lab Ring** | 30–36, 30–70, plus the north and south arms (36–64, 30–36 and 64–70) | +5 | A roofed ring corridor (ceiling +9) around the atrium, open to it on the inner side. Lab pods break the long sides. Stairs go down to the atrium (two per side) and up to the terraces. |
| **Atrium** | 36–64, 36–64 | 0 | The floor of the bowl. The **Moisture Column** (r 4) stands at the centre; two **vine pillars** (r 2) at x 42 and 58; hydroponic beds (low cover) and crates. Four stairs climb to the Lab Ring. The **lifts** in solid shafts at the north and south edges (x 48–52) run 0 ↔ +5. |
| **Hanging gardens** | (39, 45), (39, 55) and twins | +9 to +13 | Planters hung from the condenser crown over the Lab Ring's inner edge. They break lines between the overlooks at terrace height without blocking anything below. |

### 2.4 How the levels connect

| From → To | Own-side link | Shared link |
|---|---|---|
| Airlock ↔ terrace | Three airlock doors | — |
| Terrace ↔ Lab Ring | Stair in the South-West bay (y 59–62); overlook drop (down); vine wall (up) | Inlet and Orchard Terrace stairs |
| Lab Ring ↔ atrium | Two stairs on the West side | Lifts (north and south) |
| Terrace ↔ crown walk | — | Stairs from the Inlet and Orchard Terraces (x 31–34 and twins) |
| West ↔ East at +10 | — | Pump Jog (Inlet Terrace); either lane past the Orchard Pavilion |
| West ↔ East at +15 | — | Crown walks (Mist only) |

Every required route is a stair or a doorway; the lifts, vine walls and overlook drops are optional. Stairs are 3 m wide with a landing every 3.5 m of rise (5 m rises are two flights). Narrowest required points: the Pump Jog (2 m) and the terrace doors (3 m).

---

## 3. Sightlines

### 3.1 Check results

`glasshouse.py --check` (0.5 m grid, 720 rays per point, 0.42 m capsule inset). The terrace zone includes the open air over the bowl, so lines from terrace to terrace across the bowl are tested. The crown zone includes the air under the dome; the condenser crown blocks lines through the middle.

| Zone | Calm | Mist | Longest line |
|---|---|---|---|
| Atrium (0) | 29.9 m | 29.9 m | Atrium edge to the far corner, past the Column |
| Lab Ring (+5), including lines across the atrium | 45.2 m | 45.2 m | North-West corner of the Lab Ring across the atrium to the East Lab Ring |
| Terraces and airlocks (+10), including lines across the bowl | 51.8 m | 51.8 m | West Inlet Terrace corner, through the NW door, along the Inlet Terrace to its east end |
| Crown walks (+15) | 12.0 m | 39.1 m | Along a crown walk (span extended in Mist) |
| Spawn screening | none | none | No clear line from outside an airlock's damage zone to its spawn points |

In Mist, the 2D numbers for the atrium and Lab Ring are geometry only; the mist cuts visibility there to about 10 m (§6.3).

### 3.2 Key sightlines

| # | Sightline | Length | State | Notes and counters |
|---|---|---|---|---|
| S1 | Along the Inlet Terrace, west bay door to the east end | 40–52 m | Both | The longest line on the map. The Pump Jog's centre pump stops it at the centre for anyone standing in the jog. |
| S2 | Lab Ring across the atrium | 25–45 m | Calm | The Column, vine pillars and lift shafts break it into pockets. In Mist it disappears. |
| S3 | Overlook → far Lab Ring and atrium | 20–40 m, 5–10 m above | Calm; partly Mist | The overlooks are the only places the terraces see into the bowl. In Mist they see only the top of the mist (§6.3). |
| S4 | Orchard Terrace lanes | up to 40 m | Both | The pavilion splits the terrace into a north lane and a south lane. |
| S5 | Crown walk end to end | 39 m | Mist | Exposed: anyone on the span is visible from both ends and from the terraces below. |
| S6 | Crown walk → terrace below | 6–20 m, 5 m above | Both | The crown stubs are perches over the Inlet and Orchard Terraces in Calm. |

The check is 2D; S3 and S6 are cross-level lines listed by hand.

---

## 4. Spawns

### 4.1 Relay and Core Rush (respawn)

- **Home spawn:** 12 points in the airlock, behind the baffle and return screen. Always valid.
- **Damage zone:** the airlock and a 3 m strip outside its doors. Enemies inside get a 3 s warning, then rising damage.
- **Forward clusters** (scored as on Tidewall, TIDEWALL.md §4.1): **Inlet bay** (4 points at 16–24, 24–34) and **Orchard bay** (4 points at 16–24, 66–76). Never in the enemy half or on the Lab Ring.
- **Relay:** owning your home-side relay adds a 4-point cluster beside it (Calm: on your Lab Ring side; Mist: in your Inlet bay).
- **Core Rush:** forward clusters switch off while an enemy carrier is within 25 m of your socket, so defenders can't spawn on top of a delivery.

### 4.2 Groundstrike

- **Attackers:** West airlock. One attacker spawns holding the storm core. **Defenders:** East airlock.
- **Pre-round barrier:** 10 s, dropping for both teams at once.

---

## 5. Objectives by mode

### 5.1 Relay (6v6, first to 200; relays relocate at the Shift)

| Relay | Calm position | Mist position |
|---|---|---|
| **A** (West) | West Lab Ring, mid-side (33, 50), +5 | West Inlet bay (22, 26), +10 |
| **B** (centre) | Atrium, north of the Column (50, 43.5), 0 | North Crown Walk centre span (50, 11), +15 |
| **C** (East) | East Lab Ring (67, 50), +5 | East Inlet bay (78, 26), +10 |

- Every relay moves **up** at the Shift, out of the mist. The centre relay moves from the bottom of the bowl to the top, onto the span that only exists in Mist. Both teams reach it in about 11 s, by the crown stairs on their own side.
- A and C move into each team's own Inlet bay: the owner arrives in about 6 s, the enemy in about 14 s (across the Pump Jog or the crown walk). They are close enough to the Inlet Terrace to be contested.
- Score, trigger and relocation timing are as on Tidewall (TIDEWALL.md §5.2): the warning at 100 points or half time, old relays lock at T 0, new relays live and neutral at T+10 s.

### 5.2 Core Rush (6v6)

- **Core:** spawns at the foot of the Moisture Column (50, 45), on the atrium floor. A teammate's core marker is always visible; the carrier is marked to everyone, including through mist.
- **Sockets:** each team's socket is on its own Porch (24, 50 and 76, 50), outside its airlock's middle door. A team scores by carrying the core into the **enemy** socket. The carrier climbs 10 m from the atrium to the enemy terraces: by the atrium stairs, the Lab Ring and the band stair, or by a lift and a vine wall.
- **Shift trigger:** 20 s warning when either team reaches half the score limit or half the time passes. In Mist the core's climb runs through the mist, where the carrier is hard to see but always marked.
- **Reset:** a dropped core returns to the Column after 15 s untouched. Tuning (score limit, carry speed) lives in mode data.

### 5.3 Groundstrike (5v5 ranked, one life, first to 7; defenders East)

| Site | Where | Level | Attacker approaches | Defender rotation |
|---|---|---|---|---|
| **Seed Vault** | East Lab Ring, north-east corner (64–70, 30–42) | +5 | 1. Atrium → north-east stair. 2. Lab Ring north arm from the West side. 3. Inlet Terrace east half → stair down. | East airlock north door → North-East Overlook drop: about **7.5 s** |
| **Orchard** | East Orchard Terrace (74–86, 72–82) | +10 | 1. Orchard Terrace past the pavilion. 2. Lab Ring south arm → stair up. 3. East band from the South-East Overlook vine wall. | East airlock south door: about **7 s** |

- **Grounding zone:** a 6 × 6 m pad at each site with one full and two low cover pieces.
- **Rotations:** defenders rotate between sites by the vine wall at the North-East Overlook and the east terrace in about **10 s**; attackers rotate through the Lab Ring and the Orchard stair in about **11 s**. This is closer than Tidewall's 8 s gap.
- **Calm** favours the Seed Vault attack through the atrium (short, many angles). **Mist** buries the Seed Vault in mist: attacks there become close-range and thermal sights matter, while the Orchard stays clear and long-range.
- **Round schedule:** as on Tidewall (TIDEWALL.md §5.4): rounds 1–3 Calm, 4–6 Mist, side swap, 7–9 Calm, 10–12 Mist, decider in Mist.
- **Balance target:** attack round win rate within 45–55% for each site in each state.

---

## 6. Condensation Vent

### 6.1 Sequence (respawn modes)

| Time | Event | Players see and hear |
|---|---|---|
| T−20 s | Warning | The feeding tower to the north flares; the moisture line groans. HUD banner "CONDENSATION VENT IN 20". In Relay, new relay positions appear as ghost markers. |
| T−10 s | Vents prime | Frost forms on the Column; the crown walks' span motors whine. |
| T 0 | Vent | The Column's vents open and mist pours into the atrium. The crown spans start to extend. Old relays lock. |
| T+6 s | Spans in place | The crown spans lock and are walkable. Nobody stands where a span moves (it slides out from under the stub's floor), so nothing can push or crush. |
| T+8 s | Mist at full height | Mist rises from the atrium floor to +7.5 m over 8 s, covering the atrium and the Lab Ring. |
| T+10 s | New relays live | Relay mode only. |

### 6.2 How routes change

| Route | Calm | Mist | Net effect |
|---|---|---|---|
| Crown walks (+15) | Two dead-end perches each | Cross the dome; host relay B | A new top route from west to east, exposed but fast. |
| Terraces (+10) | The long outer routes | Unchanged; they become the safe, visible way round | More traffic: the bowl is now dangerous. |
| Lab Ring (+5) | Fast ring with views across the atrium | In the mist: short-range, fast, risky | The inner ring is still the shortest rotation, but you can't see who is in it. |
| Atrium (0) | The centre fight; core and relay B | Deep mist; only the core is there | Core Rush fights move into the mist. |

### 6.3 Mist rules (server-enforced)

- **Visibility:** about 10 m inside the mist for normal sights. The mist renders the same on every tier.
- **Server culling** (DESIGN.md §3.3): for each pair of players, the server measures how much of the line between their eyes passes through the mist volume (the bowl below +7.5 m). If more than 12 m of it does, the target is not replicated to the viewer. Hysteresis (cull above 12 m, restore below 11 m) prevents flicker.
- **Thermal optic:** an attachment that sees through mist to 25 m. For a client with a thermal optic equipped (not only while aiming, to avoid churn), the cull distance is 25 m. Outside the mist it is a weaker 4× sight than the standard options, so it is a real trade-off in Calm.
- **The mist surface:** a player on a terrace or a crown walk looking down sees the top of the mist. Enemies near the surface (for example at the Lab Ring's rail) can be visible from above while the mist path stays under 12 m; moving away from the rail or into the atrium hides them. This is intended: the high ground is the advantage in Mist.
- **Sound** is unaffected; footsteps in the mist carry as usual.
- Minimum brightness is clamped as in every Shift, and no tier sees further into the mist than another.

### 6.4 Movement notes

Movement metrics are Tidewall's (TIDEWALL.md §6.3). Glasshouse adds:

| Item | Value |
|---|---|
| Overlook drop | +10 → planter ledge at +7 → Lab Ring +5: two drops under 4 m, no fall damage |
| Vine wall | +5 → +10 by three mantles of 1.6 m and a ledge; about 3 s. Optional. |
| Lifts | 0 ↔ +5, 3 s ride, 6 s cycle, doors open on the atrium and the Lab Ring. Optional. If the M0 moving-platform spike fails, the lifts stay as solid shafts and the stairs carry all traffic. |
| Crown walk edges | 1.1 m solid parapets on both sides; the dome glass on the outer side |

### 6.5 Timings from spawn (sprint, ideal path)

| Route (West spawn) | Time |
|---|---|
| Out of the airlock (spawn point → middle door) | 3 s |
| To the West Lab Ring (band stair) | 6.5 s |
| To the atrium floor | 9 s |
| To relay A, Calm (33, 50) | 8 s |
| To relay A, Mist (22, 26) | 6.5 s (West); about 14 s for East |
| To relay B, Mist (crown span) | 11 s (both teams) |
| To the enemy socket (Core Rush), from the Column | about 12 s |

Path lengths at 6.6 m/s with stairs at 85%. The airlock's baffle and screen add about 2 s to every route.

---

## 7. Blockout guide

### 7.1 Metrics

Same as TIDEWALL.md §7.1. Map-specific: Lab Ring corridor 6 m wide with a 4 m ceiling (+9); terrace inner wall 5 m tall (+10 to +15) with overlooks 3 m wide and 2.2 m tall; crown walks 6 m wide; stairs of 5 m rise are two 2.5 m flights (3.9 m each) with a 1.5 m landing, 9.5 m in all.

### 7.2 Build order (M2 graybox)

1. **Skeleton:** the four levels, the dome shell, the Column and lift shafts. Walk every route in §6.5.
2. **Sight blockers:** terrace inner walls and overlooks, bay walls, Inlet pumps, Orchard Pavilion, vine pillars, hanging gardens, lab pods. Check every line in §3 with a debug trace.
3. **Shift actors:** crown spans, the mist volume (a replicated height value driving both the visual and the server's culling volume) and the vents, driven by the Shift controller (`ASGShiftDirector`).
4. **Mist culling:** a server-side relevancy check (Iris filter or Replication Graph node, per the M0 networking choice) that measures each viewer–target line through the mist volume. Profile it at 12 players with bots.
5. **Mode data:** relay positions per state, core and sockets, Groundstrike sites and round schedule in data assets.
6. **Navigation:** nav links for the lifts, overlook drops and vine walls; bots treat mist as low visibility.
7. **Playtest, then art.** The Moisture Column, the condenser crown and the dome are original landmark assets (DESIGN.md §7).

**Level structure:** one persistent level with One File Per Actor, plus Calm and Mist lighting scenarios. The dome's glass is mostly frosted below +15 to keep translucency cheap.

### 7.3 Readability

- West is dressed in amber planting lights and bamboo; East in blue grow lights and ferns. The north (Inlet) is pipes and pumps; the south (Orchard) is fruit trees and the pavilion.
- The Moisture Column is visible from every level and always marks the centre. The feeding tower is visible through the dome glass to the north.
- Callouts are painted at each stair head and overlook.

---

## 8. Mobile and tvOS notes

Collision, cover, sightlines, mist culling and Shift timing are **identical on every tier** (DESIGN.md §3.4).

| Topic | Mobile (A15+) and TV (Apple TV 4K) |
|---|---|
| **Mist** | Height fog with a fixed density, plus a few sheet meshes at the surface; no volumetric fog. The server's culling, not the visual, decides what is hidden, so a thinner-looking mist on any tier gives no advantage. Density is tuned per tier so the visual range matches 10 m. |
| **Thermal optic** | A post-process mask over the scope only; cheap. |
| **Glass** | Frosted opaque panels below +15; clear glass only in the dome's upper half (one translucent layer, sorted once). |
| **Lighting** | Baked Calm and Mist scenarios; grow lights are emissive. |
| **Plants** | Foliage cards with no wind animation on TV; vines and hanging gardens are static meshes with collision matching every tier. |
| **Draw calls** | The bowl is open, so occlusion is weaker than on Tidewall. Use HLODs per terrace bay and the Lab Ring's roof as an occluder. Budget: ≤ 1,200 draw calls in view on A15, measured in M2. |
| **Visibility-parity reference spots** | 1. A crown walk against the dome sky. 2. The Lab Ring rail in Mist seen from an overlook. 3. The atrium floor in Calm under the condenser crown (darkest spot). 4. A terrace bay against foliage. 5. A thermal-optic target in the mist. |
| **Touch** | Vine walls show an auto-mantle prompt; no required route needs one. Interaction areas for relays, core and sockets are 1.5 m wider for touch. |
| **tvOS** | Controller only; no tvOS-specific geometry. |

---

## 9. Telemetry and playtest questions

Collect per state: kills and deaths by level, time per level, relay hold time, core carry routes and times, Groundstrike site picks and win rates, overlook drop and vine wall use, and thermal-optic pick rate.

1. In Mist, does anyone fight in the atrium outside Core Rush? If it's empty, move the core's spawn or relay B's Calm spot so the mist matters more.
2. Is the thermal optic a must-pick in Mist? If its pick rate in Mist is over 40%, cut its range to 20 m.
3. Do the overlooks get camped? If overlook kills dominate, narrow them to 2 m or add a hanging planter in front of each.
4. Is S1 along the Inlet Terrace (up to 52 m) too strong? If so, add a pump housing in the west half of the terrace.
5. Is relay B on the crown span too exposed to hold? If hold times are under 10 s, add low cover on the span.
6. In Groundstrike, is the Seed Vault too easy to defend from the overlook drop? If attack win rate there is under 45%, move the North-East Overlook 3 m south.

---

## 10. Originality

Domes and greenhouses appear in other games, so Glasshouse's identity rests on what is specific to it: the stepped bowl around the Moisture Column, the condenser crown, mist that rises from the bottom while the crown walks extend at the top, and the Inlet and Orchard halves. Keep those prominent in art and marketing. Before public use, run the name check in DESIGN.md §5.
