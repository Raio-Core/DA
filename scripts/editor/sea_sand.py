"""Pale sand on the beaches and the bed of the Widow Sea, so its clear water shines turquoise in the shallows.

plan() finds the sea (low ground that joins the edge of the map; lakes and rivers keep their mud) and the beach beside it.
build() saves that as T_SR_SeaMask and joins it to the ground material. dress_world.py joins it again when it remakes the ground.
Run in the editor from a path without spaces. It also remakes the water, which this belongs with.
"""
import collections
import os
import struct
import sys
import zlib

try:
    import unreal
    ROOT = os.path.abspath(unreal.SystemLibrary.get_project_directory())
except ImportError:
    unreal = None
    ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts", "editor"))
import start_town_layout as town

HOME, MASK, SAND = "/Game/DarkAge/World", "T_SR_SeaMask", "/Game/WaterMaterials/Textures/T_Sand"
NOTE = "Sea sand"                       # marks our node in the ground material
N, STEP, HALF = town.N, town.SCALE_XY, town.HALF
BEACH_TOP, BEACH_CELLS = 190.0, 9       # sand climbs this high (cm) and this many ground squares inland
SEA_FLOOR = 3500.0                      # swimming volumes in the sea reach below its deepest bed (30 m)


def plan():
    """One byte for every corner of the ground: 255 sea bed, fading up the beach to 0."""
    raw = town.load_raw(ROOT + "/Saved/Terrain/sundered_reach.r16")
    level = [(v - 32768) * town.SCALE_Z / 128.0 for v in raw]
    out = bytearray(N * N)
    queue = collections.deque()
    for i in range(N):
        for k in (i, (N - 1) * N + i, i * N, i * N + N - 1):
            if level[k] < 0.0 and not out[k]:
                out[k] = 255
                queue.append((k, 0))
    seen = bytearray(out)
    while queue:
        k, inland = queue.popleft()
        i, j = k % N, k // N
        for m, ok in ((k - 1, i > 0), (k + 1, i < N - 1), (k - N, j > 0), (k + N, j < N - 1)):
            if not ok:
                continue
            if level[m] < 0.0:                                      # the sea, or a hollow inside a sandbank
                if out[m] != 255:
                    out[m] = 255
                    seen[m] = 1
                    queue.append((m, 0))
            elif not seen[m] and level[m] < BEACH_TOP and inland < BEACH_CELLS:
                seen[m] = 1
                high = 1.0 - max(0.0, level[m]) / BEACH_TOP
                out[m] = int(254 * min(high * 1.6, 1.0) * (1.0 - inland / float(BEACH_CELLS)))
                queue.append((m, inland + 1))
    return out


