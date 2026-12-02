# Audio

How STORMGLASS makes sound today, how to change it, and what is still missing. The code is the
client-only module `Source/SGAudio`; the sounds are under `Content/Audio`.

## Where the sounds come from

Every sound is **synthesized from scratch** by `Tools/audio/synth.py`: no recordings and no
third-party samples, so everything in this repository is ours to ship. They are good placeholders
with the right behaviour, not final audio. Recorded or licensed sounds will replace them one group
at a time, and licensed ones live in the private art repository, never here.

To change a sound, edit its function in `synth.py` and rebuild the assets:

```sh
python3 -m pip install numpy                # once
python3 Tools/audio/synth.py --reel         # WAVs + preview_reel.wav in Saved/AudioSynth
"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/Stormglass.uproject" \
  -run=pythonscript -script="$PWD/Tools/audio/import_audio.py"
git add Content/Audio                       # .uasset files go through Git LFS
```

`preview_reel.wav` is a 50 s mix of the sounds layered roughly as the game layers them, for a
quick listen without the engine. Seeds are fixed, so a rerun gives the same audio.

**Names are the contract with the code.** `SGAudioSubsystem` loads every SoundWave under
`/Game/Audio` and groups them by name: `Step_Steel_01`, `Step_Steel_02`, ... are variations of the
group `Step_Steel`, picked at random without immediate repeats. A name with no number is a loop.
Adding a variation needs no code change; adding a group needs a line that plays it.

| Group | What it is |
|---|---|
| `Carbine_Close`, `Carbine_Mech` | The shot up close, and the action cycling (heard within 15 m) |
| `Carbine_TailOutdoor`, `Carbine_TailIndoor` | What the space does with the shot: open-air roll or room ring |
| `Carbine_Distant` | The same shot from far away: low, smeared, late |
| `Bullet_Crack` | A supersonic round passing close |
| `Reload_MagOut`, `Reload_MagIn`, `Reload_Bolt` | Reload, in three parts |
| `Impact_Concrete`, `Impact_Steel`, `Impact_Water` | Bullet impacts (every other steel one ricochets) |
| `Step_Concrete`, `Step_Steel`, `Step_Water`, `Step_Wade` | Footsteps; `Wade` is water over 0.5 m |
| `Land_Concrete`, `Land_Steel`, `Land_Water` | Landing from a jump or drop |
| `Amb_Wind`, `Amb_Rain`, `Amb_RainRoof`, `Amb_Sea`, `Thunder` | Weather and sea |
| `Amb_WaterLap`, `Amb_WaterSurge`, `Amb_Turbine` | Channel water (calm, flooding) and the turbine drums |
| `Siren_Loop`, `Mover_Loop`, `Mover_Stop` | The Shift: siren, door and bridge drives, the slam when they seat |
| `Station_Chain` | A crew station's hand chain while someone hauls on it. The station's door reuses `Mover_Loop` and `Mover_Stop`, pitched up; all three are heard to 30 m |

## How the game plays them

`USGAudioSubsystem` runs on clients only. It listens to gameplay; gameplay never calls it, so the
dedicated server builds and runs none of it.

**Gunshots.** `USGHitscanWeaponComponent::OnShotFx` fires on every machine that draws a shot. A
shot is layered from what a listener would really get:

- The **close** layer, attenuated and low-passed with distance, and muffled behind walls.
- A **tail** chosen by how enclosed the *shooter* is (five upward traces): a room rings, open air
  rolls away with slaps off far walls. Half in a doorway gives a mix.
- From 40 m the **distant** layer fades in under it. Levels are set so a shot always gets quieter
  with range, so players can judge distance by ear.
- Sound takes time: a remote shot is heard `distance / 343 m/s` late. A round that passes within
  4.5 m **cracks at once**, so incoming fire from range is heard as crack, then thump (up to 0.3 s
  apart at the carbine's 100 m). The server tells every client where each shot really stopped, so
  a round that hit someone makes no wall impact and no crack for the player it hit.
- The room the *listener* is in adds reverb to everything spatial (a hall preset, switched by the
  same enclosure measure).

**Footsteps** come from each drawn character's motion, so the local player and remote players use
the same code. Cadence rises with speed; the surface is steel where the map's audio data says so,
splash or wade by the blockout's water depth, otherwise concrete. Water steps carry 30 m
(docs/maps/TIDEWALL.md §6.3). Crouching is much quieter. Your own steps are quieter than other
people's.

**Ambience.** Wind and rain under open sky; indoors the wind dulls and the rain moves to the roof.
The sea is a line emitter that slides along the shore beside the listener. Channel water laps in
Calm. Distant thunder rolls in at random.

**The Shift (Tidewall).** Everything derives from the Shift director's replicated clock, like the
doors themselves, so every client hears the same sequence and a late joiner hears the right part:
siren from the warning to T 0 and its run-down after (a rotor siren, so spin-up and run-down are
the loop pitched; full for the first seconds, then held lower so the fight stays audible), door, shutter and bridge drives with a slam when each seats, a trickle from
T−10, the flood's roar while the water rises, and the turbine drums running up. Each siren horn is
heard late by its distance, which gives the staggered echo of a real site.

## Per-map data

`Content/Data/Audio/<Map>.json`, listed under `[/Script/SGAudio.SGAudioSubsystem]` in
`Config/DefaultGame.ini`. It names the map's blockout file and adds what only audio needs: which
blockout pieces are steel (by name, by kind above a height, which covers stairs and their
landings, and doors and shutters for bullet impacts), weather
levels, the shore line, and where sirens and turbines stand. Water areas and the Shift's moving
parts are read from the blockout itself, so they cannot drift apart.

A map with no entry still gets gunshots, reload and concrete footsteps (the test range).

## Console

| Command | What it does |
|---|---|
| `sg.Audio.Volume 0..1` | Master volume (the Audio tab of the settings menu; saved per machine) |
| `sg.Audio.EffectsVolume 0..1`, `sg.Audio.AmbienceVolume 0..1` | Effects (weapons, footsteps, impacts, siren, doors) and ambience (weather, sea, turbines, channel water, thunder) |
| `sg.Audio.Debug 1` | Log every sound played |
| `sg.Audio.TestShot [metres] [shots]` | Fake incoming fire from ahead (or the nearest clear direction) that passes beside you |
| `sg.Audio.Record [seconds] [name]` | Record the game's output to `Saved/AudioCaptures/<name>.wav` |
| `sg.Audio.Demo [quit]` | Standalone: walk, sprint, fire, reload, splash, jump, take fire, run the Shift, wade; records `demo.wav` and logs an `AUDIODEMO` line with what played (`missingSounds` must be 0). Thunder is random and may not occur |

```sh
UnrealEditor Stormglass.uproject /Game/Maps/Tidewall -game -windowed -ExecCmds="sg.Shift.AutoStartSeconds 0,sg.Audio.Demo quit"
```

## Not done yet

- Other players' reloads are silent: reload state replicates to the owner only.
- The volume sliders (master, effects, ambience) scale what the audio subsystem plays; there are no engine sound classes or mixes behind them yet.
- One weapon, so one gunshot set. The layering is per weapon group name and ready for more.
- No voice, music or UI sounds.
- Indoor gunshot tails carry their own room and also feed the hall reverb; fine for now, one of
  the two goes when rooms get their own reverb.
- Sound occlusion is a single line of sight per sound, and reverb is one hall preset. Proper
  portals and per-room reverb come with the art pass, likely with audio middleware (DESIGN.md §3.7).
- Only Tidewall has audio data.
