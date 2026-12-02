# STORMGLASS Campaign: "Last Orders" — Design v0.3

> Status: **approved 2026-12-02, shipping at launch.** This adds a story mode to a game that was designed as multiplayer only (DESIGN.md up to v0.3). Andrew chose the tone, the protagonist, the co-op approach and to ship it with the game at launch (§10). Every name, number and estimate here is a starting value. Where this conflicts with DESIGN.md or a map doc, they win. Nothing here is built. v0.2 applied an independent review and v0.3 records the launch decision (both listed at the end).

---

## 1. Summary

A single-player story campaign of **eight missions, one per launch map**, about three to five hours long on a first play at the standard difficulty. The player leads a four-person tower crew through a job that goes wrong and ends with a decision about who controls the weather. It is a grounded thriller with human enemies only, played entirely in first person.

The campaign is built to reuse what multiplayer already needs:

| Reused from multiplayer | New for the campaign |
|---|---|
| The eight maps and their Shifts | An approach and an exit space added to each map (§5.1) |
| Weapons, kits, movement, damage values | Mission scripting, objectives and checkpoints (§7.2) |
| The bot AI (DESIGN.md §4.3) | Awareness and stealth, squad tactics, crew companions (§6) |
| The server-authoritative game code, run locally | Story presentation: voice, briefings, first-person scenes (§8) |
| Scalability tiers and content packs | Saves that sync across devices (§7.4) |

It ships inside the premium purchase at no extra charge, on every platform, and is playable offline on platforms that allow it (§7.4).

**The honest cost.** This is the largest addition to scope since the design was approved. For a conventional studio team the new work is in the order of **60 to 100 person-months**, plus outside costs for voice and performance (§9.2 breaks this down and says how uncertain it is). The campaign runs one milestone behind multiplayer while it is being built and ships with the game at launch, so launch waits for it (§9).

---

## 2. Principles

1. **Realism before spectacle.** The player's rifle and an enemy's rifle do the same damage on every difficulty. There are no bullet-sponge enemies, no bosses with health bars and no monsters or killer robots. Difficulty changes how well enemies see, react, aim and work together, how many there are, and how much help the interface gives; it never changes how many bullets a person takes.
2. **Enemies are people.** They talk to each other, suppress, flank, fall back when a fight is lost and can be surprised. They obey the same visibility rules as players: the mist in Glasshouse, the 25 m darkness rule in Lanternfall and the glare band on Saltreach blind them exactly as they blind a human opponent (DESIGN.md §3.3).
3. **The Shift is the centre of every mission.** In multiplayer the Shift is a scheduled change both teams plan around. In the campaign the crew knows each tower's schedule the same way, and each mission is planned around it: the Shift is the cover, the deadline or the way out.
4. **One world, two modes.** The multiplayer geometry of every map is unchanged in the campaign: walls, floors, cover and Shift behaviour are the ones the map docs describe, so the campaign teaches the real maps. Anything the campaign adds on top (extra spaces at the map's edge, mission dressing, a longer Shift sequence) is listed per mission in §4 and never loads in multiplayer.
5. **First person, always.** No third-person cutscenes. Briefings happen at a table with a paper map and a weather chart; story happens in front of the player's eyes or over the crew radio.
6. **Everything the player learns transfers.** Each mission teaches a multiplayer skill (a movement tool, a kit, a Shift) without a tutorial pop-up where a line from a crewmate will do.

---

## 3. Story

### 3.1 Premise

It is 2091 (DESIGN.md §4.1). The Stormglass Array fractured decades ago, and every tower still runs the last orders it was given. **Lowmark** is what is left of a coastal city: its lowest quarter drowned long ago, and the rest stays dry behind **Tidewall** only while the wall's pumps run. The pumps run on a single storm core. Lowmark's Harbour Council has hired a tower crew to pull that core from its cradle, service it and seat it again before the autumn surges.

While the core is out of its cradle, it is stolen. Finding out who bought it leads the crew to **Corvane Mutual**, an insurer that grew into a corporate enclave by pricing weather risk. Corvane has spent a year quietly buying storm cores for a programme it calls **Reconciliation**: re-linking every tower to the one intact control site, **Meridian Spire**, under a single set of command keys that Corvane would hold. Reconciliation would make the weather predictable again for the regions on Corvane's schedule. Lowmark is not on it. In Corvane's model, the Tidewall surges are an "uncovered loss".

Reconciliation needs three things besides cores, and the crew spends the campaign one step behind Corvane as it collects them:

- the Array's **command keys**: the codes a tower will accept new orders under, locked away after the Fracture in a vault only two people could open together;
- a **timing fix**: a reading from the Array's old timekeeping station, without which the towers' drifted clocks cannot be brought back into step;
- an unlocked **governor**: a tower's control unit that is not frozen to its last orders. The only one left is in the tower that fell at Saltreach before it could lock. (The fallen tower's mirrors are run by the separate drive in its Crown, which is why the Mirror Flash carries on after the governor is gone.)

