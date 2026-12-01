# Glasshouse: Level Design Document v0.3

> Map 2 of 8 (DESIGN.md §5.2). Modes: **Relay, Core Rush, Groundstrike**. Shift: **Condensation Vent**. Status: **paper design, ready for graybox** (planned for M2 with Lanternfall, DESIGN.md §6). Every number is a blockout starting value that playtests will change. Where this conflicts with DESIGN.md, DESIGN.md wins. Shared conventions (movement metrics, capsule, stair rules, spawn scoring) follow [TIDEWALL.md](TIDEWALL.md) unless this document says otherwise.

---

## 1. Summary

A medium map inside a botanical arcology: a glass dome fed by a Stormglass tower's moisture line. Inside, the dome is a **stepped bowl**. The atrium floor at the centre is the lowest point; a Lab Ring wraps it 5 m up; planted terraces wrap that 10 m up; two crown walks cross the top of the dome at 15 m. Two teams start in airlocks on the dome's west and east edges.

| Level | Height | Space | Fight range | Role |
|---|---|---|---|---|
| **Crown walks** | +15 m | Two narrow walks under the dome glass, north and south | 5–39 m | Exposed high routes. In Calm they are dead-end perches; after the Shift they cross the dome. |
| **Terraces and airlocks** | +10 m | Planted terraces around the bowl, walled off from it except at four overlooks | 5–47 m | The outer ring: spawns, long routes, the Orchard site |
| **Lab Ring** | +5 m | A roofed ring corridor, open to the atrium on its inner side | 5–44 m | The inner ring: fast rotations, the Seed Vault site |
| **Atrium** | 0 m | Open floor around the Moisture Column, with vine pillars and hydroponic beds | 3–30 m | The centre: the core, the Calm centre relay |

