"""Grass over the whole of /Game/DarkAge/Maps/Lvl_SunderedReach. The ground grows it around the player as they walk, so the map holds
none of it: a mask with one point for every corner of the landscape says how thick it stands, and the ground material passes that on.

None grows on roads, in or beside water, on cliffs, in the starting town's yards and fields, or within reach of a building's floor.
Run it after everything else that moves houses or roads, with the editor closed and this file copied to a path WITHOUT spaces:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/grow_grass.py"
Without the editor, it prints the plan (buildings are only known in the editor):  python scripts/editor/grow_grass.py
"""
import json, math, os, struct, sys, zlib

ROOT = "D:/Work Station/Projects/UE/DA"
sys.path.insert(0, ROOT + "/scripts/editor")
import shore
import start_town_layout as town

try:
    import unreal
except ImportError:
    unreal = None

HOME, MASK, GRASS = "/Game/DarkAge/World", "T_SR_GrassMask", "LGT_SR_Meadow"
KIT = "/Game/Medieval_Environment/Real_Landscape/Default/Meshes/Plants/SM_"
# mesh, how many on 10 m x 10 m of thick meadow, scale from and to, cm it is drawn to
PLANTS = [("Grass_01", 165.0, 0.85, 1.45, 3800), ("Grass_01_Var01", 165.0, 0.85, 1.45, 3800), ("Grass_Long_01", 32.0, 0.65, 1.10, 5500), ("Grass_Long_01_Var01", 22.0, 0.65, 1.10, 5500)]
TINTS = {"MI_Grass_01": (0.50, 0.68, 0.34), "MI_Grass_01_Var01": (0.44, 0.58, 0.32), "MI_Grass_Long_01": (0.62, 0.72, 0.40)}     # the kit's grass is straw pale beside our ground
N, STEP, HALF = town.N, town.SCALE_XY, town.HALF
CELL = STEP * math.sqrt(2.0)            # grass fades between corners, so a corner this near to something must be bare
ROAD, HOUSE = 330.0, 60.0


def plan(circles=()):
    """One byte for every corner of the ground, 0 bare to 255 thick. circles: (x, y, radius) of what stands on it."""
    raw = town.load_raw(ROOT + "/Saved/Terrain/sundered_reach.r16")
    shores = shore.Shores()
    out = bytearray(b"\xff" * (N * N))
    level = lambda i, j: (raw[max(0, min(N - 1, j)) * N + max(0, min(N - 1, i))] - 32768) * town.SCALE_Z / 128.0
    at = lambda i: i * STEP - HALF

    def near(x0, y0, x1, y1):
        for j in range(max(0, int((y0 + HALF) / STEP)), min(N, int((y1 + HALF) / STEP) + 2)):
            for i in range(max(0, int((x0 + HALF) / STEP)), min(N, int((x1 + HALF) / STEP) + 2)):
                yield j * N + i, at(i), at(j)

    for j in range(N):
        for i in range(N):
            x, y, h = at(i), at(j), level(i, j)
            steep = math.hypot(level(i + 1, j) - level(i - 1, j), level(i, j + 1) - level(i, j - 1)) / (2 * STEP)
            if h < 120.0 or steep > 0.75:
                out[j * N + i] = 0
                continue
            thick = 0.50 + 0.50 * town.noise(x / 100.0, y / 100.0, 60.0, 91)                       # thick and thin country
            thick *= 1.0 - max(0.0, min(1.0, (steep - 0.45) / 0.30)) * 0.9
            if town.in_zone(x, y):
                r, d = town.to_local(x, y)
                if town.Terrain._water(r, d) < 9.0 or town.bare(r, d) > 0.2 or town.road_gap(r, d) < 7.0 or town.in_plot(r, d, 9.0) or town.in_field(r, d):
                    thick = 0.0
            else:
                spot = shores.at(x, y)
                if spot and spot.gap > -900.0:
                    thick = 0.0
            out[j * N + i] = int(255 * thick)

    with open(ROOT + "/Data/World/sundered_reach_sites.json", encoding="utf-8") as f:
        data = json.load(f)
    home = {s["id"]: (s["x"], s["y"]) for s in data["sites"]}
    for road in data["roads"]:
        line = road.get("points") or [home[road["from"]], home[road["to"]]]
        reach = ROAD + CELL
        for a, b in zip(line, line[1:]):
            parts = max(1, int(math.dist(a[:2], b[:2]) / 4000.0))
            for k in range(parts):
                p, q = [(a[0] + (b[0] - a[0]) * f / parts, a[1] + (b[1] - a[1]) * f / parts) for f in (k, k + 1)]
                for n, x, y in near(min(p[0], q[0]) - reach, min(p[1], q[1]) - reach, max(p[0], q[0]) + reach, max(p[1], q[1]) + reach):
                    if town.nearest([p, q], x, y)[0] < reach:
                        out[n] = 0
    for cx, cy, r in circles:
        reach = r + HOUSE + CELL
        for n, x, y in near(cx - reach, cy - reach, cx + reach, cy + reach):
            if math.hypot(x - cx, y - cy) < reach:
                out[n] = 0
    return out


