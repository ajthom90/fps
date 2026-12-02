# Art pipeline

How Stormglass gets its look, and where each kind of asset lives.

## Where art lives

| Kind | Where | Why |
|---|---|---|
| Art we make ourselves (generated textures, materials built by script) | This repo: sources in `Art/`, Unreal assets in `Content/`, both through Git LFS | It is ours to publish. |
| Licensed art (Megascans, Fab kits, Epic sample content such as the mannequins) | A **private** art repo beside this one (decided 2026-12-02; not set up yet) | Those licences don't allow publishing the raw assets, and this repo is public. |

Never commit a third-party asset here. If you are unsure where something came from, it goes in the private repo.

## Surfaces (our own)

The Tidewall graybox is built at runtime from boxes ([maps/tidewall/GRAYBOX.md](maps/tidewall/GRAYBOX.md)). Each box names a **surface**, and each surface is a material plus parameters:

1. `Tools/art/make_textures.py` generates tiling PBR textures into `Art/Textures` from FFT noise (needs numpy and Pillow; output is deterministic). Per surface: `_BC` base colour with a tint mask in alpha, `_N` normal, `_ORM` occlusion/roughness/metallic.
2. `Tools/Editor/make_materials.py` runs in the editor, imports those textures to `/Game/Materials/Textures` and builds:
   - `M_SG_Surface`: world-aligned (triplanar) PBR. The boxes are scaled cubes with stretched UVs, so textures are projected in world space at a fixed size in metres. Side and top faces can use different texture sets. Parameters: `Tint`, `Wetness`, tile sizes, `MacroContrast`, `NormalStrength`.
   - `MI_SG_ConcreteWall`, `MI_SG_ConcreteFloor`, `MI_SG_PaintedSteel`, `MI_SG_TreadPlate`, `MI_SG_Corrugated`.
   - `M_SG_Water` (single-layer water) with `MI_SG_WaterBasin` and `MI_SG_WaterSea`, and `M_SG_Emissive` for light fittings.
3. `Tools/tidewall/blockout.py` gives every box a `surface` (and floors a faint `tint` of their diagram colour) and writes the `surfaces` table into the map's JSON. `USGBlockoutSubsystem` creates one material instance per surface and tint. A surface whose material is missing falls back to the flat graybox colour, so the game still runs without the assets.

To change a texture, edit `make_textures.py`, rerun it, rerun `make_materials.py`, and commit the PNGs and the `.uasset` files together.

```bash
python3 Tools/art/make_textures.py
"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Stormglass.uproject" \
    -ExecutePythonScript="$PWD/Tools/Editor/make_materials.py" -unattended -nosplash
```

`make_materials.py` clears and rebuilds each material in place. Two engine quirks it works around: `delete_all_material_expressions` only removes about half the nodes per call (it edits the list it walks), and the `set_material_instance_*_parameter_value` setters always return False, so parameter names are checked against the parent instead. While it rebuilds, the log shows "Failed to compile" warnings for the half-cleared graphs; only a game run's log says whether the finished materials compile (`grep "Failed to compile"` should find nothing).

Downward faces (soffits) use the side (formwork) textures, so ceilings don't show the floor's joints and oil stains.

World-aligned textures stay fixed in the world, so they slide across the few pieces that move during the Shift (doors, shutters, the bridge). Real meshes with their own UVs will replace those pieces.

## Sky and lighting

`SGEnvironment` (in `SGGameplay`) spawns the sun, sky atmosphere, volumetric clouds, sky light, height and volumetric fog, one unbound post-process volume and the interior light fittings on clients. Every number comes from the `environment` block of the map's JSON, which `blockout.py` writes, so the look is tuned by editing that script and restarting the game: no recompile. A map without an `environment` block gets the old flat graybox lighting.

Tidewall's look: late afternoon under broken storm cloud, a low sun from the south-west, sea haze to the north. The cloud material is the engine's `m_SimpleVolumetricCloud`; `environment.clouds.params` sets its parameters by name (a number for a scalar, `[r, g, b, a]` for a vector). Its wind is off (`Layout_WindControls` all zero), so the clouds and their shadows hold still: every player gets the same light for the whole match, and photo runs are repeatable. Its `StormClouds` switch turns the whole sky near-black; leave it at 0.

Water boxes (the basin and the 6 km sea) are kept out of distance-field lighting. The sea's field is so coarse that it blocked the sky from every surface near it, leaving shaded walls black.

Volumetric clouds are the most expensive part of the look: on the Mac Studio (uncooked `-game`, 1080p) they take a typical view from about 70 fps to about 45. Lighting is fully dynamic (Lumen and virtual shadow maps). The baked paths the lower tiers need (DESIGN.md §3.4) are not built yet.

All of it is cosmetic. Fog and cloud must stay thin enough that nothing inside the 55 m sightline cap is hidden, and the visibility-parity spots in [maps/TIDEWALL.md](maps/TIDEWALL.md) §8 have not been measured with this lighting yet.
