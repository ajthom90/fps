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
   - `M_SG_Surface`: world-aligned (triplanar) PBR. The boxes are scaled cubes with stretched UVs, so textures are projected in world space at a fixed size in metres. Side and top faces can use different texture sets. Parameters: `Tint`, `Wetness`, `Puddles`, `PuddleTileMetres`, `WetDarken`, `WetRoughness`, tile sizes, `MacroContrast`, `NormalStrength`.
   - `MI_SG_ConcreteWall`, `MI_SG_ConcreteFloor`, `MI_SG_PaintedSteel`, `MI_SG_TreadPlate`, `MI_SG_Corrugated`.
   - `M_SG_Water` (single-layer water) with `MI_SG_WaterBasin` and `MI_SG_WaterSea`, and `M_SG_Emissive` for light fittings, muzzle flash and tracers. The water is murky grey-green: it scatters little and absorbs blue most, so most of what you see is the sky's reflection. Two panning ripple normals, plus a long swell (`SwellStrength`) that only the sea turns up.
   - `M_SG_BulletMark`: a deferred decal for bullet strikes, drawn with maths in a Custom node (no texture): a small dark pit, a ragged crater of lighter, rough, freshly broken material around it, and nothing towards the edge of the decal's square. It is a DBuffer decal (colour, normal and roughness), so the mark is lit like the wall it is in, and its opacity is multiplied by a Decal Lifetime Opacity node, without which a decal component's fade-out does nothing. It reads as a strike on concrete; on steel it is wrong, and per-surface marks are not done.
3. `Tools/tidewall/blockout.py` gives every box a `surface` (and floors a faint `tint` of their diagram colour) and writes the `surfaces` table into the map's JSON. `USGBlockoutSubsystem` creates one material instance per surface and tint. A surface whose material is missing falls back to each piece's own flat graybox colour, so the game still runs without the assets.

To change a texture, edit `make_textures.py`, rerun it, rerun `make_materials.py`, and commit the PNGs and the `.uasset` files together.

```bash
python3 Tools/art/make_textures.py
"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Stormglass.uproject" \
    -ExecutePythonScript="$PWD/Tools/Editor/make_materials.py" -unattended -nosplash
```

`make_materials.py` clears and rebuilds each material in place. Two engine quirks it works around: `delete_all_material_expressions` only removes about half the nodes per call (it edits the list it walks), and the `set_material_instance_*_parameter_value` setters always return False, so parameter names are checked against the parent instead. While it rebuilds, the log shows "Failed to compile" warnings for the half-cleared graphs; only a game run's log says whether the finished materials compile (`grep "Failed to compile"` should find nothing).

Downward faces (soffits) use the side (formwork) textures, so ceilings don't show the floor's joints and oil stains. Their colour comes from a low mip, which blurs out the wall's rain streaks (on a ceiling they would all run one way).

**Wet surfaces.** `Wetness` soaks a surface: it darkens it (`WetDarken`, 0.42 by default: wet concrete reflects under half of what dry does) and gives it a satin sheen (`WetRoughness`), not a mirror. `Puddles` adds standing water on flat upward faces: the alpha of `T_SG_Macro` is a height field of the slab's low spots, sampled every `PuddleTileMetres`, and `Puddles` sets the water line (0 none; 1 puts about a fifth of the slab under water; higher floods more). A puddle is flat and mirror-smooth, with a soaked dark margin round it. In `blockout.py`, open slabs get puddles, covered floors are only damp, and the low spillway, basin and dock levels are wettest.

World-aligned textures stay fixed in the world, so they slide across the few pieces that move during the Shift (doors, shutters, the bridge). Real meshes with their own UVs will replace those pieces.

## Sky and lighting

`SGEnvironment` (in `SGGameplay`) spawns the sun, sky atmosphere, volumetric clouds, sky light, height and volumetric fog, one unbound post-process volume and the interior light fittings on clients. Every number comes from the `environment` block of the map's JSON, which `blockout.py` writes, so the look is tuned by editing that script and restarting the game: no recompile. A map without an `environment` block gets the old flat graybox lighting.

