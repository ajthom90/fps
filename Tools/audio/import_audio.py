"""Imports the WAVs made by Tools/audio/synth.py into /Game/Audio as SoundWave assets.

Run from the repo root after synth.py (the editor must not have the project open):

    python3 Tools/audio/synth.py
    UnrealEditor-Cmd "$PWD/Stormglass.uproject" -run=pythonscript -script="$PWD/Tools/audio/import_audio.py"

Reads Saved/AudioSynth/manifest.json, imports each sound into /Game/Audio/<folder>/<name>
(replacing the old one), marks loops as looping, and deletes sound assets the manifest no longer
lists. Commit the resulting Content/Audio/**/*.uasset files (Git LFS).
"""
import json
import os

import unreal

ROOT = "/Game/Audio"
source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "AudioSynth")
with open(os.path.join(source, "manifest.json"), encoding="utf-8") as fh:
    sounds = json.load(fh)["sounds"]

tasks = []
for sound in sounds:
    wav = os.path.join(source, sound["name"] + ".wav")
    if not os.path.isfile(wav):
        raise RuntimeError(f"missing {wav}; run Tools/audio/synth.py first")
    task = unreal.AssetImportTask()
    task.filename = wav
    task.destination_path = f"{ROOT}/{sound['folder']}"
    task.destination_name = sound["name"]
    task.automated = True
    task.replace_existing = True
    task.save = False
    tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

wanted = set()
for sound in sounds:
    path = f"{ROOT}/{sound['folder']}/{sound['name']}"
    wanted.add(path)
    wave = unreal.EditorAssetLibrary.load_asset(path)
    if not isinstance(wave, unreal.SoundWave):
        raise RuntimeError(f"{path} did not import as a SoundWave")
    wave.set_editor_property("looping", bool(sound["loop"]))
    if sound["loop"]:
        # Loops are faded to silence and back by SGAudio; they must keep playing while silent.
        wave.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
    if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError(f"could not save {path}")

stale = 0
for path in unreal.EditorAssetLibrary.list_assets(ROOT, recursive=True, include_folder=False):
    package = path.split(".")[0]
    if package not in wanted:
        unreal.EditorAssetLibrary.delete_asset(package)
        stale += 1

unreal.log(f"AUDIOIMPORT imported {len(sounds)} sounds into {ROOT}, removed {stale} stale assets")