def add_to(material, lib):
    """Lets the ground material grow the grass. dress_world.py calls it too, so rebuilding the ground keeps the grass."""
    assets = unreal.EditorAssetLibrary
    if not (assets.does_asset_exist(HOME + "/" + MASK) and assets.does_asset_exist(HOME + "/" + GRASS)):
        return False
    node = lambda cls, x, y: lib.create_material_expression(material, cls, x, y)
    where = node(unreal.MaterialExpressionWorldPosition, -1600, 4300)
    flat = node(unreal.MaterialExpressionComponentMask, -1450, 4300)
    for k in "rgba":
        flat.set_editor_property(k, k in "rg")
    shift = node(unreal.MaterialExpressionAdd, -1300, 4300)
    shift.set_editor_property("const_b", HALF + STEP / 2.0)            # the middle of the first texel is the first corner
    uv = node(unreal.MaterialExpressionDivide, -1150, 4300)
    uv.set_editor_property("const_b", N * STEP)
    look = node(unreal.MaterialExpressionTextureSample, -950, 4300)
    look.set_editor_property("texture", unreal.load_asset(HOME + "/" + MASK))
    look.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    look.set_editor_property("sampler_source", unreal.SamplerSourceMode.SSM_CLAMP_WORLD_GROUP_SETTINGS)      # the ground has used up its own
    look.set_editor_property("mip_value_mode", unreal.TextureMipValueMode.TMVM_MIP_LEVEL)
    look.set_editor_property("const_mip_value", 0)
    grow = node(unreal.MaterialExpressionLandscapeGrassOutput, -600, 4300)
    entry = unreal.GrassInput()
    entry.set_editor_property("name", "Meadow")
    entry.set_editor_property("grass_type", unreal.load_asset(HOME + "/" + GRASS))
    grow.set_editor_property("grass_types", [entry])
    joined = [lib.connect_material_expressions(where, "", flat, ""), lib.connect_material_expressions(flat, "", shift, "A"),
              lib.connect_material_expressions(shift, "", uv, "A"), lib.connect_material_expressions(uv, "", look, "UVs"),
              lib.connect_material_expressions(look, "R", grow, "Meadow")]
    unreal.log_warning("GR grass joined to the ground: %s" % joined)
    return all(joined)


