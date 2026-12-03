# Bots

Bots are server-side players. They exist so one person can playtest a map, so casual matches can start before they are full ([DESIGN.md](DESIGN.md) §3.3), and as the base for the campaign's human enemies ([CAMPAIGN.md](CAMPAIGN.md)).

The rule they are built on: **a bot plays by the players' rules.** It has the same character, weapon, health and damage, it moves with the same movement input, and it knows only what it has seen, heard or felt. Difficulty is how well it sees, aims and decides, never extra health or damage.

## Playing against them

Open Tidewall (editor, standalone or a listen server) and use the console:

| Command | Effect |
|---|---|
| `sg.Bots.Add [count] [profile] [team]` | Add bots. Defaults: 1 bot, the `sg.Bots.Profile` profile, team 1. A server runs at most 32; asking for more adds what fits and logs a warning. |
| `sg.Bots.Remove [count\|all]` | Remove the newest bots. |
| `sg.Bots.Profile <name>` | Profile for bots added from now on: `Recruit`, `Regular` (default) or `Veteran`. For the starting bots a list split with `/` gives each team its own: `sg.Bots.Profile=Recruit/Veteran` with `sg.Bots.Teams=2` is Recruits against Veterans. |
| `sg.Bots.Stats` | Log a `BOTSTATS` line per bot: its controller, kills, deaths, shots, hits, hits on its own side, where it is and its state. Kills count enemies only. `sg.Bots.StatsInterval <seconds>` logs them on a timer. |
| `sg.Bots.Log 0\|1\|2` | 1 (default) logs `BOT` lines: every state change and why, every cover phase, each time a bot is stuck (the hop, routing again, giving up the move) and each time it finds no route. 2 also logs two `BOTAIM` lines per burst: shots fired and landed, range, how far recoil had climbed, why the burst ended; and, a second later, the lowest the view got against where the bot meant to point. |
| `sg.Bots.Debug 1` | Draw each bot's route (a line in its state's colour), its cover (cyan box) and peek spot (blue box), where it believes its enemies are (red sphere and line when in sight, orange when remembered) and the last sound it heard (yellow sphere). Above each living bot, in the same colour, is its one-line description: name, profile and team, state (and cover phase), health, ammo, target and whether the target is in sight. Labels are not hidden by walls and overlap when bots stand in line. |
| `sg.Bots.Watch [index\|off]` | Follow a bot with a chase camera; the player's own HUD is hidden meanwhile. Works from a command line with `sg.Bots.Count` (`-ExecCmds="sg.Bots.Watch 0"`): it waits for the bot to exist. Removing the watched bot gives the view back. |

To start with bots already in the map, set the count on the command line:

```bash
"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Stormglass.uproject" /Game/Maps/Tidewall \
    -game -windowed -ResX=1920 -ResY=1080 -dpcvars=sg.Bots.Count=4
```

A dedicated server takes the same switch (`-dpcvars=sg.Bots.Count=4`) and the same commands. To host for a friend with bots, open the map as a listen server (`open /Game/Maps/Tidewall?listen`) and add them.

