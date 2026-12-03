# Scripted play-tests

`sg.Debug.Script <file>` (non-shipping builds, standalone or a client) drives the local player from a text script, so weapon handling, the player figure and the map can be checked and photographed with nobody at the keyboard. The code is `Source/SGGameplay/Private/SGDebugScript.cpp`.

```bash
Tools/demo/run.sh weapon     # recoil, spread, aiming, the first-person rifle, flash, tracers, marks
Tools/demo/run.sh figure     # the player figure from outside: stand, aim, strafe, walk, sprint, jump, die
Tools/demo/run.sh gait -benchmark -fps=45     # the stride as strips of frames 2/45 s apart, then the pose at a crew station's chain
~/.venvs/sgart/bin/python Tools/demo/gait_check.py Saved/Demo out-dir   # the strips as pictures (Pillow); cadence, foot slip and head offset from the trace
~/.venvs/sgart/bin/python Tools/demo/gait_model.py                      # the same numbers worked out without the game (numpy)
Tools/demo/run.sh stairs     # walks the West Gatehouse, North and Winch stairs
python3 Tools/demo/stairs_check.py Saved/Demo/stairs.log
Tools/demo/run.sh rain -benchmark -fps=45     # the figure at 30 m and 55 m with rain on and off, then first-person rain
~/.venvs/sgart/bin/python Tools/demo/rain_check.py Saved/Demo out-dir   # contrast of the figure, rain against dry (numpy, Pillow)
Tools/demo/run.sh marks -benchmark -fps=45    # bullet marks on steel, on concrete and on a drawn-only steel door jamb
Tools/demo/run.sh sea -benchmark -fps=45      # the sea from the Crane Deck and the Dock, six frames 2/45 s apart each
~/.venvs/sgart/bin/python Tools/demo/sea_check.py Saved/Demo out-dir    # how much the water changes between neighbouring frames, against the sky (numpy, Pillow)
Tools/demo/run.sh station    # the South Door crew station: hold, lockouts, abort, both sides, the push out of the doorway
Tools/demo/run.sh turn -benchmark -fps=45     # the figure turning on the spot and side-stepping, from a camera that stays put
```

The same scripts drive clients of a dedicated server, which is how the crew station is tested over a
network with lag (`Tools/netcheck-mac.sh`, editor mode; 150 is the lag in ms each way):

```bash
D="$PWD/Tools/demo"; export MAP=/Game/Maps/Tidewall CLIENT_A_BOT= CLIENT_B_BOT= SHOT_INTERVAL=0
# Holds, prediction, refused fire, lockout and retry wait, "chain in use", the push out of the doorway:
CLIENT_A_CMDS="sg.Debug.Script $D/station_net_a.txt" CLIENT_B_CMDS="sg.Debug.Script $D/station_net_b.txt" Tools/netcheck-mac.sh 150 150
# The holder's client is killed mid-hold, B takes the chain; then C joins with the door shut:
CLIENT_A_CMDS="sg.Debug.Script $D/station_net_a.txt" CLIENT_B_CMDS="sg.Debug.Script $D/station_net_drop_b.txt" \
  KILL_A_WHEN="hold started by" KILL_A_DELAY=2 CLIENT_C_WHEN="shut by" CLIENT_C_DELAY=4 \
  CLIENT_C_CMDS="sg.Debug.Script $D/station_net_join_c.txt" Tools/netcheck-mac.sh 75 150
# B listens to A's holds at 5 m and 25 m with sound on and records Saved/AudioCaptures/station-sound.wav:
CLIENT_SOUND=1 CLIENT_A_CMDS="sg.Debug.Script $D/station_net_a.txt" CLIENT_B_CMDS="sg.Debug.Script $D/station_net_sound_b.txt" Tools/netcheck-mac.sh 85 50
```