### 3.2 Characters (all names are placeholders pending a name search)

**The crew**

| Name | Role | In play |
|---|---|---|
| **Rhea Calloway** (player) | Rope lead. Mid-thirties, born in Lowmark; has never known normal weather. | The player character. Voiced, never seen except hands and reflections. Chooses her own loadout, as in multiplayer. |
| **Tobias "Tobe" Lindqvist** | Core handler and medic. Sixty-three. Joined the Array as a young commissioning engineer and was on shift the night it fractured; he helped write some of the last orders, and was one of the people who locked the keys away. | Companion. Kit: heal beacon. Carries the story's history and its guilt. |
| **Amara Nwosu** | Breacher. Former Lowmark harbour guard. | Companion. Kit: breaching charge. |
| **Jun Seo** | Recon. Ex-salvage, the youngest, joined for the money. | Companion. Kit: recon drone. Usually on overwatch or on the radio. |

**The opposition**

| Name | Who they are |
|---|---|
| **Corvane Mutual** | The enclave. Polite, legalistic, sure it is the adult in the room. Its armed staff are **Loss Prevention**: well equipped, disciplined, trained to hold ground. |
| **Director Ilse Marrant** | Head of Reconciliation. Never fights. Argues her case to the player in the last two missions, and it is a good case. |
| **Wyatt Osei** | Leads the tower crew Corvane hired. Rhea's old rope partner. His crew are the most dangerous enemies in the game because they move and use kits the way the player does. |
| **The Breakers** | A salvage crew hired through a broker to steal the Lowmark core. Loud, aggressive, badly coordinated. The early-game enemy. |
| **The Lowmark Harbour Council** | The crew's client. It secretly sold the core to Corvane for a promised place on the schedule, and ordered the servicing job so the core would be out of its cradle when the "raid" came. Not villains: a council that made a bet to save its city and lost. |

### 3.3 Arc

| Act | Missions | What happens |
|---|---|---|
| **1. The job** | 1–2 | The core is stolen from Tidewall. Lowmark has nineteen days of reserve pump power. The crew traces the theft to a broker in the Lanternfall night market and learns the buyer is Corvane. |
| **2. The schedule** | 3–4 | Inside Corvane's Glasshouse arcology the crew finds the Reconciliation schedule, with Lowmark written off, and the council's signature on the sale. At Cinder Yard, where Corvane tests bought cores at the plant's furnace, they take Lowmark's core back. The pumps are safe, but the other cores have already gone on to the Spire. |
| **3. The race** | 5–7 | Tobe knows what Corvane still needs because he helped lock it away. In the Undertow habitat the crew loses the command keys to Wyatt's crew. At Hollow Peak they take the timekeeping station after Corvane has its fix, and tap it, which lets them read Reconciliation's clock from then on. At Saltreach they reach the fallen tower too late to stop its governor leaving, but Rhea shows Wyatt the schedule: his home is written off too. |
| **4. Last orders** | 8 | Corvane starts Reconciliation at Meridian Spire. Wyatt gives the crew the way in and takes his own crew off the job. The tap gives the crew Reconciliation's clock: the tower's next Discharge, when the chamber opens, and the deadline a few minutes after it, when the link becomes permanent. They fight in to the core chamber between the two. |

### 3.4 Ending, and where it leaves multiplayer

Reconciliation runs through a rig Corvane has built in the Spire's core chamber: the bought cores, the governor and the keys, wired into the tower. Marrant asks Rhea to let it finish: stable weather for most of the world, today, and an offer of a place on the schedule for Lowmark that the player has good reason not to believe. The proposed single ending is that Rhea refuses and pulls the rig's master core by hand, with the Discharge still cycling round the ring outside. The rig burns out and takes the keys and the governor with it. The Array can never again be commanded from one place.

Nothing is fixed by this. Every tower, the Spire included, goes on running its last orders, and every Shift in the game still happens on schedule. The epilogue returns to Tidewall: the core is back in its cradle, the surge warning sounds, and the crew goes back to work.

That is the multiplayer world as DESIGN.md §4.1 already describes it, and the campaign changes none of it. What the campaign adds is the reason it will stay that way: there is no fix from the top any more, so every tower and every core is settled crew against crew. Finishing the story leads into the other half of the game.

Whether the player may choose Marrant's side instead is an open question (§10).

---

## 4. Missions

