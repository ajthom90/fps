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
#   M_SG_Water      single-layer water with two panning ripple normals and a swell; MI_SG_WaterBasin, MI_SG_WaterSea.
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
        elif name.endswith("_ORM") or name.endswith("Macro"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb", False)
        else:
            tex.set_editor_property("srgb", True)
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

// Rain: rings spreading on the standing water. Two offset grids of cells a hand's span across; each
// cell drops one ring at its own moment, which grows, flattens and starts again. Only puddles show
// them, and only on surfaces that blockout.py marks as open to the sky (RainRipples above zero).
if (RainRipples > 0.001 && puddle > 0.01)
{
    float2 tilt = float2(0.0, 0.0);
    for (int k = 0; k < 2; ++k)
    {
        float2 q = p.xy / 0.20 + k * float2(0.5, 0.5) + k * 37.0;
        float2 cell = floor(q);
        float2 f = frac(q) - 0.5;
        float h1 = frac(sin(dot(cell, float2(127.1, 311.7))) * 43758.5453);
        float h2 = frac(sin(dot(cell, float2(269.5, 183.3))) * 43758.5453);
        float life = frac(Time * (0.9 + 0.5 * h2) + h1 * 7.0);
        float2 dd = f - (float2(frac(h1 * 57.31), frac(h2 * 91.17)) - 0.5) * 0.3;
        float r = length(dd);
        float ring = (r - life * 0.33) * 26.0;
        float wave = sin(ring * 3.0) * exp(-ring * ring);
        // About half the cells are raining at any moment (more as RainRipples goes up).
        float on = step(frac(h1 * 13.7 + floor(Time * (0.9 + 0.5 * h2) + h1 * 7.0) * 0.37), 0.45 * RainRipples);
        tilt += dd / max(r, 1e-3) * wave * (1.0 - life) * (1.0 - life) * on;
    }
    nrm = normalize(nrm + float3(tilt * 0.9 * puddle, 0.0));
}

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
def build_water():
    mat = fresh_material("M_SG_Water")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)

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
    # A long slow swell on top of the ripples (the sea turns it up; the basin leaves it off).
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
    nrm = node(mat, unreal.MaterialExpressionNormalize, 50, 300)
    link(scaled, "", nrm, "VectorInput")
    out(mat, nrm, "", unreal.MaterialProperty.MP_NORMAL)

    base = node(mat, unreal.MaterialExpressionVectorParameter, -250, -300, parameter_name="WaterColor",
                default_value=unreal.LinearColor(0.020, 0.024, 0.018, 1), group="Water")
    out(mat, base, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    out(mat, scalar(mat, "Roughness", 0.04, -250, -100, "Water"), "", unreal.MaterialProperty.MP_ROUGHNESS)
    out(mat, node(mat, unreal.MaterialExpressionConstant, -250, -20, r=0.0), "", unreal.MaterialProperty.MP_METALLIC)
    out(mat, node(mat, unreal.MaterialExpressionConstant, -250, 40, r=0.255), "", unreal.MaterialProperty.MP_SPECULAR)

    # Murky harbour water: you see a hand's depth into it, then silt, grey-green to brown. It scatters
    # little (so it is dark, and most of what you see is the sky's reflection) and absorbs blue most.
    # Coefficients are per centimetre.
    slw = node(mat, unreal.MaterialExpressionSingleLayerWaterMaterialOutput, 300, 600)
    scatter = node(mat, unreal.MaterialExpressionVectorParameter, 0, 550, parameter_name="Scattering",
                   default_value=unreal.LinearColor(0.0052, 0.0060, 0.0040, 1), group="Water")
    absorb = node(mat, unreal.MaterialExpressionVectorParameter, 0, 750, parameter_name="Absorption",
                  default_value=unreal.LinearColor(0.014, 0.011, 0.016, 1), group="Water")
    link(scatter, "RGB", slw, "ScatteringCoefficients")
    link(absorb, "RGB", slw, "AbsorptionCoefficients")
    link(node(mat, unreal.MaterialExpressionConstant, 0, 950, r=0.0), "", slw, "PhaseG")
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)

    instance("MI_SG_WaterBasin", mat, scalars={"RippleTileMetres": 5.0, "RippleStrength": 0.35})
    instance("MI_SG_WaterSea", mat,
             scalars={"RippleTileMetres": 14.0, "RippleStrength": 0.8, "SwellStrength": 1.6, "Roughness": 0.10},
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
# solid thing over each point, 8 bits over CoverZ.y cm from CoverZ.x). A streak is only drawn where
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
    cover = CoverZ.x + Texture2DSampleLevel(CoverMap, CoverMapSampler, muv, 0.0).r * CoverZ.y;
}
a *= saturate((WorldPos.z - cover - 12.0) / 30.0);
// The cylinder's end caps show nothing, and streaks fade out towards its top and bottom.
a *= 1.0 - smoothstep(0.3, 0.6, abs(Normal.z));
a *= 1.0 - smoothstep(0.75, 1.0, abs(d.z) / HalfHeight);
return saturate(a * Opacity);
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
