"""Makes DarkAge's own small materials, for what no pack on this machine has:
  /Game/DarkAge/Characters/People   skin with cropped hair and brows, eyes (the clothing pack's bodies come in flat demo colours)
  /Game/DarkAge/Art/Materials       undyed and blue cloth, hide, paper, iron, ore and salt for the meshes dress_placeholders.py makes
They use no pack texture, so they may be committed. Safe to re-run. With the editor closed and this file copied to a path WITHOUT spaces:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/make_own_materials.py"
The people materials read custom primitive data set by FDAPeopleLooks: 0 height of the head, 1-3 skin, 4-6 hair, 7-9 eyes, 10 paint the eyes.
"""
import unreal

PEOPLE, ART = "/Game/DarkAge/Characters/People", "/Game/DarkAge/Art/Materials"
lib, assets = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
OUT = unreal.CustomMaterialOutputType
PROP = unreal.MaterialProperty

# Smooth noise from 0 to 1, inside a Custom node (a node may declare a struct but not a function).
NOISE = """struct N { float h(float3 p) { return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453); }
 float at(float3 p) { float3 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
 return lerp(lerp(lerp(h(i), h(i + float3(1,0,0)), f.x), lerp(h(i + float3(0,1,0)), h(i + float3(1,1,0)), f.x), f.y),
 lerp(lerp(h(i + float3(0,0,1)), h(i + float3(1,0,1)), f.x), lerp(h(i + float3(0,1,1)), h(i + float3(1,1,1)), f.x), f.y), f.z); } }; N n;
"""
SKIN = NOISE + """float3 p = P - float3(0, 0, HeadZ);
// The scalp: up and behind a slanted line, not below the nape. The edge is broken up so it reads as cropped hair.
float edge = dot(p, float3(0, -0.75, 0.66)) - 1.0 + (n.at(P * 2.2) - 0.5) * 1.6;
float hair = smoothstep(-0.4, 1.1, edge) * smoothstep(-7.5, -5.0, p.z + (n.at(P * 1.7) - 0.5) * 1.5);
float strand = 0.65 + 0.7 * n.at(P * float3(14, 14, 5));
float mottle = 0.90 + 0.20 * n.at(P * 0.55) * 0.7 + 0.08 * n.at(P * 3.0);
// Cheeks, nose and knuckles run redder than the rest.
float flush = saturate(1 - length(p - float3(sign(p.x) * 4.0, 8.0, -3.5)) / 4.5) * 0.30;
float3 skin = Skin * mottle * lerp(float3(1, 1, 1), float3(1.18, 0.86, 0.82), flush);
Rough = lerp(0.52 + 0.10 * n.at(P * 2.0), 0.72, hair);
float3 look = lerp(skin, Hair * strand, hair * 0.94);
if (Paint > 0.5) {
 // Measured on the women's body, whose eyes sit in the head's own slot behind a skin-coloured shell: the ball's middle and the lids' opening.
 float3 e = float3(abs(P.x) - 2.95, P.y - 5.29, p.z - 0.75);
 float open = 0.60 * sqrt(saturate(1 - pow(abs(e.x) / 1.42, 2.2)));
 float eye = smoothstep(1.62, 1.50, length(e)) * smoothstep(0.0, 0.10, open - abs(e.z)) * step(0, e.y);
 float r = length(e.xz + float2(0, 0.02));
 float ray = 0.80 + 0.35 * frac(sin(floor(atan2(e.z, e.x) * 24)) * 43758.5);
 float3 iris = Eye * ray * lerp(0.45, 1.25, saturate((0.62 - r) / 0.36));
 float3 ball = lerp(lerp(float3(0.50, 0.45, 0.41), iris, smoothstep(0.64, 0.56, r)), float3(0.004, 0.004, 0.004), smoothstep(0.26, 0.21, r));
 ball *= lerp(0.35, 1, saturate((open - e.z) / 0.35));
 look = lerp(look, ball, eye);
 Rough = lerp(Rough, 0.14, eye);
 // Lash line above the opening.
 float lash = smoothstep(0.10, 0.0, abs(e.z - open - 0.02)) * step(abs(e.x), 1.45) * step(length(e), 1.75) * step(0, e.y);
 look = lerp(look, Hair * 0.4, lash * 0.85);
}
float rise = p.z - (Paint > 0.5 ? 0.75 : -0.31), side = abs(P.x), thick = Paint > 0.5 ? 0.34 : 0.46;
float along = saturate((side - 1.1) / 4.2), arch = (Paint > 0.5 ? 1.75 : 1.70) + 0.55 * sin(along * 2.4);
float brow = smoothstep(lerp(thick, thick * 0.35, along), 0.05, abs(rise - arch) + (n.at(P * 9) - 0.5) * 0.14) * step(1.1, side) * step(side, 5.3) * step(3, P.y);
look = lerp(look, Hair * strand, brow * 0.85);
return look;"""
EYE = """float r = length(UV - 0.5);
float ring = smoothstep(0.155, 0.135, r), pupil = smoothstep(0.062, 0.050, r);
float ray = 0.80 + 0.35 * frac(sin(floor(atan2(UV.y - 0.5, UV.x - 0.5) * 24)) * 43758.5);
float3 iris = Eye * ray * lerp(0.45, 1.25, saturate((0.150 - r) / 0.09));
return lerp(lerp(float3(0.62, 0.57, 0.52), iris, ring), float3(0.004, 0.004, 0.004), pupil);"""
WEAVE = NOISE + """float2 t = UV * Threads;
float weave = 0.5 + 0.25 * sin(t.x * 6.2832) * sin(t.y * 6.2832) + 0.25 * (n.at(float3(UV * 9, 1)));
float dirt = n.at(float3(UV * 1.7, 4)) * 0.6 + n.at(float3(UV * 5.1, 7)) * 0.4;
Rough = lerp(RoughLow, RoughHigh, weave);
return Tint * lerp(1 - Wear, 1 + Wear * 0.4, dirt) * lerp(1 - Weave, 1, weave);"""


