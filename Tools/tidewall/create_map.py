"""Creates the empty /Game/Maps/Tidewall level that SGBlockoutSubsystem builds the graybox into.

Run once (the map is committed):
  UnrealEditor-Cmd Stormglass.uproject -run=pythonscript -script=Tools/tidewall/create_map.py
"""
import unreal

PATH = "/Game/Maps/Tidewall"
if unreal.EditorAssetLibrary.does_asset_exist(PATH):
    unreal.log(f"{PATH} already exists")
else:
    subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not subsystem.new_level(PATH):
        raise RuntimeError(f"could not create {PATH}")
    subsystem.save_current_level()
    unreal.log(f"created {PATH}")