Each client logs to `Saved/NetCheck/<run>/clientA.log` (and B, C); screenshots go to `Saved/Demo` (A's are
`a-*`, B's `b-*`, C's `c-*`). Clients start seconds apart and screenshots stall a busy machine, so these
scripts follow each other with `wait` rather than by the clock.

Screenshots go to `Saved/Demo/<name>.png` and the log to `Saved/Demo/<script>.log`. Run one at a time. The scripts are timed in game seconds, so on a busy machine, where the game drops to a few frames per second, the pictures no longer line up with the steps; add `-benchmark -fps=45` (extra arguments go to the game) to step the game a fixed 1/45 s per frame however long each frame takes. Leave it off when measuring frame rate.

## The stride

`gait.txt` walks the figure past a side-on camera aimed, walking and sprinting, then strafing and backwards from the front, and then hauls the South Door's chain. Measured on 2026-12-03 (`-benchmark -fps=45`; the head is the drawn head's offset from where it is when standing, from `GetHeadOffset` in the trace):

| Stretch | Steps a second (footstep sounds at that speed) | Foot down | Furthest a planted toe moved between frames | Head forwards | Head up and down |
|---|---|---|---|---|---|
| Aimed walk, 2.7 m/s | 2.25 (2.26) | 0.27 s | 0.7 mm | 0.0 cm | -1.0 to +1.0 cm |
| Walk, 4.5 m/s | 2.81 (2.81) | 0.16 s | 0.1 mm | 0.0 cm | -1.0 to +1.0 cm |
| Sprint, 6.8 m/s | 3.46 (3.50) | 0.09 s | 1.1 mm | 0.0 to +1.9 cm | -1.2 to +0.8 cm |
| Strafe, 4.5 m/s | 2.81 | 0.13 s | 0.5 mm | 0.0 cm | -1.0 to +1.0 cm |
| Backwards, 4.5 m/s | 2.81 | 0.09 s | 0.0 mm | 0.0 cm | -1.0 to +1.0 cm |
| At the chain | | | | 0.0 cm | 0.0 cm |

The head's sideways offset is 0.0 cm throughout. Steps a second is one over the median time between one foot coming down and the next. The strips are in [docs/maps/tidewall/shots/figure-2](../../docs/maps/tidewall/shots/figure-2). The chain row was measured with an earlier chain pose (left hand on the chain); the pose now in the game moves the same parts (arms, shoulders, rifle) and has not been run through this script again. A crew station's hold only starts while the camera looks the way the player does, so the script starts it from behind and then moves the camera.

## Turning and side steps

`turn.txt` stands the figure in the West spawn hall in front of a camera that stays where it is (`cam fixed`; an orbit camera turns with the player, so it cannot show a turn), turns it through 180° at 120° a second with a frame every 4/45 s, then has it side-step to its right and back to its left across the view, seen from the front, with a frame every 2/45 s.

Run on 2026-12-03 against the figure as it is, the strips are in [docs/maps/tidewall/shots/figure-3](../../docs/maps/tidewall/shots/figure-3) as `before-turn-strip.jpg` (every second frame of the turn, then the frame after it) and `before-strafe-strip.jpg`. They show the two faults the next change to `USGFigureComponent` is meant to fix:

- **Turning on the spot is a turntable.** A standing figure's feet are not planted at all (planting only happens in a stride), so the whole pose, feet included, swivels with the body: the same stance in every frame, seen from a different side.
- **Side steps cross through each other.** Both feet step along the line of travel, each from under its own hip, and going sideways those two lines are one line: the legs scissor through each other in the middle of every step, and the feet stay turned about 40° towards the travel.