def fresh(folder, name):
    path = folder + "/" + name
    material = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(material)
    return material


def node(material, cls, x, y, **values):
    made = lib.create_material_expression(material, cls, x, y)
    for key, value in values.items():
        made.set_editor_property(key, value)
    return made


def code(material, text, inputs, rough=False):
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    made = node(material, unreal.MaterialExpressionCustom, -400, 0, code=text, inputs=pins, output_type=OUT.CMOT_FLOAT3)
    if rough:
        extra = unreal.CustomOutput()
        extra.set_editor_property("output_name", "Rough")
        extra.set_editor_property("output_type", OUT.CMOT_FLOAT1)
        made.set_editor_property("additional_outputs", [extra])
    for name, source in inputs.items():
        if not lib.connect_material_expressions(source, "", made, name):
            unreal.log_error("OM could not join %s" % name)
    return made


def own(material, name, slot, start, vector=True):
    """A parameter each body fills in through its custom primitive data."""
    cls = unreal.MaterialExpressionVectorParameter if vector else unreal.MaterialExpressionScalarParameter
    made = node(material, cls, -900, 150 * slot, parameter_name=name, use_custom_primitive_data=True, primitive_data_index=slot)
    made.set_editor_property("default_value", unreal.LinearColor(*start, 1.0) if vector else start)
    if not vector:
        return made
    mask = node(material, unreal.MaterialExpressionComponentMask, -650, 150 * slot, r=True, g=True, b=True, a=False)
    lib.connect_material_expressions(made, "", mask, "")
    return mask


def finish(material, usages=("MATUSAGE_SKELETAL_MESH",)):
    for usage in usages:
        lib.set_material_usage(material, getattr(unreal.MaterialUsage, usage))
    lib.recompile_material(material)
    saved = assets.save_asset(material.get_path_name().split(".")[0], only_if_is_dirty=False)
    unreal.log_warning("OM %s saved=%s" % (material.get_name(), saved))