**Teams.** Humans are team 0. Bots on the same team do not fight each other, so the default (everything on team 1) is "all bots against the players". Team 255 is free-for-all. `sg.Bots.Teams=2` splits the starting bots over teams 1 and 2, which also fight each other (team 2, being even, starts on the West side, the first human's side), and `sg.Bots.IgnoreHumans 1` makes bots leave human players alone, so you can watch a bot match with `sg.Bots.Watch`. Until game modes have teams, a bot team's side of the map is the parity of its number: odd teams use the odd-numbered starts (East on Tidewall), even teams the even ones. The first human spawns West. A side with more bots than starts shares them: a bot that would begin inside another is moved a step or two aside.

Not to be confused with `sg.Bot.Strafe` and `sg.Bot.Fire` (no "s"): those turn a *client* into a scripted test dummy for the netcode checks ([NETCODE.md](NETCODE.md)).

## What it looks like

Frames from Tidewall, 1920x1080, three Regulars a side or three against the player ([shots](bots/shots/)). Tracers were slowed from 450 m/s to 25 m/s for these captures only, so a still frame can catch them; at their real speed a tracer is on screen for about two frames. The earlier chase-camera frames still carry the player's own HUD (health, ammo, crosshair) and no labels; both were fixed afterwards, and the labels frame below shows the overlay as it is now.

| Frame | What it shows |
|---|---|
| [chase-cam-firefight-slowed-tracers.jpg](bots/shots/chase-cam-firefight-slowed-tracers.jpg) | `sg.Bots.Watch`: the followed bot and an enemy trading fire at a few metres on the upper deck. |
| [chase-cam-firefight-close-slowed-tracers.jpg](bots/shots/chase-cam-firefight-close-slowed-tracers.jpg) | The same fight a few seconds earlier. |
| [chase-cam-bot-leaving-cover-to-peek.jpg](bots/shots/chase-cam-bot-leaving-cover-to-peek.jpg) | A bot stepping out from behind a wall to its peek spot (Cover, peek-out). |
| [debug-overlay-firefight-slowed-tracers.jpg](bots/shots/debug-overlay-firefight-slowed-tracers.jpg) | `sg.Bots.Debug 1` from the chase camera: three bots in the pump hall, tracers both ways, red spheres on enemies in sight, yellow spheres where bots last heard something. |
| [debug-overlay-labels-firefight-slowed-tracers.jpg](bots/shots/debug-overlay-labels-firefight-slowed-tracers.jpg) | The overlay with its labels: the followed bot ("Engage ... target SGCharacter_7 (in sight)") firing at an enemy in the pump hall; the labels of bots further off in the same direction overlap. |
| [debug-overlay-bot-holding-cover.jpg](bots/shots/debug-overlay-bot-holding-cover.jpg) | A bot holding in cover: its cover spot (cyan), its peek spot (blue), an orange line to where it remembers its enemy. |
| [debug-overlay-bot-on-stairs-with-route.jpg](bots/shots/debug-overlay-bot-on-stairs-with-route.jpg) | A bot coming down the gallery stairs to look into a sound, its route drawn ahead of it. |
| [first-person-bot-shooting-back-slowed-tracers.jpg](bots/shots/first-person-bot-shooting-back-slowed-tracers.jpg) | The player's view: a bot firing back (its round passing to the right) while the player hits it; health 52. |
| [first-person-debug-overlay-bot-firing-slowed-tracers.jpg](bots/shots/first-person-debug-overlay-bot-firing-slowed-tracers.jpg) | The same with the debug overlay: the red line is the bot's fix on the player. |

## What a bot does

| State | When | What it looks like |
|---|---|---|
| **Patrol** | Nothing known | Walks or runs between the map's named places, looking where it is going and glancing aside every few seconds. Stops and looks around on arrival. |
| **Investigate** | Heard something | Turns to face it, then goes to look, at a run if it is far and carefully if it is near. If there is no way there, it looks that way and searches the nearest place it can reach. |
| **Engage** | Enemy in sight | Aims, fires bursts sized to the range, strafes in short runs (less at range, where it aims down sights), closes in if the enemy is too far to trade shots with; if it can get no nearer (the enemy is across a gap), it fights from where it is. |
| **Cover** | Reloading, hurt, shot at by someone it cannot see, or (by temperament, and only if there is cover within about 5 m) when a fight starts | Runs to the nearest spot the enemy cannot see, holds there, then steps out to a place it can shoot from, fires, and steps back. After two peeks with nobody in sight it goes looking. |
| **Hunt** | Enemy out of sight | Goes to where it last saw or heard the enemy, weapon on the spot as it arrives. |
| **Search** | Arrived and found nobody | Checks a few places nearby, then goes back to patrolling. More noise from the place it is searching makes it look that way, not start over. |

### Senses

- **Sight** is a view cone (60° to each side for a Regular) with a range, tested by line of sight to the head and to the chest. Seeing is not instant: awareness builds up over time, slower at the edge of vision, at distance and when the target is half hidden, faster when the target moves or fires or the bot is already alert. Once it reaches the top the bot has *noticed* the enemy, and after its reaction time it acts.
- **Hearing.** Gunshots are heard across most of the map and give a rough position. Footsteps carry about 13 m at a walk and 22 m at a sprint for a Regular (9 m and 16 m for a Recruit, 16 m and 26 m for a Veteran), half that through a wall; moving slower than three quarters of walking speed (aiming down sights, for now) is silent. A walker is placed about once a second, to within 30% of the distance, so steps tell the bot roughly where to go and look, not where to aim. The server reports shots through `USGNoiseSubsystem`; footsteps are read from how fast a character is moving.
- **Being shot at.** A hit, or a round passing within 2.5 m, tells the bot it is under fire and roughly where from.
- **Memory.** The bot aims at, hunts and takes cover from where it *believes* an enemy is: the last place it saw or heard it. What it believes about someone out of sight is only as good as its ears: an enemy who keeps firing or running is re-placed from the sound (a firing one at most twice a second, to within 12% of the distance, or 8% when the rounds are passing close or landing; a running one once a second, to within 30%), so the bot can follow the noise round a corner; one who goes quiet stays where the bot last had it. A bot is not told when someone else kills an enemy out of its sight: it goes on believing that enemy is where it last had them, until the memory runs out or it goes there and finds nobody. It knows of a death it saw, or caused. Guesses are moved onto floor a person could stand on, so the bot can always go and look. Enemies are forgotten after a while out of sight.
- **Who to fight.** The nearest, with someone in sight ahead of someone remembered, and its current target kept unless another is clearly better. Whoever has hurt it in the last second and a half comes first: shot from behind, it turns.

### Shooting

The bot turns the same view a player turns and fires through the weapon's ordinary path, so every shot gets the weapon's spread, recoil, fire rate and reload, and the server validates it like any other shot.

- Its view closes on the aim point with a lag and a top turning speed, so it takes time to swing onto a target. It follows a target in sight by part of that target's own motion across its view (its `TrackingLead`), so it trails a crossing target by about (1 − `TrackingLead`) × the target's speed × the lag: about 15 cm on someone walking past a Regular, about 45 cm past a Recruit.
- A wandering error is added to the aim point. It is larger on a new target and settles, and it grows with the target's sideways speed, the bot's own movement and being hit.
- Recoil kicks the bot's view exactly as it kicks a player's, and the bot does not cancel a kick the moment it happens. It pulls the kick back out over 0.12 s / `RecoilControl`, so sustained fire climbs by about the weapon's kick per second times that (measured with the carbine on bursts of ten rounds or more: about 2.8° for a Recruit, 1.9° for a Regular and 1.4° for a Veteran), which is why it fires bursts. When the climb takes the view off the target the burst ends early. After a burst the weapon settles back by itself; the bot does not let that pull its view under the target.
- It pulls the trigger when it believes it is on target, and holds fire when a teammate is in the line.

### Moving

Routes come from the map's navmesh, which `USGBlockoutSubsystem` builds the first time bots are added (it rebuilds itself where the Shift moves doors, shutters and the bridge). The bot follows a route with plain movement input, so acceleration, the sprint rule (only when running the way it faces), wading speed and stairs are the players'. It does not aim down sights while closing on a distant enemy or on its way to cover, because sights slow it to a creep. If it stops making progress, for instance at a door the Shift has just shut, it hops once (the only time it jumps: enough to clear a lip it has caught on) and then routes again.

## Profiles

A profile is a JSON file in `Content/Data/Tuning/Bots/`, read into `FSGBotTuning` ([SGBotTuning.h](../Source/SGAI/Public/SGBotTuning.h) documents every field). Fields a file leaves out keep the defaults in the header.

| | Recruit | Regular | Veteran |
|---|---|---|---|
| Time to notice (plain view) | 0.55 s | 0.3 s | 0.2 s |
| Reaction | 0.45 s | 0.28 s | 0.2 s |
| Aim error, settled | 2.0° | 1.1° | 0.45° |
| Field of view, each side | 55° | 60° | 70° |
| Aim lag | 0.16 s | 0.11 s | 0.08 s |
| Follows a moving target (`TrackingLead`) | 40% | 70% | 90% |
| Recoil pulled back over (`RecoilControl`) | 0.48 s (0.25) | 0.24 s (0.5) | 0.16 s (0.75) |
| Goes for the head | never | 15% of fights | 35% of fights |
| Looks for cover when a fight starts | 30% | 50% | 70% |

The numbers were tuned on four-minute bot-against-bot matches on Tidewall (three a side, the Shift at one minute). Hits on enemies per round fired came to about 22% for Recruits, 26 to 34% for Regulars and 31 to 39% for Veterans; one match to the next differs by several points, so in matches of one profile against itself a Regular team can out-shoot a Veteran one. By range a Regular landed about 35% inside 8 m, 25% at 8 to 20 m and 20% at 20 to 40 m; a Recruit 30%, 18% and 7%. Three Veterans beat three Recruits 35 kills to 6 and three Regulars 27 to 16. Nobody has yet measured them against people: tune them again from playtests, and add a profile by adding a file.

## For the campaign

The campaign's enemies are human and take the same damage the player deals ([CAMPAIGN.md](CAMPAIGN.md)), which is what these bots already are. What the campaign adds on top:

- **A team and a profile per enemy.** `ASGBotController::Configure(Profile, Team)` is all a spawner needs; enemy types (sentry, patrol, marksman) are profiles.
- **Placed behaviour.** Patrol currently walks between the map's named places. A campaign level will want posts, patrol routes and "hold this room"; those replace Patrol's choice of destination and leave the rest alone.
- **Stealth.** The awareness build-up, the footstep rule and remembered positions are what a stealth approach needs; the level has to supply light and noise worth hiding in.
- **Squads.** Bots do not talk to each other yet. Shared knowledge ("contact, east stairs") and roles (one suppresses, one flanks) belong in a layer above the controller.

## How it is built

Bots are their own module, `SGAI`, above `SGGameplay` in the layering ([CAMPAIGN.md](CAMPAIGN.md) §7.2). It is built into every target that can be a server (the dedicated server, the Game target, the editor) and left out of the connect-only Client target.

| Piece | Where | Job |
|---|---|---|
| `ASGBotController` | `SGAI` | One bot: senses, the state machine, route following, aim and trigger. An `AAIController`, so it only exists on the server. |
| `FSGBotTuning`, `SGBotMath` | `SGAI` | The profile, and the pure rules (noticing, turning, burst length, hearing) with unit tests in `Tests/SGBotTests.cpp`. |
| `USGBotSubsystem` | `SGAI` | Adds and removes bots, picks their start spots, the console commands and the chase camera. |
| `ISGBotProvider` | `SGGameplay` | How a game mode asks for bots without depending on `SGAI`: `ISGBotProvider::Get()->AddBots(...)`. `SGAI` registers the implementation when it loads. The base game mode calls `PrepareRespawn` before every respawn; nothing asks for bots through it yet. |
| `USGNoiseSubsystem` | `SGGameplay` | Server-side "a shot was fired from here to there". No audio; that is SGAudio's on each client. |
| `SGAudio` | its own module | What players hear, on each client, from the same shots and the same movement: a bot's gunfire and footsteps sound like a player's because they come through the players' weapon and movement code. Bots do not listen to it; they hear through `USGNoiseSubsystem` and by reading how fast a character moves. |
| `USGHealthComponent::OnDamaged` | `SGGameplay` | Server-side "this character was just hit, by whom". |
| `ASGGameMode::OnPawnKilled` | `SGGameplay` | Server-side "this character died, killed by whom", for every character. The bot subsystem scores kills from it. |

Bots spawn and respawn through the game mode like players (it asks `ISGBotProvider::PrepareRespawn` first, so a bot picks its start from where everyone is at that moment), a bot whose pawn is destroyed under it (out of the world) asks for a new one, and the weapon cannot tell them apart from a player: on the server a bot's pawn is locally controlled, so the weapon's owning-client code runs there and sends the shot to itself.

**Differences from the campaign doc's plan.** [CAMPAIGN.md](CAMPAIGN.md) §7.2 names StateTree as the likely way to write per-character behaviour, to be confirmed by a spike. This first version decides in a plain C++ state machine instead, because it had to be reviewable as text and buildable without the editor. The senses, route following, aim and cover search do not depend on what makes the decisions, so moving the decisions to StateTree later replaces `TickState` and its helpers and leaves the rest. Cover is found by sampling the navmesh around the bot when it is needed, not from a pre-generated set of cover points; that is cheap enough for a handful of bots and is the part most likely to need the generator §7.2 describes.

## Not done yet

- **No jumping as a way to get anywhere, and no dropping, mantling or crouching.** Bots only use routes the navmesh has (the one hop when stuck is to free themselves, not a route), and only cover a standing person fits behind: the 1 m parapets are not cover to them.
- **No crew stations, objectives or modes.** They fight; they do not work the South Door chain or play Relay or Groundstrike. A bot never presses interact, so it cannot start or interrupt a station; it walks past one like any other piece of the map. When a player shuts a station's door the navmesh rebuilds there and a bot routes round it, the same way it does for the Shift's doors (not yet watched happening: in the bot matches nobody worked the station, so it stayed open).
- **No squad behaviour**, and same-team bots can still hit each other with a stray round: the game has no friendly-fire rule yet.
- **Mist and darkness do not hide anyone.** Sight is range, angle and line of sight only. Maps whose Shift changes visibility need that fed in ([DESIGN.md](DESIGN.md) §5 requires it server-side anyway).
- **Humans are one team.** In a listen game the second human spawns East, among team 1's bots, and with `sg.Bots.Teams=2` team 2 starts West among the first human, until game modes assign sides.
- **Cost is only measured small.** A headless server spent about 0.5 ms a frame on 6 bots and 0.6 to 0.9 ms on 12, holding 60 Hz. A full lobby has not been run. The navmesh is the part to watch: it is built at runtime and rebuilds tiles during the Shift. The cover search is the next: one search can take about 60 navmesh projections and 180 line traces in a frame, at most once every 1.5 s per bot.

## Known issues

What the test matches and frames left unconvincing, or never showed at all.

- **Against a careful human at range: untested.** The scripted test player aims perfectly with no spread, which says nothing about a person, and in the bot matches almost no round was fired beyond 40 m. Whether a Regular loses to someone who takes their time at distance, as intended, is not known.
- **Hit rates are noisy.** One four-minute match to the next, the same profile moves by several points (Regulars 26 to 34%, Veterans 31 to 39%), and two teams of the same profile in one match have differed by 14. Head to head the better profile wins clearly; the percentages alone do not rank them.
- **Running for cover when hurt rarely saves a bot.** In one Regular match 17 of 30 bots that broke for cover after being hurt or running dry died on the way, most within half a second: they were already losing. That is also why most deaths are logged in the Cover state.
- **Investigate and Search alternate.** With gunfire going on nearby a bot goes to a sound, finds nobody, starts searching, hears the next shot and sets off again: 16 to 30 such switches within three seconds per match, in runs of two or three. It looks like chasing the latest noise.
- **A bot stood still at the top of the East Rim Passage ramp** for seven seconds at a time in two early matches (three bots). A fix was made to how routes pick their end points and it has not been seen in the twenty or so matches since, but the cause was never proven.
- **Debug labels overlap and show through walls** when bots stand in line from the camera.
- **Fights are close.** Most rounds are fired inside 20 m, in the hall and on the decks; bots rarely trade fire down the long sight lines.
- **Paths that have never run in a match:** the restart after a bot's pawn is destroyed under it (falling out of the world), fighting from where it stands when it cannot close on an enemy beyond 40 m, an enemy becoming a friend mid-fight (`sg.Bots.IgnoreHumans` switched on), removing the bot the chase camera is following, and the warning for `sg.Bots.Watch` on a bot that never appears. Giving up on a place with no route has run twice.
- **The Client target has not been built since the HUD changes** (hiding the player's HUD on another view, keeping the Shift banner). They compile in the editor and were seen working in a standalone game and on a networked editor client; a Client build is still owed.
- **Screenshots predate the merge with the realism pass.** The frames under "What it looks like" show the bots as they behave now, but the map has since gained beams, rails, rain and bullet marks, and the HUD a crew-station line.