Tidewall's look: late afternoon under a storm deck. The sky lights the yard; the sun is a weak, wide source (`sourceAngle` 12°) low in the south-west that adds only soft shadows, and `cloudShadowStrength` sets how much of it the deck stops. The air is grey, not blue: little Rayleigh scattering (`rayleighScale`), no ozone (`otherAbsorptionScale` 0, or the sky turns violet), more Mie haze, so the sea fades into the sky at the horizon. The cloud material is the engine's `m_SimpleVolumetricCloud`; `environment.clouds.params` sets its parameters by name (a number for a scalar, `[r, g, b, a]` for a vector). `Layout_CloudGlobalScale` (default 256) is the size of the cloud pattern: 100 puts visible shapes in the sky. Its wind is off (`Layout_WindControls` all zero), so the clouds and their shadows hold still: every player gets the same light for the whole match, and photo runs are repeatable. Its `StormClouds` switch turns the whole sky near-black; leave it at 0.

The sky light is a real-time capture and must be switched on with `SetRealTimeCaptureEnabled`. The first pass set the `bRealTimeCapture` flag directly, which left the sky light adding nothing: shade and interiors were lit by bounced sun alone and went black. If shade ever goes black again, test `skyLight.intensity` 0 against 1 first.

Interiors: the fittings are cool white (5600 K) and unshadowed. There are far fewer of them than a real station would have, so `fittings.indirect` (3) makes each one bounce more than it should, and `post.lumenSkylightLeaking` adds a small floor of sky light, which keeps faces turned away from the nearest fitting out of the black. `post.exposureMinEV` is how far the camera opens up indoors: lower is brighter interiors.

Water boxes (the basin and the 6 km sea) are kept out of distance-field lighting. The sea's field is so coarse that it blocked the sky from every surface near it, leaving shaded walls black.

Volumetric clouds are the most expensive part of the look: on the Mac Studio (uncooked `-game`, 1080p) they take a typical view from about 70 fps to about 45. Lighting is fully dynamic (Lumen and virtual shadow maps). The baked paths the lower tiers need (DESIGN.md §3.4) are not built yet.

All of it is cosmetic. Fog and cloud must stay thin enough that nothing inside the 55 m sightline cap is hidden, and the visibility-parity spots in [maps/TIDEWALL.md](maps/TIDEWALL.md) §8 have not been measured with this lighting yet.

## Players and the rifle (stand-ins)

Until real character and weapon models exist, `USGFigureComponent` builds a human figure from primitive shapes (cylinders for limbs, balls at the joints so they meet at any angle) and poses it in code each frame: a shooter's stance when still (left foot forward, shoulders turned, the rifle's butt in the right shoulder), legs that step with the distance covered (along the direction of travel, so strafing steps sideways), arms on a rifle that turns about the shoulder with the aim, a lean and a low carry in a sprint, hanging legs in the air and a backwards fall on death that ends with the rifle on the chest. Because the hips stay level, the stride is made in the legs: the trailing foot rolls on to its toes, the leading foot lands on its heel, and the legs stretch for what is still missing (about 5% walking, 9% at a full sprint). The capsule's bottom rides 2 cm above a flat floor and 8 cm above a stair's ramp, so the legs alone reach down to the floor found under the figure (up to 10 cm, a few per cent of their length); the hips, torso and head keep their place in the capsule, and with it in the hitboxes. The same component builds the first-person rifle and forearms. The vest and helmet carry the team colour.

The hitboxes did not change (a body capsule and a head sphere on the character). The figure is sized and posed to sit inside them (the spine's lean is limited, the hips shift back under it, rise to make up for the lean and bob only a little with the stride; measured with `Tools/demo/run.sh figure` on 2026-12-02, the drawn head's centre stays between 2.8 cm below and 1.2 cm above where it is when standing, and within 1.9 cm of the capsule's axis, through walking, strafing, sprinting, jumping, aiming up and down and on stairs), so what you can see of the head and torso can be hit; the bottom few centimetres of the chin count as body. A sprinting figure's leading foot and hands can reach a little outside the body capsule, and the capsule is wider than the torso, so a shot just past an arm can still hit. Per-limb hitboxes come with the real models.

The owner does not see their own figure (they see the first-person rifle and forearms instead) but it still casts their shadow. `Tools/demo/run.sh figure` photographs the figure from outside in each pose; the frames are in [maps/tidewall/shots/figure-1](maps/tidewall/shots/figure-1).