The map is **mirrored** across its north–south centre line (x = 50). North and south are deliberately different: the north holds the **Inlet** (the moisture line's pumps) and the south holds the **Orchard** (fruit trees and a pavilion), so the two halves of each team's side play differently.

**Peek side.** On a mirrored map one team gets right-hand corners where the other gets left-hand ones (TIDEWALL.md §3). The corners that matter most (the terrace doors, the pump lanes, the atrium stair heads) are double-sided: each can be taken from either side.

**The Shift, in one line:** Condensation Vent floods the bowl with mist up to 9 m (the Lab Ring ceiling), burying the atrium and the Lab Ring, and extends the crown walks' centre spans so they cross the dome. Control moves **up**: the clear terraces and crown walks become the routes that matter, and the misty centre becomes a close-range brawl where thermal sights pay off.

---

## 2. Layout

### 2.1 Diagrams

The diagrams are generated from one table of blockout shapes in [`glasshouse/glasshouse.py`](glasshouse/glasshouse.py), using the shared [`maplib.py`](maplib.py). `--check` measures the longest clear line in every zone against the 55 m cap, confirms the spawn and its exit are screened, and checks that every stair has a clear run and clear approaches (§3).

**Calm (before the Shift):**

![Glasshouse top-down, Calm](glasshouse/glasshouse-calm.svg)

**Mist (after the Shift):**

![Glasshouse top-down, Mist](glasshouse/glasshouse-mist.svg)

**Cross-section through the centre (x = 50), north on the left:**

![Glasshouse cross-section](glasshouse/glasshouse-section.svg)

**Section through the North-West Overlook (y = 38.5), west on the left:** how the overlook, the light well, the vine wall and the Lab Ring fit together.

![Glasshouse overlook section](glasshouse/glasshouse-overlook-section.svg)

### 2.2 Coordinates and footprint

- Map space is in metres. **x** runs west to east (0–100) and **y** runs north to south (0–100). The origin is the north-west corner at atrium-floor height (z = 0). In Unreal, 1 m = 100 uu.
- The dome is an octagon 100 m across. Walkable heights: 0 (atrium), +5 (Lab Ring), +10 (terraces, airlocks), +15 (crown walks). The Moisture Column rises to the **condenser crown**, a disc 20 m in radius hung at +12 to +20 around the Column, with a drip skirt to 21.5 m.
- The two sets of spawn points are about 94 m apart in a straight line; the running route is about 115 m from spawn to the enemy door and 142 m spawn to spawn.
- **Mirror line:** x = 50. Each West shape at x has an East twin at 100 − x − width.

### 2.3 Areas and callouts

West names are listed; East twins use "East". The Inlet Terrace, Orchard Terrace, atrium and crown walks are shared.

| Callout | Where (x, y) | Level | What it is |
|---|---|---|---|
| **West Airlock** | 0–14, 40–60 | +10 | Spawn: a decontamination hall, roofed at +14. Two doors in its east wall (y 41–44 and 56–59) open onto the West terrace, each with a **porch wing wall** on its outer side (y 39.5–40.5 and 59.5–60.5, x 14.5–20). Inside, a baffle wall (x 9–10) has one gap (y 48.5–51.5) that faces the solid wall between the doors, and a return screen (x 5.5–6.5, y 44–56) hides the spawn points (x 0.5–5, y 46–54). |
| **West Porch** | 14–30, 40–60 | +10 | The terrace in front of the airlock, between two staggered bay walls (y 47–48 and 54–55, 4 m tall). |
| **West Inlet bay** | 14–30, 14–40 (with the NW corner) | +10 | North bay of the West terrace. A door (y 18–21) in the full-height corner wall leads east into the Inlet Terrace; a seed-crate stack (24–26, 17.5–21.5) stands behind it. The **North-West Overlook** (x 29–30, y 37–40) is a window into the bowl. |
| **West Orchard bay** | 14–30, 60–86 (with the SW corner) | +10 | South bay. Holds the West **core socket** (22, 76). A door (y 80–83) leads into the Orchard Terrace, with a seed-crate stack behind it. The **band stair** (20.5–30, 64.5–67.5) runs down to the Lab Ring, under the terrace's inner wall. The **South-West Overlook** (y 60–63) is just north of it. |
| **Overlooks** | x 29–30, y 37–40 and 60–63 (and East twins) | +10 | The only windows from the terraces into the bowl: 3 m wide, 2.2 m tall, with a 1 m rail. Below each, the Lab Ring roof has a **light well** (x 30–36, 3 m long) so the overlook sees down into the Lab Ring and across the atrium. |
| **Vine walls** | x 30–33 under each overlook | +5 → +10 | A stepped planter wrapped in vines, standing on the Lab Ring floor inside the light well: three steps 1 m deep at +6.5, +8 and +9.5, leaving 3 m to the parapet. Up is three 1.5 m mantles and a 0.5 m step onto the overlook, through a 1.5 m gap in its rail (about 3 s); down is the same in reverse (about 1.5 s). Optional. |
| **Inlet Terrace** | 30–70, 14–29 | +10 | The north terrace, around the Inlet pumps (44–56). Two 3 m **pump lanes** cross the centre line, north (y 17.5–20.5) and south (y 24.5–27.5) of the centre pump; a pipe manifold (35–36.5, 24.5–27) breaks the south lane's line. Stairs: down to the Lab Ring (x 38–41 and twin) and up to the North Crown Walk (32–41.5, 14–17 and twin, rising east onto a 3 × 3 m landing at +15, x 41.5–44.5, that joins the stub). Stairwells are railed holes in the terrace floor; the Inlet stairwell leaves a 3 m slot (x 41–44) at the south lane's west entry. The pumps have sloped tops: they are not perches. A rail runs along the terrace's north edge under the stubs, and each +15 landing has a parapet on its pump side. |
| **Orchard Terrace** | 30–70, 71–86 | +10 | The south terrace: a tree tub, low planters and the **Orchard Pavilion** (46–54, 74–83), with 3 m lanes north (y 71–74) and south (y 83–86) of it. Stairs down to the Lab Ring (x 40–43 and twin) and up to the South Crown Walk (32–41.5, 83–86 and twin, with the same +15 landing). |
| **North / South Crown Walk** | 30–70, 8–14 and 86–92 | +15 | Narrow walks under the dome glass, with condenser fins and 1.1 m solid parapets. **Calm:** two 14.5 m stubs on each walk (x 30–44.5 and 55.5–70), closed by gates at their inner ends; the two stubs of a walk see each other across the terrace air (up to 28 m). **Mist:** the 11 m centre span extends and the gates open. Below the span is the dome's service void (out of bounds). |
| **West Lab Ring** | 30–36, 30–70, plus the north and south arms (36–64, 30–36 and 64–70) | +5 | A roofed ring corridor (ceiling +9; the roof is sloped glass, not walkable), open to the atrium on its inner side behind a **1 m solid parapet** (gaps only at the atrium stairs). Lab pods stand against the outer wall, leaving 3 m to pass. The mist fills the ring to its ceiling in Mist. |
| **Atrium** | 36–64, 36–64 | 0 | The floor of the bowl. The **Moisture Column** (r 4) stands at the centre; two **vine pillars** (r 2) at x 42 and 58; hydroponic beds (low cover) and crates. Four stairs climb to the Lab Ring. Two **condensate downpipes** (x 48–52 at the north and south edges) run full height and break lines across the atrium. |
| **Hanging gardens** | (39, 45), (39, 55) and twins | +9 to +13 | Planters hung from the condenser crown over the atrium's edge, just inside the Lab Ring parapet. They break lines between the overlooks at terrace height without blocking anything below. |

**Wall heights.** Terrace inner walls run from +10 to +15. The north bay wall (y 47–48) runs 12 m out from the airlock and ends in a 2 m return, so no spot on the Porch outside the damage zone sees both airlock doors. The corner walls between each bay and the Inlet or Orchard Terrace run full height to the dome glass; their doors are 3 m tall. Bay walls and porch wing walls are 4 m tall (to +14). The airlock is roofed at +14. Frosted glass is opaque and stops bullets on every tier.

### 2.4 How the levels connect

| From → To | Own-side link | Shared link |
|---|---|---|
| Airlock ↔ terrace | Two airlock doors | — |
| Terrace ↔ Lab Ring | Band stair (Orchard bay); overlook and vine wall (optional) | Inlet and Orchard Terrace stairs |
| Lab Ring ↔ atrium | Two stairs on the West side | — |
| Terrace ↔ crown walk | — | Stairs from the Inlet and Orchard Terraces (x 32–41.5 and twins) |
| West ↔ East at +10 | — | The two pump lanes (Inlet Terrace); either lane past the Orchard Pavilion |
| West ↔ East at +15 | — | Crown walks (Mist only) |

Every required route is a stair or a doorway; vine walls are optional. Stairs are 3 m wide; a 5 m rise is two flights of 3.9 m with a 1.5 m landing (9.3 m in plan, drawn as 9.5 m). Narrowest required points are 3 m: the terrace doors, the pump lanes, the pavilion lanes, and the gaps beside the lab pods. The stair check (§3.1) confirms every stair's run and approaches are clear of solids.

---

## 3. Sightlines

### 3.1 Check results

`glasshouse.py --check` (0.5 m grid, 720 rays per point, 0.42 m capsule inset; a result within 1 m of the cap fails). The terrace zone includes the open air over the bowl, so lines from terrace to terrace across the bowl are tested. The crown zone includes the air under the dome; the condenser crown blocks lines through the middle.

| Zone | Calm | Mist | Longest line |
|---|---|---|---|
| Atrium (0) | 30.0 m | 30.0 m | Atrium edge to the far corner, past the Column |
| Lab Ring (+5), including lines across the atrium | 43.6 m | 43.6 m | West Lab Ring's north-west corner across the atrium to the East Lab Ring |
| Terraces and airlocks (+10), including lines across the bowl | 46.9 m | 46.9 m | Along the north pump lane, between the seed crates behind the two Inlet doors (S1) |
| Crown walks (+15) | 28.4 m | 39.0 m | Calm: from one stub to the other stub's landing, across the terrace air. Mist: along a crown walk with the span out. |
| Spawn screening | none | none | No clear line from outside an airlock's damage zone to its spawn points **or to its baffle gap** |
| Stairs | clear | clear | Every stair's run and both 1.5 m approaches are free of solids |

In Mist, the 2D numbers for the atrium and Lab Ring are geometry only; the mist cuts visibility there to about 8 m (§6.3). Also checked by hand: no standable point inside the airlock has a clear line to the team's own socket.

### 3.2 Key sightlines

| # | Sightline | Length | State | Notes and counters |
|---|---|---|---|---|
| S1 | Along the north pump lane, through both Inlet doors | up to 47 m | Both | The longest line at standing height (S7, from a stair mid-flight, reaches 48 m). The seed crates behind each door stop it reaching into the bays; the south lane is broken by the manifold. |
| S2 | Lab Ring across the atrium | 25–44 m | Calm | The Column, vine pillars and downpipes break it into pockets. In Mist it disappears. |
| S3 | Overlook → Lab Ring and atrium, through the light well | 5–35 m, 5–10 m above | Calm; partly Mist | Over the Lab Ring parapet, an overlook sees the atrium floor from about 5 m past the parapet (x ≈ 41) outwards. |
| S4 | Orchard Terrace lanes | up to 35 m | Both | The pavilion splits the terrace into a north lane and a south lane. |
| S5 | Crown walk end to end | 39 m | Mist | Exposed: anyone on the span is visible from both ends and from the terraces below. |
| S6 | Crown walk → Inlet or Orchard Terrace below | 6–32 m, 5 m above | Both | The crown walks overlook only their own terrace: the full-height corner walls stop lines into the bays, the terrace inner walls and the condenser stop lines into the bowl. |

| S7 | Mid-flight on a +5 → +10 stair, under the Lab Ring roof, to another stair across the bowl | up to 48 m | Calm | Measured with the stair flights as extra sight zones. In Mist the mist fills this slot to the ceiling and the line dies. |

The check is 2D; S3, S6 and S7 are cross-level lines measured by hand.

---

## 4. Spawns

### 4.1 Relay and Core Rush (respawn)

- **Home spawn:** 12 points in the airlock, behind the baffle and return screen. Always valid.
- **Damage zone:** the airlock and a 3 m strip outside its doors (x 14–17), porches included. Enemies inside get a 3 s warning, then rising damage.
- **Forward clusters** (scored as on Tidewall, TIDEWALL.md §4.1): **Inlet bay** (4 points at 15–19, 34–39) and **Orchard bay** (4 points at 15–19, 61–66). Never in the enemy half, and never within 18 m of a live relay.
- **Core Rush:** forward clusters switch off while an enemy carrier is within 25 m of your socket. Your socket is 20 m from your airlock's south door, so defenders spawning at home still need about 3 s to reach it.

### 4.2 Groundstrike

- **Attackers:** West airlock. One attacker spawns holding the storm core. **Defenders:** East airlock.
- **Pre-round barrier:** 10 s, dropping for both teams at once. The spawn damage zones are off in Groundstrike (one life; the barrier does their job).

---

## 5. Objectives by mode

### 5.1 Relay (6v6, first to 200; relays relocate at the Shift)

| Relay | Calm position | Mist position |
|---|---|---|
| **A** (West) | Orchard Terrace, west half (37, 74), +10 | Inlet Terrace, west half (35, 24), +10 |
| **B** (centre) | Atrium, north of the Column (50, 43.5), 0 | South Crown Walk centre span (50, 89), +15 |
| **C** (East) | Orchard Terrace, east half (63, 74), +10 | Inlet Terrace, east half (65, 24), +10 |

- The relays use three levels in each state and both halves of the map. A and C sit on the shared terraces near the centre line, so they are contested: the owner arrives in about 10–11 s, the enemy in about 14 s (Tidewall's gap is 11 s against 17 s).
- At the Shift, A and C move from the Orchard to the Inlet, and B climbs from the bottom of the bowl to the top, onto the span that only exists in Mist. Both teams reach B in about 12.5 s, by the Orchard crown stair on their own side.
- Score, trigger and relocation timing are as on Tidewall (TIDEWALL.md §5.2): the warning at 100 points or half time, old relays lock at T 0, new relays live and neutral at T+10 s.

### 5.2 Core Rush (6v6)

- **Core:** spawns at the foot of the Moisture Column (50, 45), on the atrium floor. A teammate's core marker is always visible; the carrier is marked to everyone, including through mist.
- **Sockets:** each team's socket is in its own Orchard bay (22, 76 and 78, 76), 20 m from the airlock's south door and out of line with both doors. A team scores by carrying the core into the **enemy** socket. The carry climbs 10 m: atrium stair, Lab Ring, then the enemy's band stair, which tops out 10 m from the socket.
- **Carry:** the carrier moves at 90% speed and can't mantle (no vine walls). Column to the enemy socket is about 59 m of path: about 10.5 s.
- **Shift trigger:** 20 s warning when either team reaches half the score limit or half the time passes. In Mist the core's climb runs through the mist, where the carrier is hard to see but always marked.
- **Reset:** a dropped core returns to the Column after 15 s untouched. Tuning (score limit, carry speed) lives in mode data.

### 5.3 Groundstrike (5v5 ranked, one life, first to 7; defenders East)

| Site | Where | Level | Attacker approaches | Attacker arrival | Defender arrival |
|---|---|---|---|---|---|
| **Seed Vault** | East Lab Ring, north-east corner (64–70, 30–40) | +5 | 1. Atrium → north-east atrium stair. 2. Lab Ring north arm, after the NW overlook drop. 3. Inlet Terrace east half → Inlet stair down. | about **13.5 s** by the NW vine wall (about 16 s by stairs) | about **8 s** by the NE vine wall (about 12 s by stairs) |
| **Orchard** | East Orchard bay (72–84, 72–80) | +10 | 1. Orchard Terrace past the pavilion → SE door. 2. Lab Ring south arm → Orchard stair up → SE door. 3. Lab Ring → East band stair. | about **16 s** | about **7 s** (south door) |

- **Grounding zone:** a pad at each site with one full and two low cover pieces: 6 × 6 m at the Orchard, 3 × 6 m against the ring's outer wall at the Seed Vault, leaving the 3 m lane clear.
- **Rotations:** the fastest rotation for both teams is the East band stair (x 70–79.5, y 64.5–67.5): Seed Vault to Orchard in about **8 s**. Defenders can also go over the terrace (NE vine wall, then the East band) in about 9 s. Rotations are equal, so the defenders' edge comes from their spawn, not the map.
- **The NE overlook** looks straight down onto the Seed Vault through its light well: a strong defensive spot in Calm, buried-but-shallow in Mist (§6.3).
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
| T 0 | Vent | The Column's vents open and mist pours into the atrium. The crown spans start to extend; the stub gates stay shut. Old relays lock. |
| T+6 s | Spans in place | The spans lock and the gates open. Nobody can stand on a moving span (the gates keep everyone off), so it needs no moving-platform support. |
| T+8 s | Mist at full height | Mist rises from the atrium floor to +9 m over 8 s, filling the atrium and the Lab Ring to its ceiling. |
| T+10 s | New relays live | Relay mode only. |

### 6.2 How routes change

| Route | Calm | Mist | Net effect |
|---|---|---|---|
| Crown walks (+15) | Two dead-end perches each | Cross the dome; host relay B | A new top route from west to east, exposed but fast. |
| Terraces (+10) | The long outer routes | Unchanged; they become the safe, visible way round | More traffic: the bowl is now dangerous. |
| Lab Ring (+5) | Fast ring with views across the atrium | In the mist: short-range, fast, risky | The inner ring is still the shortest rotation, but you can't see who is in it. |
| Atrium (0) | The centre fight; core and relay B | Deep mist; only the core is there | Core Rush fights move into the mist. |

### 6.3 Mist rules (server-enforced)

The mist is a gameplay volume first and a visual second (DESIGN.md §3.3).

- **The volume:** the bowl inside the terrace walls, from the atrium floor up to +9 m, the Lab Ring's ceiling. A Lab Ring player's eyes (+6.65) are 2.35 m under its surface; an atrium player's eyes are 7.35 m under it. Raising it to the ceiling closes the slot under the Lab Ring roof, so lines between stairs across the bowl die in Mist too.
- **Visual:** an analytic slab fog (a custom material that integrates the same slab the server uses), identical on every tier, opaque at **8 m** of path through the mist. No exponential height fog and no surface sheet meshes, so nothing drawn crosses a sightline.
- **Server culling:** for each viewer and target, the server measures the path through the mist from the viewer's eye to three points on the target (head, chest, feet) and uses the **shortest**. If it is over 12 m, the target is not replicated to that viewer; it is restored below 11 m, leaving a 3 m margin over the 8 m visual range. To avoid pop-in, the server tests predicted positions of **both** the target and the viewer's eye (half the viewer's round trip plus 100 ms ahead, including a jump apex and standing height), so a viewer whose eye rises out of the mist gets targets before they can be seen.
- **What hides whom:** players on the atrium floor are hidden from above unless the viewer looks down steeply and close. Players on the Lab Ring are 2.35 m under the surface: the Lab Ring roof hides them from the terraces, and through a light well or across the open inner edge a viewer above sees them only out to about 18 m across the bowl. That is intended: the high ground is the advantage in Mist. The crown walks can't see into the bowl at all (the terrace inner walls and the condenser are in the way).
- **Thermal optic:** an attachment that sees through mist to 25 m. A viewer's cull distance is 25 m **while aiming down a thermal sight and for 2 s after**; swapping weapons ends the grace. Outside the mist it is a weaker 4× sight than the standard options, so it is a real trade-off in Calm.
- **Sound, shots and effects:** a culled target still makes sound. The server sends its footsteps, shots and reloads as positional sound events with no pawn attached. Tracers and muzzle flashes from a culled shooter's misses are not drawn (a hit reveals the shooter, below); a player hit by one gets the usual damage-direction indicator. Grenades, drones and deployables use the same rule as players. The killcam replays from the server's record, and spectators see what the player they are watching sees.
- **Exceptions and edge cases:**
  - Only enemies are culled; teammates are always replicated.
  - The Core Rush carrier's **marker** is always sent; the carrier's pawn follows the normal rule.
  - A shooter who damages a viewer is replicated to that viewer for 2 s, so a thermal shot from 12–25 m is never one-way.
  - Shots fired at a culled target register normally (the server decides hits); the shooter sees only the hit marker.
  - The thermal range starts at the ADS input, and the first snapshot after scoping in carries the targets it reveals.
  - Sound events are sent only within audible range, so they can't act as a position feed.
- **Cost:** 12 players means at most 72 enemy pairs per tick, which is cheap. Profile relevancy churn (targets entering and leaving) instead, with bots, in M2. An Iris filter or a Replication Graph node both work; pick the one that matches the M0 networking choice.
- Minimum brightness is clamped as in every Shift, and no tier sees further into the mist than another.

### 6.4 Movement notes

Movement metrics are Tidewall's (TIDEWALL.md §6.3). Glasshouse adds:

| Item | Value |
|---|---|
| Overlook to Lab Ring | Down the vine wall: three drops of 1.5 m or less. Dropping straight from the overlook to the Lab Ring floor is 5 m and takes Tidewall's fall damage for drops over 4 m. |
| Vine wall | +5 → +10 by three 1.5 m mantles and a 0.5 m step; about 3 s up, 1.5 s down. Optional. |
| Lab Ring inner edge | 1 m solid parapet; no open drop to the atrium. |
| Crown walk edges | 1.1 m solid parapets on both sides; the dome glass on the outer side. |

There are no lifts: the two downpipes that stand where lifts were first drawn are solid. Every climb is a stair, with the vine walls as optional shortcuts.

### 6.5 Timings from spawn (sprint, ideal path)

| Route (West spawn) | Time |
|---|---|
| Out of the airlock (spawn point → door) | about 4 s |
| To the West Lab Ring (band stair) | 7.5 s |
| To the atrium floor | 11 s |
| To relay B, Calm (atrium), by the NW vine wall | 11 s |
| To relay A, Calm (37, 74) | about 11 s (West); about 14 s for East |
| To relay A, Mist (35, 24) | 10 s (West); about 14 s for East |
| To relay B, Mist (south crown span) | 12.5 s (both teams) |
| To your own socket (Core Rush) | 7 s |
| Carrying the core from the Column to the enemy socket | about 10.5 s |

Path lengths at 6.6 m/s with stairs at 85%. The airlock's baffle and screen add about 2 s to every route, the price of a spawn whose exit can't be seen.

---

## 7. Blockout guide

### 7.1 Metrics

Same as TIDEWALL.md §7.1. Map-specific: Lab Ring corridor 6 m wide with a 4 m ceiling (+9); terrace inner wall 5 m tall (+10 to +15) with overlooks 3 m wide and 2.2 m tall; light wells 6 × 3 m; crown walks 6 m wide; stairs of 5 m rise are two 2.5 m flights (3.9 m each) with a 1.5 m landing, 9.3 m in all.

### 7.2 Build order (M2 graybox)

1. **Skeleton:** the four levels, the dome shell, the Column and downpipes. Walk every route in §6.5.
2. **Sight blockers:** terrace inner walls, overlooks and light wells, bay and wing walls, Inlet pumps and manifold, Orchard Pavilion, seed crates, vine pillars, hanging gardens, lab pods. Check every line in §3 with a debug trace.
3. **Shift actors:** crown spans and their gates, the mist volume (a replicated height value driving both the slab fog and the server's culling volume) and the vents, driven by the Shift controller (`ASGShiftDirector`).
4. **Mist culling:** the server-side relevancy rule in §6.3, with sound events for culled targets.
5. **Mode data:** relay positions per state, core and sockets, Groundstrike sites and round schedule in data assets.
6. **Navigation:** nav links for the vine walls; bots treat mist as low visibility.
7. **Playtest, then art.** The Moisture Column, the condenser crown and the dome are original landmark assets (DESIGN.md §7).

**Level structure:** one persistent level with One File Per Actor, plus Calm and Mist lighting scenarios. The dome's glass is mostly frosted below +15 to keep translucency cheap.

### 7.3 Readability

- West is dressed in amber planting lights and bamboo; East in blue grow lights and ferns. The north (Inlet) is pipes and pumps; the south (Orchard) is fruit trees and the pavilion.
- The condenser crown hangs over the whole bowl and can be seen from everywhere under the dome, so it always marks the centre; the Column itself is seen from the atrium, the Lab Ring and the overlooks. The feeding tower is visible through the dome glass to the north.
- Callouts are painted at each stair head and overlook.

---

## 8. Mobile and tvOS notes

Collision, cover, sightlines, mist culling and Shift timing are **identical on every tier** (DESIGN.md §3.4).

| Topic | Mobile (A15+) and TV (Apple TV 4K) |
|---|---|
| **Mist** | The same analytic slab fog on every tier (no volumetric fog, no sheet meshes), opaque at 8 m of path. The server's culling, not the visual, decides what is hidden. |
| **Thermal optic** | A post-process mask over the scope only; cheap. |
| **Glass** | Frosted opaque panels below +15 (opaque and bullet-blocking on every tier); clear glass only in the dome's upper half (one translucent layer, sorted once). |
| **Lighting** | Baked Calm and Mist scenarios; grow lights are emissive. |
| **Plants** | Foliage cards with no wind animation on TV; vines and hanging gardens are static meshes with collision matching every tier. |
| **Draw calls** | The bowl is open, so occlusion is weaker than on Tidewall. Use HLODs per terrace bay and the Lab Ring's roof as an occluder. Budget: ≤ 1,200 draw calls in view on A15, measured in M2. |
| **Visibility-parity reference spots** | 1. A crown walk against the dome sky. 2. The Lab Ring through a light well in Mist, seen from an overlook. 3. The atrium floor in Calm under the condenser crown (darkest spot). 4. A terrace bay against foliage. 5. A thermal-optic target in the mist. 6. A player on the far crown stub at 39 m. |
| **Touch** | Vine walls show an auto-mantle prompt; no required route needs one. Interaction areas for relays, core and sockets are 1.5 m wider for touch. |
| **tvOS** | Controller only; no tvOS-specific geometry. |

---

## 9. Telemetry and playtest questions

Collect per state: kills and deaths by level, time per level, relay hold time, core carry routes and times, Groundstrike site picks and win rates, vine wall use, and thermal-optic pick rate.

1. In Mist, does anyone fight in the atrium outside Core Rush? If it's empty, move the core's spawn or relay B's Calm spot so the mist matters more.
2. Is the thermal optic a must-pick in Mist? If its pick rate in Mist is over 40%, cut its range to 20 m.
3. Do the overlooks get camped? If overlook kills dominate, narrow all four to 2 m or hang a planter in front of each.
4. Is S1 along the north pump lane (up to 47 m) too strong? If so, move both seed-crate stacks 2 m closer to their doors.
5. Is relay B on the crown span too exposed to hold? If hold times are under 10 s, add low cover on the span.
6. In Mist, are relays A and C held from the North Crown Walk above them (11 m up, no relay of its own)? If so, add a frosted screen on the walk's terrace side over each relay.
7. In Groundstrike, do defenders win the Orchard on arrival time (they get there about 9 s ahead, and two attacker routes share the SE door)? If attack win rate there is under 45%, add a second door into the East Orchard bay from the Orchard Terrace.
8. In Groundstrike, is the Seed Vault too easy to defend from the NE overlook? If attack win rate there is under 45%, move the site 4 m south, out from under the light well.

---

## 10. Originality

Domes and greenhouses appear in other games, so Glasshouse's identity rests on what is specific to it: the stepped bowl around the Moisture Column, the condenser crown, mist that rises from the bottom while the crown walks extend at the top, and the Inlet and Orchard halves. The review found no map it copies. Keep those prominent in art and marketing. Before public use, run the name check in DESIGN.md §5.