Each mission runs 20 to 35 minutes and has three parts: an **approach**, the **multiplayer map** as the main space, and an **exit** (§5.1). The smaller maps make the shorter missions. Missions follow the art priority order in DESIGN.md §6 (Tidewall, Lanternfall, Glasshouse, Cinder Yard, then the rest), so the first half of the campaign is finished first.

| # | Title | Map | The job | How the Shift is used | Enemy | Teaches |
|---|---|---|---|---|---|---|
| 1 | **Low Water** | Tidewall | Pull the pump core for servicing; then defend the Pump Hall against a raid from the Dock and chase the thieves out through the Spillway. | Turbine Surge arrives on schedule mid-raid. The Main Doors seal, the fight moves up to the Turbine Gallery, and the thieves get away across the lowered Bridge to the far tunnel Ledge while the Spillway floods beneath it. | Breakers | Movement, shooting, reading a Shift warning. |
| 2 | **Dead Neon** | Lanternfall | Meet the broker in the night market, take his ledger, get out. | The crew times the meeting for the Blackout. The first third is weapons down in a lit, crowded market; the rest is a fight out through the dark by weapon light, through the Karaoke House fire doors the Blackout opens. | Breakers, the broker's guards | Lean, close quarters, light and darkness. |
| 3 | **Under Glass** | Glasshouse | Enter Corvane's arcology by the West Airlock unseen, copy the Reconciliation schedule from the Lab Ring, and cross the dome to the East Airlock. | The Condensation Vent is the plan: the mist hides the crew in the Atrium and Lab Ring, and it extends the Crown Walks, which become a way across the dome above the mist. They are exposed, and Loss Prevention holds the terraces, which are the safer way round, so the crossing is the mission's risk. | Loss Prevention | Stealth and awareness, thermal sights, the recon drone. |
| 4 | **Rolling Stock** | Cinder Yard | Reach the Core room in the Steam Trench, where Lowmark's core waits for the furnace, and carry it out of the yard. | Core Haul is on the plant's timetable. The crew times the grab so that the train forming along the Haul Line cuts the yard in two and leaves Loss Prevention's reserve on the wrong side. It can still cross by the north band, the trench and the two slow enclosed bridges, so the reserve is delayed, not stopped. | Loss Prevention, Wyatt's crew (first meeting) | Carrying a core (as in Core Rush and Groundstrike), the breaching charge, fighting round moving cover. |
| 5 | **Pressure** | Undertow | Dock at the West Lock, cross the habitat to the key vault beyond the East Lock, and get back out. | The habitat is failing. The three Hull Breaches happen in the published order (Moon Pool, Sub Dock, Reactor Hub), each one pumping the last module dry as it does in multiplayer, so one crossing is always shut and it is never the same one for long. The way out is the submarine in the Sub Dock, which reopens when the hub goes. | Wyatt's crew | Route planning as the map closes, bulkhead doors, smoke. |
| 6 | **Timekeeper** | Hollow Peak | Cross from the research station to the observatory, take the timekeeping station and hold it long enough to tap it. | Ice Line opens the chasm floor as a hidden fourth way across. Later the player chooses when to cut the rope bridge to slow the counter-attack. | Loss Prevention | Long sightlines, holding ground with the whole crew, the heal beacon. |
| 7 | **White Noon** | Saltreach | Cross the solar farm, enter the fallen tower's tube at the Root and fight through to the governor's housing in the Core Chamber; leave by the Crown. | The Mirror Flash holds its band in three fixed positions in a published cycle, and nothing can be seen through it. The crew crosses each field while the band stands between them and Corvane's marksmen, and stays out of it where its folded panels leave no cover. The second half, inside the tube, is close fighting the glare never reaches. | Loss Prevention, Wyatt's crew (last meeting) | Marksman rifles, range, using a Shift as cover. |
| 8 | **Last Orders** | Meridian Spire | Break through the yard to the core chamber and pull the rig's master core. | The chamber is sealed until the tower discharges, and the tap from mission 6 tells the crew when. The first half is the fight to be at the shutters at that moment. After the Discharge the shutters stay open and the Maintenance Ring's live decking cycles in its visible pattern for the rest of the mission. | Loss Prevention, at full strength | Everything; no new tools. |

**What each mission adds on top of the multiplayer map**

