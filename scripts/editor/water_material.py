"""Makes the Sundered Reach's water material, M_SR_Water, and its river, lake and sea versions in /Game/DarkAge/World.

It is Unreal's single layer water: light is absorbed and scattered by the real depth, so the shallows are clear and the deep is dark.
The ripples are laid out in world space, so neighbouring sheets of water join without a seam whichever way each one is turned.
place_water.py rebuilds it; build_start_town.py makes it only if it is missing.
"""
import unreal

HOME = "/Game/DarkAge/World"
PARENT = "M_SR_Water"
RIPPLES = ["/Game/WaterMaterials/Textures/" + n for n in ("T_Water_Normal", "T_Water_Normal_Large", "T_Water_Normal_Subtle")]

# Per cm of water: what is scattered back (the water's own colour) and what is absorbed; then ripple strength.
KINDS = {
    "river": ("MI_SR_River", (0.00013, 0.00026, 0.00021), (0.0058, 0.0032, 0.0038), 0.22),        # cool green, clear at the edges
    "lake": ("MI_SR_Lake", (0.00009, 0.00025, 0.00027), (0.0060, 0.0027, 0.0029), 0.20),
    "sea": ("MI_SR_Sea", (0.00005, 0.00040, 0.00058), (0.0034, 0.00042, 0.00026), 0.32),          # a warm lagoon: bright and clear to 15 m
}
KINDS["pan"] = KINDS["lake"]


def _find(names):
    """The first of these textures that is really stored as a normal map, wherever the pack keeps it."""
    lib = unreal.EditorAssetLibrary
    every = {a.split("/")[-1].split(".")[0]: a for a in lib.list_assets("/Game/WaterMaterials", True)}
    for name in names:
        asset = every.get(name.split("/")[-1])
        texture = unreal.load_asset(asset) if asset else None
        if texture and texture.get_editor_property("compression_settings") == unreal.TextureCompressionSettings.TC_NORMALMAP:
            return texture
    return None


