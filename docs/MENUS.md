# Menus and settings

The game has a main menu, a pause menu and a settings screen. They are built in C++ with Slate (`Source/SGUI/Private/Menu`), with no UI assets, and are owned by the HUD (`ASGHUD`).

## What the player sees

**Main menu.** Starting the game without a map or an address opens the front end: join a server by address, play Tidewall or the firing range alone, settings, quit. The last address joined is remembered. Joining takes an IP address (or a dotted host name) with an optional port. If a connection fails or is lost, the main menu says so.

**Pause menu.** Escape (Start on a gamepad) opens it in a game: resume, settings, leave game, quit. The game keeps running behind it, blurred and dimmed, because a multiplayer match cannot stop. Escape goes back one level, and from the top level back to the game.

**Settings.** Three tabs. Everything applies as it changes and is saved per machine, except the window mode and resolution, which wait for Apply display.

| Tab | Setting | Notes |
|---|---|---|
| Controls | Mouse sensitivity | 0.05 to 5 on a logarithmic slider. 1.0 turns 0.175 degrees per mouse count. The `-` and `=` keys still step it in game |
| Controls | Invert vertical look | Mouse and gamepad |
| Controls | Key bindings | Move, jump, sprint, fire, aim, reload, use. Click a key, then press the new key or mouse button. A key already in use swaps. Escape and the console keys cannot be bound. Gamepad buttons are fixed |
| Video | Field of view | 70 to 110 degrees at the hip, default 95. Aiming keeps the weapon's zoom factor |
| Video | Window mode, resolution | Fullscreen, borderless window or windowed. Applied together with Apply display. A borderless window always uses the desktop resolution, and the rows show the saved setting, not a size forced with `-ResX`/`-windowed` |
| Video | Graphics quality | Low, Medium, High and Epic: the engine's presets with this game's changes on top (`Config/DefaultScalability.ini`, [PERFORMANCE.md](PERFORMANCE.md)). Picking a preset also sets the render scale to the one that keeps the current resolution inside that preset's pixel budget |
| Video | Render scale | 40 to 100 percent of the output resolution. The detected default never goes under 45 |
| Video | Vertical sync, frame rate limit | Limit: 30 to 240 fps or unlimited |
| Audio | Master, effects, ambience | Effects are weapons, footsteps, impacts, the siren and moving doors. Ambience is weather, the sea, turbines, channel water and thunder |

Reset this tab puts the open tab back to its defaults. On the Video tab the defaults are the ones detected for this machine, not the top preset: the quality preset the first-run calibration settled on and the render scale that goes with it at the current resolution, with vertical sync and the frame rate limit off. It leaves the window mode and resolution alone. On a machine that has never finished a calibration (settings from an older build), it sets the first guess and the next level calibrates it.

**First start on a machine.** With no saved video choice the game picks one: a first guess before the first menu is drawn (preset, window mode, resolution and render scale), then a calibration in the first level that is drawn, which times frames for a few seconds per preset and settles on the highest one that holds the target. The calibration changes the preset and the render scale only, never the window mode or resolution. Until it finishes, the quality can change once or twice in the first half minute of the first match. Changing the preset, render scale, window mode or resolution by hand cancels it. [PERFORMANCE.md](PERFORMANCE.md) has the rules and the numbers.

## Where settings live

| What | Code | Saved in `GameUserSettings.ini` under |
|---|---|---|
| Sensitivity, invert Y, field of view, volumes, last server address | `SGUserSettings` (SGCore) | `[Stormglass.UserSettings]` |
| Key bindings (only those changed from the default) | `SGKeyBindings` (SGGameplay) | `[Stormglass.UserSettings]`, keys `Key.<Action>` |
| Window mode, resolution, quality, render scale, vsync, frame limit | the engine's `UGameUserSettings` | `[/Script/Engine.GameUserSettings]`, `[ScalabilityGroups]` |
| That the first-run defaults were applied, and the preset calibration settled on | `SGVideoDefaults` (SGCore) | `[Stormglass.UserSettings]`, keys `VideoDefaultsVersion`, `VideoCalibratedPreset` and `VideoCalibrationPending` (1 while a calibration is owed) |

Each number in `SGUserSettings` is also a console variable, so the menu, the console and `-dpcvars` at launch change the same value, and every change is saved:

| Console variable | Range | Default |
|---|---|---|
| `sg.Input.MouseSensitivity` | 0.05 to 5 | 1 |
| `sg.Input.InvertY` | 0 or 1 | 0 |
| `sg.View.Fov` | 70 to 110 | 95 |
| `sg.Audio.Volume`, `sg.Audio.EffectsVolume`, `sg.Audio.AmbienceVolume` | 0 to 1 | 1 |

A sensitivity saved by an older build (in `[/Script/SGGameplay.SGInputSettings]`) is picked up once and saved in the new place.

## How it fits together

- **Front end.** `Config/DefaultEngine.ini` sets `LocalMapOptions=?frontend`. The engine adds that to the default map when the game starts with no map or address on the command line, and when it falls back to the default map after a failed or lost connection. `ASGGameMode` then spawns nobody (standalone only, so a server started without a map still runs a game), and `ASGHUD` opens the main menu. Launching with a map or an address skips the front end, so test scripts are unaffected.
- **Escape.** `ASGPlayerController` maps Escape and gamepad Start to an action and broadcasts `OnMenuRequested`. `ASGHUD` listens, so SGGameplay still does not depend on SGUI.
- **Input while a menu is open.** The HUD switches the player controller to UI-only input, shows the cursor and releases anything held (fire, sprint, aim). The canvas HUD is hidden behind the menu.
- **Key bindings.** `ASGPlayerController::MapKeys` fills the Enhanced Input mapping context from `SGKeyBindings` and rebuilds it when a binding changes.
- **Look.** `FSGMenuStyle` holds the colours, fonts and widget styles: near-black panels, off-white text, hairlines and one amber accent, the same amber as the HUD's Shift warning.

## Testing without a keyboard

```bash
Tools/demo/menus.sh        # screenshots of every screen to Saved/Demo/menu_*.png
```

`sg.UI.Tour` (non-shipping builds, set at launch with `-dpcvars=sg.UI.Tour=2`) shows each screen in turn, saves a screenshot of each and quits. `sg.UI.Menu home|controls|video|audio|close` opens a screen from the console. `sg.UI.State` logs who has the input (menu or game), the cursor, the keyboard focus and the pawn; `sg.UI.Key <key> 1|0` sends a key press or release through Slate as the keyboard would, so a script can press Escape or W and show where the key went.

Screenshots of every screen from the Mac Studio (1920x1080) are in `docs/menus/shots/`.

## Not done yet

- Gamepad and keyboard navigation between controls. The menu is mouse-driven; Escape and gamepad B go back.
- Rebinding gamepad buttons, toggle-to-sprint and toggle-to-aim, a separate sensitivity for aiming and for the gamepad.
- A confirm-or-revert countdown after changing the window mode or resolution.
- A server browser, player name, and a live backdrop behind the main menu.
- Hosting from the menu. A listen-server host who picks Leave game ends the match for everyone, without a warning.
- The hip field of view is the player's setting; `BaseFov` in the weapon tuning is now only the reference the aim zoom is worked out from.
- UI sounds, localisation tables, and text scaling for accessibility.
