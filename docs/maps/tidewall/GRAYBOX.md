# Tidewall graybox

A playable blockout of Tidewall ([TIDEWALL.md](../TIDEWALL.md) v0.4), with the Turbine Surge, built to answer one question first: **can defenders rotate between the Groundstrike sites too fast?**

Short answer from measured routes (not yet a playtest): without help the defenders' advantage was about 9.4 s against the doc's 8 s. The Annex dock doors bring it back to 8.3 s. See [Rotation result](#rotation-result).

## How it is built

The level is generated, not hand-placed, the same way as the test range:

1. `Tools/tidewall/blockout.py` turns the layout doc's tables (it imports them from `make_diagrams.py`, the script that draws the diagrams) into `Content/Data/Blockout/Tidewall.json`: 492 named boxes (floors, walls, roofs, stairs as ramps, cover, water, two landmarks, the South Door with its chains and canopy) plus 1664 drawn-only detail pieces (stair treads, handrails and posts, the structural detail below, and the 118 blocks of the sea wall under the map; the game draws them as instances and the dedicated server skips them), 12 player starts, named points, routes, the Shift's moving parts, the crew station, lights, the navigation bounds and screenshot views.
2. `Content/Maps/Tidewall.umap` is an empty level (made once by `Tools/tidewall/create_map.py`).
3. `USGBlockoutSubsystem` builds the JSON at begin play on the server and on every client, in the same order, so each piece has the same name everywhere and works as a movement base over the network. Maps opt in through `[/Script/SGGameplay.SGBlockoutSubsystem] BlockoutMaps` in `DefaultGame.ini`.

To change the layout, edit the tables or the explicit geometry in `blockout.py`, run it, and commit the JSON:

```bash
python3 Tools/tidewall/blockout.py --stats
```

Coordinates follow the doc: map x is east (UE +X), map y is south (UE +Y), metres × 100. The ocean is north.

### Structural detail

`add_structure_details()` and `add_services()` in `blockout.py` work the detail out from the pieces already made, so it follows the layout when the layout changes. All of it is kind `detail`: drawn only, never colliding, never named, so the 492 named pieces and their order are exactly what they were without it. Because bullets and players pass through it, it is kept thin or out of reach; nothing here may look like cover.

| Detail | Where | Size |
|---|---|---|
| Steel door and window frames | openings with wall above them (doors, the Winch House window). A cut that runs to the top of its wall (a parapet gap, a stair leaving a hall, the dock wall's steps) is not a doorway and stays bare | 12 cm wide on the wall, 5 cm proud of each face |
| Damp plinth | each wall face that stands on a floor, at every level where a floor meets it, and only along the stretch where the floor is | 20 cm high, 3 cm proud |
| Coping | every wall top open to the sky, stopping where something stands on the wall or rises through it; not on a top that is flush with a floor | wraps the top 8 cm, 4 cm proud, 1 cm above the wall (it must not hide a head the parapet does not cover) |
| Roof beams | under every roof at least 3 m across, across the short span about every 4 m: a web and a bottom flange. A beam is left out where it would hang less than 2.4 m above a floor or stair under it, and stops either side of a solid that stands up into it and of the path of anything the Shift moves (the gallery shutters lift into the roof space) | 24 cm flange, 25 to 80 cm deep |
| Sliding-door housings | a steel plate on each wall face over a Main Door where it stows inside the wall. The door is the wall's own thickness, so without the plates the two fought over the same faces | 3.5 cm proud |
| Pipe runs | on brackets along the Pump Hall's south wall (4.3 m up), the spawn halls' outer walls (3.7 m) and the Annex wall towards the hall (4.6 m); each end turns into the wall, and a run stops at any solid in its way | 8 to 22 cm pipes, at most 32 cm off the wall, all above head height |
| Cable trays | two under the Pump Hall roof, hung from every beam, broken at the full-height pipe banks | 40 cm wide at 10.8 m |
| Kerb | along the Rim's open south edge, broken where the basin stairs leave it | 20 cm wide, 12 cm high |

A detail piece may carry `"rot": [pitch, yaw, roll]` (degrees, about its centre), which `USGBlockoutSubsystem` applies to detail pieces only, in the instanced path and in the per-actor measuring mode. The engine's cylinder stands on end, so a horizontal pipe is a cylinder pitched or rolled 90°: its `w` and `h` are the diameter and `z1 - z0` is its length, centred on its middle. Colliding pieces are never turned.

**The South Door stays bare.** `RESERVED_OPENINGS` leaves the door (wall y = 52, x 68–72) without a frame, and `RESERVED_ZONES` keeps every detail piece out of x 66–74, y 51.75–54 (from the wall's inner face out over the Rim: the canopy zone); pipe runs also stop 10 cm short of it inside the hall. The generator checks every detail piece against the zone at the end (`check_reserved_zones`). The crew-station work builds there.

**The sea wall.** `add_sea_wall()` fills in under the map. Every piece stops at its own underside, which left the Dock's slab, the halls and the basin hanging 1.7 m or more above the sea with the water running on under them, and nothing for the sea to meet but the offshore tower. Wherever a piece stands at ground level or lower, a block now runs from that piece's underside down to −9 m (the sea is at −6 m), flush with the outer faces: 118 blocks of surface `SeaWall`, merged from cells of equal height. A deck or roof that overhangs open air gets nothing under it, and the South Door's reserved zone is left hollow (it is enclosed on every side). It is kind `detail` like the rest: no collision, no name, not on the dedicated server, so a player who gets off the map falls through it as through the sea. The water's shoreline foam follows these blocks through a map painted from them ([ART.md](../../ART.md#the-sea)): after changing anything that stands in the sea, rerun `Tools/art/make_textures.py TidewallShore` and `Tools/Editor/make_materials.py`, or `ci/check_repo.py` fails.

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

- **Route times:** `sg.Blockout.Routes [quit]` (or `-dpcvars=sg.Blockout.RoutesOnStart=1` to measure once the map is built, `=2` to measure and then quit) builds the navmesh, waits for it to settle, measures every route in the JSON in Calm, switches to Surge, measures again, returns to Calm and measures a third time with every crew station shut (`CalmStationsShut`), logs `ROUTE` lines and writes each leg's path, length and times to `Saved/Blockout/routes-<State>.json`. It changes the map's state for everyone on the server, ends in Calm with the stations open, and cancels the automatic Shift, so use it on an empty server.
- **Detail cost:** `-dpcvars=sg.Blockout.StairDetails=0` leaves out every drawn-only detail piece (steps, rails and the structural detail) and shows the collision ramps; `=2` spawns each detail piece as its own actor instead of as an instance. Measured on the Mac Studio on 2026-12-02 (uncooked `-game`, 1080p, the 13 photo views): 41–54 fps in all three cases (means 48.0 instanced, 48.3 per actor, 48.5 without the detail; run-to-run noise is about 1 fps). Spawning the pieces took about 35 ms without the detail or with it instanced, and 70–135 ms with 792 extra actors. Those numbers are from when the stairs were the only detail (792 pieces); they have not been measured again with the structural detail. The surface material needs its instanced-static-mesh usage flag (`make_materials.py` sets it); without it a game build draws the instanced steps and rails in the default grey.
- **Feet on stairs:** `Tools/demo/run.sh stairs` then `Tools/demo/stairs_check.py` compares the player's feet with the drawn treads on the West Gatehouse, North and Winch stairs. The capsule's bottom rides 8.4 cm above the collision ramp (its round end on a 32° slope), so it is between 0.8 cm below and 17.7 cm above the tread under it. The drawn figure's legs reach down to the ramp itself, so by that arithmetic its boots are within half a riser (9.4 cm) of the tread, above or below; this is derived from the capsule's numbers, not measured on the figure.
- **Scripted play-tests:** `Tools/demo/run.sh weapon|figure|gait|stairs|station` drives the local player from a script (`sg.Debug.Script`), for checking weapon handling, the player figure, the stairs and the crew station without anyone at the keyboard; see [Tools/demo/README.md](../../../Tools/demo/README.md).
- **Screenshots:** `sg.Blockout.Photo <label>` (or `-dpcvars=sg.Blockout.PhotosOnStart=1`, or `=2` for Calm only) saves each view in the JSON to `Saved/Blockout/<view>-<label>.png`. The top view hides the roofs. Standalone game only. `sg.Blockout.PhotoViews=a+b` limits it to some views (`+`, because `-dpcvars` splits on commas), and `sg.Blockout.PhotoSettleSeconds` (default 5) is how long each view waits for exposure and Lumen before the shot. Each `PHOTO` log line gives the average fps while that view settled. For example, run windowed at 1080p:

  ```bash
  "$UE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Stormglass.uproject" /Game/Maps/Tidewall \
      -game -windowed -ResX=1920 -ResY=1080 -dpcvars=sg.Blockout.PhotosOnStart=1
  ```

  The `fp_west_spawn` and `fp_east_spawn` views are at eye height on a player start, turned 40° towards the middle of the spawn yard, and `hall_from_west_main_door` stands just south of the door and looks across the hall past the drums. [shots/realism-1](shots/realism-1) has the set from the second realism round (storm light, wet slabs, water). The views from `dock_yard` on look at the structural detail (beams, doorways, parapets, pipe runs, the bare South Door); [shots/structure-1](shots/structure-1) has them (Calm only; the gallery in Surge, where the shutters lift between the cut beams, has not been photographed), and [shots/rain-1](shots/rain-1) the rain ([ART.md](../../ART.md#rain)). The last seven views are for rain and the sea: `slab_ripples` looks down the Crane Deck's puddles, `basin_rings` down into the basin from the rim, `bridge_in_rain` across the basin at the bridge, `under_bridge` along the basin floor under the deck, `on_bridge` along the deck from eye height where Surge puts it, and `sea_from_crane_deck` and `sea_from_dock` out over the wall; [shots/rain-2](shots/rain-2) and [shots/sea-1](shots/sea-1) have them in Calm and Surge. Three more look at the foot of the sea wall: `sea_wall_foot` straight down over the Dock's north edge, `sea_wall_along` down along the wall from the Dock's west end, and `sea_wall_from_sea` back at the wall from over the water, where no player can stand; [shots/sea-2](shots/sea-2) has these and the others before and after the foam ([ART.md](../../ART.md#the-sea)).

The navmesh is runtime-generated (`RuntimeGeneration=Dynamic` in `DefaultEngine.ini`) inside bounds the subsystem places, so it rebuilds where the Shift moves geometry. It is only built when something needs it (measuring routes, or adding bots), so matches without either don't pay for it. Its agent is configured to match the player capsule, radius 42 cm, height 180 cm and step 45 cm (doc §7.1); the `ROUTE` log line confirms the values in use. Bots use it ([BOTS.md](../../BOTS.md)).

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

## Crew station: the South Door

The map's first crew station ([TIDEWALL.md](../TIDEWALL.md) §11) is in the graybox. Screenshots are in [shots/station-1](shots/station-1).

**How it is built.** `blockout.py` writes a `stations` entry (id, timings, the four chain positions, the doorway box) and tags the door piece with `"station": {"id", "offset"}`. On the server the subsystem spawns one `ASGCrewStation` per entry. The actor owns the hold, its timer, the lockouts and the open or shut state, and replicates the state and the server time the door started moving. Every machine moves the door piece from that clock, the same way the Shift's parts follow the Shift director. Open, the door sits in the wall above the doorway.

**Playing it.** Stand at a chain, face it and hold **F** (gamepad: the top face button). The rifle lowers and cannot fire, aim, reload or sprint; you can look around but not step away. After 4 s the door travels for 1 s, then nobody can start a hold for 6 s. Letting go early makes that player wait 3 s. The HUD shows the door's state at the top right for everyone, and a prompt, a progress bar or "wait" at a chain. The chain rattles while it is hauled, the door runs and slams, all heard to 30 m. The door passes through players as it comes down and blocks them once seated; anyone in the doorway then is moved to the side they were nearer. `sg.Station.Set south_door open|shut` (server) sets it at once.

**Checked on 2026-12-02** (Mac Studio, standalone, `Tools/demo/run.sh station`): a full hold shuts the door; fire during the hold is refused; a hold during the lockout and one inside the 3 s wait are refused; an aborted hold leaves the door alone; looking away does not end a hold; the Rim side works under the canopy; a player in the doorway is pushed out. The navmesh rebuilds around the shut door.

**Measured routes** (game speed; Calm / Surge / Calm with the door shut):

| Route | Calm | Surge | Calm, door shut |
|---|---|---|---|
| West spawn → hall-side chain | 11.7 s, 79.4 m | 11.9 s, 81.1 m | 11.7 s |
| West spawn → Rim-side chain | 11.4 s, 77.9 m | 11.4 s | 11.4 s |
| Hall side → Rim side of the doorway | 0.6 s, 4.0 m | 0.6 s | 11.8 s, 80.9 m |
| Rotation Winch → Sluice through the centre | 18.0 s, 124.6 m | 18.0 s | 25.6 s, 176.7 m |
| Rotation Sluice → Winch through the centre | 18.0 s, 124.6 m | 18.0 s | 25.4 s, 175.3 m |

Every other route is the same in all three passes.

**Checked over the network on 2026-12-02** (a dedicated server and two or three scripted clients on the Mac Studio, 50 ms and 150 ms of lag each way; scripts `Tools/demo/station_net_*.txt`, commands in [Tools/demo/README.md](../../../Tools/demo/README.md), screenshots in [shots/station-net-1](shots/station-net-1)):

- The holder's rifle lowers in the frame of the press, before the server confirms (84 ms later at 50 ms), and stays lowered with no gap; fire is not sent during the hold and works again after it.
- A second client sees the door start 0.1 s (50 ms lag) to 0.26 s (150 ms) after the server, sees "chain in use" at the other chain, and keeps its rifle up.
- A press inside the 3 s wait shows "wait" with no dip of the rifle, and if kept down starts the hold the moment the wait ends.
- A player standing in the doorway is not touched while the door comes down and is put on the nearer side when it seats, with 2 to 6 movement corrections in the next 0.4 s and never inside the door or under the floor.
- A holder whose client is killed loses the hold after 2 s of silence, and another player can take the chain. A client that joins with the door shut draws it shut.
- With sound on, the chain loop starts with the hold and stops with it, the drive runs for the travel and the stop plays once. Against the rain the chain's rattle is 15 to 23 dB up at 5 m and 3 to 5 dB up at 25 m: clear close by, faint at range.

Three bugs found this way are fixed: after a hitch a client's copy of the server clock trailed by about 2 s, so doors and hold bars ran late (`ASGGameState` now restarts the engine's clock average when a sample disagrees with it; the Shift uses the same clock); the rifle-lowering guess ran out before the confirmation at 150 ms (it now lasts half a second plus the round trip); and a crashed client kept its hold until the connection timed out.

Other players see the hauler lower the rifle into the left hand and pull the chain with the right. The push out of the doorway leads a moving player's position by their round trip, 0.2 s at most, and also catches a player who will be in the doorway within that lead. So someone walking through at up to 200 ms round trip comes out on the side they were heading for; beyond that the lead is short of what they see, and they can still be put back. Checked on 2026-12-03 with a player walking through at 1.6 m/s as the door seats. At 50 ms each way they are carried 25 to 50 cm forward and walk on, with 3 corrections and one 15 cm step back. At 150 ms each way they are carried about 80 cm forward, still on the heading side, but for the next 0.3 s they jump about 45 cm back every other frame (5 corrections) while they cross the narrow passage beyond. A player standing still in the middle of the doorway still goes to the nearer side, and one standing 65 cm short of the door face (31 cm outside the push box) is not moved. Screenshots: [hauler-third-person-1](shots/station-net-1/hauler-third-person-1.jpg) (the reach up the chain) and [-2](shots/station-net-1/hauler-third-person-2.jpg) (the pull down), both from the standalone demo.

The prompt changes to "Hauling the chain" on the press, before the server confirms.

Known and left as they are for now: a dropped player's figure stands at the chain until the connection times out. A client frozen for 2 s mid-hold loses the hold.

**Not built or not checked yet:**

- The Groundstrike limits (once per team per round, not in the first 25 s) and the bots' nav link: neither Groundstrike nor bots use the station yet.
- The wait after an aborted hold is per player, not per team as §11.2 says, because the game has no teams in code yet.
- Lag variance, packet loss, separate machines and a listen-server host on the chain are not tested (see the network check below).
- Surge with the door shut is not measured, and `sg.Blockout.PhotosOnStart` takes no shut pass (use `sg.Blockout.Photo <label with "shut" in it>`).
- The §11.7 telemetry is only `STATION` log lines so far. Each client is told which player holds the chain (for the sound's position), which a cheat could read; §11.2 says it is never shown.

## What the graybox leaves out

- **Modes:** no Relay points, Groundstrike grounding zones, barriers, round flow or Shift schedule; the Shift starts on a timer or by command.
- **Movement:** no mantle, vault, slide or crouch rules from §6.3 yet (only wading speed). Fall damage is not modelled.
- **Shift details:** the doors slide, but pushing a player in the doorway aside (§6.1) is not implemented or tested; there is no amber flash, siren, drum spin or splash audio. The water is a flat slab with a water material and no collision; depth comes from the subsystem.
- **Art:** generated world-aligned PBR surfaces, sky, clouds and fog ([ART.md](../../ART.md)), but still boxes: door frames, wall plinths, copings, roof beams, pipe runs and cable trays are thin drawn-only boxes and cylinders (see [Structural detail](#structural-detail)); no props yet. Rain falls outdoors. The sea has a shaded swell and chop, The sea has whitecaps and foam along the sea wall, but is still a flat slab: no displacement, no spray. The basin and the sea show rain rings, rain stops on the bridge deck wherever the Shift has put it, and no ring is drawn under the deck, its ramps or the Rim's stairs ([ART.md](../../ART.md#rain)); all of it has only been looked at in stills. Stairs are drawn as steps with handrails but collide (and stop bullets) as the hidden ramp under them, up to 9.4 cm from the drawn tread; the handrails do not collide. Baffles and drums are simple boxes and cylinders.
- **Sightlines:** the §3 lines have not been checked with line traces in the built level yet (build order step 2).
- **Late join in Surge:** a client that joins after the Shift may see Calm and the warning banner for a moment, until its clock syncs with the server's.
- **Bots:** they play the map ([BOTS.md](../../BOTS.md)), but they do not jump to get anywhere (a stuck bot hops once to free itself), drop from ledges or crouch, so they never take a route the navmesh does not have.
