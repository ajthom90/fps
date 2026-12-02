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
Tools/demo/run.sh marks -benchmark -fps=45    # bullet marks on steel and on concrete
Tools/demo/run.sh station    # the South Door crew station: hold, lockouts, abort, both sides, the push out of the doorway
```

Screenshots go to `Saved/Demo/<name>.png` and the log to `Saved/Demo/<script>.log`. Run one at a time. The scripts are timed in game seconds, so on a busy machine, where the game drops to a few frames per second, the pictures no longer line up with the steps; add `-benchmark -fps=45` (extra arguments go to the game) to step the game a fixed 1/45 s per frame however long each frame takes. Leave it off when measuring frame rate.

## Rain and visibility

`rain.txt` stands the figure on the West dock in front of the Annex wall and photographs it from a fixed camera 30 m and 55 m away, five frames with rain and five with `sg.Rain 0`, at the game's field of view (95°) and aimed (62°). `rain_check.py` measures how far the figure's pixels stand out from their surround in each frame. Measured on 2026-12-02 (1080p, `-benchmark -fps=45`):

| Case | Figure on screen | Contrast dry (weakest frame) | Contrast in rain (weakest frame) | Rain / dry | Figure pixels a streak changes by over 4%, worst frame |
|---|---|---|---|---|---|
| 30 m, 95° | 18 × 52 px | 0.105 | 0.103 | 0.98 | 0.1% |
| 55 m, 95° | 10 × 28 px | 0.076 | 0.074 | 0.97 | 0.4% |
| 55 m, 62° (aimed) | 18 × 52 px | 0.102 | 0.095 | 0.93 | 5.1% |

So in the worst frame of fifteen the figure keeps 93% of its dry contrast. These are stills of a standing figure against one dark wall, in the local player's blue; nothing here measures how moving streaks read in play, or the enemy orange. Frames and enlarged crops are in [docs/maps/tidewall/shots/rain-1](../../docs/maps/tidewall/shots/rain-1).

## Script lines

`<seconds since the player first spawned> <step> [arguments]`; `#` starts a comment.

| Step | Does |
|---|---|
| `tp x y z yaw pitch` | Teleport: metres, z at the feet, then the view in degrees |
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
| `trace 0/1` | Log position, feet height, speed, view, field of view, aim, spread, the drawn head's offset from the capsule centre, whether a crew station is being worked, and for each foot whether it is planted and where its toe is in the world, every frame |
| `cmd ...` | Run a console command |
| `quit` | Exit |

Every shot logs `DEMO shot=<n> t= pitch= yaw= spreadDeg= ads=` (the view just before that shot's kick), which is how the recoil pattern is checked. While firing, the script never touches the view: the weapon treats view movement against the kick as the player pulling down.

The outside cameras show the player as other players see them, with one difference: the local player's figure wears the local colour (blue), not the enemy orange.
