# Tools/perf: frame-rate benchmark for the packaged Mac build

Measures the packaged game on the Mac Studio and the Mac Mini and compares settings. The results
and what they led to are in [docs/PERFORMANCE.md](../../docs/PERFORMANCE.md).

| File | What it does |
|---|---|
| `bench.py` | Writes an `sg.Debug.Script` file, starts the game with it, waits for it to quit and collects the CSVs, log and screenshots into a run folder |
| `analyze.py` | Per-view table for a run folder: average, 1% low, game / render / GPU thread times, GPU passes |
| `abreport.py` | For an `ab` run: what each change saved against the unchanged captures either side of it |
| `gpuprof.py` | Pulls the `ProfileGPU` tables out of a game log |
| `sheet.py` | Side-by-side JPEG of the same view from several runs, with labels (needs Pillow) |

## Running it

Run from the Mac Studio. Python 3, standard library only.

```bash
# Four views, 20 s each, on the Mini, with the settings a new machine gets
Tools/perf/bench.py baseline --host mini --res default --build 2026-12-04-perf --fresh --delay 60 --tag after-mini-defaults
Tools/perf/analyze.py ~/projects/fps-perf-out/runs/after-mini-defaults --passes

# The same with every quality group forced to Epic at 100% render scale, in a 1920x1080 window
Tools/perf/bench.py baseline --host mini --res 1920x1080 --build 2026-12-04-perf --epic --tag after-mini-epic

# One change at a time in one view, each between two unchanged captures
Tools/perf/bench.py ab --host mini --res 1920x1080 --view B --varfile changes.json --tag ab-mini-crane
Tools/perf/abreport.py ~/projects/fps-perf-out/runs/ab-mini-crane --md
```

- `--host`: `studio` runs the build under `~/StormglassBuilds/<build>/Mac/` on this machine;
  `mini` runs `~/StormglassBuilds/<build>/` on `andrews-mac-mini.local` over SSH (key login).
- `--views`: letters from `A` basin and bridge, `S` out to sea, `B` crane deck, `C` pump hall. Default all four.
- `--res`: `WxH` for a window of that size, `default` for the saved resolution in a window, `native` for the saved mode as it is.
- `--fresh`: the saved `GameUserSettings.ini` is set aside for the run and put back afterwards, so
  the game starts as on a machine that has never run it. Give `--delay 60` with it: the first-run
  calibration needs most of a minute before the settings stop changing.
- `--autodetect`: leave the first-run detection on without `--fresh`, to see what it does with settings that are already saved.
- `--pre FILE`, `--warmed FILE`: console commands to run before the first view, and after the throwaway pass.
- `--varfile FILE.json`: a list of `[name, [commands], [commands that undo them]]` for `ab`.
- `--dry`: print the script and stop.
- Runs land in `~/projects/fps-perf-out/runs/<tag>/` (`SG_PERF_OUT` changes the folder).

Every run uses 4 bots in two teams that ignore the player (`sg.Bots.Count=4`, `sg.Bots.Teams=2`,
`sg.Bots.IgnoreHumans=1`), vsync off and no frame limit. Without `--fresh` it also passes
`sg.Video.AutoDetect=0`, so the first-run detection cannot change settings in the middle of a measurement.
With `--fresh` it passes `sg.Video.AutoDetect=2`, which also lets the calibration time frames
while the game is not the focused application (nobody is at the machine).

## How the numbers are made

- Each view is visited once first and thrown away (shaders, caches), then again for the capture:
  5 s to settle, a screenshot, a 20 s `CsvProfile` capture, a `ProfileGPU` frame.
- **1% low** is the mean of the slowest 1% of frames in the capture, given as a frame time and as fps.
  The first 3 frames of a capture are dropped (starting the capture hitches).
- In an `ab` run every fifth capture is the unchanged game, and a change is compared with the mean
  of the unchanged captures either side of it. The spread of those is printed: a saving smaller
  than it is noise.

## Things that will trip you up

- **The app is sandboxed.** The script file has to be inside
  `~/Library/Containers/com.YourCompany.Stormglass/Data/`; the log, CSVs, screenshots and
  `GameUserSettings.ini` are under that folder's `Library/`. `bench.py` handles this.
- **Fullscreen hangs on a locked screen.** Over SSH to a Mini whose screen is locked, use a window.
- **The Development build sometimes dies while starting** (about 1 start in 5 on the Mini; engine
  memory-tracker race, see docs/PERFORMANCE.md). `bench.py` starts it again, up to 4 times.
- **Keep one launch under 30 captures.** The game crashed in the 31st `CsvProfile` capture of a launch, twice.
- **Per-pass GPU times on Metal miss compute passes.** TSR and volumetric fog read 0 and their time
  lands in the next pass; draw-call counters read 0. Trust frame-time differences between captures.
- **A console command outranks a quality level.** Change `sg.*Quality` in a fresh launch before
  touching any variable the level sets, or the level will not move it.
- **`GameUserSettings.ini` is copied to `bench/GameUserSettings.kept.ini`** in the container during
  a run and restored after it, also when the run fails or is interrupted. The game is stopped
  before the file goes back, so it cannot write its own on the way out.
- **One run per machine.** A run takes `bench/lock` in the container and refuses to start while a
  game is running or the lock is held. If a run died and left the lock, check that no game is
  running there and remove the folder; the next run then restores the kept settings file first.
- **A launch that does not quit** within two minutes of its script's last step is stopped.