def save_mask(mask):
    chunk = lambda tag, body: struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))
    rows = b"".join(b"\0" + bytes(mask[j * N:(j + 1) * N]) for j in range(N))
    png = ROOT + "/Saved/Terrain/%s.png" % MASK
    with open(png, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", N, N, 8, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows, 6)) + chunk(b"IEND", b""))
    return png


def buildings(actors):
    """(x, y, radius) of every piece of scenery that has a floor or stands on the ground, from the level itself."""
    out = set()
    for a in actors:
        label = a.get_actor_label()
        if not isinstance(a, unreal.DAInstancedScatter) or not label.startswith(("SR_dress_houses", "ST_", "BW_farm", "BW_stone", "FI_")):
            continue
        if any(w in label for w in ("tree", "shrub", "grass", "water")):
            continue
        for part in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
            mesh = part.static_mesh
            if mesh is None:
                continue
            box = mesh.get_bounding_box()
            mx, my = (box.min.x + box.max.x) / 2, (box.min.y + box.max.y) / 2
            size = min(1200.0, math.hypot(box.max.x - box.min.x, box.max.y - box.min.y) / 2)
            for n in range(part.get_instance_count()):
                t = part.get_instance_transform(n, True)
                t = t[1] if isinstance(t, tuple) else t
                p, k = unreal.MathLibrary.transform_location(t, unreal.Vector(mx, my, 0)), t.scale3d
                out.add((round(p.x / 100) * 100.0, round(p.y / 100) * 100.0, round(size * max(abs(k.x), abs(k.y)) / 100) * 100.0))
    return out


def build():
    import world_level
    assets, tools, lib = unreal.EditorAssetLibrary, unreal.AssetToolsHelpers.get_asset_tools(), unreal.MaterialEditingLibrary
    if not world_level.open_level():
        unreal.log_error("GR could not open the level; nothing changed")
        return
    circles = buildings(world_level.actors())
    mask = plan(circles)
    unreal.log_warning("GR %d pieces kept clear, %.0f%% of the ground bare" % (len(circles), 100.0 * sum(v == 0 for v in mask) / len(mask)))
    task = unreal.AssetImportTask()
    for key, value in (("filename", save_mask(mask)), ("destination_path", HOME), ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    texture = unreal.load_asset(HOME + "/" + MASK)
    for key, value in (("srgb", False), ("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE), ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS),
                       ("never_stream", True), ("address_x", unreal.TextureAddress.TA_CLAMP), ("address_y", unreal.TextureAddress.TA_CLAMP)):
        texture.set_editor_property(key, value)
    assets.save_asset(HOME + "/" + MASK, only_if_is_dirty=False)

    full = HOME + "/" + GRASS
    kind = unreal.load_asset(full) if assets.does_asset_exist(full) else tools.create_asset(GRASS, HOME, unreal.LandscapeGrassType, unreal.LandscapeGrassTypeFactory())
    def green(worn):
        """Our own greener copy of a kit grass material."""
        name = worn.get_name() if worn else ""
        if name not in TINTS:
            return worn
        path = HOME + "/MI_SR_" + name[3:]
        made = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset("MI_SR_" + name[3:], HOME, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        lib.set_material_instance_parent(made, worn)
        lib.set_material_instance_vector_parameter_value(made, "Base_Color_Tint", unreal.LinearColor(*TINTS[name], 1.0))
        assets.save_asset(path, only_if_is_dirty=False)
        return made

    kinds = []
    for name, many, low, high, reach in PLANTS:
        mesh = unreal.load_asset(KIT + name)
        if mesh is None:
            unreal.log_error("GR missing " + KIT + name)
            continue
        v = unreal.GrassVariety()
        span = unreal.FloatInterval()
        span.set_editor_property("min", low); span.set_editor_property("max", high)
        for key, value in (("grass_mesh", mesh), ("override_materials", [green(s.material_interface) for s in mesh.get_editor_property("static_materials")]), ("grass_density", unreal.PerPlatformFloat(many)), ("start_cull_distance", unreal.PerPlatformInt(int(reach * 0.6))),
                           ("end_cull_distance", unreal.PerPlatformInt(reach)), ("scaling", unreal.GrassScaling.UNIFORM), ("scale_x", span), ("random_rotation", True),
                           ("align_to_surface", True), ("use_grid", True), ("placement_jitter", 1.0), ("cast_dynamic_shadow", False), ("cast_contact_shadow", False),
                           ("receives_decals", False), ("use_landscape_lightmap", False), ("instance_world_position_offset_disable_distance", 1800)):
            try:
                v.set_editor_property(key, value)
            except Exception as problem:
                unreal.log_error("GR %s: %s" % (key, problem))
        kinds.append(v)
    kind.set_editor_property("grass_varieties", kinds)
    kind.set_editor_property("enable_density_scaling", True)
    assets.save_asset(full, only_if_is_dirty=False)

    small = 0
    for a in world_level.scatters():                                    # small plants placed before DAInstancedScatter left them out of the light's distance fields
        for part in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
            if part.get_collision_profile_name() == "NoCollision" and part.get_editor_property("affect_distance_field_lighting"):
                part.set_editor_property("affect_distance_field_lighting", False)
                small += 1
    unreal.log_warning("GR %d plant components taken out of the distance fields" % small)
    ground = unreal.load_asset(HOME + "/M_SR_Ground")
    if not any(isinstance(e, unreal.MaterialExpressionLandscapeGrassOutput) for e in _expressions(ground)):
        add_to(ground, lib)
        lib.recompile_material(ground)
        assets.save_asset(HOME + "/M_SR_Ground", only_if_is_dirty=False)
    unreal.log_warning("GR save=%s" % world_level.save())


def _expressions(material):
    """Every node in the material, or none where this engine does not list them."""
    try:
        return unreal.MaterialEditingLibrary.get_material_expressions(material)
    except AttributeError:
        return [e for e in unreal.ObjectIterator(unreal.MaterialExpressionLandscapeGrassOutput) if e.get_outer().get_path_name().startswith(material.get_path_name())]


if __name__ == "__main__":
    if unreal is not None:
        build()
        import water_material
        water_material.build_underwater()
        unreal.SystemLibrary.quit_editor()
    else:
        mask = plan()
        print("GR %.0f%% of the ground bare, mean %.2f" % (100.0 * sum(v == 0 for v in mask) / len(mask), sum(mask) / len(mask) / 255.0))
        save_mask(mask)
