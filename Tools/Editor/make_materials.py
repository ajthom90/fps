# Imports Art/Textures (made by Tools/art/make_textures.py) and builds Stormglass's surface materials
# in /Game/Materials. Safe to rerun: existing assets are rebuilt in place.
#
# Run headless from the repo root (macOS shown; see docs/ART.md):
#   $UE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor "$PWD/Stormglass.uproject" \
#       -ExecutePythonScript="$PWD/Tools/Editor/make_materials.py" -unattended -nosplash
#
# What it makes:
#   M_SG_Surface    world-aligned (triplanar) PBR surface. The graybox is built from scaled cubes whose
#                   UVs stretch, so textures are projected in world space at a fixed size in metres.
#                   Side faces and top faces can use different texture sets (a wall's top is a slab).
#   MI_SG_*         one instance per surface: ConcreteWall, ConcreteFloor, PaintedSteel, TreadPlate, Corrugated.
#   M_SG_Water      single-layer water: swell and chop worked out in the shader, panning ripple normals, rain rings;
#                   MI_SG_WaterBasin, MI_SG_WaterSea.
#   M_SG_Emissive   glowing light fittings, muzzle flash and tracers.
#   M_SG_BulletMark deferred decal (DBuffer): a dark pitted hole with a lighter chipped rim, drawn with maths, no texture.
#   M_SG_BulletMarkSteel  the same kind of decal for steel: a bright dent in bare metal with scorched paint round it.
#   M_SG_Rain       falling rain: streaks drawn with maths on cylinders that follow the camera (ASGRainActor).
import os

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(ROOT, "Art", "Textures")
DEST = "/Game/Materials"
TEX = DEST + "/Textures"

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


# ---------------------------------------------------------------------------- textures
def import_textures():
    tasks = []
    for f in sorted(os.listdir(SRC)):
        if not f.endswith(".png"):
            continue
        t = unreal.AssetImportTask()
        t.filename = os.path.join(SRC, f)
        t.destination_path = TEX
        t.automated = True
        t.replace_existing = True
        t.save = False
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    for f in sorted(os.listdir(SRC)):
        if not f.endswith(".png"):
            continue
        name = f[:-4]
        tex = eal.load_asset(f"{TEX}/{name}")
        if not tex:
            raise RuntimeError("import failed: " + f)
        if name.endswith("_N"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
        elif name.endswith("_ORM") or name.endswith("Macro") or name.endswith("Foam") or name.endswith("Shore"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb", False)
        else:
            tex.set_editor_property("srgb", True)
        if name.endswith("Shore"):
            # A map of distances over one level, not a tiling surface: no mips, and its edge value (far
            # from any shore) carries on beyond it.
            tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
            tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
        eal.save_loaded_asset(tex)
    unreal.log("SG: imported textures")


def tex(name):
    asset = eal.load_asset(f"{TEX}/T_SG_{name}")
    if not asset:
        raise RuntimeError("missing texture T_SG_" + name)
    return asset


# ---------------------------------------------------------------------------- helpers
def fresh_material(name):
    path = f"{DEST}/{name}"
    mat = eal.load_asset(path) if eal.does_asset_exist(path) else None
    if mat:
        # Back to a plain lit surface material first, so the half-cleared graph doesn't fail to compile as water or as a decal.
        mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
        mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_SURFACE)
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
        # delete_all_material_expressions removes from the list it walks, so each call only
        # deletes about half the nodes; repeat until the graph is empty.
        for _ in range(32):
            if mel.get_num_material_expressions(mat) == 0:
                break
            mel.delete_all_material_expressions(mat)
        if mel.get_num_material_expressions(mat):
            raise RuntimeError(f"{name}: could not clear the old graph")
    else:
        mat = tools.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    return mat


def node(mat, cls, x, y, **props):
    e = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def scalar(mat, name, value, x, y, group="Surface"):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value, group=group)


def texture_object(mat, name, texture, x, y, sampler):
    return node(mat, unreal.MaterialExpressionTextureObjectParameter, x, y, parameter_name=name, texture=texture,
                sampler_type=sampler, group="Textures")


def struct(cls, **props):
    """Unreal structs take no keyword arguments in this engine's Python; set fields one by one."""
    s = cls()
    for k, v in props.items():
        s.set_editor_property(k, v)
    return s


def link(a, out, b, inp):
    if not mel.connect_material_expressions(a, out, b, inp):
        raise RuntimeError(f"connect failed: {a.get_name()}.{out} -> {b.get_name()}.{inp}")


def out(mat, a, out_name, prop):
    if not mel.connect_material_property(a, out_name, prop):
        raise RuntimeError(f"connect failed: {a.get_name()}.{out_name} -> {prop}")


