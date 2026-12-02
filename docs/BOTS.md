# Bots

Bots are server-side players. They exist so one person can playtest a map, so casual matches can start before they are full ([DESIGN.md](DESIGN.md) §3.3), and as the base for the campaign's human enemies ([CAMPAIGN.md](CAMPAIGN.md)).

The rule they are built on: **a bot plays by the players' rules.** It has the same character, weapon, health and damage, it moves with the same movement input, and it knows only what it has seen, heard or felt. Difficulty is how well it sees, aims and decides, never extra health or damage.

## Playing against them

Open Tidewall (editor, standalone or a listen server) and use the console:

| Command | Effect |
|---|---|
| `sg.Bots.Add [count] [profile] [team]` | Add bots. Defaults: 1 bot, the `sg.Bots.Profile` profile, team 1. |
| `sg.Bots.Remove [count\|all]` | Remove the newest bots. |
| `sg.Bots.Profile <name>` | Profile for bots added from now on: `Recruit`, `Regular` (default) or `Veteran`. |
| `sg.Bots.Stats` | Log a `BOTSTATS` line per bot: kills, deaths, shots, hits, state. |
| `sg.Bots.Debug 1` | Draw each bot's state, its route, its cover and where it believes its enemies are. |
| `sg.Bots.Watch [index\|off]` | Follow a bot with a chase camera. |

To start with bots already in the map, set the count on the command line:

```bash
"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Stormglass.uproject" /Game/Maps/Tidewall \
    -game -windowed -ResX=1920 -ResY=1080 -dpcvars=sg.Bots.Count=4
```

A dedicated server takes the same switch (`-dpcvars=sg.Bots.Count=4`) and the same commands. To host for a friend with bots, open the map as a listen server (`open /Game/Maps/Tidewall?listen`) and add them.

**Teams.** Humans are team 0. Bots on the same team do not fight each other, so the default (everything on team 1) is "all bots against the players". Team 255 is free-for-all. `sg.Bots.Teams=2` splits the starting bots over teams 1 and 2, which also fight each other, and `sg.Bots.IgnoreHumans 1` makes bots leave human players alone, so you can watch a bot match with `sg.Bots.Watch`. Until game modes have teams, a bot team's side of the map is the parity of its number: odd teams use the odd-numbered starts (East on Tidewall), even teams the even ones. The first human spawns West.

Not to be confused with `sg.Bot.Strafe` and `sg.Bot.Fire` (no "s"): those turn a *client* into a scripted test dummy for the netcode checks ([NETCODE.md](NETCODE.md)).

## What a bot does

| State | When | What it looks like |
|---|---|---|
| **Patrol** | Nothing known | Walks or runs between the map's named places, looking where it is going and glancing aside every few seconds. Stops and looks around on arrival. |
| **Investigate** | Heard something | Turns to it and goes to look, at a run if it is far and carefully if it is near. |
| **Engage** | Enemy in sight | Aims, fires bursts sized to the range, strafes in short runs (less at range, where it aims down sights), closes in if the enemy is too far to trade shots with. |
| **Cover** | Reloading, hurt, shot at by someone it cannot see, or (by temperament) when a fight starts | Runs to the nearest spot the enemy cannot see, holds there, then steps out to a place it can shoot from, fires, and steps back. After two peeks with nobody in sight it goes looking. |
| **Hunt** | Enemy out of sight | Goes to where it last saw or heard the enemy, weapon on the spot as it arrives. |
| **Search** | Arrived and found nobody | Checks a few places nearby, then goes back to patrolling. |

### Senses

- **Sight** is a view cone with a range, tested by line of sight to the head and to the chest. Seeing is not instant: awareness builds up over time, slower at the edge of vision, at distance and when the target is half hidden, faster when the target moves or fires or the bot is already alert. Once it reaches the top the bot has *noticed* the enemy, and after its reaction time it acts.
- **Hearing.** Gunshots are heard across most of the map and give a rough position. Footsteps carry about 13 m at a walk and 22 m at a sprint; moving slower than three quarters of walking speed (aiming down sights, for now) is silent. The server reports shots through `USGNoiseSubsystem`; footsteps are read from how fast a character is moving.
- **Being shot at.** A hit, or a round passing within 2.5 m, tells the bot it is under fire and roughly where from.
- **Memory.** The bot aims at, hunts and takes cover from where it *believes* an enemy is: the last place it saw or heard it. It does not track anyone through walls. Enemies are forgotten after a while out of sight.