| # | Approach and exit attach at | Campaign-only dressing or states |
|---|---|---|
| 1 | West of the Gatehouse (service road); beyond the far tunnel Ledge the Bridge leads to (an outfall landing where the thieves' boats wait). Decided with the Tidewall owner (§5.2). | The core cradle and service gear in the Pump Hall. |
| 2 | The West Tea House (a covered lane into the market); the East Tea House (canal landing). | Market crowd and stalls before the Blackout. Stalls stand only where the map already has solid stall blocks. |
| 3 | West Airlock (arrival dock); East Airlock (service tunnel). | Corvane staff and lab equipment. No new states. |
| 4 | West Crew Hall (plant fence line); East Crew Hall (ash road). | The core in the Core room, which is its Core Rush position. No new states. |
| 5 | West Lock (the crew's submersible); East Lock (the key vault, a new module). | A three-breach sequence. Every state in it is a multiplayer state, but a Skirmish match has two breaches and pumps out only on the second, so the campaign needs a third step that pumps out as well. A usable submarine in the Sub Dock. |
| 6 | The research station's team hall on the east rim (mountain road), used for both arrival and exit. | Timekeeping equipment in the Observatory. No new states. If riding the cable car proves reliable in the moving-platform spike (DESIGN.md §6, M0), the crew leaves on it, with companions seated aboard by script (§7.2); otherwise by the service tunnel. |
| 7 | West Depot (salt road); beyond the Crown (the convoy's lay-by). | None: the governor's housing is already in the Core Chamber. No new states. |
| 8 | West Gate (the route Wyatt gives); none: the mission ends in the chamber. | Corvane's rig in the core chamber. No new states. |

**Mission notes that need care**

- **Dead Neon has civilians.** The market is crowded until the first shot, which is not the player's: the player cannot raise a weapon until the meeting goes wrong. The crowd then empties through the lanes within seconds and is gone before the fight is properly under way. Civilians are never targets, harming one fails the mission, and no enemy fires into the crowd. This is the scene most likely to affect the age rating (§8.4) and it is written with that in mind.
- **Under Glass can be finished without firing.** It is the one mission where stealth is the main route. If the crew is discovered it becomes a fighting withdrawal, not a failure.
- **White Noon and Last Orders are each half without a Shift.** The tube on Saltreach is never lit, and Meridian Spire is in its Steady state until the Discharge. Those halves rely on encounter design alone.
- **The core pull** in mission 8 is the one new interaction in the campaign: a slow, hands-on sequence under fire, covered by the crew. It is what tower crews exist to do, and the player has watched Tobe do it in mission 1.

---

## 5. Reusing the maps

### 5.1 Approach, map, exit

A multiplayer map is 60 to 130 m across and built for two teams starting at opposite ends. A mission needs a start, a build-up and a way out. Each mission therefore adds up to two small spaces to its map, built from the same art kit:

- **Approach** (3 to 8 minutes): where the crew arrives and the mission is set up.
- **Exit** (2 to 5 minutes): where the mission's last beat plays.

Target: the two additions together are no more than **half the multiplayer map's floor area**. They attach at the team spawn buildings or the map boundary, and they live in separate sublevels that multiplayer never loads. The main space is used more than once in most missions (in, then back out in a different Shift state), which is how a small map carries twenty minutes.

### 5.2 Rules

- Multiplayer geometry and Shift behaviour are not edited for the campaign (Principle 4).
- A campaign space may only join the map through a wall that is solid in multiplayer. In the campaign that wall has a door; in multiplayer it stays a wall.
- Mission dressing must not add or remove cover inside the multiplayer footprint beyond what §4 lists for that mission.
- Campaign spaces keep the 55 m sightline cap, because weapon ranges are tuned to it, and the same stair and gap clearances. Spawn and symmetry rules do not apply. Each map's `--check` script keeps covering the multiplayer footprint; campaign spaces get their own shape table and run the same sightline and clearance checks.
- Each map doc gains a short "Campaign" section when its mission is designed, written with whoever owns that map doc. **TIDEWALL.md is being revised by the realism pass in another thread, so mission 1's map section waits for that work to merge.**

### 5.3 Replay

Mission select opens after a mission is finished. An **alternate start** that begins a mission in its other Shift state is a candidate for after launch, along with scored challenge runs. Neither is in scope.

---

## 6. AI

### 6.1 One AI for bots and campaign

DESIGN.md §4.3 already requires bots that run on dedicated servers and on the device. The campaign AI is that same AI with more layers, never a second system:

| Layer | Multiplayer bots | Campaign |
|---|---|---|
| Navigation, aiming, weapon and kit use | ✅ | ✅ same code |
| Shift awareness (routes change, water slows, decks go live) | ✅ | ✅ same code |
| Perception limited by the server's visibility rules | ✅ | ✅ same code |
| Finding and using cover | ✅ | ✅ same code |
| Awareness states (unaware, suspicious, searching, fighting) | not used; bots always know a match is on | ✅ |
| Squad roles and coordination | light (objective play) | ✅ suppress, flank, move in turns, fall back |
| Companions that follow the player's lead | no | ✅ |
| Scripted placement and reinforcement | no | ✅ by the mission director |

The first four rows are multiplayer work that exists whether or not there is a campaign. The last four are the campaign's cost. Better cover use and squad play carry back into casual backfill and the Firing Range.

### 6.2 How enemies behave

- **Senses.** Sight is a cone with a range set by light, mist, glare and the target's movement and stance. Hearing reacts to gunfire, footsteps (by surface and speed), doors and voices. Suppressed weapons are quieter, not silent.
- **Awareness.** Suspicion builds with exposure and decays slowly. A suspicious guard investigates; a guard who finds a body or hears a shot raises the alarm by voice or radio, and the alarm travels only as far as a voice or a radio would carry it.
- **Fighting.** Squads of three to five have a leader. They take cover, keep the player's last known position under fire, send one or two members round a flank route the map docs already name, throw smoke to cross open ground and use the same kits the player has. They do not know where the player is unless one of them has seen or heard them.
- **Breaking.** A squad that has lost most of its members stops pushing and falls back to the next squad or out of the fight. Whether enemies can surrender is an open question (§10).
- **Being hurt.** Damage values are multiplayer's. A hit staggers. Wounded enemies crawling to cover or being dragged by a squadmate would add a lot to realism and a lot to animation cost; it is a stretch goal, not in the estimate.

### 6.3 Enemy types

| Type | Used by | Behaviour |
|---|---|---|
| **Rifleman** | all | The baseline. Cover, suppression, grenades. |
| **Marksman** | Loss Prevention | Holds a named long sightline. Relocates after two or three shots. |
| **Breacher** | Breakers, Wyatt's crew | Shotgun or SMG. Pushes through doors behind a charge or smoke. |
| **Support gunner** | Loss Prevention | LMG. Pins a lane so the rest can move. |
| **Shield bearer** | Loss Prevention | Carries deployable cover forward for the squad. |
| **Drone operator** | Wyatt's crew | Flies a recon drone that marks the player for their squad. Destroying the drone or stopping the operator blinds the squad. |
| **Crew lead** | Wyatt's crew | Coordinates two squads. Not tougher than anyone else; removing them makes the squads worse at working together. |

Three factions give three flavours from the same types: the **Breakers** rush and shout, **Loss Prevention** holds ground and manoeuvres by the book, and **Wyatt's crew** uses every mantle, vault and side route the map has, and kits.

### 6.4 Companions

Two crewmates are usually beside the player; Jun is usually on overwatch. Companions fight competently but leave the decisive act to the player, do not block doorways and use their kit when asked or when it is obviously right. A single context-sensitive order button covers "hold here", "move there" and "use your kit on that", depending on what the player is looking at, so it works on controllers and touch.

Two concessions to playability are deliberate and should be read as such by a project that wants realism:

- **Companions can be downed and revived but do not die** outside scripted story moments. On Realistic, a downed companion stays down until the next checkpoint.
- **Enemies do not detect companions during stealth** unless the player has been detected. Otherwise the player is punished for the AI's mistakes.

### 6.5 Difficulty

Damage is the same on every setting (Principle 1). The health and healing model is whatever multiplayer uses; DESIGN.md does not specify it yet, and the campaign does not add its own.

| Setting | What changes |
|---|---|
| **Story** | Slower enemy reactions and aim, smaller squads, more healing supplies, objective markers on. |
| **Standard** | The tuned experience. |
| **Realistic** | Enemies at full awareness and coordination, full squads, scarce healing supplies, no objective markers or hit markers. |

Aim assist on controller and touch follows the multiplayer tuning for those inputs.

---

## 7. Technology

### 7.1 Where it runs

The campaign runs in the `Stormglass` Game target with the device as its own server, the same way the Firing Range and offline bots do (DESIGN.md §3.0, §4.3). No dedicated server is used and none is paid for. Solo play can pause.

All mission logic is written server-side and replicated, as multiplayer code is. A solo game has no network connection, so that discipline is not exercised by playing; it is kept honest by a CI test that runs mission 1 as a host plus one connected client. This reduces the later cost of co-op (§10); it does not remove it. Co-op would still need its own design for hosting, pause, checkpoints and which crewmates humans replace.

### 7.2 Code structure

Two new modules join the layering in DESIGN.md §3.1:

```
SGUI → SGCampaign → SGAI → SGGameplay → SGNet/SGOnline → SGCore
```

- **`SGAI`**: controllers, perception, awareness, cover, squad coordination and companions. Used by multiplayer bots and the campaign. Built into the dedicated server.
- **`SGCampaign`**: the mission director, objectives, checkpoints, the save format and story triggers. No UI and no client-only code, so it can be built into the server if co-op later needs it.
- **Modes must not depend upward.** Game modes live in `SGGameplay` and need to add bots for backfill, but `SGAI` sits above them. `SGGameplay` therefore defines a small bot-provider interface, and `SGAI` registers its implementation at startup, the same pattern `ISGPlatformServices` uses for stores.
- Housekeeping: both modules are added to `Stormglass.uproject`, to each target that needs them and to the layer table in `ci/check_repo.py`; the engine's AI and navigation modules become dependencies of `SGAI` (navigation is already used by the blockout code), and the StateTree plugins are enabled for the Game and Server targets.

Implementation direction. Each item is an assumption until a spike in the pinned engine (5.8.4) confirms it, and the spike is the first task of phase C0:

- **Behaviour:** UE's StateTree for per-character behaviour, with squad decisions made by a small C++ coordinator per squad.
- **Cover:** the engine has no cover system. We write a generator that finds cover points from level geometry and a scorer that ranks them at run time against known threats. Multiplayer bots need this anyway.
- **Perception:** our own sight and hearing service in `SGAI`, because it must share the server's visibility rules for mist, darkness and glare with the replication code. UE's AI Perception component is used only if it can be driven by those rules.
- **Navigation:** a Shift changes where characters can walk: doors close, a bridge lowers, water slows. Three mechanisms could do this: regenerating the navmesh at run time, one prebuilt navmesh per Shift state, or nav links and modifiers switched by state. A lowered bridge cannot be done with modifiers alone. Grayboxes are spawned from blockout JSON at run time (`SGBlockoutSubsystem`), so they need run-time generation regardless; shipped art maps may not. The spike picks the mechanism and measures its cost on the Apple TV. Characters do not path onto moving platforms in the first version.
- **Shift control:** `ASGShiftDirector` today handles one Shift between two states, and `StartShift` is ignored once a Shift is scheduled. A mission can already start a Shift by calling `StartShift`. The campaign needs two additions: restoring a Shift mid-sequence when a checkpoint loads (which means saving and restoring its start time), and a sequence length set by the mission, for Undertow's third breach. Multi-step sequences and repeating cycles in general (Undertow's two Skirmish breaches, the cycles on Saltreach and Meridian Spire) are multiplayer requirements already, and the campaign builds on whatever multiplayer makes for them.
- **Missions:** a mission is a data asset with a JSON mirror (DESIGN.md §3.1) describing objectives, triggers, encounters and checkpoints. Blueprints are used for content wiring only.
- **Levels:** the multiplayer level is loaded unchanged. Campaign spaces, encounters and dressing are separate sublevels. While maps are grayboxes built from blockout JSON, campaign spaces are a second blockout file loaded on top.

### 7.3 Performance

The same encounters run on every tier, so the smallest device sets the budget.

- **Starting budget:** at most **16 full AI characters** active at once, with others asleep until the mission director wakes them. The market crowd in mission 2 is not full AI: it is up to 40 simple walkers with no perception or combat, budgeted separately.
- **Gate (phase C1):** measured on an Apple TV 4K (A12) and an iPhone 13 (A15) at 60 fps on the Mobile and TV tiers, on the worst cases and not only on mission 1: the mission 2 crowd and a full 16-character fight. Memory is measured too, since DESIGN.md §3.2 already flags A12 headroom, and the iPhone runs a full 35-minute mission to check for thermal throttling.
- **If the budget does not hold on A12:** a lower AI update rate on that device, or a lower cap for everyone. Encounter design never differs by platform.

### 7.4 Saves and offline play

- **Checkpoints.** A checkpoint stores the mission step, the map's Shift state and timing, the crew's state and the player's loadout. Checkpoints are frequent (every objective step). There is no free save. On iOS and iPadOS, where an app in the background can be closed by the system at any time, the game also writes a checkpoint when it is sent to the background outside combat.
- **Storage and sync.** Saves are written locally with a format version and synced through the account service. When two devices disagree, completed missions are merged and the furthest checkpoint in the current mission wins. On tvOS nothing may live only on the device (DESIGN.md §3.4), so tvOS needs a sign-in to keep campaign progress.
- **Moving between devices** works within a store family. The premium purchase is per store with no cross-buy (DESIGN.md §3.3), so continuing a Steam campaign on an iPad means owning the game on both.
- **Offline.** On desktop, iOS and iPadOS the campaign is fully playable offline and syncs when next online. The campaign amends two DESIGN.md rules, as DESIGN.md §4.5 records: "no progression earned offline" (§4.3) and "clients only read" progression (§3.3). The campaign save is written by the client and could be edited by a determined player. That risk is accepted because the only thing it can unlock outside the campaign is a small set of cosmetics.
- **Apple content packs.** Each mission's campaign spaces and audio are a pack layered on that map's pack (DESIGN.md §3.4). Mission 1 is not in the 2 GB install; it downloads first.

---

## 8. Presentation

### 8.1 Storytelling

- **Briefings** are playable first-person scenes of two to three minutes: the crew round a table, a paper map of the real multiplayer layout, and the tower's schedule marked on a weather chart. They teach the map before the player walks it.
- **In-mission story** is crew dialogue, radio and what the player sees. Marrant and Wyatt are voices before they are faces.
- **No collectibles.** Optional reading (the broker's ledger, the schedule, the vault log) is a few documents per mission that a crewmate will summarise aloud for players who skip them.

### 8.2 Voice and performance

Starting estimate: **2,500 to 4,000 recorded lines**. Story dialogue is the smaller part; combat lines for three enemy factions and three companions, with enough variety not to repeat, are the larger part. Eight speaking characters need full performances. The eight briefings add about twenty minutes of close-up facial performance, which needs facial capture or hand animation of the same quality. English voice at launch, subtitles in every supported language. Recording happens once, late (phase C3), from a locked script; until then all dialogue is temporary.

### 8.3 Faces

Facial animation is the most expensive part of a realistic story. The design keeps it small: the three companions and three other characters (Marrant, Wyatt, the council chair) are commissioned hero characters under DESIGN.md §7 decision 7. Everyone else wears what the weather makes them wear: respirators, storm hoods, goggles, dive masks. That fits the world and removes most facial work.

### 8.4 Rating and content

The campaign shows realistic armed violence between people, which will sit at the upper end of the age ratings multiplayer would get anyway. DESIGN.md §3.7 lists age ratings as not yet specified; the campaign's script and the market scene in mission 2 are reviewed against the target rating before recording. No gore system is proposed.

### 8.5 Accessibility

Subtitles with speaker names and direction, adjustable size, on by default. Story difficulty. A setting that replaces sound-only awareness cues with visual ones. These extend the accessibility work DESIGN.md §3.7 already owes.

---

## 9. Phases and cost

### 9.1 Phases

Each campaign phase starts **after** the multiplayer milestone that delivers what it builds on (DESIGN.md §6), so the campaign never competes with that milestone for the same unfinished systems. The price is that the campaign's last phase comes after the multiplayer beta, and launch waits for it.

| Phase | Builds on | Runs during | Contents | Exit criteria |
|---|---|---|---|---|
| **C0 — Proof** | M1 (Tidewall, bots, the Surge) | M2 | The engine spike in §7.2; `SGAI` and `SGCampaign` modules; mission director, objectives, checkpoints; mission 1 on Tidewall without approach or exit spaces | "Low Water" is playable start to finish, offline, on macOS, Windows and Linux, with a scripted Surge and a checkpoint reload mid-Shift; the host-plus-client test runs in CI |
| **C1 — Depth** | M2 (Lanternfall and Glasshouse graybox) | M3 | Awareness and stealth, squad tactics, companions, difficulty settings; hero characters commissioned; approach and exit spaces for mission 1; missions 2 and 3 in graybox; the performance gate in §7.3 | Missions 1 to 3 playable in order with temporary voice; the gate passes on iPhone and Apple TV |
| **C2 — Whole story** | M3 (all maps graybox) | M4 | Missions 4 to 8 in graybox; save sync; briefings; the full script in temporary voice; casting; the name search (§10); art for the mission 1 to 3 spaces; the campaign in the beta | The whole campaign can be played start to finish on every platform, missions 4 to 8 still in graybox |
| **C3 — Finish** | M4 (map art and audio) | M5, before launch | Rating and originality review, then script lock; voice recording; remaining art and audio for campaign spaces; hero characters integrated; localised subtitles; rating review; difficulty and accessibility passes | A new player finishes the campaign on Standard without help; all tiers meet their frame-rate targets. **This is a launch gate.** |
| **C4 — After launch** | C3 | after launch | Co-op for up to four players (if approved), alternate starts, challenge runs | — |

**What this means for launch.** The campaign ships at launch (decision D4, §10). Launch therefore waits for C3, and C3 cannot finish inside M4: voice is recorded from a script that is only locked once the whole story is playable (the end of C2 and of M4) and has passed its rating and originality review (the start of C3). Launch moves later than a multiplayer-only launch by at least the length of the C3 work that remains after beta. That minimum holds only if the campaign has its own people: the 60 to 100 person-months in §9.2 fall mostly in M2 to M4, and if the same people build both, those milestones get longer as well. To keep that as short as possible, three things start before C3:

- **Hero characters** are commissioned during C1, because they have the longest lead time of anything in the campaign. Their faces are designed, not scanned from the actors, so this does not wait for casting.
- **Casting and the script's first full draft** happen during C2, so that recording can begin as soon as the script locks.
- **Art for campaign spaces** starts in M4 for the spaces whose graybox is already signed off (missions 1 to 3, built in C1), directly behind those maps' art. This is the one deliberate exception to the rule that a phase only builds on the milestone before it. Spaces for missions 4 to 8 are grayboxed during C2 and get their art in C3.

The beta in M4 includes the campaign in whatever state it has reached, so story missions get outside playtesting before launch.

**If the schedule slips,** launch moves; the campaign is not split off into a later update. Inside the campaign the cut order is: approach and exit spaces shrunk to the minimum, then briefings reduced to voice over the paper map. Missions are not cut individually, because the story needs all eight.

**First step:** the only work before M1 finishes is paper: the mission 1 beat sheet and the Tidewall campaign section, once the Tidewall realism pass has merged.

### 9.2 Cost estimate

Order-of-magnitude figures for a conventional team, given so the size of the work is visible. They are not a schedule: DESIGN.md has not fixed team size or milestone dates, and no part of this has been prototyped. Treat each line as accurate to within a factor of two.

| Work | Person-months | Notes |
|---|---|---|
| Campaign AI layers (awareness, squads, companions) | 15–25 | On top of the multiplayer bots, which are not counted here |
| Mission spaces (14 small spaces, graybox through art) | 15–25 | Reuses each map's art kit |
| Mission scripting and encounter tuning, 8 missions | 10–16 | |
| Mission director, saves, sync, UI | 5–8 | |
| Writing, voice direction, facial and body performance | 6–10 | Plus outside costs: actors, studio, capture |
| Hero characters (6) | 4–6 | Commissioned (DESIGN.md §7 decision 7); partly outside cost |
| Testing, performance and platform work | 8–12 | Five platform families |
| **Total** | **about 60–100** | |

---

## 10. Decisions and open questions

**Decisions** (made by Andrew on 2026-12-02):

| # | Question | Decision | Alternatives not chosen |
|---|---|---|---|
| D1 | Tone | **Grounded heist thriller**: one crew, human enemies, who controls the weather | Open war story; lonely survival mystery |
| D2 | Protagonist | **Named, voiced crew lead** with a fixed crew of four | The player's own silent operator; a different crew member each mission |
| D3 | Co-op | **Solo at launch, built co-op ready** | Solo only; co-op at launch |
| D4 | When it ships | **At launch**, with the rest of the game | A free update after launch |

**Open questions** (not blocking; each is answered before the phase shown):

| Question | Proposal | Needed by |
|---|---|---|
| One ending or a final choice? | One ending (§3.4). A choice doubles the last scene's cost. | C2 |
| Can enemies surrender? | Not in the first version: they break and retreat. Surrender raises hard rating and design questions about what the player may then do. | C1 |
| Do campaign cosmetics unlock in multiplayer? | Yes, a small set (the crew's gear), with the risk in §7.4 accepted. | C2 |
| Names | Lowmark, Corvane Mutual, the mission titles and all character names need the same name search as the map names (DESIGN.md §5). "Last Orders" is already the title of a well-known novel and film, so it may not survive that search. The beta shows these names publicly, so the search comes first. | C2, before the beta |

---

## 11. Originality

The story, characters, factions and missions are written for this project and built from its own maps and Shifts. The shapes it uses are common ones: a crew of specialists, a stolen object, a corporation with a plan, a persuasive opponent on the radio, a last choice between managed order and none. Because they are common, the script gets a deliberate check before it is locked (the start of phase C3) against the best-known works that use them, and anything that reads as taken from one specific game or film is rewritten. Two places are flagged for that check now: the ending in §3.4, and the market scene in mission 2, which must not resemble scenes in other shooters where the player walks among civilians under threat.

---

**What changed in v0.2.** Fable's review of v0.1 found that missions 4 and 5 contradicted their map docs (the Cinder Yard train stops at the furnace gate and cannot be ridden; the Undertow submarine sits in a module that floods second), that the ending switched off the Shifts multiplayer depends on, that the module order broke the layering rule, and that the plan was under-costed and its phases were not really a step behind multiplayer. v0.2 redesigns missions 4, 5, 7 and 8 around how each Shift actually works, rewrites the ending so every tower keeps running, adds the bot-provider interface, states what `ASGShiftDirector` lacks, keeps damage equal on every difficulty, drops the 90 m sightline cap, moves each phase one milestone later, adds a cost estimate and raises the voice estimate. It also names the two companion concessions to realism, the save risks and the navigation choice left to the spike.

A second review then checked the rewrite against each map doc. It moved mission 7's objective to the governor housing that Saltreach already has in its Core Chamber, corrected the Tidewall Bridge and Cinder Yard crossing descriptions, and tightened the Shift-control, save and length statements.

**What changed in v0.3.** Andrew decided on 2026-12-02 that the campaign ships at launch. §9.1 now makes the campaign's finishing phase a launch gate, starts the long-lead work (hero characters, casting, campaign-space art) earlier, and puts the campaign into the beta. DESIGN.md's roadmap and decisions carry the same change.
