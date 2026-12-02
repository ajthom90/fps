# Tidewall graybox

A playable blockout of Tidewall ([TIDEWALL.md](../TIDEWALL.md) v0.4), with the Turbine Surge, built to answer one question first: **can defenders rotate between the Groundstrike sites too fast?**

Short answer from measured routes (not yet a playtest): without help the defenders' advantage was about 9.4 s against the doc's 8 s. The Annex dock doors bring it back to 8.3 s. See [Rotation result](#rotation-result).

## How it is built

The level is generated, not hand-placed, the same way as the test range:

1. `Tools/tidewall/blockout.py` turns the layout doc's tables (it imports them from `make_diagrams.py`, the script that draws the diagrams) into `Content/Data/Blockout/Tidewall.json`: 474 named boxes (floors, walls, roofs, stairs as ramps, cover, water, two landmarks) plus 1160 drawn-only detail pieces (stair treads, handrails and posts, door frames, wall plinths and copings, roof beams; the game draws them as instances and the dedicated server skips them), 12 player starts, named points, routes, the Shift's moving parts, lights, the navigation bounds and screenshot views.
2. `Content/Maps/Tidewall.umap` is an empty level (made once by `Tools/tidewall/create_map.py`).
3. `USGBlockoutSubsystem` builds the JSON at begin play on the server and on every client, in the same order, so each piece has the same name everywhere and works as a movement base over the network. Maps opt in through `[/Script/SGGameplay.SGBlockoutSubsystem] BlockoutMaps` in `DefaultGame.ini`.

To change the layout, edit the tables or the explicit geometry in `blockout.py`, run it, and commit the JSON:

```bash
python3 Tools/tidewall/blockout.py --stats
```

Coordinates follow the doc: map x is east (UE +X), map y is south (UE +Y), metres × 100. The ocean is north.

## The Shift

`ASGShiftDirector` (spawned by the server, always relevant) replicates one value: the server time of T 0. Every machine moves the doors, shutters, gates, bridge and water from that time, so all clients agree without replicating each moving part. The HUD shows "TURBINE SURGE IN n" during the warning.

| Part | Movement | When (doc §6.1) |
|---|---|---|
| Main Doors | slide 6 m sideways | T−5 s, over 5 s |
| Gallery shutters and North Stairs landing doors | rise 5 m | T 0, over 2 s |
| Gallery stair gates | rise 6 m | T 0, over 2 s |
| Bridge | lowers 5 m | T 0, over 6 s |
| Water | rises 0.95 m (0.15 m to 1.1 m) | T 0, over 8 s |

Wading caps speed at 4.0 m/s in water deeper than 0.5 m and 3.0 m/s deeper than 0.9 m (`USGCharacterMovementComponent::GetMaxSpeed`). Client and server compute it the same way from the replicated Shift time, so they agree once the water has settled; while it rises, the client's estimate of server time can lag by about a round trip, which may cost a correction at the moment a threshold is crossed. Depth is the water's height above the channel and basin floor, the same everywhere in the water, so the 4.0 m/s band only lasts about 3 s of the rise. The cap applies while walking, not in the air, so jumping through water is not slowed yet.

Console (server):

| Command | Effect |
|---|---|
| `sg.Shift.AutoStartSeconds` | Respawn-mode stand-in: warning starts this many seconds after play begins (default 240, 0 = never). Set early with `-dpcvars=`. |
| `sg.Shift.Start [warn]` | Start the warning now (default 20 s). |
| `sg.Shift.Set calm\|surge` | Jump to a state, as round modes do between rounds. |

## Running it

- **Editor or standalone:** open `/Game/Maps/Tidewall` and play. West and East starts are interleaved, so teams alternate sides.
- **Networked (dedicated server plus two bot clients):**

  ```bash
  MAP=/Game/Maps/Tidewall SERVER_ARGS="-dpcvars=sg.Shift.AutoStartSeconds=25" Tools/netcheck-mac.sh 60 30 1 editor
  ```

- **Route times:** `sg.Blockout.Routes [quit]` (or `-dpcvars=sg.Blockout.RoutesOnStart=1` to measure once the map is built, `=2` to measure and then quit) builds the navmesh, waits for it to settle, measures every route in the JSON in Calm, switches to Surge, measures again, logs `ROUTE` lines and writes each leg's path, length and times to `Saved/Blockout/routes-<State>.json`. It changes the map's state for everyone on the server, ends in Calm, and cancels the automatic Shift, so use it on an empty server.
- **Stair detail cost:** `-dpcvars=sg.Blockout.StairDetails=0` leaves out the drawn steps and rails and shows the collision ramps; `=2` spawns each detail piece as its own actor instead of as an instance. Measured on the Mac Studio on 2026-12-02 (uncooked `-game`, 1080p, the 13 photo views): 41–54 fps in all three cases (means 48.0 instanced, 48.3 per actor, 48.5 without the detail; run-to-run noise is about 1 fps). Spawning the pieces takes about 35 ms without the detail or with it instanced, and 70–135 ms with 792 extra actors. The surface material needs its instanced-static-mesh usage flag (`make_materials.py` sets it); without it a game build draws the instanced steps and rails in the default grey.
- **Feet on stairs:** `Tools/demo/run.sh stairs` then `Tools/demo/stairs_check.py` compares the player's feet with the drawn treads on the West Gatehouse, North and Winch stairs. The capsule's bottom rides 8.4 cm above the collision ramp (its round end on a 32° slope), so it is between 0.8 cm below and 17.7 cm above the tread under it. The drawn figure's legs reach down to the ramp itself, so by that arithmetic its boots are within half a riser (9.4 cm) of the tread, above or below; this is derived from the capsule's numbers, not measured on the figure.
- **Scripted play-tests:** `Tools/demo/run.sh weapon|figure|stairs` drives the local player from a script (`sg.Debug.Script`), for checking weapon handling, the player figure and the stairs without anyone at the keyboard; see [Tools/demo/README.md](../../../Tools/demo/README.md).
- **Screenshots:** `sg.Blockout.Photo <label>` (or `-dpcvars=sg.Blockout.PhotosOnStart=1`, or `=2` for Calm only) saves each view in the JSON to `Saved/Blockout/<view>-<label>.png`. The top view hides the roofs. Standalone game only. `sg.Blockout.PhotoViews=a+b` limits it to some views (`+`, because `-dpcvars` splits on commas), and `sg.Blockout.PhotoSettleSeconds` (default 5) is how long each view waits for exposure and Lumen before the shot. Each `PHOTO` log line gives the average fps while that view settled. For example, run windowed at 1080p:

  ```bash
  "$UE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Stormglass.uproject" /Game/Maps/Tidewall \
      -game -windowed -ResX=1920 -ResY=1080 -dpcvars=sg.Blockout.PhotosOnStart=1
  ```

  The `fp_west_spawn` and `fp_east_spawn` views are at eye height on a player start, turned 40° towards the middle of the spawn yard, and `hall_from_west_main_door` stands just south of the door and looks across the hall past the drums. [shots/realism-1](shots/realism-1) has the set from the second realism round (storm light, wet slabs, water).

The navmesh is runtime-generated (`RuntimeGeneration=Dynamic` in `DefaultEngine.ini`) inside bounds the subsystem places, so it rebuilds where the Shift moves geometry. It is only built when routes are measured, so normal matches don't pay for it. Its agent is configured to match the player capsule, radius 42 cm, height 180 cm and step 45 cm (doc §7.1); the `ROUTE` log line confirms the values in use. Bots can use it later.

## Route results

Navmesh path length in the built level, timed two ways. The **doc model** uses sprint 6.6 m/s, stairs and ramps at 85% and wading at 4.0 or 3.0 m/s, so the numbers compare with §5.3 and §6.4. The **game** time is the current sprint speed (6.8 m/s) over the flat distance, since the character doesn't slow on stairs today. Doc estimates are in brackets. Treat the times as about ±0.5 s: the floor under the path is sampled every 50 cm, and the path is the shortest one, not necessarily the fastest.

| Route | Calm, doc model | Calm, game | Surge, doc model | Surge, game |
|---|---|---|---|---|
| West spawn → hall Plaza | 12.2 s (13) | 11.8 s | 14.4 s (doc n/a: doors sealed) | 13.3 s |
| West spawn → Crane Deck | 15.9 s (13) | 14.7 s | 14.2 s (13) | 13.1 s |
| West spawn → West Mouth | 11.2 s (11) | 10.6 s | 11.2 s (11) | 10.6 s |
| West spawn → Booth | no path: gallery shut (doc n/a) | | 12.8 s (12) | 12.1 s |
| Defender spawn → Winch | 10.1 s (9) | 9.1 s | 10.1 s (9) | 9.1 s |
| Defender spawn → Sluice | 7.5 s (7) | 7.2 s | 7.5 s (7) | 7.2 s |
| Attacker spawn → Winch | 21.0 s | 19.7 s | 19.2 s | 18.0 s |
| Attacker spawn → Sluice | 18.2 s (20) | 17.0 s | 18.2 s (22) | 17.0 s |
| **Rotation Winch ↔ Sluice, defenders (East Annex)**, 62.6 m | **10.1 s (9)** | 8.9 s | 10.1 s (9) | 8.9 s |
| Rotation Winch ↔ Sluice, attackers (centre), 124.6 m | 19.5 s (17) | 18.0 s | 19.5 s (17) | 18.0 s |
| **Rotation Winch ↔ Sluice, attackers (Winch Stair, dock, Annex dock door)**, 116.3 m | **18.4 s** | 16.6 s | 18.4 s | 16.6 s |

Notes on the misses:

- **Defender spawn → Winch** is 1.1 s over the doc in its model and on target at game speed.
- **West spawn → Crane Deck** in Calm is about 3 s over the doc. That path has not been looked at yet.
- **Attacker spawn → Sluice** is 2 to 4 s under the doc in both states. The navmesh takes a dry route through the attackers' own Sluice Room, up their Rim Passage, across the Rim and down the East Rim Passage. It is open in both states, rather than the doc's hall-and-Rim (Calm) or Ledge-and-Bridge (Surge) estimates. Either the doc underestimated that route or the graybox's Rim Passage is more open than intended; worth checking against the diagrams.

## Rotation result

**With the Annex dock doors, the gap between the two sides' rotations is 8.3 s in the doc's model (7.7 s at game speed), on the doc's 8 s.** Without them it was 9.4 s (9.1 s).

- **Defenders** rotate through their Annex and Mezz: Apron, Mezz Stair, Mezz, Annex stair, Annex ground floor, Sluice stair. 62.6 m, 10.1 s.
- **Attackers** used to have only the centre: Winch, Crane Deck, North Stairs, hall, South Door, Rim, Rim Passage. 124.6 m, 19.5 s.
- **Attackers now** go through the Winch House, down the East Winch Stair, west along the dock, up the steps and in through the East Annex dock door, then across the Annex ground floor and down the Sluice stair. 116.3 m, 18.4 s. They never touch the Mezz or the Mezz Stair, but their last 30 m (the Annex ground floor and the single Annex stair) is shared with the defenders' rotation, so the 8.3 s is a race to a choke the defenders reach first and from above.

None of these paths uses anything the Shift moves, so Calm and Surge are the same.

**Where the door is.** The door (4 m, x 115.5–119.5 in the East Annex's north wall, mirrored in the West) sits at the Annex's spawn end, with 3.5 m of steps down to the dock. The space under the steps is filled, and the dock wall is only cut where the steps pass, so nobody can crawl under them. A door at the Winch Stair end of the same wall (x 101–105) was measured first: 94.3 m, 15.1 s, a gap of only 5.0 s, which overshoots the doc's 8 s by 3 s. Placing it at the far end makes attackers run the length of the dock, which is what lands the gap on 8 s. If playtests show defenders still winning too often, sliding the door along the wall towards the Winch Stair is a small change in `blockout.py` (the steps, the two wall gaps and the route point) that tunes the gap anywhere between about 5 and 8 s.

**Winch Stair fix.** Measuring the door route showed that the Winch Stair did not work for the player-sized navmesh at all: in an 8 m tower each landing was 1.35 m clear between the walls, too tight to turn on, and the door from the Winch House was 1.5 m with only 1.25 m clear of the house's north wall. The tower is now 8.5 m deep (y 0.5 to 9, landings 1.65 m clear) with a 2 m door and a parapet on the top landing's open edge, so the doc's Winch approach 2 (Dock → East Winch Stair) also works now. No other route changed.

The door does not change any other route: attackers still reach the Sluice fastest by the Rim Passage (115.9 m), and defender and spawn times are unchanged. The sightline check (`make_diagrams.py --check`) still passes, with no line from outside a spawn hall reaching its spawn points. Screenshot views `east_annex_dock_door_from_dock` and `east_annex_dock_door_inside` show the door.

So the doc's §9 question 5 (do defenders win too often?) is back to where the doc started, but this is route arithmetic, not a playtest. Two things could still move it:

- The navmesh does not use drops or jumps. Jump height is about 1.15 m, enough to clear the 1.0 m parapets, so a defender dropping from the East Mezz may cut more off their rotation.
- These are ideal single-runner times. They say how fast players can move between sites, not what teams will do.

## What the graybox leaves out

- **Modes:** no Relay points, Groundstrike grounding zones, barriers, round flow or Shift schedule; the Shift starts on a timer or by command.
- **Movement:** no mantle, vault, slide or crouch rules from §6.3 yet (only wading speed). Fall damage is not modelled.
- **Shift details:** the doors slide, but pushing a player in the doorway aside (§6.1) is not implemented or tested; there is no amber flash, siren, drum spin or splash audio. The water is a flat slab with a water material and no collision; depth comes from the subsystem.
- **Art:** generated world-aligned PBR surfaces, sky, clouds and fog ([ART.md](../../ART.md)), but still boxes: door frames, wall plinths, copings and roof beams are thin drawn-only boxes; no pipes or props yet. Stairs are drawn as steps with handrails but collide (and stop bullets) as the hidden ramp under them, up to 9.4 cm from the drawn tread; the handrails do not collide. Baffles and drums are simple boxes and cylinders.
- **Sightlines:** the §3 lines have not been checked with line traces in the built level yet (build order step 2).
- **Late join in Surge:** a client that joins after the Shift may see Calm and the warning banner for a moment, until its clock syncs with the server's.
- **Bots:** none yet. The navmesh setup they would use exists, but it is only built when `sg.Blockout.Routes` runs.