### Shooting

The bot turns the same view a player turns and fires through the weapon's ordinary path, so every shot gets the weapon's spread, recoil, fire rate and reload, and the server validates it like any other shot.

- Its view closes on the aim point with a lag and a top turning speed, so it takes time to swing onto a target and trails one that moves.
- A wandering error is added to the aim point. It is larger on a new target and settles, and it grows with the target's sideways speed, the bot's own movement and being hit.
- Recoil kicks the bot's view exactly as it kicks a player's. The bot holds low by part of the expected climb (its `RecoilControl`); the rest shows as drift up the target, which is why it fires bursts.
- It pulls the trigger when it believes it is on target, and holds fire when a teammate is in the line.

### Moving

Routes come from the map's navmesh, which `USGBlockoutSubsystem` builds the first time bots are added (it rebuilds itself where the Shift moves doors, shutters and the bridge). The bot follows a route with plain movement input, so acceleration, the sprint rule (only when running the way it faces), wading speed and stairs are the players'. If it stops making progress, for instance at a door the Shift has just shut, it routes again.

## Profiles

A profile is a JSON file in `Content/Data/Tuning/Bots/`, read into `FSGBotTuning` ([SGBotTuning.h](../Source/SGAI/Public/SGBotTuning.h) documents every field). Fields a file leaves out keep the defaults in the header.

| | Recruit | Regular | Veteran |
|---|---|---|---|
| Time to notice (plain view) | 0.55 s | 0.3 s | 0.2 s |
| Reaction | 0.45 s | 0.28 s | 0.2 s |
| Aim error, settled | 1.6° | 0.8° | 0.45° |
| Aim lag | 0.16 s | 0.11 s | 0.08 s |
| Recoil anticipated | 25% | 50% | 75% |
| Goes for the head | never | 15% of fights | 35% of fights |
| Looks for cover when a fight starts | 30% | 50% | 70% |

These are first guesses, set before anyone had played against them. Tune them from playtests, and add a profile by adding a file.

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
| `ISGBotProvider` | `SGGameplay` | How a game mode asks for bots without depending on `SGAI`: `ISGBotProvider::Get()->AddBots(...)`. `SGAI` registers the implementation when it loads. Nothing calls it yet. |
| `USGNoiseSubsystem` | `SGGameplay` | Server-side "a shot was fired from here to there". No audio; that is SGAudio's on each client. |
| `USGHealthComponent::OnDamaged` | `SGGameplay` | Server-side "this character was just hit, by whom". |

Bots spawn and respawn through the game mode like players, and the weapon cannot tell them apart from one: on the server a bot's pawn is locally controlled, so the weapon's owning-client code runs there and sends the shot to itself.

**Differences from the campaign doc's plan.** [CAMPAIGN.md](CAMPAIGN.md) §7.2 names StateTree as the likely way to write per-character behaviour, to be confirmed by a spike. This first version decides in a plain C++ state machine instead, because it had to be reviewable as text and buildable without the editor. The senses, route following, aim and cover search do not depend on what makes the decisions, so moving the decisions to StateTree later replaces `TickState` and its helpers and leaves the rest. Cover is found by sampling the navmesh around the bot when it is needed, not from a pre-generated set of cover points; that is cheap enough for a handful of bots and is the part most likely to need the generator §7.2 describes.

## Not done yet

- **No jumping, dropping, mantling or crouching.** Bots only use routes the navmesh has, and only cover a standing person fits behind: the 1 m parapets are not cover to them.
- **No crew stations, objectives or modes.** They fight; they do not work the South Door chain or play Relay or Groundstrike.
- **No squad behaviour**, and same-team bots can still hit each other with a stray round: the game has no friendly-fire rule yet.
- **Mist and darkness do not hide anyone.** Sight is range, angle and line of sight only. Maps whose Shift changes visibility need that fed in ([DESIGN.md](DESIGN.md) §5 requires it server-side anyway).
- **Humans are one team.** In a listen game the second human spawns East, among team 1's bots, until game modes assign sides.
- **Cost is unmeasured** on a dedicated server with a full lobby of bots. The navmesh is the part to watch: it is built at runtime and rebuilds tiles during the Shift.