There are no "after" strips. The change (let go of a planted foot once the body has turned more than about 70° from it, plant a standing figure's feet so that it steps round, and give side steps a lead foot and a closing foot that do not cross) is C++, and no C++ could be built in this round: the project-only build stopped with `FailedDueToEngineChange`. Nothing was written to `SGFigureComponent.cpp`, and the stride table above is unchanged because the stride is.

## Rain and visibility

`rain.txt` stands the figure on the West dock in front of the Annex wall and photographs it from a fixed camera 30 m and 55 m away, five frames with rain and five with `sg.Rain 0`, at the game's field of view (95°) and aimed (62°). `rain_check.py` measures how far the figure's pixels stand out from their surround in each frame. Measured on 2026-12-02 (1080p, `-benchmark -fps=45`):

| Case | Figure on screen | Contrast dry (weakest frame) | Contrast in rain (weakest frame) | Rain / dry | Figure pixels a streak changes by over 4%, worst frame |
|---|---|---|---|---|---|
| 30 m, 95° | 18 × 52 px | 0.105 | 0.103 | 0.98 | 0.1% |
| 55 m, 95° | 10 × 28 px | 0.076 | 0.074 | 0.97 | 0.4% |
| 55 m, 62° (aimed) | 18 × 52 px | 0.102 | 0.095 | 0.93 | 5.1% |

That was at rain `brightness` 1.0. At 0.75 (2026-12-03) the three ratios are 0.99, 0.99 and 0.92, with 0.1%, 0.4% and 3.1% of the figure's pixels changed. So in the worst frame of fifteen the figure keeps 92% of its dry contrast. These are stills of a standing figure against one dark wall, in the local player's blue; nothing here measures how moving streaks read in play, or the enemy orange. Frames and enlarged crops are in [docs/maps/tidewall/shots/rain-1](../../docs/maps/tidewall/shots/rain-1).

## Script lines

`<seconds since the player first spawned> <step> [arguments]`; `#` starts a comment.

| Step | Does |
|---|---|
| `tp x y z yaw pitch` | Teleport: metres, z at the feet, then the view in degrees (on a client the server moves the pawn) |
| `look yaw pitch` | Set the view once |
| `turn yawRate pitchRate` | Keep turning, degrees per second (`turn 0 0` stops) |
| `move forward right` | Hold movement input, -1 to 1 (`move 0 0` stops) |
| `sprint 0/1`, `aim 0/1`, `fire 0/1`, `use 0/1` | Hold or release (`use` is the interact input that works a crew station's chain) |
| `jump`, `reload`, `kill` | Once (`kill` needs authority: standalone) |
| `cam fp` | First person |
| `cam orbit dist yaw pitch height` | Outside camera, `dist` cm from the player; yaw 0 is behind them, 180 in front |
| `cam fixed x y z height` | Outside camera at a fixed place (metres), looking at the player |
| `camfov degrees` | Field of view of the outside cameras (70 to start with; the game's own view is 95, 62 aimed) |
| `hud 0/1` | Hide or show the HUD |
| `shot name` | Save a screenshot now |
| `shotonfire name n` | Save the frame in which the nth shot from now is fired |
| `trace 0/1` | Log position, feet height, speed, view, field of view, aim, spread, the drawn head's offset from the capsule centre, whether the weapon is down for a crew station (`station`, including the client's guess), movement corrections so far (`corr`), the first crew station's door as drawn (`door`), and for each foot whether it is planted and where its toe is in the world, every frame |
| `cmd ...` | Run a console command |
| `srv ...` | Run a console command on the server (a client sends it with `ServerExec`) |
| `wait shut\|open\|held\|free\|moving [seconds]` | Stop the script clock until the first crew station is in that state as this machine sees it (at most 60 s, or the given seconds) |
| `shotdoor name alpha` | Save a screenshot when the drawn door passes `alpha` (0 open, 1 shut) |
| `quit` | Exit |

Every shot logs `DEMO shot=<n> t= pitch= yaw= spreadDeg= ads=` (the view just before that shot's kick), which is how the recoil pattern is checked. While firing, the script never touches the view: the weapon treats view movement against the kick as the player pulling down.

The outside cameras show the player as other players see them, with one difference: the local player's figure wears the local colour (blue), not the enemy orange.