def instance(name, parent, textures=None, scalars=None, vectors=None):
    path = f"{DEST}/{name}"
    mi = eal.load_asset(path) if eal.does_asset_exist(path) else None
    if not mi:
        mi = tools.create_asset(name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    # The library's setters always return False in this engine, so check names against the parent.
    have = {
        "texture": {str(n) for n in mel.get_texture_parameter_names(parent)},
        "scalar": {str(n) for n in mel.get_scalar_parameter_names(parent)},
        "vector": {str(n) for n in mel.get_vector_parameter_names(parent)},
    }
    for kind, values, setter in (("texture", textures, mel.set_material_instance_texture_parameter_value),
                                 ("scalar", scalars, mel.set_material_instance_scalar_parameter_value),
                                 ("vector", vectors, mel.set_material_instance_vector_parameter_value)):
        for k, v in (values or {}).items():
            if k not in have[kind]:
                raise RuntimeError(f"{name}: no {kind} parameter {k} in {parent.get_name()}")
            setter(mi, k, v)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    return mi


# ---------------------------------------------------------------------------- rain rings (shared)
# Rings that raindrops leave on standing water, as a block of HLSL that M_SG_Surface (puddles) and
# M_SG_Water (the basin, the sea) both paste into their Custom nodes. The block reads:
#   float2 RingPos     where on the water, metres
#   float  RingAmount  0 none; 1 puts a ring in about 75% of the cells at any moment
#   float  RingFoot    metres of water one pixel covers (taken with ddx/ddy outside any branch): the
#                      geometric mean of its two sides, so a ring seen at a low angle, where a pixel is
#                      several times longer than it is wide, is still drawn (as the flat ellipse it is)
#   float  RingSize    1 for a puddle's rings; open water gets bigger ones
#   float2 RingToEye   the horizontal direction from the water to the eye
#   float  Time
# and declares:
#   float2 ringTilt    how far the surface normal leans, to add to its horizontal part
#   float  ringBlur    0 to 1: the share of the rings too fine for this pixel to draw
#   float  ringLean    how far the ring's face here is turned towards the eye (+) or away from it (-)
# Three grids of cells (46, 31 and 21 cm, times RingSize); each cell drops one ring at its own
# moment, which grows to a third of the cell, flattens and starts again. A ring is a few centimetres
# from crest to crest. A normal that changes faster than the pixels shimmers; so each grid fades out
# as its rings near one pixel a crest (full strength while a pixel is under 4% of the cell, gone at
# 11%), and ringBlur says how much went missing. That is later than the two pixels a crest first
# written, which took the rings away before they could be seen; whether they flicker near the limit
# with the camera moving has not been checked. The materials turn
# that into roughness: a rained-on puddle at a distance is a dull sheet, not a mirror.
#
# ringLean exists because the tilted normal alone showed nothing in the game (2026-12-03): the water
# mirrors an even grey sky, and Lumen's reflections are traced at half size and filtered over frames
# and neighbours, which a 2 cm crest moving 15 cm a second does not survive. What a real ring shows
# under such a sky is Fresnel: the face turned away from the eye meets the view at a lower angle and
# mirrors more sky, the face turned towards it mirrors less and shows the dark bottom. The materials
# shade that light and dark arc themselves from ringLean.
RAIN_RINGS_HLSL = r"""
float2 ringTilt = float2(0.0, 0.0);
float ringBlur = 0.0;
float ringLean = 0.0;
if (RingAmount > 0.001)
{
    for (int k = 0; k < 3; ++k)
    {
        float cellM = (k == 0 ? 0.46 : (k == 1 ? 0.31 : 0.21)) * RingSize;
        float2 q = RingPos / cellM + k * 17.3;
        float sharp = saturate((0.11 - RingFoot / cellM) / 0.07);
        float2 cell = floor(q);
        float2 f = frac(q) - 0.5;
        float h1 = frac(sin(dot(cell, float2(127.1, 311.7))) * 43758.5453);
        float h2 = frac(sin(dot(cell, float2(269.5, 183.3))) * 43758.5453);
        float beat = Time * (1.1 + 0.6 * h2) + h1 * 7.0;
        float life = frac(beat);
        float2 dd = f - (float2(frac(h1 * 57.31), frac(h2 * 91.17)) - 0.5) * 0.3;
        float r = length(dd);
        float ring = (r - life * 0.33) * 20.0;
        float wave = sin(ring * 3.0) * exp(-ring * ring);
        float on = step(frac(h1 * 13.7 + floor(beat) * 0.37), 0.75 * RingAmount);
        ringTilt += dd / max(r, 1e-3) * (wave * pow(1.0 - life, 1.5) * on * sharp);
        ringBlur += (1.0 - sharp) / 3.0;
    }
    ringBlur *= saturate(RingAmount);
    ringLean = dot(ringTilt, RingToEye);
}
"""


# ---------------------------------------------------------------------------- M_SG_Surface
# One Custom node does the projection: twelve texture samples (three per axis, plus soffits), blended by the face
# normal. Normals are swizzled from each projection's texture axes straight to world axes, so the
# material outputs a world-space normal (Tangent Space Normal is off).
#
# Texture axes: side projections map U to the horizontal world axis and V to world down, so streaks
# painted down the image run down the wall. The top projection maps U to world X and V to world Y.
SURFACE_HLSL = r"""
float3 n = normalize(Normal);
float3 w = pow(abs(n), 8.0);
w /= (w.x + w.y + w.z);
float3 s = sign(n + 1e-5);
float3 p = WorldPos / 100.0;

float2 uvX = float2(p.y, -p.z) / SideTile;
float2 uvY = float2(p.x, -p.z) / SideTile;
float2 uvZ = float2(p.x, p.y) / TopTile;

float4 bcX = Texture2DSample(SideBC, SideBCSampler, uvX);
float4 bcY = Texture2DSample(SideBC, SideBCSampler, uvY);
// Soffits (downward faces) are cast against formwork like the walls, not trowelled like the floors.
float down = step(n.z, 0.0);
float2 uvD = float2(p.x, p.y) / SideTile;
// A soffit takes its colour from a low mip, which blurs away the wall's rain streaks (they would all run
// along world Y); the pores, seams and tie holes still come through the normal and the occlusion.
float4 bcZ = lerp(Texture2DSample(TopBC, TopBCSampler, uvZ), Texture2DSampleLevel(SideBC, SideBCSampler, uvD, 5.0), down);
float4 bc = bcX * w.x + bcY * w.y + bcZ * w.z;

float3 ormX = Texture2DSample(SideORM, SideORMSampler, uvX).rgb;
float3 ormY = Texture2DSample(SideORM, SideORMSampler, uvY).rgb;
float3 ormZ = lerp(Texture2DSample(TopORM, TopORMSampler, uvZ).rgb, Texture2DSample(SideORM, SideORMSampler, uvD).rgb, down);
float3 orm = ormX * w.x + ormY * w.y + ormZ * w.z;

float3 tX = UnpackNormalMap(Texture2DSample(SideN, SideNSampler, uvX)).xyz;
float3 tY = UnpackNormalMap(Texture2DSample(SideN, SideNSampler, uvY)).xyz;
float3 tZ = lerp(UnpackNormalMap(Texture2DSample(TopN, TopNSampler, uvZ)).xyz, UnpackNormalMap(Texture2DSample(SideN, SideNSampler, uvD)).xyz, down);
tX.xy *= NormalStrength; tY.xy *= NormalStrength; tZ.xy *= NormalStrength;
// +U and +V of each projection in world axes (V is world down on the sides).
float3 nX = float3(s.x * tX.z, tX.x, -tX.y);
float3 nY = float3(tY.x, s.y * tY.z, -tY.y);
float3 nZ = float3(tZ.x, tZ.y, s.z * tZ.z);
float3 nrm = normalize(nX * w.x + nY * w.y + nZ * w.z);

// Variation over tens of metres, so the tiling never shows as a grid.
float3 macro = Texture2DSample(Macro, MacroSampler, (p.xy + p.z * float2(0.37, 0.61)) / MacroTile).rgb;
float3 base = bc.rgb * lerp(float3(1, 1, 1), Tint, bc.a);
base *= lerp(1.0 - MacroContrast, 1.0 + MacroContrast, macro.r);

// Wetness: water soaks into porous surfaces and darkens them a lot (wet concrete reflects about
// half as much as dry) and gives them a satin sheen, not a mirror. Damp patches come from the macro
// map; upward faces hold more water than walls.
float up = saturate(n.z);
float flat = saturate((n.z - 0.9) * 10.0);
float porous = 1.0 - orm.b;
float damp = saturate(Wetness * (0.5 + 0.5 * up) + (macro.g - 0.5) * Wetness * 0.8);
// Puddles: standing water in the slab's low spots. The macro map's alpha is a height field sampled
// every few metres; Puddles moves the water line (0 none, 1 about a fifth of the slab under water).
float low = Texture2DSample(Macro, MacroSampler, p.xy / PuddleTile).a;
float level = low + (Puddles - 1.0) * 0.12 + (orm.g - 0.68) * 0.06;
float puddle = smoothstep(0.50, 0.54, level) * flat * step(0.001, Puddles);
// The slab is soaked dark around each puddle, fading out over a few hand's widths.
damp = max(damp, smoothstep(0.30, 0.50, level) * flat * step(0.001, Puddles));
base *= lerp(1.0, WetDarken, damp * porous);
float rough = lerp(orm.g, min(orm.g, WetRoughness), damp * (0.4 + 0.6 * up));
// A puddle is flat, dark and mirror-smooth: fade the surface detail out under the water.
// What you see in it is the reflection, so the slab under it only darkens a little more.
nrm = normalize(lerp(nrm, n, puddle * 0.94));
base *= lerp(1.0, 0.8, puddle);
rough = lerp(rough, 0.02, puddle);

// Rain on walls (RainWet; blockout.py sets it on concrete that stands in the open on both sides):
// the upright faces run with water. They darken in streaks, narrow across the wall and long down it
// (the macro map read with its two axes stretched very differently), and take a faint sheen. The
// streaks hold still: nothing here moves.
float upright = 1.0 - saturate(abs(n.z) * 3.0);
float2 along = float2(dot(p.xy, float2(0.7071, 0.7071)), p.z);
float runs = Texture2DSample(Macro, MacroSampler, along / float2(1.9, 37.0)).b * 0.6
    + Texture2DSample(Macro, MacroSampler, along / float2(0.53, 11.0) + 0.37).r * 0.4;
float rainWet = RainWet * upright * saturate(0.35 + 1.6 * (runs - 0.35));
base *= lerp(1.0, 0.68, rainWet * porous);
rough = lerp(rough, min(rough, 0.24), rainWet * 0.55);

// Rain on slabs: where a drop lands on wet concrete (not in a puddle) it throws up a fleck of spray,
// seen for a tenth of a second as a pale dot a centimetre or so across. One grid of 7 cm cells,
// each with its own clock; a drop lands in about one cell-beat in five. Only where RainRipples is set
// (slabs open to the sky), and only close to: the dots fade out before they are finer than a pixel.
float speck = 0.0;
float speckFoot = sqrt(length(ddx(p.xy)) * length(ddy(p.xy)));
if (RainRipples > 0.001)
{
    float2 sq = p.xy / 0.07;
    float2 sc = floor(sq);
    float s1 = frac(sin(dot(sc, float2(113.5, 271.9))) * 43758.5453);
    float s2 = frac(sin(dot(sc, float2(419.2, 371.9))) * 43758.5453);
    float sbeat = Time * (1.7 + 1.1 * s2) + s1 * 11.0;
    float slife = frac(sbeat);
    float son = step(frac(s1 * 7.3 + floor(sbeat) * 0.61), 0.2 * RainRipples);
    float2 sd = frac(sq) - 0.5 - (float2(frac(s1 * 57.31), frac(s2 * 91.17)) - 0.5) * 0.6;
    float dot2 = 1.0 - smoothstep(0.03 + 0.35 * slife, 0.10 + 0.35 * slife, length(sd));
    speck = son * dot2 * (0.5 + 0.5 * s2) * (1.0 - smoothstep(0.05, 0.3, slife)) * saturate((0.3 - speckFoot / 0.07) / 0.2);
}
speck *= flat * (1.0 - puddle);
base += speck * 0.12;
rough = lerp(rough, 0.6, speck);

// Rain: rings spreading on the standing water (see RAIN_RINGS_HLSL above). Only puddles show them,
// and only on surfaces that blockout.py marks as open to the sky (RainRipples above zero). Close to,
// the rings tilt the mirror, which shows as light and dark arcs wherever the puddle reflects an
// edge (a wall against the sky); far off, where they are finer than the pixels, the puddle goes dull.
float2 RingPos = p.xy;
float RingFoot = sqrt(length(ddx(p.xy)) * length(ddy(p.xy)));
float RingAmount = puddle > 0.01 ? RainRipples : 0.0;
float RingSize = 1.0;
float2 RingToEye = CameraVector.xy / max(length(CameraVector.xy), 1e-3);
""" + RAIN_RINGS_HLSL + r"""
nrm = normalize(nrm + float3(ringTilt * 0.6 * puddle, 0.0));
rough = lerp(rough, max(rough, 0.16), ringBlur * puddle);
// The ring's light and dark arcs (see ringLean above), stronger the lower the view.
base = max(base + (-ringLean) * RingSheen * puddle * (1.0 - 0.5 * saturate(CameraVector.z)), 0.0);

OutNormal = nrm;
OutORM = float3(orm.r, rough, orm.b);
return base;
"""


def build_surface():
    mat = fresh_material("M_SG_Surface")
    mat.set_editor_property("tangent_space_normal", False)
    # Stair treads and rails are drawn as instances (USGBlockoutSubsystem::AddDetailInstance). Without
    # this flag a game build cannot compile the instanced variant and draws them in the default grey.
    mat.set_editor_property("used_with_instanced_static_meshes", True)

    wp = node(mat, unreal.MaterialExpressionWorldPosition, -900, -200)
    vn = node(mat, unreal.MaterialExpressionVertexNormalWS, -900, -100)
    color = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
    normal = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    masks = unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    inputs = [
        ("WorldPos", wp), ("Normal", vn),
        ("SideBC", texture_object(mat, "SideBC", tex("ConcreteWall_BC"), -900, 0, color)),
        ("SideN", texture_object(mat, "SideN", tex("ConcreteWall_N"), -900, 100, normal)),
        ("SideORM", texture_object(mat, "SideORM", tex("ConcreteWall_ORM"), -900, 200, masks)),
        ("TopBC", texture_object(mat, "TopBC", tex("ConcreteFloor_BC"), -900, 300, color)),
        ("TopN", texture_object(mat, "TopN", tex("ConcreteFloor_N"), -900, 400, normal)),
        ("TopORM", texture_object(mat, "TopORM", tex("ConcreteFloor_ORM"), -900, 500, masks)),
        ("Macro", texture_object(mat, "Macro", tex("Macro"), -900, 600, masks)),
        ("SideTile", scalar(mat, "SideTileMetres", 4.8, -900, 700)),
        ("TopTile", scalar(mat, "TopTileMetres", 6.0, -900, 780)),
        ("MacroTile", scalar(mat, "MacroTileMetres", 31.0, -900, 860)),
        ("MacroContrast", scalar(mat, "MacroContrast", 0.14, -900, 940)),
        ("NormalStrength", scalar(mat, "NormalStrength", 1.0, -900, 1020)),
        ("Wetness", scalar(mat, "Wetness", 0.0, -900, 1100)),
        ("Puddles", scalar(mat, "Puddles", 0.0, -900, 1260)),
        ("PuddleTile", scalar(mat, "PuddleTileMetres", 13.0, -900, 1340)),
        ("WetDarken", scalar(mat, "WetDarken", 0.42, -900, 1420)),
        ("WetRoughness", scalar(mat, "WetRoughness", 0.30, -900, 1500)),
        ("RainRipples", scalar(mat, "RainRipples", 0.0, -900, 1580)),
        ("RainWet", scalar(mat, "RainWet", 0.0, -900, 1900)),
        ("RingSheen", scalar(mat, "RingSheen", 0.25, -900, 1740)),
        ("CameraVector", node(mat, unreal.MaterialExpressionCameraVectorWS, -900, 1820)),
        ("Time", node(mat, unreal.MaterialExpressionTime, -900, 1660)),
        ("Tint", node(mat, unreal.MaterialExpressionVectorParameter, -900, 1180, parameter_name="Tint",
                      default_value=unreal.LinearColor(1, 1, 1, 1), group="Surface")),
    ]
    custom = node(mat, unreal.MaterialExpressionCustom, -400, 300)
    custom.set_editor_property("description", "Triplanar PBR")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("inputs", [struct(unreal.CustomInput, input_name=n) for n, _ in inputs])
    custom.set_editor_property("additional_outputs", [
        struct(unreal.CustomOutput, output_name="OutNormal", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3),
        struct(unreal.CustomOutput, output_name="OutORM", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3),
    ])
    custom.set_editor_property("code", SURFACE_HLSL)
    for name, expr in inputs:
        link(expr, "RGB" if name == "Tint" else "", custom, name)

    orm = node(mat, unreal.MaterialExpressionComponentMask, -100, 500, r=True, g=False, b=False, a=False)
    rough = node(mat, unreal.MaterialExpressionComponentMask, -100, 600, r=False, g=True, b=False, a=False)
    metal = node(mat, unreal.MaterialExpressionComponentMask, -100, 700, r=False, g=False, b=True, a=False)
    for m in (orm, rough, metal):
        link(custom, "OutORM", m, "")
    out(mat, custom, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    out(mat, custom, "OutNormal", unreal.MaterialProperty.MP_NORMAL)
    out(mat, orm, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    out(mat, rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    out(mat, metal, "", unreal.MaterialProperty.MP_METALLIC)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def build_surface_instances(parent):
    def tset(side, top):
        return {"SideBC": tex(side + "_BC"), "SideN": tex(side + "_N"), "SideORM": tex(side + "_ORM"),
                "TopBC": tex(top + "_BC"), "TopN": tex(top + "_N"), "TopORM": tex(top + "_ORM")}
    instance("MI_SG_ConcreteWall", parent, tset("ConcreteWall", "ConcreteFloor"), {"SideTileMetres": 4.8, "TopTileMetres": 6.0})
    instance("MI_SG_ConcreteFloor", parent, tset("ConcreteWall", "ConcreteFloor"), {"SideTileMetres": 4.8, "TopTileMetres": 6.0})
    instance("MI_SG_PaintedSteel", parent, tset("PaintedSteel", "PaintedSteel"),
             {"SideTileMetres": 2.0, "TopTileMetres": 2.0, "MacroContrast": 0.08})
    instance("MI_SG_TreadPlate", parent, tset("PaintedSteel", "TreadPlate"),
             {"SideTileMetres": 2.0, "TopTileMetres": 0.8, "MacroContrast": 0.10},
             vectors={"Tint": unreal.LinearColor(0.10, 0.11, 0.12, 1)})
    instance("MI_SG_Corrugated", parent, tset("Corrugated", "Corrugated"),
             {"SideTileMetres": 2.0, "TopTileMetres": 2.0, "MacroContrast": 0.10})


# ---------------------------------------------------------------------------- M_SG_Water
# The water's surface is worked out in one Custom node, in world space (the water is a flat slab, so
# the normal is simply the slope of the height we choose to give it):
#   - Swell and chop: six trains of waves, each a sine pushed towards a sharper crest and a flatter
#     trough, running at the speed deep water gives a wave of its length (omega = sqrt(g k)), so long
#     swells overtake short chop as they do at sea. SwellHeight and ChopHeight are the summed
#     amplitudes in metres (0: none, the basin), SwellHeading the way they travel (degrees; 90 is
#     south, on to the wall). No vertex moves: the slab stays flat and only its shading changes.
#   - The two panning ripple textures (and SwellNormal, a third at a middle size) for the fine grain.
#   - Rain rings (RainRings), the same ones the puddles show. Not under cover: RainCover is 1 where
#     something stands over the water (see WATER_COVER_HLSL), and takes the rings away there.
#   - Foam (FoamAmount, 0 for the basin). Whitecaps: small patches, each born where a crest was
#     breaking (the waves' summed height at that point and moment above CapStart -- at the shipped -0.14
#     this only rules out troughs, see docs/ART.md -- which a slow broad
#     pattern, the Foam texture's blue, raises and lowers so they come in flurries), running on with
#     the crest for a second, then left behind to thin from a net with holes to threads to nothing
#     over CapLife seconds, with thin streaks drawn out down the wind (StreakAmount). FoamPeak is the
#     most foam a patch ever has, short of closing its holes; none is drawn beyond FoamFarMetres.
#     Shoreline (ShoreFoam): the same net within ShoreWidth metres of anything solid, wider as a
#     crest arrives, with lines of wash that run out from the wall, and a thin unbroken line at the
#     wall itself. The distance comes from a map of the level's sea
#     (ShoreMap: T_SG_TidewallShore, painted by make_textures.py from the blockout's pieces; the
#     rectangle it covers arrives as ShoreX0, ShoreY0, ShoreInvW, ShoreInvH and ShoreRangeMetres
#     through the surface's "scalars", and while those are 0 there is no shore), so it is the same
#     from every side and angle. The scene depth behind the water (WaterDepth) adds to that line
#     where the water is a few centimetres deep to the eye. (The engine's global distance field was
#     tried first, 2026-12-03: it drew the band in one run and not in the next, same view.) Foam is
#     drawn by turning the base colour pale and the surface rough. (The first whitecaps, 2026-12-03,
#     were wherever the summed height stood above the threshold at the moment, filled in: they read
#     as ice floes.)
# A wave thinner than two pixels is faded out and its steepness is added to the roughness instead,
# so towards the horizon the sea turns from moving facets into a dull band, without shimmer.
# OutShade follows the height: crests scatter more light (CrestGain), troughs less.
# It is driven by the material's Time, so it is the same sea for every player, though each client's
# clock starts when it loads the map: two players see the same waves at different moments. Nothing
# in the game reads it.
WATER_WAVES = [
    # wavelength m, share of its group's height, heading offset in degrees, phase
    ("SwellHeight", 41.0, 0.50, -14.0, 0.0),
    ("SwellHeight", 27.0, 0.30, 9.0, 2.1),
    ("SwellHeight", 17.0, 0.20, 24.0, 4.4),
    ("ChopHeight", 7.3, 0.45, -35.0, 1.3),
    ("ChopHeight", 4.1, 0.33, 41.0, 3.7),
    ("ChopHeight", 2.3, 0.22, 3.0, 5.2),
]


# The whitecaps' grids: a cell's length down the wind and across it in metres (times CapCell), how far
# the rows are shifted, and a seed.
WATER_CAP_GRIDS = [
    (24.0, 8.0, 0.00, 1.7),
    (29.0, 9.5, 0.43, 7.3),
]


def water_hlsl():
    code = r"""
float2 p = WorldPos.xy / 100.0;
float foot = max(length(ddx(p)), length(ddy(p)));
float2 slope = float2(0.0, 0.0);
float height = 0.0;
float lost = 0.0;
float total = 1e-4;
float head = SwellHeading * 0.0174533;
float lag = 0.0;
float chop = 0.0;
float chopTotal = 1e-4;
"""
    for (group, length, share, offset, phase) in WATER_WAVES:
        code += r"""
{
    float ang = head + (%(offset).4f);
    float2 dir = float2(cos(ang), sin(ang));
    float kk = 6.2831853 / %(length).3f;
    float amp = %(group)s * %(share).3f;
    float ph = dot(p, dir) * kk - Time * sqrt(9.81 * kk) + %(phase).3f;
    float ps = ph - 0.3 * cos(ph);
    float vis = saturate((0.5 - foot / %(length).3f) / 0.25);
    slope += dir * (amp * kk * cos(ps) * (1.0 + 0.3 * sin(ph)) * vis);
    height += amp * sin(ps) * vis;
    lag += amp * sin(ps + 1.0) * vis;
    chop += %(chop).1f * amp * sin(ps) * vis;
    chopTotal += %(chop).1f * amp;
    lost += amp * kk * amp * kk * 0.5 * (1.0 - vis * vis);
    total += amp;
}
""" % {"group": group, "length": length, "share": share, "offset": offset * 3.14159265 / 180.0, "phase": phase,
       "chop": 1.0 if group == "ChopHeight" else 0.0}
    code += r"""
float2 RingPos = p;
float RingFoot = sqrt(length(ddx(p)) * length(ddy(p)));
float RingAmount = RainRings * (1.0 - RainCover);
float RingSize = RingScale;
float2 RingToEye = CameraVector.xy / max(length(CameraVector.xy), 1e-3);
""" + RAIN_RINGS_HLSL + r"""
// The ripple textures arrive as one summed normal, x and y already scaled by RippleStrength.
float2 fine = Ripples.xy / max(Ripples.z, 0.2);
float3 n = normalize(float3(fine - slope + ringTilt * 0.5, 1.0));
// The slab's sides keep their own normal.
n = normalize(lerp(Normal, n, saturate(Normal.z)));
// Roughness squared is about the spread of slopes: add what the faded waves and rings took away.
lost += 0.0005 * ringBlur;
OutRough = min(0.5, pow(pow(BaseRough, 4.0) + 2.0 * lost, 0.25));
OutShade = clamp(1.0 + CrestGain * height / total, 0.3, 2.5);
// A ring's light and dark arcs (see ringLean in the rain-ring block), through the light the water
// scatters back. (Tried through the Specular input instead, 2026-12-03: single-layer water showed
// no change at all.)
OutShade = max(OutShade - ringLean * RingSheen, 0.0);

// Foam. Two copies of the texture at unrelated sizes drift across each other, so its net never
// repeats to the eye. lace is a slope from 1 on a bubble wall to 0 in the middle of a hole: foam is
// what is left of (amount + lace - 1), so a little foam is threads, more is a net with holes, and the
// amount is never let reach the point where the holes close.
float foam = 0.0;
float2 fuv = p / FoamTile;
float2 fdx = ddx(fuv), fdy = ddy(fuv);
float2 wdir = float2(cos(head), sin(head));
float2 wperp = float2(-wdir.y, wdir.x);
float2 q = float2(dot(p, wdir), dot(p, wperp));
// For the streaks: the broad pattern read 8 times longer down the wind than across it.
float2 suvw = q * float2(1.0 / 26.0, 1.0 / 3.2);
float2 sdx = ddx(suvw), sdy = ddy(suvw);
float eyeM = length(WorldPos - EyePos) / 100.0;
if (FoamAmount + ShoreFoam > 0.001 || Debug > 0.5)
{
    float3 fa = Texture2DSampleGrad(Foam, FoamSampler, fuv + Time * float2(0.011, 0.006), fdx, fdy).rgb;
    float3 fb = Texture2DSampleGrad(Foam, FoamSampler, fuv * 0.37 - Time * float2(0.004, 0.007), fdx * 0.37, fdy * 0.37).rgb;
    float patch = Texture2DSampleLevel(Foam, FoamSampler, p / 190.0 + Time * float2(0.0013, 0.0021), 0.0).b;
    float lace = saturate(fa.g * (0.55 + 0.45 * fa.r) * 0.75 + fb.g * (0.6 + 0.4 * fb.r) * 0.45 + fa.r * 0.12);
    float hn = height / total;
    // Thin lines down the wind: where the stretched pattern crosses three levels.
    // (Pushed sideways by the foam's own broad shapes, or they are ruled lines.)
    float sb = Texture2DSampleGrad(Foam, FoamSampler, suvw + float2(0.0, Time * 0.004 + (fb.b - 0.5) * 0.22 + (fa.b - 0.5) * 0.08), sdx, sdy).b;
    float threads = saturate(1.0 - abs(frac(sb * 3.0) - 0.5) / 0.30);
    // Far off there is none: a patch there is a few pixels of white at best, and a sea speckled to
    // the horizon read as ice. FoamFar is where the last of it goes.
    float farFade = 1.0 - smoothstep(0.35 * FoamFar, FoamFar, eyeM);
    float2 bend = float2(fa.b, fb.b) - 0.5;
    float white = 0.0;
    float dbgEnv = 0.0;
    float dbgAge = 0.0;
"""
    # Whitecaps: two grids of cells of unrelated sizes laid over each other, so no grid shows. Each
    # cell lives its own short life over and over (CapLife seconds, give or take a quarter): a patch
    # is born at a point in it, but only if the waves' summed height at that point at that moment
    # stood above the threshold (meant as a breaking crest; at CapStart -0.14 it only rules out troughs,
    # see docs/ART.md). For about a second its front runs
    # on down the wind with the crest; then the crest leaves it behind and it thins from a net with
    # holes to threads to nothing, with thin streaks drawn out downwind of it. Everything is nought
    # at the cell's edge, at birth and at the end, so nothing is cut off and nothing pops.
    for (cell_u, cell_v, offset_v, seed) in WATER_CAP_GRIDS:
        code += r"""
    {
        float2 cs = float2(%(cell_u).1f, %(cell_v).1f) * CapCell;
        float row = floor(q.y / cs.y + %(offset_v).2f);
        float rh = frac(sin(row * 12.9898 + %(seed).1f) * 43758.5453);
        float col = floor(q.x / cs.x + rh);
        float cid = col * 127.1 + row * 311.7 + %(seed).1f;
        float h1 = frac(sin(cid) * 43758.5453);
        float h2 = frac(sin(cid + 5.3) * 24634.6345);
        float life = CapLife * (0.75 + 0.5 * h1);
        float tt = Time / life + h2;
        float cyc = floor(tt);
        float age = (tt - cyc) * life;
        float kid = cid + cyc * 17.17;
        float k1 = frac(sin(kid + 1.1) * 43758.5453);
        float k2 = frac(sin(kid + 2.2) * 35311.7131);
        float k3 = frac(sin(kid + 3.3) * 19642.3491);
        float2 born = float2((col - rh + 0.14 + 0.16 * k1) * cs.x, (row - %(offset_v).2f + 0.32 + 0.36 * k2) * cs.y);
        float2 bp = wdir * born.x + wperp * born.y;
        float tb = Time - age;
        float hb = 0.0;
        float cb = 0.0;
""" % {"cell_u": cell_u, "cell_v": cell_v, "offset_v": offset_v, "seed": seed}
        for (group, length, share, offset, phase) in WATER_WAVES:
            code += r"""
        {
            float ang = head + (%(offset).4f);
            float kk = 6.2831853 / %(length).3f;
            float ph = dot(bp, float2(cos(ang), sin(ang))) * kk - tb * sqrt(9.81 * kk) + %(phase).3f;
            float hs = %(group)s * %(share).3f * sin(ph - 0.3 * cos(ph));
            hb += hs;
            cb += %(chop).1f * hs;
        }
""" % {"group": group, "length": length, "share": share, "offset": offset * 3.14159265 / 180.0, "phase": phase,
       "chop": 1.0 if group == "ChopHeight" else 0.0}
        code += r"""
        float thr = lerp(CapStart + 0.14, CapStart - 0.08, patch) + (k3 - 0.5) * 0.10;
        float strength = saturate((hb / total + 0.18 * cb / chopTotal - thr) / 0.15);
        // The patch: a stadium from the birth point to where the front has run to, size its
        // half-width; the streaks reach on beyond it. bend pushes the outline about so it is no stadium.
        float size = CapSize * cs.y * (0.075 + 0.10 * k3);
        float2 l = q - born + bend * (0.16 * cs.y);
        float run = min(age, 1.2) * cs.x * (0.07 + 0.07 * k1);
        float tail = saturate(age / 2.5) * cs.x * (0.09 + 0.12 * k2);
        float du = l.x - clamp(l.x, 0.0, run);
        float ds = l.x - clamp(l.x, 0.0, run + tail);
        float inBody = saturate(1.0 - (du * du / 1.7 + l.y * l.y) / (size * size));
        float inTail = saturate(1.0 - (ds * ds / 1.7 + l.y * l.y) / (size * size));
        // Like a wave, a patch thinner than a pixel or so is not drawn.
        float seen = saturate((2.4 - foot / size) / 1.2);
        float rise = saturate(age / 0.25);
        float gone = saturate((age - 0.2 * life) / (0.8 * life));
        float amount = FoamPeak * sqrt(strength) * rise * pow(1.0 - gone, 1.2) * inBody * (1.6 - 0.6 * inBody);
        float bodyFoam = saturate((amount + lace - 1.0) * 1.5);
        // The streaks are the same net, kept only along the thin lines: rows of scraps, not drawn lines.
        float streak = saturate((FoamPeak * StreakAmount * sqrt(strength) * rise * (1.0 - gone) * inTail * threads + lace - 1.0) * 1.5);
        white = max(white, max(bodyFoam, streak) * seen);
        dbgEnv = max(dbgEnv, strength * max(inBody, 0.5 * inTail));
        dbgAge = max(dbgAge, step(0.001, strength * inTail) * age / life);
    }
"""
    code += r"""
    white *= farFade;

    // The shore. dM is metres to the nearest solid thing, from the level's shore map; WaterDepth is
    // centimetres of water along the line of sight. The same net as the whitecaps, thickest near the
    // wall and thinning over ShoreWidth, more of it as a crest arrives, with lines of wash running
    // out from the wall; and a thin unbroken line where the water meets the wall.
    float2 suv = (p - ShoreRect.xy) * ShoreRect.zw;
    float dM = 1000.0;
    if (suv.x > 0.0 && suv.x < 1.0 && suv.y > 0.0 && suv.y < 1.0)
    {
        float near = Texture2DSampleLevel(ShoreMap, ShoreMapSampler, suv, 0.0).r;
        dM = near < 0.995 ? near * ShoreRange : 1000.0;
    }
    float reach = ShoreWidth * (0.8 + 0.4 * hn);
    float band = saturate(1.0 - dM / max(reach, 0.05));
    float wash = 0.5 + 0.5 * sin(dM * 3.0 - Time * 1.9 + fb.b * 5.0 + fa.b * 3.0);
    float shoreAmount = FoamPeak * 1.2 * pow(band, 0.8) * (0.45 + 0.55 * wash);
    float shore = saturate((shoreAmount + lace - 1.0) * 1.5);
    float contact = max(saturate(1.0 - dM / 0.45), saturate(1.0 - WaterDepth / 14.0));
    shore = max(shore, contact * (0.55 + 0.35 * lace)) * (1.0 - smoothstep(0.7 * FoamFar, 2.0 * FoamFar, eyeM));
    foam = saturate(white * FoamAmount + shore * ShoreFoam);
    // Debug (a test value, through the surface's "scalars"): paints one term as foam. 1 the distance to
    // the shore (white at the wall, gone at 3 m), 2 the water's depth to the eye (gone at 3 m), 3 the
    // rain cover, 4 where crests are breaking, 5 the whitecaps' patches before the net is cut out of
    // them, 6 how far through its life each patch is.
    if (Debug > 0.5)
    {
        foam = Debug < 1.5 ? saturate(1.0 - dM / 3.0) : (Debug < 2.5 ? saturate(1.0 - WaterDepth / 300.0) : (Debug < 3.5 ? RainCover : (Debug < 4.5 ? patch : (Debug < 5.5 ? dbgEnv : dbgAge))));
    }
}
OutFoam = foam;
OutRough = lerp(OutRough, 0.9, foam);
// Foam is bubbles: it has no smooth face to mirror the sky, so the swell's normal is flattened under it.
n = normalize(lerp(n, float3(0.0, 0.0, 1.0), foam * 0.6 * saturate(Normal.z)));
return n;
"""
    return code


# What stands over the water and keeps the rain off it, as up to four rectangles in metres
# (RainCover0X0, RainCover0Y0, RainCover0X1, RainCover0Y1, and 1 to 3 the same). blockout.py works
# them out for each open piece of water and gives them through the surface's "scalars": for the basin,
# the strip the bridge and its ramps cover (the deck is over the water in Calm and in Surge alike) and
# the two stairs down from the Rim. The edge is soft over 20 cm. A rectangle of no size covers nothing.
# (The rain itself reads ASGRainActor's height map. That is made at run time and would have to be
# handed to the water's material in code; these rectangles need none.)
WATER_COVER_RECTS = 4


def water_cover_hlsl():
    code = "float2 m = WorldPos.xy / 100.0;\nfloat c = 0.0;\n"
    for i in range(WATER_COVER_RECTS):
        code += ("{ float2 a = min(m - float2(X0_%d, Y0_%d), float2(X1_%d, Y1_%d) - m);"
                 " c = max(c, saturate(min(a.x, a.y) / 0.2 + 0.5) * step(X0_%d + 0.001, X1_%d)); }\n" % ((i,) * 6))
    return code + "return c;\n"


def build_water():
    mat = fresh_material("M_SG_Water")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)
    # The Custom node below gives the normal in world space.
    mat.set_editor_property("tangent_space_normal", False)

    wp = node(mat, unreal.MaterialExpressionWorldPosition, -1500, 0)
    xy = node(mat, unreal.MaterialExpressionComponentMask, -1300, 0, r=True, g=True, b=False, a=False)
    link(wp, "", xy, "")
    tile = scalar(mat, "RippleTileMetres", 8.0, -1500, 150, "Water")
    cm = node(mat, unreal.MaterialExpressionConstant, -1500, 230, r=100.0)
    tile_cm = node(mat, unreal.MaterialExpressionMultiply, -1300, 180)
    link(tile, "", tile_cm, "A")
    link(cm, "", tile_cm, "B")
    uv = node(mat, unreal.MaterialExpressionDivide, -1100, 50)
    link(xy, "", uv, "A")
    link(tile_cm, "", uv, "B")

    samples = []
    for i, (scale, sx, sy) in enumerate([(1.0, 0.020, 0.008), (0.37, -0.013, 0.021)]):
        k = node(mat, unreal.MaterialExpressionConstant, -1100, 250 + i * 250, r=1.0 / scale)
        suv = node(mat, unreal.MaterialExpressionMultiply, -900, 100 + i * 250)
        link(uv, "", suv, "A")
        link(k, "", suv, "B")
        pan = node(mat, unreal.MaterialExpressionPanner, -700, 100 + i * 250, speed_x=sx, speed_y=sy)
        link(suv, "", pan, "Coordinate")
        s = node(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, 100 + i * 250,
                 parameter_name="RippleNormal" if i == 0 else "RippleNormal2", texture=tex("Water_N"),
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, group="Water")
        link(pan, "", s, "UVs")
        samples.append(s)
    add2 = node(mat, unreal.MaterialExpressionAdd, -250, 200)
    link(samples[0], "RGB", add2, "A")
    link(samples[1], "RGB", add2, "B")
    # A third copy of the ripple texture at 4.3 times the size, between the chop and the ripples
    # (the sea turns it up; the basin leaves it off).
    swell_k = node(mat, unreal.MaterialExpressionConstant, -1100, 800, r=1.0 / 4.3)
    swell_uv = node(mat, unreal.MaterialExpressionMultiply, -900, 700)
    link(uv, "", swell_uv, "A")
    link(swell_k, "", swell_uv, "B")
    swell_pan = node(mat, unreal.MaterialExpressionPanner, -700, 700, speed_x=0.006, speed_y=0.011)
    link(swell_uv, "", swell_pan, "Coordinate")
    swell = node(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, 700,
                 parameter_name="SwellNormal", texture=tex("Water_N"),
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, group="Water")
    link(swell_pan, "", swell, "UVs")
    swell_strength = scalar(mat, "SwellStrength", 0.0, -500, 950, "Water")
    swell_scaled = node(mat, unreal.MaterialExpressionMultiply, -350, 800)
    link(swell, "RGB", swell_scaled, "A")
    link(swell_strength, "", swell_scaled, "B")
    add = node(mat, unreal.MaterialExpressionAdd, -200, 250)
    link(add2, "", add, "A")
    link(swell_scaled, "", add, "B")
    strength = scalar(mat, "RippleStrength", 0.5, -500, 600, "Water")
    one = node(mat, unreal.MaterialExpressionConstant, -500, 680, r=1.0)
    scale3 = node(mat, unreal.MaterialExpressionAppendVector, -250, 620)
    sxy = node(mat, unreal.MaterialExpressionAppendVector, -380, 600)
    link(strength, "", sxy, "A")
    link(strength, "", sxy, "B")
    link(sxy, "", scale3, "A")
    link(one, "", scale3, "B")
    scaled = node(mat, unreal.MaterialExpressionMultiply, -100, 300)
    link(add, "", scaled, "A")
    link(scale3, "", scaled, "B")

    cover_inputs = [("WorldPos", wp)]
    for i in range(WATER_COVER_RECTS):
        for j, edge in enumerate(("X0", "Y0", "X1", "Y1")):
            cover_inputs.append((f"{edge}_{i}", scalar(mat, f"RainCover{i}{edge}", 0.0, -900, 1500 + (i * 4 + j) * 80, "Rain cover")))
    cover = node(mat, unreal.MaterialExpressionCustom, -600, 1500)
    cover.set_editor_property("description", "Rain cover")
    cover.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    cover.set_editor_property("inputs", [struct(unreal.CustomInput, input_name=n) for n, _ in cover_inputs])
    cover.set_editor_property("code", water_cover_hlsl())
    for name, expr in cover_inputs:
        link(expr, "", cover, name)

    # How much water lies behind this pixel along the line of sight, in centimetres.
    depth = node(mat, unreal.MaterialExpressionSubtract, -350, 1400)
    # (Plain Scene Depth does not compile in a single-layer water material; this node is the one that does.)
    link(node(mat, unreal.MaterialExpressionSceneDepthWithoutWater, -600, 1350), "", depth, "A")
    link(node(mat, unreal.MaterialExpressionPixelDepth, -600, 1420), "", depth, "B")

    # The shore map's rectangle: its corner in metres and one over its width and height (0: no map).
    shore_xy = node(mat, unreal.MaterialExpressionAppendVector, -350, 1900)
    link(scalar(mat, "ShoreX0", 0.0, -600, 1880, "Foam"), "", shore_xy, "A")
    link(scalar(mat, "ShoreY0", 0.0, -600, 1960, "Foam"), "", shore_xy, "B")
    shore_wh = node(mat, unreal.MaterialExpressionAppendVector, -350, 2060)
    link(scalar(mat, "ShoreInvW", 0.0, -600, 2040, "Foam"), "", shore_wh, "A")
    link(scalar(mat, "ShoreInvH", 0.0, -600, 2120, "Foam"), "", shore_wh, "B")
    shore_rect = node(mat, unreal.MaterialExpressionAppendVector, -200, 1980)
    link(shore_xy, "", shore_rect, "A")
    link(shore_wh, "", shore_rect, "B")

    inputs = [
        ("WorldPos", wp), ("Normal", node(mat, unreal.MaterialExpressionVertexNormalWS, -100, 420)),
        ("Time", node(mat, unreal.MaterialExpressionTime, -100, 480)),
        ("Ripples", scaled),
        ("SwellHeight", scalar(mat, "SwellHeight", 0.0, -100, 540, "Waves")),
        ("ChopHeight", scalar(mat, "ChopHeight", 0.0, -100, 620, "Waves")),
        ("SwellHeading", scalar(mat, "SwellHeading", 90.0, -100, 700, "Waves")),
        ("CrestGain", scalar(mat, "CrestGain", 0.0, -100, 780, "Waves")),
        ("RainRings", scalar(mat, "RainRings", 0.0, -100, 860, "Waves")),
        ("RingScale", scalar(mat, "RingScale", 2.5, -100, 1020, "Waves")),
        ("RingSheen", scalar(mat, "RingSheen", 2.2, -100, 1100, "Waves")),
        ("CameraVector", node(mat, unreal.MaterialExpressionCameraVectorWS, -100, 1180)),
        ("BaseRough", scalar(mat, "Roughness", 0.04, -100, 940, "Water")),
        ("RainCover", cover),
        ("Foam", texture_object(mat, "Foam", tex("Foam"), -100, 1260, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)),
        ("FoamAmount", scalar(mat, "FoamAmount", 0.0, -100, 1340, "Foam")),
        ("FoamTile", scalar(mat, "FoamTileMetres", 9.0, -100, 1420, "Foam")),
        ("CapStart", scalar(mat, "CapStart", 0.40, -100, 1500, "Foam")),
        ("CapCell", scalar(mat, "CapCell", 1.0, -350, 2200, "Foam")),
        ("CapLife", scalar(mat, "CapLifeSeconds", 6.0, -350, 2280, "Foam")),
        ("CapSize", scalar(mat, "CapSize", 1.0, -350, 2360, "Foam")),
        ("FoamPeak", scalar(mat, "FoamPeak", 0.66, -350, 2440, "Foam")),
        ("StreakAmount", scalar(mat, "StreakAmount", 0.8, -350, 2520, "Foam")),
        ("FoamFar", scalar(mat, "FoamFarMetres", 260.0, -350, 2600, "Foam")),
        ("EyePos", node(mat, unreal.MaterialExpressionCameraPositionWS, -350, 2680)),
        ("ShoreFoam", scalar(mat, "ShoreFoam", 0.0, -100, 1580, "Foam")),
        ("ShoreWidth", scalar(mat, "ShoreWidthMetres", 6.0, -100, 1660, "Foam")),
        ("ShoreMap", texture_object(mat, "ShoreMap", tex("TidewallShore"), -100, 1740, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)),
        ("ShoreRect", shore_rect),
        ("ShoreRange", scalar(mat, "ShoreRangeMetres", 8.0, -100, 2060, "Foam")),
        ("WaterDepth", depth),
        ("Debug", scalar(mat, "Debug", 0.0, -100, 1820, "Foam")),
    ]
    surface = node(mat, unreal.MaterialExpressionCustom, 150, 300)
    surface.set_editor_property("description", "Water surface")
    surface.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    surface.set_editor_property("inputs", [struct(unreal.CustomInput, input_name=n) for n, _ in inputs])
    surface.set_editor_property("additional_outputs", [
        struct(unreal.CustomOutput, output_name="OutRough", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1),
        struct(unreal.CustomOutput, output_name="OutShade", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1),
        struct(unreal.CustomOutput, output_name="OutFoam", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1),
    ])
    surface.set_editor_property("code", water_hlsl())
    for name, expr in inputs:
        link(expr, "", surface, name)
    out(mat, surface, "return", unreal.MaterialProperty.MP_NORMAL)
    out(mat, surface, "OutRough", unreal.MaterialProperty.MP_ROUGHNESS)

    base = node(mat, unreal.MaterialExpressionVectorParameter, -250, -300, parameter_name="WaterColor",
                default_value=unreal.LinearColor(0.020, 0.024, 0.018, 1), group="Water")
    base_shaded = node(mat, unreal.MaterialExpressionMultiply, 350, -300)
    link(base, "RGB", base_shaded, "A")
    link(surface, "OutShade", base_shaded, "B")
    # Foam: pale and matt. (The water's Opacity input is left alone, at its default of 1: the engine
    # reads that as the surface fully covering the water under it, so what is seen is this base colour
    # and the mirrored sky, and the scattering below only tints it. Foam therefore needs nothing more
    # than the base colour.)
    # 0.17 is set against the screen, not an albedo: see FoamColor in docs/ART.md.
    foam_color = node(mat, unreal.MaterialExpressionVectorParameter, -250, -500, parameter_name="FoamColor",
                      default_value=unreal.LinearColor(0.165, 0.175, 0.172, 1), group="Foam")
    base_foamed = node(mat, unreal.MaterialExpressionLinearInterpolate, 550, -350)
    link(base_shaded, "", base_foamed, "A")
    link(foam_color, "RGB", base_foamed, "B")
    link(surface, "OutFoam", base_foamed, "Alpha")
    out(mat, base_foamed, "", unreal.MaterialProperty.MP_BASE_COLOR)
    out(mat, node(mat, unreal.MaterialExpressionConstant, -250, -20, r=0.0), "", unreal.MaterialProperty.MP_METALLIC)
    out(mat, node(mat, unreal.MaterialExpressionConstant, -250, 40, r=0.255), "", unreal.MaterialProperty.MP_SPECULAR)

    # Murky harbour water: you see a hand's depth into it, then silt, grey-green to brown. It scatters
    # little (so it is dark, and most of what you see is the sky's reflection) and absorbs blue most.
    # Coefficients are per centimetre.
    slw = node(mat, unreal.MaterialExpressionSingleLayerWaterMaterialOutput, 600, 600)
    scatter = node(mat, unreal.MaterialExpressionVectorParameter, 0, 1050, parameter_name="Scattering",
                   default_value=unreal.LinearColor(0.0052, 0.0060, 0.0040, 1), group="Water")
    absorb = node(mat, unreal.MaterialExpressionVectorParameter, 0, 1250, parameter_name="Absorption",
                  default_value=unreal.LinearColor(0.014, 0.011, 0.016, 1), group="Water")
    scatter_shaded = node(mat, unreal.MaterialExpressionMultiply, 350, 1050)
    link(scatter, "RGB", scatter_shaded, "A")
    link(surface, "OutShade", scatter_shaded, "B")
    link(scatter_shaded, "", slw, "ScatteringCoefficients")
    link(absorb, "RGB", slw, "AbsorptionCoefficients")
    link(node(mat, unreal.MaterialExpressionConstant, 0, 1450, r=0.0), "", slw, "PhaseG")
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)

    instance("MI_SG_WaterBasin", mat, scalars={"RippleTileMetres": 5.0, "RippleStrength": 0.35})
    # The sea: a storm swell of 1.5 m (summed amplitude) running on to the wall, with a 0.34 m chop
    # across it. Steepness (amplitude times wave number) is 0.10 to 0.12 for each swell train and 0.13
    # to 0.20 for the chop: the crests that add up are breaking, which is what the whitecaps show.
    instance("MI_SG_WaterSea", mat,
             scalars={"RippleTileMetres": 14.0, "RippleStrength": 0.8, "SwellStrength": 0.6, "Roughness": 0.10,
                      "SwellHeight": 1.5, "ChopHeight": 0.34, "SwellHeading": 100.0, "CrestGain": 0.8,
                      "FoamAmount": 1.0, "ShoreFoam": 1.0, "CapStart": -0.14, "CapCell": 0.75, "CapSize": 1.35},
             vectors={"Scattering": unreal.LinearColor(0.0016, 0.0022, 0.0019, 1),
                      "Absorption": unreal.LinearColor(0.022, 0.014, 0.015, 1)})


# ---------------------------------------------------------------------------- M_SG_Emissive
def build_emissive():
    mat = fresh_material("M_SG_Emissive")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    col = node(mat, unreal.MaterialExpressionVectorParameter, -500, 0, parameter_name="Color",
               default_value=unreal.LinearColor(1, 0.9, 0.8, 1))
    inten = node(mat, unreal.MaterialExpressionScalarParameter, -500, 200, parameter_name="Intensity", default_value=30.0)
    mul = node(mat, unreal.MaterialExpressionMultiply, -250, 100)
    link(col, "RGB", mul, "A")
    link(inten, "", mul, "B")
    out(mat, mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)


# ---------------------------------------------------------------------------- M_SG_BulletMark
# A bullet strike on masonry, drawn in the decal's own 0-1 square: a small dark pit, a ragged crater
# of freshly broken (lighter, dry, rough) material around it, and nothing at all towards the edge of
# the square, so the decal's box never shows. USGWeaponViewComponent spawns it with a random roll.
MARK_HLSL = r"""
float2 p = (UV - 0.5) * 2.0;
float r = length(p);
float a = atan2(p.y, p.x);
// A ragged outline from a few harmonics around the circle; the same wobble moves the pit off round.
float wob = 0.10 * sin(a * 3.0 + 1.3) + 0.07 * sin(a * 5.0 + 4.1) + 0.05 * sin(a * 9.0 + 0.7);
float holeR = 0.20 + wob * 0.18;
float rimR = 0.62 + wob;
// Speckle, in cells a few millimetres across.
float2 g = floor(UV * 28.0);
float n = frac(sin(dot(g, float2(12.9898, 78.233))) * 43758.5453);
float2 g2 = floor(UV * 11.0 + 3.7);
float n2 = frac(sin(dot(g2, float2(39.346, 11.135))) * 24634.6345);

float pit = 1.0 - smoothstep(holeR - 0.07, holeR + 0.05, r);
float crater = 1.0 - smoothstep(rimR - 0.20, rimR, r);
// Chips: the crater's outer part breaks up into flakes rather than ending on a clean line.
float outer = smoothstep(holeR + 0.1, rimR, r);
crater *= lerp(1.0, step(0.35, n2), outer * 0.8);

float3 chipped = lerp(float3(0.36, 0.35, 0.33), float3(0.52, 0.51, 0.48), n);
float3 col = lerp(chipped, float3(0.012, 0.011, 0.010), pit);
// A little soot just outside the pit.
col *= lerp(1.0, 0.55, (1.0 - smoothstep(holeR, holeR + 0.22, r)) * (1.0 - pit));

// The crater is a shallow bowl and the pit a steep one: tilt the normal towards the centre.
float2 dir = p / max(r, 1e-3);
float slope = crater * 0.55 * smoothstep(0.0, rimR, r) + pit * 0.0 + smoothstep(holeR + 0.08, holeR - 0.04, r) * smoothstep(0.0, holeR, r) * 1.6;
slope += (n - 0.5) * 0.5 * crater;
OutNormal = normalize(float3(-dir * slope, 1.0));
OutOpacity = saturate(max(pit, crater * (0.80 + 0.2 * n)));
return col;
"""


def build_bullet_mark():
    mat = fresh_material("M_SG_BulletMark")
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    # DBuffer decal: it changes the surface's colour, normal and roughness before lighting, so the
    # mark is lit, shadowed and reflected like the wall it is in.
    mat.set_editor_property("material_decal_response", unreal.MaterialDecalResponse.MDR_COLOR_NORMAL_ROUGHNESS)

    uv = node(mat, unreal.MaterialExpressionTextureCoordinate, -700, 0)
    custom = node(mat, unreal.MaterialExpressionCustom, -400, 0)
    custom.set_editor_property("description", "Bullet mark")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("inputs", [struct(unreal.CustomInput, input_name="UV")])
    custom.set_editor_property("additional_outputs", [
        struct(unreal.CustomOutput, output_name="OutNormal", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3),
        struct(unreal.CustomOutput, output_name="OutOpacity", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1),
    ])
    custom.set_editor_property("code", MARK_HLSL)
    link(uv, "", custom, "UV")
    out(mat, custom, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    out(mat, custom, "OutNormal", unreal.MaterialProperty.MP_NORMAL)
    # A decal component's fade-out (SetFadeOut) only reaches the material through this node.
    life = node(mat, unreal.MaterialExpressionDecalLifetimeOpacity, -400, 200)
    opacity = node(mat, unreal.MaterialExpressionMultiply, -150, 150)
    link(custom, "OutOpacity", opacity, "A")
    link(life, "", opacity, "B")
    out(mat, opacity, "", unreal.MaterialProperty.MP_OPACITY)
    out(mat, node(mat, unreal.MaterialExpressionConstant, -400, 300, r=0.92), "", unreal.MaterialProperty.MP_ROUGHNESS)
    out(mat, node(mat, unreal.MaterialExpressionConstant, -400, 380, r=0.0), "", unreal.MaterialProperty.MP_METALLIC)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)


# ---------------------------------------------------------------------------- M_SG_BulletMarkSteel
# A bullet strike on painted steel plate: a small dent of bright bare metal, a ring of paint burnt
# and flaked off down to dark primer, and a few thin scratches of smeared jacket thrown outwards.
STEEL_MARK_HLSL = r"""
float2 p = (UV - 0.5) * 2.0;
float r = length(p);
float a = atan2(p.y, p.x);
float wob = 0.06 * sin(a * 3.0 + 0.6) + 0.04 * sin(a * 7.0 + 2.9);
float dentR = 0.17 + wob * 0.3;
float ringR = 0.36 + wob;
float2 g = floor(UV * 30.0);
float n = frac(sin(dot(g, float2(12.9898, 78.233))) * 43758.5453);

float dent = 1.0 - smoothstep(dentR - 0.04, dentR + 0.03, r);
float ring = (1.0 - smoothstep(ringR - 0.10, ringR, r)) * (1.0 - dent);
// Splash: thin bright spokes, each its own length, fading outwards.
float spokes = 14.0;
float sa = a / 6.2831853 * spokes;
float sid = floor(sa);
float sr = frac(sin(sid * 91.7) * 43758.5453);
float spoke = (1.0 - smoothstep(0.0, 0.16, abs(frac(sa) - 0.5))) * step(0.35, sr);
spoke *= smoothstep(ringR - 0.05, ringR + 0.05, r) * (1.0 - smoothstep(ringR, ringR + 0.15 + 0.4 * sr, r));

float3 bare = lerp(float3(0.50, 0.50, 0.50), float3(0.72, 0.71, 0.69), n);
float3 primer = lerp(float3(0.030, 0.028, 0.026), float3(0.075, 0.060, 0.050), n);
float3 col = lerp(primer, bare, saturate(dent + spoke * 0.8));

float2 dir = p / max(r, 1e-3);
// A dished dent with a raised lip where the plate was pushed out.
float slope = smoothstep(0.0, dentR, r) * dent * 1.4 - smoothstep(dentR, dentR + 0.05, r) * (1.0 - smoothstep(dentR + 0.05, dentR + 0.12, r)) * 0.7;
OutNormal = normalize(float3(-dir * slope, 1.0));
OutOpacity = saturate(max(dent, max(ring * (0.75 + 0.25 * n), spoke * 0.7)));
OutRM = float2(lerp(0.75, 0.28, saturate(dent + spoke)), saturate(dent + spoke));
return col;
"""


def build_bullet_mark_steel():
    mat = fresh_material("M_SG_BulletMarkSteel")
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("material_decal_response", unreal.MaterialDecalResponse.MDR_COLOR_NORMAL_ROUGHNESS)

    uv = node(mat, unreal.MaterialExpressionTextureCoordinate, -700, 0)
    custom = node(mat, unreal.MaterialExpressionCustom, -400, 0)
    custom.set_editor_property("description", "Bullet mark on steel")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("inputs", [struct(unreal.CustomInput, input_name="UV")])
    custom.set_editor_property("additional_outputs", [
        struct(unreal.CustomOutput, output_name="OutNormal", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3),
        struct(unreal.CustomOutput, output_name="OutOpacity", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1),
        struct(unreal.CustomOutput, output_name="OutRM", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT2),
    ])
    custom.set_editor_property("code", STEEL_MARK_HLSL)
    link(uv, "", custom, "UV")
    out(mat, custom, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    out(mat, custom, "OutNormal", unreal.MaterialProperty.MP_NORMAL)
    life = node(mat, unreal.MaterialExpressionDecalLifetimeOpacity, -400, 200)
    opacity = node(mat, unreal.MaterialExpressionMultiply, -150, 150)
    link(custom, "OutOpacity", opacity, "A")
    link(life, "", opacity, "B")
    out(mat, opacity, "", unreal.MaterialProperty.MP_OPACITY)
    rough = node(mat, unreal.MaterialExpressionComponentMask, -150, 300, r=True, g=False, b=False, a=False)
    metal = node(mat, unreal.MaterialExpressionComponentMask, -150, 380, r=False, g=True, b=False, a=False)
    link(custom, "OutRM", rough, "")
    link(custom, "OutRM", metal, "")
    out(mat, rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    out(mat, metal, "", unreal.MaterialProperty.MP_METALLIC)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)


# ---------------------------------------------------------------------------- M_SG_Rain
# Falling rain, drawn on upright cylinders centred on the camera (ASGRainActor makes a few of them at
# different radii, so near streaks pass in front of far ones). Around the cylinder the surface is cut
# into columns; in each column short streaks fall at the column's own speed, each at its own place
# across the column. No texture: the pattern is hashes of the column and streak numbers.
#
# CoverMap is a top-down height map of the level that ASGRainActor builds at run time (the highest
# solid thing over each point, 8 bits over CoverZ.y cm from CoverZ.x; red is everything fixed, green
# the bridge deck, which moves). A streak is only drawn where
# it is above that height, so there is no rain under a roof, and from indoors it is seen through
# doors and windows, falling outside.
RAIN_HLSL = r"""
float3 d = WorldPos - CamPos;
float zM = WorldPos.z / 100.0;
float u = (atan2(d.y, d.x) / 6.2831853 + 0.5) * Columns + zM * Slant;
float col = floor(u);
float fu = frac(u);
float r1 = frac(sin(col * 127.1 + Layer * 311.7) * 43758.5453);
float r2 = frac(sin(col * 269.5 + Layer * 183.3) * 43758.5453);
float r3 = frac(sin(col * 419.2 + Layer * 71.9) * 43758.5453);
// One streak per period; periods differ by column so rows never line up.
float period = StreakLength * (4.0 + 5.0 * r3);
float v = (zM + Time * Speed * (0.8 + 0.4 * r2)) / period + r1 * 10.0;
float idx = floor(v);
float fv = frac(v);
float rx = frac(sin((col + idx * 57.0) * 91.7 + Layer * 13.0) * 43758.5453);
float ry = frac(sin((col * 3.0 + idx) * 37.3 + Layer * 5.0) * 43758.5453);
float seg = StreakLength / period;
// Thinner than a pixel: keep a pixel's width and lose opacity instead, so far streaks fade, not flicker.
float wpx = fwidth(u);
float w = max(StreakWidth, wpx);
float across = saturate(1.0 - abs(fu - (0.2 + 0.6 * rx)) / w) * saturate(StreakWidth / w);
// Brightest at the leading (lower) end, with a tail above it.
float t = fv / seg;
float along = step(t, 1.0) * smoothstep(0.0, 0.15, t) * (1.0 - t);
float a = across * along * step(ry, Density) * (0.6 + 0.4 * r2);

// Under cover: compare with the level's top-down height at this point.
float2 muv = (WorldPos.xy - CoverRect.xy) * CoverRect.zw;
float cover = -1.0e6;
if (muv.x > 0.0 && muv.x < 1.0 && muv.y > 0.0 && muv.y < 1.0)
{
    float4 cm = Texture2DSampleLevel(CoverMap, CoverMapSampler, muv, 0.0);
    cover = CoverZ.x + cm.r * CoverZ.y;
    // Green is the one deck the Shift moves (the bridge) at its Calm height; CoverZ.z is how far it
    // has travelled since (cm, negative is down). Where there is no deck, green is 0 and loses.
    cover = max(cover, CoverZ.x + cm.g * CoverZ.y + CoverZ.z);
}
a *= saturate((WorldPos.z - cover - 12.0) / 30.0);
// The cylinder's end caps show nothing (RAIN_CAPS_HLSL folds them away before they are drawn; this
// covers a mesh whose caps share the side's vertices), and streaks fade out towards its top and bottom.
a *= 1.0 - smoothstep(0.3, 0.6, abs(Normal.z));
a *= 1.0 - smoothstep(0.75, 1.0, abs(d.z) / HalfHeight);
return saturate(a * Opacity);
"""


# The cylinder's two end caps would be drawn across most of the view above and below the camera only
# to come out fully transparent. The engine's cylinder gives its caps their own vertices, with
# normals straight up or down: move those to the camera, which is the cylinder's centre, and every
# cap triangle has no area and is never rasterised.
RAIN_CAPS_HLSL = r"""
return abs(Normal.z) > 0.5 ? CamPos - WorldPos : float3(0.0, 0.0, 0.0);
"""


def build_rain():
    mat = fresh_material("M_SG_Rain")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)

    masks = unreal.MaterialSamplerType.SAMPLERTYPE_MASKS

    def vec(name, y):
        return node(mat, unreal.MaterialExpressionVectorParameter, -900, y, parameter_name=name,
                    default_value=unreal.LinearColor(0, 0, 0, 0), group="Rain")
    rect = vec("CoverRect", 300)
    cz = vec("CoverZ", 500)
    rect4 = node(mat, unreal.MaterialExpressionAppendVector, -650, 300)
    link(rect, "RGB", rect4, "A")
    link(rect, "A", rect4, "B")
    inputs = [
        ("WorldPos", node(mat, unreal.MaterialExpressionWorldPosition, -900, -300), ""),
        ("CamPos", node(mat, unreal.MaterialExpressionCameraPositionWS, -900, -200), ""),
        ("Normal", node(mat, unreal.MaterialExpressionVertexNormalWS, -900, -100), ""),
        ("Time", node(mat, unreal.MaterialExpressionTime, -900, 0), ""),
        ("CoverMap", texture_object(mat, "CoverMap", tex("Macro"), -900, 100, masks), ""),
        ("CoverRect", rect4, ""),
        ("CoverZ", cz, "RGB"),
        ("Columns", scalar(mat, "Columns", 300.0, -900, 700, "Rain"), ""),
        ("Slant", scalar(mat, "Slant", 0.0, -900, 780, "Rain"), ""),
        ("Layer", scalar(mat, "Layer", 1.0, -900, 860, "Rain"), ""),
        ("StreakLength", scalar(mat, "StreakLength", 0.5, -900, 940, "Rain"), ""),
        ("StreakWidth", scalar(mat, "StreakWidth", 0.03, -900, 1020, "Rain"), ""),
        ("Speed", scalar(mat, "Speed", 9.0, -900, 1100, "Rain"), ""),
        ("Density", scalar(mat, "Density", 0.5, -900, 1180, "Rain"), ""),
        ("Opacity", scalar(mat, "Opacity", 0.2, -900, 1260, "Rain"), ""),
        ("HalfHeight", scalar(mat, "HalfHeight", 1200.0, -900, 1340, "Rain"), ""),
    ]
    custom = node(mat, unreal.MaterialExpressionCustom, -400, 300)
    custom.set_editor_property("description", "Rain streaks")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    custom.set_editor_property("inputs", [struct(unreal.CustomInput, input_name=n) for n, _, _ in inputs])
    custom.set_editor_property("code", RAIN_HLSL)
    for name, expr, pin in inputs:
        link(expr, pin, custom, name)
    out(mat, custom, "", unreal.MaterialProperty.MP_OPACITY)

    caps = node(mat, unreal.MaterialExpressionCustom, -400, 700)
    caps.set_editor_property("description", "Fold the end caps away")
    caps.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    cap_inputs = [(name, expr) for name, expr, _ in inputs if name in ("WorldPos", "CamPos", "Normal")]
    caps.set_editor_property("inputs", [struct(unreal.CustomInput, input_name=n) for n, _ in cap_inputs])
    caps.set_editor_property("code", RAIN_CAPS_HLSL)
    for name, expr in cap_inputs:
        link(expr, "", caps, name)
    out(mat, caps, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    color = node(mat, unreal.MaterialExpressionVectorParameter, -400, -200, parameter_name="Color",
                 default_value=unreal.LinearColor(0.6, 0.65, 0.68, 1), group="Rain")
    bright = scalar(mat, "Brightness", 1.0, -400, 0, "Rain")
    emissive = node(mat, unreal.MaterialExpressionMultiply, -150, -100)
    link(color, "RGB", emissive, "A")
    link(bright, "", emissive, "B")
    out(mat, emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)


try:
    import_textures()
    build_surface_instances(build_surface())
    build_water()
    build_emissive()
    build_bullet_mark()
    build_bullet_mark_steel()
    build_rain()
    eal.save_directory(DEST)
    unreal.log("SG: materials built in " + DEST)
except Exception as e:  # make the failure visible in the log, then still quit
    unreal.log_error("SG: make_materials failed: " + str(e))
    raise
finally:
    unreal.SystemLibrary.quit_editor()
