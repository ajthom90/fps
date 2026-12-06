# Performance

How fast the game runs on the two Macs it is developed on, what the frame is spent on, what each
quality preset changes, and how to measure it again. Measured 2026-12-04 (Studio) and 2026-12-05 (Mini) on Tidewall with 4 bots.

- **Mac Studio**: M2 Ultra, 4K display that the game sees as a 1920x1080 desktop.
- **Mac Mini**: M6, a display the game sees as a 3360x1890 desktop.

The target is 60 fps on average and a 1% low of about 50 fps or better, in every benchmark view,
at the settings the game picks for the machine on its first start.

## Results

Frames per second, average with the 1% low in brackets. Four fixed views, 20 s each, 4 bots
fighting, vertical sync off. "Before" is the 2026-12-03 build, which started every machine at
Epic. "After" is the 2026-12-04-perf build.

### Mac Studio

| Settings | Basin | Crane deck | Pump hall | Facing a wall |
|---|---|---|---|---|
| Before: Epic, 1920x1080 window (engine renders 73%) | 37.7 (28) | 38.5 (28) | 45.4 (16) | 49.1 (34) |
| **After: first-run default, High at 79%, 1920x1080** | **67.4 (60)** | **69.1 (62)** | **83.8 (73)** | **92.6 (80)** |
| After: Epic, 1920x1080 window (engine renders 73%) | 52.4 (48) | 52.2 (47) | 71.1 (65) | 81.1 (70) |
| Before: Epic, 1280x720 window (100%) | 44.0 (31) | 41.2 (30) | 50.5 (34) | 53.9 (36) |
| After: Epic, 1280x720 window (100%) | 60.1 (55) | 53.3 (48) | 74.6 (66) | 85.3 (74) |
| Control: new build with the old sky and Lumen settings, Epic, 1080p | 38.7 | 39.5 | 46.7 | 49.6 |

The control row is the new build with the changes switched back by console (Lumen quality 2, TSR
history 200%, cloud shadow map 512 pixels over 150 km, sky capture live). It lands within 1 fps of
the old build, so the gain comes from the settings below and not from anything else that changed
between the builds (the storm sea is in the new build and not in the old one).

### Mac Mini

| Settings | Basin | Crane deck | Pump hall | Facing a wall |
|---|---|---|---|---|
| Before: Epic, 3360x1890 (engine renders 53%) | 16.8 (15) | 17.2 (15) | 17.9 (16) | 19.4 (17) |
| Before: Epic, 1920x1080 window (engine renders 73%) | 22.3 (19) | 22.2 (19) | 23.8 (20) | 25.6 (21) |
| **After: first-run default, High at 45%, 3360x1890** | **63.4 (56)** | **61.1 (54)** | **70.7 (62)** | **82.8 (60)** |
| After: Epic, 3360x1890 (engine renders 53%) | 33.3 (32) | 33.6 (29) | 40.0 (36) | 48.2 (44) |
| After: Epic, 1920x1080 window (engine renders 73%) | 48.1 (44) | 44.9 (35) | 55.5 (50) | 70.0 (60) |
| Control: new build with the old sky and Lumen settings, Epic, 3360x1890 | 18.6 | 18.0 | 18.2 | 21.0 |

Measured 2026-12-05 on a rebuild of the 2026-12-04-perf build from main after this work was merged
(the same code plus the last review fixes). The default row is the
slowest of three fresh starts (no saved settings). All three picked High at 45% in a borderless
3360x1890 window, and the calibration timed High at 11.6 to 12.2 ms and Epic (at the 58% its 2.1 megapixel budget gives) at 22.5 to
25.2 ms against its 12.5 ms target:

| Fresh start | Basin | Crane deck | Pump hall | Facing a wall |
|---|---|---|---|---|
| 1 | 69.3 (67) | 66.3 (64) | 77.2 (74) | 90.5 (87) |
| 2 | 63.8 (57) | 61.6 (55) | 71.0 (61) | 83.6 (71) |
| 3 | 63.4 (56) | 61.1 (54) | 70.7 (62) | 82.8 (60) |

The Mini meets the target at its default, with little to spare: the crane deck is 1 fps over the
line. The first start was about 9% faster than the two after it. I do not know why; the Mini had
been idle for a day before the first and the runs followed each other directly, so heat is a
guess. The control row is 0.3 to 1.8 fps faster than the old build was (16.8 to 19.4), so most but
not all of the gain at Epic is the settings.