def people():
    skin = fresh(PEOPLE, "M_DA_Skin")
    where = node(skin, unreal.MaterialExpressionPreSkinnedPosition, -1200, 0)
    carried = node(skin, unreal.MaterialExpressionVertexInterpolator, -1000, 0)
    lib.connect_material_expressions(where, "", carried, "")
    look = code(skin, SKIN, {"P": carried, "HeadZ": own(skin, "HeadZ", 0, 168.0, False), "Skin": own(skin, "Skin", 1, (0.5, 0.3, 0.2)), "Hair": own(skin, "Hair", 4, (0.05, 0.03, 0.015)),
                            "Eye": own(skin, "Eye", 7, (0.09, 0.045, 0.02)), "Paint": own(skin, "Paint", 10, 0.0, False)}, True)
    lib.connect_material_property(look, "", PROP.MP_BASE_COLOR)
    lib.connect_material_property(look, "Rough", PROP.MP_ROUGHNESS)
    lib.connect_material_property(node(skin, unreal.MaterialExpressionConstant, -400, 300, r=0.35), "", PROP.MP_SPECULAR)
    skin.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE_PROFILE)
    lib.connect_material_property(node(skin, unreal.MaterialExpressionConstant, -400, 400, r=0.6), "", PROP.MP_OPACITY)
    finish(skin)

    eyes = fresh(PEOPLE, "M_DA_Eyes")
    look = code(eyes, EYE, {"UV": node(eyes, unreal.MaterialExpressionTextureCoordinate, -900, 0), "Eye": own(eyes, "Eye", 7, (0.09, 0.045, 0.02))})
    lib.connect_material_property(look, "", PROP.MP_BASE_COLOR)
    lib.connect_material_property(node(eyes, unreal.MaterialExpressionConstant, -400, 300, r=0.12), "", PROP.MP_ROUGHNESS)
    finish(eyes)

    hidden = fresh(PEOPLE, "M_DA_Hidden")
    hidden.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    lib.connect_material_property(node(hidden, unreal.MaterialExpressionConstant, -400, 0, r=0.0), "", PROP.MP_OPACITY_MASK)
    finish(hidden)


def art():
    base = fresh(ART, "M_DA_Plain")
    value = lambda name, start, y: node(base, unreal.MaterialExpressionScalarParameter, -900, y, parameter_name=name, default_value=start)
    tint = node(base, unreal.MaterialExpressionVectorParameter, -900, 0, parameter_name="Tint", default_value=unreal.LinearColor(0.4, 0.33, 0.22, 1.0))
    rgb = node(base, unreal.MaterialExpressionComponentMask, -650, 0, r=True, g=True, b=True, a=False)
    lib.connect_material_expressions(tint, "", rgb, "")
    look = code(base, WEAVE, {"UV": node(base, unreal.MaterialExpressionTextureCoordinate, -900, 150), "Tint": rgb, "Threads": value("Threads", 60.0, 250), "Weave": value("Weave", 0.25, 350),
                              "Wear": value("Wear", 0.35, 450), "RoughLow": value("RoughLow", 0.85, 550), "RoughHigh": value("RoughHigh", 0.95, 650)}, True)
    lib.connect_material_property(look, "", PROP.MP_BASE_COLOR)
    lib.connect_material_property(look, "Rough", PROP.MP_ROUGHNESS)
    lib.connect_material_property(value("Metal", 0.0, 750), "", PROP.MP_METALLIC)
    finish(base, ("MATUSAGE_INSTANCED_STATIC_MESHES", "MATUSAGE_NANITE"))
    for name, colour, numbers in (("Cloth", (0.42, 0.34, 0.23), {}), ("ClothBlue", (0.055, 0.085, 0.140), {}), ("Paper", (0.56, 0.47, 0.31), {"Weave": 0.05, "Wear": 0.25}),
                                  ("Hide", (0.24, 0.125, 0.062), {"Threads": 7.0, "Weave": 0.12, "Wear": 0.55, "RoughLow": 0.60, "RoughHigh": 0.80}),
                                  ("Iron", (0.17, 0.165, 0.16), {"Threads": 5.0, "Weave": 0.18, "Wear": 0.5, "RoughLow": 0.34, "RoughHigh": 0.60, "Metal": 1.0}),
                                  ("Ore", (0.20, 0.105, 0.070), {"Threads": 3.0, "Weave": 0.35, "Wear": 0.75, "RoughLow": 0.45, "RoughHigh": 0.90, "Metal": 0.25}),
                                  ("Salt", (0.66, 0.60, 0.55), {"Threads": 4.0, "Weave": 0.15, "Wear": 0.30, "RoughLow": 0.25, "RoughHigh": 0.70})):
        path = "%s/MI_DA_%s" % (ART, name)
        made = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset("MI_DA_" + name, ART, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        lib.set_material_instance_parent(made, base)
        lib.set_material_instance_vector_parameter_value(made, "Tint", unreal.LinearColor(*colour, 1.0))
        for key, number in numbers.items():
            lib.set_material_instance_scalar_parameter_value(made, key, number)
        assets.save_asset(path, only_if_is_dirty=False)


def build():
    people()
    art()


if __name__ == "__main__":
    build()
    unreal.SystemLibrary.quit_editor()