def save_mask(mask):
    chunk = lambda tag, body: struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))
    rows = b"".join(b"\0" + bytes(mask[j * N:(j + 1) * N]) for j in range(N))
    png = ROOT + "/Saved/Terrain/%s.png" % MASK
    with open(png, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", N, N, 8, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows, 6)) + chunk(b"IEND", b""))
    return png


def add_to(material, lib):
    """Lays the sand over the painted ground, under the rain and the snow. Safe to call twice."""
    if not unreal.EditorAssetLibrary.does_asset_exist(HOME + "/" + MASK) or unreal.load_asset(SAND) is None:
        unreal.log_warning("SS no sea mask or sand; the shore stays muddy")
        return False
    snowed = lib.get_material_property_input_node(material, unreal.MaterialProperty.MP_BASE_COLOR)
    rained = lib.get_inputs_for_material_expression(material, snowed)[0]
    painted = lib.get_inputs_for_material_expression(material, rained)[0]
    if not isinstance(rained, unreal.MaterialExpressionMultiply):
        raise RuntimeError("SS the ground material is not laid out as dress_world.py makes it")
    if painted.get_editor_property("desc") == NOTE:
        return True

    def node(cls, x, y, **props):
        n = lib.create_material_expression(material, cls, x, y)
        for key, value in props.items():
            n.set_editor_property(key, value)
        return n

    bad = []

    def link(a, b, pin, out=""):
        if not lib.connect_material_expressions(a, out, b, pin):
            bad.append("%s.%s" % (type(b).__name__, pin))

    where = node(unreal.MaterialExpressionWorldPosition, -1600, 5000)
    flat = node(unreal.MaterialExpressionComponentMask, -1450, 5000, r=True, g=True, b=False, a=False)
    shift = node(unreal.MaterialExpressionAdd, -1300, 5000, const_b=HALF + STEP / 2.0)      # the middle of the first texel is the first corner
    uv = node(unreal.MaterialExpressionDivide, -1150, 5000, const_b=N * STEP)
    link(where, flat, ""); link(flat, shift, "A"); link(shift, uv, "A")
    mask = node(unreal.MaterialExpressionTextureSample, -950, 5000, texture=unreal.load_asset(HOME + "/" + MASK),
                sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, sampler_source=unreal.SamplerSourceMode.SSM_CLAMP_WORLD_GROUP_SETTINGS)
    link(uv, mask, "UVs")

    def sand(size, y):
        d = node(unreal.MaterialExpressionDivide, -1150, y, const_b=size)
        link(flat, d, "A")
        t = node(unreal.MaterialExpressionTextureSample, -950, y, texture=unreal.load_asset(SAND), sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        link(d, t, "UVs")
        return t

    fine, broad = sand(330.0, 5300), sand(5100.0, 5600)
    # Only the light and dark of the scan is used; the colour is ours: pale coral sand.
    code = node(unreal.MaterialExpressionCustom, -500, 5200, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    pins = []
    for name in ("Mask", "Fine", "Broad"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    code.set_editor_property("inputs", pins)
    code.set_editor_property("code", """float near = dot(Fine.rgb, float3(0.3, 0.6, 0.1)), wide = dot(Broad.rgb, float3(0.3, 0.6, 0.1));
float grain = clamp(0.55 + 0.45 * (near + wide) / 0.60, 0.65, 1.15);
return float4(float3(0.40, 0.345, 0.255) * grain, smoothstep(0.22, 0.62, Mask.r + (near - 0.3) * 0.35));""")
    link(mask, code, "Mask", "RGB"); link(fine, code, "Fine", "RGB"); link(broad, code, "Broad", "RGB")
    colour = node(unreal.MaterialExpressionComponentMask, -300, 5150, r=True, g=True, b=True, a=False)
    share = node(unreal.MaterialExpressionComponentMask, -300, 5300, r=False, g=False, b=False, a=True)
    link(code, colour, ""); link(code, share, "")
    beach = node(unreal.MaterialExpressionLinearInterpolate, 200, -200, desc=NOTE)
    link(painted, beach, "A"); link(colour, beach, "B"); link(share, beach, "Alpha"); link(beach, rained, "A")
    # Sand is smooth: the forest floor's bumps fade out under it.
    bumps = lib.get_material_property_input_node(material, unreal.MaterialProperty.MP_NORMAL)
    smooth = node(unreal.MaterialExpressionLinearInterpolate, 200, 750)
    most = node(unreal.MaterialExpressionMultiply, 50, 850, const_b=0.85)
    link(bumps, smooth, "A", "RGB"); link(node(unreal.MaterialExpressionConstant3Vector, 50, 780, constant=unreal.LinearColor(0.0, 0.0, 1.0, 0.0)), smooth, "B")
    link(share, most, "A"); link(most, smooth, "Alpha")
    if not lib.connect_material_property(smooth, "", unreal.MaterialProperty.MP_NORMAL):
        bad.append("normal")
    unreal.log_warning("SS sand joined to the ground, problems: %s" % bad)
    return not bad


def deepen(actors):
    """Lets divers reach the sea bed: the sea's swimming volumes grow downwards, their tops stay."""
    done = 0
    for a in actors:
        if not isinstance(a, unreal.PhysicsVolume) or not a.get_actor_label().startswith("WT_swim"):
            continue
        spot, size, turn = a.get_actor_location(), a.get_actor_scale3d(), a.get_actor_rotation()
        top = spot.z + size.z * 100.0
        if abs(top) > 20.0 or abs(turn.pitch) > 0.01 or abs(turn.yaw) > 0.01 or size.z * 200.0 >= SEA_FLOOR - 1.0:
            continue
        a.set_actor_scale3d(unreal.Vector(size.x, size.y, SEA_FLOOR / 200.0))
        a.set_actor_location(unreal.Vector(spot.x, spot.y, top - SEA_FLOOR / 2.0), False, True)
        done += 1
    unreal.log_warning("SS %d sea volumes now reach the bed" % done)
    return done


def build():
    import water_material
    import world_level
    if not world_level.open_level():
        raise RuntimeError("SS could not open the level")
    assets, lib = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
    task = unreal.AssetImportTask()
    for key, value in (("filename", save_mask(plan())), ("destination_path", HOME), ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(HOME + "/" + MASK)
    for key, value in (("srgb", False), ("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE),
                       ("address_x", unreal.TextureAddress.TA_CLAMP), ("address_y", unreal.TextureAddress.TA_CLAMP)):
        texture.set_editor_property(key, value)
    assets.save_asset(HOME + "/" + MASK, only_if_is_dirty=False)
    ground = unreal.load_asset(HOME + "/M_SR_Ground")
    if add_to(ground, lib):
        lib.recompile_material(ground)
        assets.save_asset(HOME + "/M_SR_Ground", only_if_is_dirty=False)
    water_material.build()
    water_material.build_underwater()
    if deepen(world_level.actors()):
        unreal.log_warning("SS save=%s" % world_level.save())


if __name__ == "__main__":
    if unreal is not None:
        build()
        unreal.SystemLibrary.quit_editor()
    else:
        made = plan()
        print("sea %.1f%%, beach %.2f%%" % (100.0 * sum(v == 255 for v in made) / len(made), 100.0 * sum(0 < v < 255 for v in made) / len(made)))