The emulation made before the Mini could be measured (the old build with the new settings typed
in) had put High at 45% at 61.5 fps in its worst view with a 1% low of 54.7. The real build gives
61.1 and 54.4.

### Each preset on the Studio, 1920x1080

| Preset and render scale | Basin | Crane deck | Pump hall | Facing a wall |
|---|---|---|---|---|
| Epic, 100% | 43.1 (30) | 38.1 (34) | 52.4 (42) | 60.2 (55) |
| High, 79% | 67.4 (60) | 69.1 (62) | 83.8 (73) | 92.6 (80) |
| Medium, 88% | 87.4 (76) | 73.9 (66) | 94.9 (81) | 104.7 (76) |
| Low, 88% | 114.6 (63) | 116.0 (65) | 114.9 (63) | 114.6 (65) |

### Screenshots

The same frame before and after, and across the presets, are in `docs/perf/shots/`:

- `studio-sheets/{basin,crane,hall,sea}.jpg`: before at Epic, after at Epic, after at the default.
- `mini-sheets/{basin,crane,hall,sea}.jpg`: the Mini at 3360x1890, before at Epic, after at the
  default, after at Epic. The single stills are `mini-{before-epic,after-epic,after-default}-*.jpg`.
  At the default the picture is softer (45% render scale against 53%) and the pump hall reads
  about 4% darker than at Epic, before or after; the basin is about 4% darker after than before
  at either preset.
- `studio-presets/{basin,crane,hall,sea}.jpg`: Epic, High, Medium, Low.
- `studio-before-epic-*.jpg`, `studio-after-*-*.jpg`: the single stills.

("sea" is the view that faces a wall. Its position was meant to look out to sea and does not; it
is kept because the before numbers were taken there, and it stands in for a cheap view.)

## Where the frame went, and what was done

GPU time per frame before the changes, at Epic, in the worst view. The game is GPU-bound on both
machines: the game thread takes under 1 ms and the render thread's own work 2 to 3 ms.

| Pass | Mini 3360x1890 | Mini 1080p | Studio 1080p |
|---|---|---|---|
| Cloud shadow map | 18.0 ms | 17.9 ms | 3.5 ms |
| Lumen final gather | 15.1 | 7.9 | 4.8 |
| TSR (anti-aliasing and upscale) | 9.2 | 4.1 | 2.9 |
| Clouds in view | 3.2 | 5.5 | 5.9 |
| Lumen scene lighting | 2.8 | 2.7 | 1.3 |
| Everything else | 11.2 | 6.7 | 7.1 |
| Total | 59.5 | 44.8 | 25.5 |

1. **Cloud shadow map.** The engine traced a 512x512 map through the cloud material every frame,
   over a 150 km radius: about 590 m a pixel, so the whole 140 m map sat inside one pixel. The
   presets now trace the same pixel size over a smaller radius: 128 pixels over 37.5 km at Epic,
   64 over 18.75 km at High and Medium, 32 over 10 km at Low. On the Mini at 1080p a 64-pixel map
   costs 1.2 ms where the 512-pixel one cost 17.9 ms. Brightness of the sunlit deck with exposure
   pinned: 8.1 (old), 8.1 (Epic), 8.2 (High and Medium), 7.3 (Low), out of 255. Turning the map
   off was tried and rejected: the ground gets three times brighter, and dimming the sun to
   compensate halves the brightness of the sky.
2. **Lumen quality.** The map's post-process volume asked for quality 2 in four fields. They are
   now 1, the engine's default. All of the saving is the final gather field (5 ms in the pump
   hall on the Studio); the other three were inside the noise. Stills of the hall at 2 and at 1
   differ by less than the frame-to-frame noise.
3. **TSR history.** Epic kept TSR's history at 200% of the output resolution. It is now 100%.
4. **Sky light capture.** The sky was captured again every frame, although nothing in it moves
   (the clouds have no wind and the Shift changes no lighting). It is now captured until it has
   converged (5 s, at least 96 frames, and 3 s without a hitching frame, so that a first launch still
   compiling the cloud shaders does not hold a sky without clouds) and then held. A setting that feeds the capture reopens
   it. The hold survives a change of texture quality, post-processing quality and window size
   (held stills before and after each change are the same to within 0.2 in 255 in every part of
   the picture). **The held sky light is not quite the live one.** Outdoors on the crane deck,
   switching between held and live and back, with nothing else changed: the sky reads 187 held
   and 182 live (of 255), a wall in shade 52.7 held and 55.8 live, the wet deck 123.3 and 122.6.
   Indoors in the pump hall the two are within 0.7. So shade outdoors is about 6% darker with
   the hold than with the capture running. Why is not known (`sg.Gfx.SkyCaptureHold 0` turns
   the hold off). This removed the periodic slow frames: on the Studio at Epic the gap between the average
   and the 1% low went from about 9 ms to about 2 ms.
