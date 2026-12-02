# Scripted play-tests

`sg.Debug.Script <file>` (non-shipping builds, standalone or a client) drives the local player from a text script, so weapon handling, the player figure and the map can be checked and photographed with nobody at the keyboard. The code is `Source/SGGameplay/Private/SGDebugScript.cpp`.

```bash
Tools/demo/run.sh weapon     # recoil, spread, aiming, the first-person rifle, flash, tracers, marks
Tools/demo/run.sh figure     # the player figure from outside: stand, aim, strafe, walk, sprint, jump, die
Tools/demo/run.sh stairs     # walks the West Gatehouse, North and Winch stairs
python3 Tools/demo/stairs_check.py Saved/Demo/stairs.log
Tools/demo/run.sh station    # the South Door crew station: hold, lockouts, abort, both sides, the push out of the doorway
```

The same scripts drive clients of a dedicated server, which is how the crew station is tested over a
network with lag (`Tools/netcheck-mac.sh`, editor mode; 150 is the lag in ms each way):

```bash
D="$PWD/Tools/demo"; export MAP=/Game/Maps/Tidewall CLIENT_A_BOT= CLIENT_B_BOT= SHOT_INTERVAL=0
# Holds, prediction, refused fire, lockout and retry wait, "chain in use", the push out of the doorway:
CLIENT_A_CMDS="sg.Debug.Script $D/station_net_a.txt" CLIENT_B_CMDS="sg.Debug.Script $D/station_net_b.txt" Tools/netcheck-mac.sh 110 150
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
| `hud 0/1` | Hide or show the HUD |
| `shot name` | Save a screenshot now |
| `shotonfire name n` | Save the frame in which the nth shot from now is fired |
| `trace 0/1` | Log position, feet height, speed, view, field of view, aim, spread, the drawn head's offset from the capsule centre, whether the weapon is down for a crew station (`station`, including the client's guess), movement corrections so far (`corr`) and the first crew station's door as drawn (`door`) every frame |
| `cmd ...` | Run a console command |
| `srv ...` | Run a console command on the server (a client sends it with `ServerExec`) |
| `wait shut\|open\|held\|free\|moving [seconds]` | Stop the script clock until the first crew station is in that state as this machine sees it (at most 60 s, or the given seconds) |
| `shotdoor name alpha` | Save a screenshot when the drawn door passes `alpha` (0 open, 1 shut) |
| `quit` | Exit |

Every shot logs `DEMO shot=<n> t= pitch= yaw= spreadDeg= ads=` (the view just before that shot's kick), which is how the recoil pattern is checked. While firing, the script never touches the view: the weapon treats view movement against the kick as the player pulling down.

The outside cameras show the player as other players see them, with one difference: the local player's figure wears the local colour (blue), not the enemy orange.
