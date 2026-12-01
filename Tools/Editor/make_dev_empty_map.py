# Creates /Game/Maps/Dev_Empty: a flat floor, a PlayerStart and a directional light.
# Classic (non-OFPA) level; a placeholder until the first real map (DESIGN.md §3.6 wants OFPA for real maps).
# Run headless from the repo root: $UE/Engine/Binaries/Linux/UnrealEditor "$PWD/Stormglass.uproject" -ExecutePythonScript=<this file> -nullrhi -unattended
# (the -run=pythonscript commandlet has no editor world, so actor spawns fail there)
import unreal

MAP = "/Game/Maps/Dev_Empty"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if unreal.EditorAssetLibrary.does_asset_exist(MAP):
    raise RuntimeError(MAP + " already exists; not overwriting")

if not les.new_level(MAP, False):
    raise RuntimeError("new_level failed for " + MAP)

cube = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube")
floor = eas.spawn_actor_from_object(cube, unreal.Vector(0, 0, -50))
floor.set_actor_label("Floor")
floor.set_actor_scale3d(unreal.Vector(100, 100, 1))  # 100 m x 100 m, 1 m thick, top at z=0

start = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 100))
start.set_actor_label("PlayerStart")

sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(0, -45, 30))
sun.set_actor_label("Sun")

if not les.save_current_level():
    raise RuntimeError("save_current_level failed")
unreal.log("SG: created " + MAP)
unreal.SystemLibrary.quit_editor()