5. **Clouds in view.** High, Medium and Low cap the samples per cloud ray (64, 48, 32, where the
   map asks for 96) and the samples each takes towards the sun (6, 5, 3, where it asks for 10).
   Epic is uncapped. The clouds stay on at every preset.

## What each preset changes

The four presets are the engine's quality levels (`Engine/Config/BaseScalability.ini`) with this
game's additions from `Config/DefaultScalability.ini`:

| | Epic | High | Medium | Low |
|---|---|---|---|---|
| Cloud shadow map | 128 px over 37.5 km | 64 px over 18.75 km | 64 px over 18.75 km | 32 px over 10 km |
| Cloud ray samples, towards sun | uncapped | 64, 6 | 48, 5 | 32, 3 |
| TSR history | 100% of output | engine's | engine's | engine's |
| Volumetric fog grid | engine's | engine's | High's grid | High's grid |
| Rendered pixels the preset is tuned for | 2.1 million | 1.3 million | 1.6 million | 1.6 million |

Everything else is the engine's own level for that preset (Lumen's quality, shadow resolution,
view distance, effects, post-processing). The project settings keep Lumen, virtual shadow maps,
TSR and volumetric fog on at every preset; a quality level cannot turn those off.

**Where the look changes.**

- Epic, High and Medium look the same in stills apart from sharpness. I could not find a
  difference in the cloud shadow, the sky or the hall's lighting.
- The render scale is the visible cost. The first-run default renders 79% on the Studio and 45%
  on the Mini's 3360x1890 desktop, upscaled by TSR. Before, the engine's own default was 73% and
  53% at those sizes.
- **Low looks different indoors.** The engine's Low turns Lumen's global illumination off, and the
  pump hall goes flat and about 40% brighter. Neither Mac ends up on Low. Keeping a cheap Lumen at
  Low is not done.

The `sg.Gfx.*` console variables (`Source/SGGameplay/Private/SGEnvironment.cpp`) reach the sky's
component properties that no engine variable does, so the presets can set them and they can be
tuned in a running game: cloud shadows on or off, their radius, resolution and samples, the cloud
ray sample scales and tracing distances, clouds on or off, the sky capture's resolution and hold
time, and the Lumen quality of the post volume. A negative value means "what the map's JSON
says". Type `sg.Gfx.` in the console for the list.

## First start on a machine

A machine with no saved video settings does not start at Epic. `SGVideoDefaults` (SGCore) does
three things; the numbers are in `[Stormglass.VideoDefaults]` in `Config/DefaultGame.ini`.

1. **First guess.** It runs the engine's hardware benchmark. The CPU index is used (Studio 180,
   Mini 290 to 308). The GPU index is not: on Metal the engine's GPU test reports 346319.6 on the
   Studio and 346319.6 or 346730.2 on the Mini, so any index above 2000 is ignored and the guess is High.
   On a machine with a believable GPU index, the guess is the highest preset whose thresholds it
   reaches.
2. **Pixels.** The game starts in a borderless window at the desktop's resolution, with the render
   scale set so the rendered pixels stay inside the preset's budget, never under 45%. This happens
   once, when the engine has come up and before the first menu is drawn. It is the only time the
   game sets the window mode or resolution by itself.
3. **Calibration.** In the first level drawn it waits 7 s, times 3 s of frames, and compares the
   median with 12.5 ms. Over: one preset down, and again. Under: one preset up, kept only if that
   also holds. The target is 12.5 ms and not 16.7 because the spawn view is about 30% cheaper than
   the worst view. A step changes the quality preset and the render scale, nothing else.

What the calibration is careful about:

- **It times what the frame costs**, the GPU's own time for it or the game thread's if that is
  longer, not the time between frames. Vertical sync or a frame limit therefore does not hide a
  slow preset or make a fast one look slow.
- **No GPU time, no calibration.** Where the driver reports no GPU frame time, the first guess is
  kept and saved as the machine's preset. On the Macs the time is there; Windows and Linux have
  not been run.