def build():
    """Builds the material and its versions. False if it could not be made, and then the pack's own water is used."""
    lib, assets = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    ripple = _find(RIPPLES)
    if ripple is None:
        unreal.log_warning("WM no ripple texture; keeping the pack's water")
        return False
    full = HOME + "/" + PARENT
    if assets.does_asset_exist(full):
        mat = unreal.load_asset(full)
        lib.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(PARENT, HOME, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)
    mat.set_editor_property("tangent_space_normal", False)
    mat.set_editor_property("two_sided", True)                  # seen from below by a swimmer
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    bad = []

    def node(cls, x, y, **props):
        n = lib.create_material_expression(mat, cls, x, y)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def link(a, b, pin, out=""):
        if not lib.connect_material_expressions(a, out, b, pin):
            bad.append("%s.%s" % (type(b).__name__, pin))

    wp = node(unreal.MaterialExpressionWorldPosition, -2200, 0)
    xy = node(unreal.MaterialExpressionComponentMask, -2050, 0, r=True, g=True, b=False, a=False)
    link(wp, xy, "")

    def waves(size_cm, vx, vy, y):
        d = node(unreal.MaterialExpressionDivide, -1900, y, const_b=size_cm)
        link(xy, d, "A")
        pan = node(unreal.MaterialExpressionPanner, -1700, y, speed_x=vx, speed_y=vy)
        link(d, pan, "Coordinate")
        t = node(unreal.MaterialExpressionTextureSample, -1500, y, texture=ripple, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        link(pan, t, "UVs")
        return t

    small, mid, wide = waves(430.0, 0.035, 0.022, -300), waves(1570.0, -0.014, 0.019, 0), waves(9300.0, 0.004, -0.003, 300)
    away = node(unreal.MaterialExpressionPixelDepth, -1500, 700)
    far = node(unreal.MaterialExpressionSmoothStep, -1300, 700, const_min=2500.0, const_max=40000.0)
    link(away, far, "Value")
    near_sum = node(unreal.MaterialExpressionAdd, -1200, -150)
    link(small, near_sum, "A", "RGB"); link(mid, near_sum, "B", "RGB")
    far_sum = node(unreal.MaterialExpressionMultiply, -1200, 300, const_b=2.0)
    link(wide, far_sum, "A", "RGB")
    both = node(unreal.MaterialExpressionLinearInterpolate, -1000, 0)          # close up the fine ripples, far off only the broad ones
    link(near_sum, both, "A"); link(far_sum, both, "B"); link(far, both, "Alpha")
    strength = node(unreal.MaterialExpressionScalarParameter, -1000, 250, parameter_name="Ripples", default_value=0.5)
    flat = node(unreal.MaterialExpressionConstant3Vector, -1000, 350, constant=unreal.LinearColor(0.0, 0.0, 2.0, 0.0))
    eased = node(unreal.MaterialExpressionLinearInterpolate, -800, 100)
    link(flat, eased, "A"); link(both, eased, "B"); link(strength, eased, "Alpha")
    normal = node(unreal.MaterialExpressionNormalize, -600, 100)
    link(eased, normal, "VectorInput")
    rough = node(unreal.MaterialExpressionLinearInterpolate, -600, 700, const_a=0.06, const_b=0.24)     # distant ripples blur the sun's glare
    link(far, rough, "Alpha")
    specular = node(unreal.MaterialExpressionConstant, -600, 850, r=0.255)     # water reflects 2% head on
    black = node(unreal.MaterialExpressionConstant3Vector, -600, 950, constant=unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
    clear = node(unreal.MaterialExpressionConstant, -600, 1030, r=0.0)          # left alone it is 1: a solid black skin that hides the water below
    for n, prop in ((normal, unreal.MaterialProperty.MP_NORMAL), (rough, unreal.MaterialProperty.MP_ROUGHNESS),
                    (specular, unreal.MaterialProperty.MP_SPECULAR), (clear, unreal.MaterialProperty.MP_OPACITY), (black, unreal.MaterialProperty.MP_BASE_COLOR)):
        if not lib.connect_material_property(n, "", prop):
            bad.append(str(prop))

    out = node(unreal.MaterialExpressionSingleLayerWaterMaterialOutput, -200, 1200)
    pins = [str(p) for p in lib.get_material_expression_input_names(out)]
    unreal.log_warning("WM water pins %s, ripple %s" % (pins, ripple.get_name()))

    def pin(word):
        return next((p for p in pins if word in p.lower()), word)

    _, scatter, absorb, _ = KINDS["river"]
    # Colour parameters are kept in thousandths, since a value this small is hard to read or edit.
    for word, name, value, y in (("scatter", "Scatter", scatter, 1100), ("absorption", "Absorb", absorb, 1300)):
        p = node(unreal.MaterialExpressionVectorParameter, -700, y, parameter_name=name,
                 default_value=unreal.LinearColor(*[v * 1000.0 for v in value], 1.0))
        m = node(unreal.MaterialExpressionMultiply, -450, y, const_b=0.001)
        link(p, m, "A"); link(m, out, pin(word))
    if bad:
        unreal.log_warning("WM could not join: " + ", ".join(bad))
        return False
    lib.recompile_material(mat)
    assets.save_asset(full, False)

    for name, scatter, absorb, ripples in {v[0]: v for v in KINDS.values()}.values():
        path = HOME + "/" + name
        inst = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
            name, HOME, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        lib.set_material_instance_parent(inst, mat)
        lib.set_material_instance_vector_parameter_value(inst, "Scatter", unreal.LinearColor(*[v * 1000.0 for v in scatter], 1.0))
        lib.set_material_instance_vector_parameter_value(inst, "Absorb", unreal.LinearColor(*[v * 1000.0 for v in absorb], 1.0))
        lib.set_material_instance_scalar_parameter_value(inst, "Ripples", ripples)
        lib.update_material_instance(inst)
        assets.save_asset(path, False)
    unreal.log_warning("WM made " + PARENT)
    return True


def get(kind, make=True):
    """The material for this kind of water, or None if it cannot be made."""
    path = HOME + "/" + KINDS[kind][0]
    if not unreal.EditorAssetLibrary.does_asset_exist(path) and not (make and build()):
        return None
    return unreal.load_asset(path)


def build_underwater():
    """M_SR_Underwater: what the player sees with their eye in the water (UDAUnderwaterSubsystem). Things fade into murk with distance."""
    lib, assets = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
    full = HOME + "/M_SR_Underwater"
    if assets.does_asset_exist(full):
        mat = unreal.load_asset(full)
        lib.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_SR_Underwater", HOME, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)

    seen = lib.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -900, 0)
    seen.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    depth = lib.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -900, 300)
    depth.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_SCENE_DEPTH)
    day = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 550)
    day.set_editor_property("parameter_name", "Daylight")
    day.set_editor_property("default_value", 1.0)
    code = lib.create_material_expression(mat, unreal.MaterialExpressionCustom, -450, 0)
    code.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    pins = []
    sea = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 700)
    sea.set_editor_property("parameter_name", "Sea")
    sea.set_editor_property("default_value", 0.0)
    for name in ("Seen", "Depth", "Day", "Sea"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    code.set_editor_property("inputs", pins)
    code.set_editor_property("code", """float far = max(Depth.r, 0.0);
float3 through = exp(-far * lerp(float3(0.0026, 0.0012, 0.0014), float3(0.0011, 0.00036, 0.00028), Sea));     // red goes first
float3 lit = lerp(float3(0.050, 0.150, 0.140), float3(0.030, 0.400, 0.560), Sea);
float3 murk = lerp(float3(0.004, 0.010, 0.014), lit, saturate(Day));
return Seen.rgb * through * lerp(float3(0.72, 0.95, 0.90), float3(0.80, 1.0, 1.0), Sea) + murk * (1.0 - through);""")
    ok = all([lib.connect_material_expressions(seen, "Color", code, "Seen"), lib.connect_material_expressions(depth, "Color", code, "Depth"),
              lib.connect_material_expressions(day, "", code, "Day"), lib.connect_material_expressions(sea, "", code, "Sea"),
              lib.connect_material_property(code, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)])
    lib.recompile_material(mat)
    unreal.log_warning("WM underwater connected=%s save=%s" % (ok, assets.save_asset(full, only_if_is_dirty=False)))
    return ok
