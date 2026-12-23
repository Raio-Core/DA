"""Creates the wild horses' coats in /Game/DarkAge/Materials/Horses: M_HorseCoat and one MI_HorseCoat_<name> per COATS row.
The wild horses wear the African Animals zebra body (the owned horses have no walk or gallop clips). This material keeps
the zebra's normal, roughness and mane cut-out but replaces its colour with a plain coat; MARKINGS lets a little of the
original pattern through, so hooves and muzzle stay darker and a dun keeps the faint leg bars real primitive horses have.
Copy the pack's Zebra folder to Content/AfricanAnimalsPack/Zebra first. Editor CLOSED:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/path/to/DA/scripts/editor/build_horse_coats.py" -unattended -nullrhi
Safe to re-run: the material is rebuilt and the colours are set again. New coat: add a row here and a look for it in
Content/DarkAge/Data/CreatureLooks.json.
"""
import unreal

PATH = "/Game/DarkAge/Materials/Horses"
TEX = "/Game/AfricanAnimalsPack/Zebra/Textures/T_Zebra_"

# name -> (linear RGB coat colour, how much of the zebra pattern darkens it: 0 = none, 1 = full stripes)
COATS = {
    "Dun":  ((0.42, 0.27, 0.13), 0.30),
    "Bay":  ((0.16, 0.060, 0.025), 0.20),
    "Grey": ((0.36, 0.35, 0.33), 0.15),
}

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def get_or_create(name, cls, factory):
    full = PATH + "/" + name
    asset = unreal.load_asset(full) if eal.does_asset_exist(full) else None
    return asset or tools.create_asset(name, PATH, cls, factory)


def sampler_type(tex):
    """The sampler has to match how the texture is stored, or the material doesn't compile."""
    compression = tex.get_editor_property("compression_settings")
    if compression == unreal.TextureCompressionSettings.TC_NORMALMAP:
        return unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    if compression == unreal.TextureCompressionSettings.TC_MASKS:
        return unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    srgb = tex.get_editor_property("srgb")
    if compression == unreal.TextureCompressionSettings.TC_GRAYSCALE:
        return unreal.MaterialSamplerType.SAMPLERTYPE_GRAYSCALE if srgb else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE
    if compression == unreal.TextureCompressionSettings.TC_ALPHA:
        return unreal.MaterialSamplerType.SAMPLERTYPE_ALPHA
    return unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if srgb else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR


textures = {name: unreal.load_asset(TEX + name) for name in ("BaseColor", "Nml", "OcclusionRoughnessMetallic", "Transparency")}
missing = [name for name, tex in textures.items() if tex is None]
if missing:
    raise RuntimeError("COATS zebra textures not found (%s): copy the pack's Zebra folder to Content/AfricanAnimalsPack/Zebra" % ", ".join(missing))

mat = get_or_create("M_HorseCoat", unreal.Material, unreal.MaterialFactoryNew())
mel.delete_all_material_expressions(mat)
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
mat.set_editor_property("two_sided", True)
mat.set_editor_property("used_with_skeletal_mesh", True)


def sample(name, y):
    node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -900, y)
    node.set_editor_property("texture", textures[name])
    node.set_editor_property("sampler_type", sampler_type(textures[name]))
    return node


def scalar(name, value, x, y):
    node = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def connect(a, out, b, pin):
    if not mel.connect_material_expressions(a, out, b, pin):
        raise RuntimeError("COATS could not connect %s to %s" % (a.get_name(), pin))


def output(node, out, prop):
    if not mel.connect_material_property(node, out, prop):
        raise RuntimeError("COATS could not connect %s to %s" % (node.get_name(), prop))


# Base colour = CoatColor * lerp(1, zebra pattern, Markings)
base = sample("BaseColor", -400)
coat = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, -700)
coat.set_editor_property("parameter_name", "CoatColor")
coat.set_editor_property("default_value", unreal.LinearColor(0.3, 0.2, 0.1, 1.0))
markings = scalar("Markings", 0.2, -900, -150)
pattern = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -550, -350)
pattern.set_editor_property("const_a", 1.0)
connect(base, "R", pattern, "B")
connect(markings, "", pattern, "Alpha")
colour = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, -500)
connect(coat, "", colour, "A")
connect(pattern, "", colour, "B")
output(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)

output(sample("Nml", 0), "RGB", unreal.MaterialProperty.MP_NORMAL)
orm = sample("OcclusionRoughnessMetallic", 300)
output(orm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
output(orm, "G", unreal.MaterialProperty.MP_ROUGHNESS)
output(scalar("Specular", 0.3, -550, 500), "", unreal.MaterialProperty.MP_SPECULAR)
output(sample("Transparency", 600), "R", unreal.MaterialProperty.MP_OPACITY_MASK)
mel.recompile_material(mat)
saved = [eal.save_asset(PATH + "/M_HorseCoat")]

for name, (rgb, amount) in COATS.items():
    inst = get_or_create("MI_HorseCoat_" + name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(inst, mat)
    mel.set_material_instance_vector_parameter_value(inst, "CoatColor", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    mel.set_material_instance_scalar_parameter_value(inst, "Markings", amount)
    mel.update_material_instance(inst)
    saved.append(eal.save_asset(PATH + "/MI_HorseCoat_" + name))
unreal.log_warning("COATS saved=%s" % saved)