- **It belongs to one level.** Leaving the level stops it and keeps it owed, so it starts again in
  the next one. It does not time the menu map or a loading screen.
- **It waits while the game is not the focused application** or the bundled pipeline cache is
  still compiling: the 10 s settle-and-time window of the preset under test starts over when
  the wait ends. The log says when it starts waiting and when it resumes.
- **It throws away a window in which frames hitch** (more than 2% of them both over 25 ms and
  over 2.5 times the median time between frames). After six such windows at one preset it stops
  and tries again in the next level. If that preset was a step up that never got timed, the last
  preset that held is put back first.
- **The player's own choice ends it.** Changing the preset, the render scale (already while
  dragging the slider), the window mode or the resolution in the settings cancels a calibration
  that is owed or running. Unless the preset is what they changed, a preset that was only on
  trial goes back to the last one that held; a render scale they set is kept.
- **A new defaults version** (`Version` in `[Stormglass.VideoDefaults]`) on a machine that has
  run the game before replaces the preset and its render scale only, and calibrates again. The
  window mode and resolution are set on the very first start and never again.

| | Mac Studio | Mac Mini |
|---|---|---|
| CPU index / GPU index | 180 / 346319.6 (ignored) | 290 to 308 / 346319.6 or 346730.2 (ignored) |
| First guess | High, 1920x1080, 79% | High, 3360x1890, 45% |
| Calibration | High 11.2 ms, Epic 16.6 ms: stays High (every fresh start, 10 of 10, one with an emptied Metal shader cache) | High 11.6 to 12.2 ms, Epic 22.5 to 25.2 ms: stays High (3 of 3 fresh starts) |
| Default | High, 1920x1080 borderless, 79% | High, 3360x1890 borderless, 45% |

Settings saved by an earlier build are left as they are. "Reset this tab" on the Video settings
returns to the detected preset and render scale and leaves the window mode and resolution alone
([MENUS.md](MENUS.md)); on a machine that never finished a calibration it also asks for one in
the next level. Windows and Linux use the same code; a
real GPU index there picks the first guess, and the calibration corrects it. Neither has been
run.

`AllowLowerFullscreen=1` makes a display too big for a preset's pixels start fullscreen at a
lower resolution instead of at the render-scale floor. It is off: it could not be tried, because
the game hangs going fullscreen while the Mac's screen is locked, and both were.

## Measuring again

[Tools/perf/README.md](../Tools/perf/README.md) has the commands. In short:

```bash
Tools/perf/bench.py baseline --host mini --res default --build 2026-12-04-perf --fresh --delay 45 --tag after-mini-defaults
```

```bash
Tools/perf/analyze.py ~/projects/fps-perf-out/runs/after-mini-defaults --passes
```

## Not measured, and known problems

- **How close the Mini's default is to the line.** High at 45% costs 11.6 to 12.2 ms where the
  calibration allows 12.5, and the crane deck holds 61 fps. A heavier scene than these four views
  may drop under 60 there; Medium is the next step down and was not measured on the Mini's real
  build (the emulation had Medium at 50% at 67 fps in its worst view).
- **A real match.** The views are a player standing still with 4 bots fighting around the map.
  Six or more players in one place, the Shift running and the storm at its worst were not timed.
- **Fullscreen**, at any resolution, on either Mac.
- **The first launches after a build is packaged stutter**, on the machine that packaged it: 60 to
  80 ms frames and 6 to 12 ms on the RHI thread for the first five minutes or so, where a normal
  start has 2 ms. I do not know the cause. It is not the Metal shader cache: a start with that
  cache emptied ran as smoothly as any other (worst view 67.4 fps) and calibrated to the same
  preset. Spotlight was indexing the new package at the time. The benchmark numbers above were
  taken after it had passed.
- **The Development build sometimes dies while starting** (4 times in about 20 launches on the
  Mini). All four crash reports are the same engine race: the game thread shuts the low-level
  memory tracker down because it is not enabled, while the main thread allocates under a tracker
  scope and asserts in `FLLMTracker::PopTag`. It is not in this game's code, and a Shipping build
  has no tracker. Nothing was changed for it; the benchmark tool starts the game again.
- **Per-pass GPU times on Metal** miss compute passes, so the pass table above is from switching
  things off one at a time, not from the profiler's own split.
- Windows and Linux.
