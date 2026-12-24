"""Stage 3 of the world: ground material, foliage, rocks and real houses in /Game/DarkAge/Maps/Lvl_SunderedReach.
Needs (local only, never in git) the packs brought over with scripts/tools/migrate_assets.py: Megascans, the Medieval
Houses Modular Vol 2 kit (and its house maps) and the Medieval Village pine. Run after place_settlements.py, editor
otherwise closed; safe to re-run (it replaces its own "SR_dress_" actors and the grey houses and walls):
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/dress_world.py"
Swap art by editing the tables below. Layout stays in Data/World/sundered_reach_sites.json.
The starting town and its valley are left alone (build_start_town.py dresses them); only their roads are painted here.
"""
import array, json, math, random, struct, sys, zlib
import unreal

ROOT = "D:/Work Station/Projects/UE/DA"
sys.path.insert(0, ROOT + "/scripts/editor")
import beautify_world
import shore
import start_town_layout as start_town
import world_level
MAP = "/Game/DarkAge/Maps/Lvl_SunderedReach"
STAGES = {"ground", "foliage", "houses", "mood"}          # add "houses" to swap the grey boxes and walls for the house kit
MAT_PATH, MAT_NAME = "/Game/DarkAge/World", "M_SR_Ground"
N, SCALE_XY, SCALE_Z = 1009, 800.0, 200.0
HALF = (N - 1) * SCALE_XY / 2.0
PLANTS = "/Game/Megascans/3D_Plants/"
ROCKS = "/Game/Megascans/3D_Assets/"
SURF = "/Game/Megascans/Surfaces/"
CLIFFS = ["/Game/Ancient_Temple/Textures/Cliff/T_Cliff_Rocky_Mud_AlbedoA",
          "/Game/DarkAge/Environment/AncientTemple/Content/Ancient_Temple/Textures/Cliff/T_Cliff_Rocky_Mud_AlbedoA"]
HOUSES = "/Game/Medieval_Environment/Medieval_Houses_Vol2/"

# Grass and ferns are the ready-made ones from the Medieval Houses kit's landscape; Megascans only for low ground cover.
KIT_PLANTS = "/Game/Medieval_Environment/Real_Landscape/Default/Meshes/Plants/"
GRASS = [KIT_PLANTS + "SM_Grass_01", KIT_PLANTS + "SM_Grass_01_Var01", KIT_PLANTS + "SM_Grass_Long_01", KIT_PLANTS + "SM_Grass_Long_01_Var01"]
LOW = [KIT_PLANTS + "SM_Fern_01", PLANTS + "LeafyDandelions/SM_LeafyDandelions_00", PLANTS + "LeafyDandelions/SM_LeafyDandelions_02",
       PLANTS + "GroundCoverA/SM_GroundCover_02", PLANTS + "GroundCoverA/SM_GroundCover_06"]
OAKS = ["/Game/Medieval_Environment/Real_Landscape/Default/Meshes/Trees/SM_White_Oak_01",
        "/Game/Medieval_Environment/Real_Landscape/Default/Meshes/Trees/SM_White_Oak_02"]
PINES = ["/Game/MedievalVillage/Meshes/Scatter/SM_Pine_01"] + ["/Game/PN_interactiveSpruceForest/Meshes/full/low/spruce_full_0%d_low" % n for n in (1, 2, 3)] * 9        # full spruces; the pine is nearly bare, so only a few
BOULDERS = [ROCKS + "IcelandicBoulder/SM_IcelandicBoulder", ROCKS + "MossyRock/SM_MossyRock"]
DMM = "/Game/DarkMedieval/Meshes/"
HOUSE_MAPS = {"small": ["02"], "house": ["01", "02", "03"], "hall": ["04"]}
WALL_MESH = HOUSES + "Meshes/SM_MH_02_Stone_Wall_01"

data = array.array("H")
with open(ROOT + "/Saved/Terrain/sundered_reach.r16", "rb") as f:
    data.fromfile(f, N * N)
plan = json.load(open(ROOT + "/Data/World/sundered_reach_sites.json"))
raw = json.load(open(ROOT + "/Saved/Export/houses_raw.json")) if "houses" in STAGES else {}   # made by export_houses.py
rng = random.Random(plan.get("seed", 1) + 3)


def ground(x, y):
    fi, fj = (x + HALF) / SCALE_XY, (y + HALF) / SCALE_XY
    i, j = max(0, min(N - 2, int(fi))), max(0, min(N - 2, int(fj)))
    a, b = fi - i, fj - j
    h = lambda p, q: (data[q * N + p] - 32768) * SCALE_Z / 128.0
    return h(i, j) * (1 - a) * (1 - b) + h(i + 1, j) * a * (1 - b) + h(i, j + 1) * (1 - a) * b + h(i + 1, j + 1) * a * b


def slope(x, y, d=600.0):
    return math.hypot(ground(x + d, y) - ground(x - d, y), ground(x, y + d) - ground(x, y - d)) / (2 * d)


# ---------------------------------------------------------------- roads
by_id = {s["id"]: s for s in plan["sites"]}
segments = []
for r in plan["roads"]:                  # a road follows its own points if it has them, otherwise it runs straight
    line = r.get("points") or [(by_id[r[k]]["x"], by_id[r[k]]["y"]) for k in ("from", "to")]
    segments += [(p[0], p[1], q[0], q[1]) for p, q in zip(line, line[1:]) if math.dist(p, q) > 1.0
                 and not (start_town.in_zone(*p) and start_town.in_zone(*q))]            # the starting town paints and clears its own
dressed_sites = [s for s in plan["sites"] if not s.get("layout")]
start = (0.0, -80800.0)
BUCKET = 8000.0                          # segments are looked up by grid square; distances asked for must stay under this


def bucketed(items):
    """items: (ax, ay, bx, by, ...) segments -> grid square -> the ones within BUCKET of it."""
    grid = {}
    for item in items:
        ax, ay, bx, by = item[:4]
        for i in range(int((min(ax, bx) - BUCKET) // BUCKET), int((max(ax, bx) + BUCKET) // BUCKET) + 1):
            for j in range(int((min(ay, by) - BUCKET) // BUCKET), int((max(ay, by) + BUCKET) // BUCKET) + 1):
                grid.setdefault((i, j), []).append(item)
    return grid


def off_line(x, y, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy + 1e-6)))
    return math.hypot(x - ax - t * dx, y - ay - t * dy)


road_grid = bucketed(segments)


def near_road(x, y, d):
    return any(off_line(x, y, *s) < d for s in road_grid.get((int(x // BUCKET), int(y // BUCKET)), ()))


# ---------------------------------------------------------------- water (made by shape_world.py): nothing is planted or built in it
water = json.load(open(ROOT + "/Data/World/sundered_reach_water.json"))["bodies"]
river_grid = bucketed([(p[0], p[1], q[0], q[1], max(p[3], q[3])) for b in water if b["kind"] == "river" for p, q in zip(b["points"], b["points"][1:])])
shores = [b["shore"] for b in water if b["kind"] == "lake"]
shores = [(min(p[0] for p in s), min(p[1] for p in s), max(p[0] for p in s), max(p[1] for p in s), s) for s in shores]
pans = [b for b in water if b["kind"] == "pan"]


def wet(x, y, pad=0.0):
    """In a river, lake, salt pan or the sea. pad widens rivers, pans and the box round a lake, not the lake's own shore."""
    if ground(x, y) < 0:
        return True
    if any(off_line(x, y, *s[:4]) < s[4] + pad for s in river_grid.get((int(x // BUCKET), int(y // BUCKET)), ())):
        return True
    if any(abs(x - b["x"]) < b["rx"] + pad and abs(y - b["y"]) < b["ry"] + pad for b in pans):
        return True
    for x0, y0, x1, y1, ring in shores:
        if x0 <= x <= x1 and y0 <= y <= y1:
            inside = False
            for (ax, ay), (bx, by) in zip(ring, ring[1:] + ring[:1]):
                if (ay > y) != (by > y) and x < ax + (bx - ax) * (y - ay) / (by - ay):
                    inside = not inside
            if inside:
                return True
    return False


def in_town(x, y, pad=0.0):
    return any((x - cx) ** 2 + (y - cy) ** 2 < (r + pad) ** 2 for cx, cy, r in footprints)


MASK_N, MASK_REACH = 2048, 2000.0       # road paint mask: pixels per side; how far from a road the distance is stored


def build_road_mask():
    """Red = closeness to a road centre line (1 on it, 0 at MASK_REACH), green = inside a town or city (cobbles),
    blue = the waterside (1 at the water and under it, 0 a metre or so above it)."""
    red, green, blue = bytearray(MASK_N * MASK_N), bytearray(MASK_N * MASK_N), bytearray(MASK_N * MASK_N)
    texel = 2 * HALF / MASK_N

    def pixels(x0, y0, x1, y1):
        for j in range(max(0, int((y0 + HALF) / texel)), min(MASK_N, int((y1 + HALF) / texel) + 2)):
            for i in range(max(0, int((x0 + HALF) / texel)), min(MASK_N, int((x1 + HALF) / texel) + 2)):
                yield j * MASK_N + i, (i + 0.5) * texel - HALF, (j + 0.5) * texel - HALF

    for ax, ay, bx, by in segments:
        dx, dy = bx - ax, by - ay
        length2 = dx * dx + dy * dy + 1e-6
        chunks = int(math.sqrt(length2) / 4000.0) + 1
        for c in range(chunks):
            px, py, qx, qy = ax + dx * c / chunks, ay + dy * c / chunks, ax + dx * (c + 1) / chunks, ay + dy * (c + 1) / chunks
            for k, x, y in pixels(min(px, qx) - MASK_REACH, min(py, qy) - MASK_REACH, max(px, qx) + MASK_REACH, max(py, qy) + MASK_REACH):
                t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / length2))
                v = int(255 * max(0.0, 1.0 - math.hypot(x - ax - t * dx, y - ay - t * dy) / MASK_REACH))
                if v > red[k]:
                    red[k] = v
    # The starting town's roads, trodden yard and ploughed fields (earth), and its cobbled square.
    spots = [start_town.to_world(*p) for _, line in start_town.ROADS.values() for p in line if start_town.in_zone(*start_town.to_world(*p))]
    spots += [start_town.to_world(*p) for p in start_town.WALL]
    for k, x, y in pixels(min(p[0] for p in spots) - 2000, min(p[1] for p in spots) - 2000, max(p[0] for p in spots) + 2000, max(p[1] for p in spots) + 2000):
        if start_town.in_zone(x, y):
            r, d = start_town.to_local(x, y)
            red[k] = max(red[k], int(255 * start_town.bare(r, d)))
            if math.dist((r, d), start_town.SQUARE) < start_town.SQUARE_CLEAR + 3.0 + 5.0 * start_town.noise(r, d, 5.0, 71) and not start_town.in_garden(r, d, 80.0):
                green[k] = 255
    for hx, hy, hr in {c for circles in house_circles.values() for c in circles}:            # trodden earth round every house
        for k, x, y in pixels(hx - hr - 900, hy - hr - 900, hx + hr + 900, hy + hr + 900):
            worn = 1.0 - (math.hypot(x - hx, y - hy) - hr * 0.75) / 700.0 - 0.9 * start_town.noise(x / 100.0, y / 100.0, 9.0, 72)
            red[k] = max(red[k], int(255 * max(0.0, min(1.0, 0.75 + 0.25 * worn)))) if worn > 0.0 else red[k]
    for site in dressed_sites:
        if site["kind"] in ("town", "city", "hold"):
            reach = 6000.0 if site["kind"] == "city" else 4500.0
            for k, x, y in pixels(site["x"] - reach, site["y"] - reach, site["x"] + reach, site["y"] + reach):
                if math.hypot(x - site["x"], y - site["y"]) < reach:
                    green[k] = 255
    shores, n, step = shore.Shores(), start_town.N, start_town.SCALE_XY
    raw = start_town.load_raw(ROOT + "/Saved/Terrain/sundered_reach.r16")
    level = lambda i, j: (raw[j * n + i] - 32768) * start_town.SCALE_Z / 128.0
    for j in range(n - 1):
        for i in range(n - 1):
            corner = [level(i, j), level(i + 1, j), level(i, j + 1), level(i + 1, j + 1)]
            x, y = -HALF + (i + 0.5) * step, -HALF + (j + 0.5) * step
            if start_town.in_zone(x, y):
                water_at = start_town.WATER * 100.0 if start_town.Terrain._water(*start_town.to_local(x, y)) < 14.0 else None
            else:
                spot = shores.at(x, y)
                water_at = spot.z if spot and spot.gap > -1800.0 else 0.0 if spot is None and min(corner) < 150.0 else None
            if water_at is None or min(corner) > water_at + 140.0:
                continue
            for k, px, py in pixels(x - step / 2, y - step / 2, x + step / 2 - texel, y + step / 2 - texel):
                a, b = max(0.0, min(1.0, (px - x) / step + 0.5)), max(0.0, min(1.0, (py - y) / step + 0.5))
                h = (corner[0] * (1 - a) + corner[1] * a) * (1 - b) + (corner[2] * (1 - a) + corner[3] * a) * b
                blue[k] = max(blue[k], int(255 * max(0.0, min(1.0, 1.0 - (h - water_at) / 130.0))))
    rows = bytearray()
    for j in range(MASK_N):
        line = bytearray(MASK_N * 3)
        line[0::3] = red[j * MASK_N:(j + 1) * MASK_N]
        line[1::3] = green[j * MASK_N:(j + 1) * MASK_N]
        line[2::3] = blue[j * MASK_N:(j + 1) * MASK_N]
        rows.append(0)
        rows += line
    chunk = lambda tag, body: struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))
    png = ROOT + "/Saved/Terrain/T_SR_RoadMask.png"
    with open(png, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", MASK_N, MASK_N, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(bytes(rows), 6)) + chunk(b"IEND", b""))
    task = unreal.AssetImportTask()
    for key, value in (("filename", png), ("destination_path", MAT_PATH), ("automated", True), ("replace_existing", True), ("save", True)):
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mask = unreal.load_asset(MAT_PATH + "/T_SR_RoadMask")
    mask.set_editor_property("srgb", False)
    mask.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    mask.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    mask.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    unreal.EditorAssetLibrary.save_asset(MAT_PATH + "/T_SR_RoadMask")
    return mask


# ---------------------------------------------------------------- ground material
def build_material():
    full = MAT_PATH + "/" + MAT_NAME
    road_mask = build_road_mask()
    lib = unreal.MaterialEditingLibrary
    if unreal.EditorAssetLibrary.does_asset_exist(full):        # rebuilt in place, so the landscape keeps its reference
        mat = unreal.load_asset(full)
        lib.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(MAT_NAME, MAT_PATH, unreal.Material, unreal.MaterialFactoryNew())

    def node(cls, x, y, **props):
        n = lib.create_material_expression(mat, cls, x, y)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def link(a, b, pin, out=""):
        lib.connect_material_expressions(a, out, b, pin)

    wp = node(unreal.MaterialExpressionWorldPosition, -1600, 0)
    xy = node(unreal.MaterialExpressionComponentMask, -1450, 0, r=True, g=True, b=False, a=False)
    link(wp, xy, "")

    def uv(size_cm, y):
        d = node(unreal.MaterialExpressionDivide, -1250, y, const_b=size_cm)
        link(xy, d, "A")
        return d

    def tex(path, coords, y, normal=False):
        t = node(unreal.MaterialExpressionTextureSample, -900, y, texture=unreal.load_asset(path))
        t.set_editor_property("sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)      # there are only 16 of its own
        t.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal
                              else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        link(coords, t, "UVs")
        return t

    near, far = uv(400.0, -300), uv(2900.0, 300)
    forest = tex(SURF + "ForestGround/T_ForestGround_A", near, -500)
    moss = tex(SURF + "MossyGround/T_MossyGround_A", near, -250)
    macro = tex(SURF + "MossyGround/T_MossyGround_A", far, 0)        # large-scale patches break up the tiling
    forest_wide = tex(SURF + "ForestGround/T_ForestGround_A", uv(1370.0, -700), -700)        # the same ground at another size
    tint = tex(SURF + "MossyGround/T_MossyGround_A", uv(21000.0, 150), 150)                 # light and dark country, seen from afar
    patch = node(unreal.MaterialExpressionComponentMask, -650, 0, r=False, g=True, b=False, a=False)
    link(macro, patch, "", "RGB")
    sharp = node(unreal.MaterialExpressionSmoothStep, -500, 0, const_min=0.08, const_max=0.22)
    link(patch, sharp, "Value")
    def tone(source, out, drain, colour, y):
        """A texture with some of its own colour taken out and another put in."""
        d = node(unreal.MaterialExpressionDesaturation, -350, y)
        link(source, d, "", out); link(node(unreal.MaterialExpressionConstant, -450, y + 40, r=drain), d, "Fraction")
        m = node(unreal.MaterialExpressionMultiply, -200, y)
        link(d, m, "A"); link(node(unreal.MaterialExpressionConstant3Vector, -350, y + 80, constant=unreal.LinearColor(*colour, 1.0)), m, "B")
        return m

    turf = node(unreal.MaterialExpressionLinearInterpolate, -300, -350)
    mixed = node(unreal.MaterialExpressionLinearInterpolate, -450, -550, const_alpha=0.45)
    link(forest, mixed, "A", "RGB"); link(forest_wide, mixed, "B", "RGB")
    link(mixed, turf, "A"); link(moss, turf, "B", "RGB"); link(sharp, turf, "Alpha")
    green_land = tone(turf, "", 0.25, (0.66, 0.92, 0.50), -450)             # the scans are autumn brown: this is green country
    # The year and the weather, which the game writes into MPC_DA_Sky (DASkyShowComponent): the grass turns, rain darkens it, snow settles.
    sky = unreal.load_asset("/Game/DarkAge/World/Sky/MPC_DA_Sky")
    if sky is None:
        unreal.log_warning("SR no MPC_DA_Sky: run make_sky_assets.py first; the ground will not follow the seasons")

    def from_sky(name, y, usual):
        if sky is None:
            return node(unreal.MaterialExpressionConstant4Vector, -900, y, constant=unreal.LinearColor(*usual)) if isinstance(usual, tuple) else node(unreal.MaterialExpressionConstant, -900, y, r=usual)
        return node(unreal.MaterialExpressionCollectionParameter, -900, y, collection=sky, parameter_name=name)

    seasons, wet_now, snow_now = from_sky("Seasons", 3000, (0.0, 1.0, 0.0, 0.0)), from_sky("Wet", 3500, 0.0), from_sky("Snow", 3600, 0.0)
    turned = None
    for i, look in enumerate(((0.92, 1.12, 0.85), (1.0, 1.0, 1.0), (1.45, 0.95, 0.62), (1.05, 0.86, 0.80))):          # spring, summer, autumn, winter
        share = node(unreal.MaterialExpressionComponentMask, -700, 3000 + i * 100, r=i == 0, g=i == 1, b=i == 2, a=i == 3)
        link(seasons, share, "")
        part = node(unreal.MaterialExpressionMultiply, -550, 3000 + i * 100)
        link(share, part, "A"); link(node(unreal.MaterialExpressionConstant3Vector, -700, 3050 + i * 100, constant=unreal.LinearColor(*look, 1.0)), part, "B")
        if turned is None:
            turned = part
        else:
            total = node(unreal.MaterialExpressionAdd, -400, 3000 + i * 100)
            link(turned, total, "A"); link(part, total, "B")
            turned = total
    flat = node(unreal.MaterialExpressionMultiply, -150, -450)
    link(green_land, flat, "A"); link(turned, flat, "B")
    vn = node(unreal.MaterialExpressionVertexNormalWS, -900, 550)
    up = node(unreal.MaterialExpressionComponentMask, -750, 550, r=False, g=False, b=True, a=False)
    link(vn, up, "")
    rocky = node(unreal.MaterialExpressionSmoothStep, -550, 550, const_min=0.93, const_max=0.80)
    link(up, rocky, "Value")
    # Cliffs: rock laid on from the side (along x or y, whichever the slope faces), so it does not smear down steep ground.
    cliff = next((p for p in CLIFFS if unreal.EditorAssetLibrary.does_asset_exist(p) and unreal.load_asset(p)), SURF + "HeavyMud/T_HeavyMud_A")
    unreal.log_warning("SR cliffs use " + cliff)

    away = node(unreal.MaterialExpressionPixelDepth, -900, 2200)
    far_off = node(unreal.MaterialExpressionSmoothStep, -750, 2200, const_min=6000.0, const_max=45000.0)
    link(away, far_off, "Value")

    def side(r, g, y):
        m = node(unreal.MaterialExpressionComponentMask, -1450, y, r=r, g=g, b=True, a=False)
        link(wp, m, "")
        both = []
        for size, drop in ((2100.0, 0), (17300.0, 100)):                # near: detail; far: great slabs, so no grid shows on the hillsides
            d = node(unreal.MaterialExpressionDivide, -1250, y + drop, const_b=size)
            link(m, d, "A")
            both.append(tex(cliff, d, y + drop))
        mix = node(unreal.MaterialExpressionLinearInterpolate, -700, y)
        link(both[0], mix, "A", "RGB"); link(both[1], mix, "B", "RGB"); link(far_off, mix, "Alpha")
        return mix

    facing = node(unreal.MaterialExpressionComponentMask, -750, 650, r=True, g=False, b=False, a=False)
    link(vn, facing, "")
    facing_x = node(unreal.MaterialExpressionAbs, -650, 650)
    link(facing, facing_x, "")
    facing_edge = node(unreal.MaterialExpressionSmoothStep, -550, 650, const_min=0.15, const_max=0.40)
    link(facing_x, facing_edge, "Value")
    rock = node(unreal.MaterialExpressionLinearInterpolate, -650, 300)
    link(side(True, False, 1800), rock, "A"); link(side(False, True, 2000), rock, "B"); link(facing_edge, rock, "Alpha")
    grey = node(unreal.MaterialExpressionDesaturation, -500, 250)
    how_grey = node(unreal.MaterialExpressionConstant, -600, 380, r=0.45)
    link(rock, grey, ""); link(how_grey, grey, "Fraction")
    colour = node(unreal.MaterialExpressionLinearInterpolate, -100, -100)
    link(flat, colour, "A"); link(grey, colour, "B"); link(rocky, colour, "Alpha")
    tint_g = node(unreal.MaterialExpressionComponentMask, -650, 150, r=False, g=True, b=False, a=False)
    link(tint, tint_g, "", "RGB")
    tint_s = node(unreal.MaterialExpressionSmoothStep, -500, 150, const_min=0.05, const_max=0.25)
    link(tint_g, tint_s, "Value")
    shade = node(unreal.MaterialExpressionLinearInterpolate, -350, 150, const_a=0.72, const_b=1.18)
    link(tint_s, shade, "Alpha")
    shaded = node(unreal.MaterialExpressionMultiply, 0, -100)
    link(colour, shaded, "A"); link(shade, shaded, "B")
    # Roads painted over the ground: packed mud in the country, cobbles inside towns, with a ragged edge.
    shift = node(unreal.MaterialExpressionAdd, -1250, 900, const_b=HALF)
    link(xy, shift, "A")
    mask_uv = node(unreal.MaterialExpressionDivide, -1100, 900, const_b=2 * HALF)
    link(shift, mask_uv, "A")
    mask = node(unreal.MaterialExpressionTextureSample, -900, 900, texture=road_mask)
    mask.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    link(mask_uv, mask, "UVs")
    closeness = node(unreal.MaterialExpressionComponentMask, -700, 900, r=True, g=False, b=False, a=False)
    link(mask, closeness, "", "RGB")
    in_town_paint = node(unreal.MaterialExpressionComponentMask, -700, 1050, r=False, g=True, b=False, a=False)
    link(mask, in_town_paint, "", "RGB")
    ragged = tex(SURF + "MossyGround/T_MossyGround_A", uv(700.0, 1200), 1200)
    wobble = node(unreal.MaterialExpressionComponentMask, -700, 1200, r=False, g=True, b=False, a=False)
    link(ragged, wobble, "", "RGB")
    nudge = node(unreal.MaterialExpressionMultiply, -550, 1200, const_b=0.25)
    link(wobble, nudge, "A")
    edge = node(unreal.MaterialExpressionAdd, -400, 950)
    link(closeness, edge, "A"); link(nudge, edge, "B")
    on_road = node(unreal.MaterialExpressionSmoothStep, -250, 950, const_min=0.87, const_max=0.93)
    link(edge, on_road, "Value")
    mud = tex(SURF + "HeavyMud/T_HeavyMud_A", uv(350.0, 1400), 1400)
    cobble_files = [a for a in unreal.EditorAssetLibrary.list_assets(SURF + "Cobblestone") if a.split(".")[0].endswith("_A")]
    cobbles = tex(cobble_files[0].split(".")[0], uv(300.0, 1600), 1600)
    road_colour = node(unreal.MaterialExpressionLinearInterpolate, 0, 1100)
    trodden = tone(mud, "RGB", 0.8, (0.43, 0.39, 0.32), 1300)               # dark, damp earth rather than red sand
    setts = tone(cobbles, "RGB", 0.35, (0.42, 0.41, 0.39), 1700)
    link(trodden, road_colour, "A"); link(setts, road_colour, "B"); link(in_town_paint, road_colour, "Alpha")
    # The waterside: pebbles and wet mud in patches, darkest at the water, with a ragged edge where the grass begins.
    by_water = node(unreal.MaterialExpressionComponentMask, -700, 2500, r=False, g=False, b=True, a=False)
    link(mask, by_water, "", "RGB")
    ragged_wet = node(unreal.MaterialExpressionAdd, -500, 2500)
    link(by_water, ragged_wet, "A"); link(nudge, ragged_wet, "B")
    on_shore = node(unreal.MaterialExpressionSmoothStep, -350, 2500, const_min=0.45, const_max=0.85)
    link(ragged_wet, on_shore, "Value")
    pebbles = tex("/Game/A_Surface_Footstep/Environment_Assets/Textures/T_Ground_Gravel_D", uv(260.0, 2650), 2650)
    muddy = tone(mud, "RGB", 0.85, (0.29, 0.27, 0.22), 2800)
    stony = tone(pebbles, "RGB", 0.4, (0.24, 0.23, 0.20), 2650)
    bank = node(unreal.MaterialExpressionLinearInterpolate, -200, 2700)
    link(muddy, bank, "A"); link(stony, bank, "B"); link(sharp, bank, "Alpha")
    shore_colour = node(unreal.MaterialExpressionLinearInterpolate, 0, 2500)
    link(shaded, shore_colour, "A"); link(bank, shore_colour, "B"); link(on_shore, shore_colour, "Alpha")
    painted = node(unreal.MaterialExpressionLinearInterpolate, 100, -100)
    link(shore_colour, painted, "A"); link(road_colour, painted, "B"); link(on_road, painted, "Alpha")
    soaked = node(unreal.MaterialExpressionLinearInterpolate, 150, 3500, const_a=1.0, const_b=0.58)
    link(wet_now, soaked, "Alpha")
    rained_on = node(unreal.MaterialExpressionMultiply, 300, 0)
    link(painted, rained_on, "A"); link(soaked, rained_on, "B")
    level_ground = node(unreal.MaterialExpressionSmoothStep, -550, 3700, const_min=0.62, const_max=0.88)            # snow slides off the cliffs
    link(up, level_ground, "Value")
    patchy = node(unreal.MaterialExpressionAdd, -550, 3800)                 # and lies in patches as it comes and goes
    link(snow_now, patchy, "A"); link(nudge, patchy, "B")
    settled = node(unreal.MaterialExpressionSmoothStep, -400, 3800, const_min=0.22, const_max=0.75)
    link(patchy, settled, "Value")
    lying = node(unreal.MaterialExpressionMultiply, -250, 3750)
    link(level_ground, lying, "A"); link(settled, lying, "B")
    any_snow = node(unreal.MaterialExpressionSmoothStep, -400, 3950, const_min=0.0, const_max=0.10)
    link(snow_now, any_snow, "Value")
    white = node(unreal.MaterialExpressionMultiply, -100, 3800)
    link(lying, white, "A"); link(any_snow, white, "B")
    snowed_on = node(unreal.MaterialExpressionLinearInterpolate, 450, 0)
    link(rained_on, snowed_on, "A"); link(white, snowed_on, "Alpha")
    link(node(unreal.MaterialExpressionConstant3Vector, 300, 150, constant=unreal.LinearColor(0.72, 0.76, 0.82, 1.0)), snowed_on, "B")
    lib.connect_material_property(snowed_on, "", unreal.MaterialProperty.MP_BASE_COLOR)
    nrm = tex(SURF + "ForestGround/T_ForestGround_N", near, 750, normal=True)
    lib.connect_material_property(nrm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    rough = node(unreal.MaterialExpressionLinearInterpolate, -200, 400, const_a=0.9, const_b=0.66)          # wet ground shines a little
    link(on_shore, rough, "Alpha")
    shiny = node(unreal.MaterialExpressionMultiply, -50, 3500, const_b=0.8)
    link(wet_now, shiny, "A")
    rough_wet = node(unreal.MaterialExpressionLinearInterpolate, 100, 400, const_b=0.35)
    link(rough, rough_wet, "A"); link(shiny, rough_wet, "Alpha")
    lib.connect_material_property(node(unreal.MaterialExpressionConstant, 100, 550, r=0.22), "", unreal.MaterialProperty.MP_SPECULAR)       # soil and grass do not glare
    lib.connect_material_property(rough_wet, "", unreal.MaterialProperty.MP_ROUGHNESS)
    import grow_grass
    grow_grass.add_to(mat, lib)
    import sea_sand
    sea_sand.add_to(mat, lib)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_asset(full)
    return mat


eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not world_level.open_level(MAP):
    raise RuntimeError("SR could not open " + MAP)


def cool_spruces():
    """Our own darker, greener versions of the spruce pack's yellow needles: mesh path -> its materials in slot order."""
    lib, assets, looks = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary, {}
    green = unreal.LinearColor(0.42, 0.66, 0.42, 1.0)
    for path in sorted(set(PINES)):
        mesh = unreal.load_asset(path) if "spruce" in path else None
        if mesh is None:
            continue
        slots = []
        for slot in mesh.get_editor_property("static_materials"):
            source = slot.material_interface
            if source is None:
                slots = []
                break
            name = source.get_path_name().split(".")[0]
            tint = "Tint" if "imposter" in name else "Leaf Tint" if name.endswith(("_leaf", "_branch")) else None
            if tint:
                ours = "MI_SR_" + name.split("/")[-1]
                full = MAT_PATH + "/" + ours
                inst = unreal.load_asset(full) if assets.does_asset_exist(full) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
                    ours, MAT_PATH, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
                lib.set_material_instance_parent(inst, source)
                lib.set_material_instance_vector_parameter_value(inst, tint, green)
                if tint == "Leaf Tint":                              # needles thin out with distance and left the trees bare: keep them
                    keep = inst.get_editor_property("base_property_overrides")
                    keep.set_editor_property("override_opacity_mask_clip_value", True)
                    keep.set_editor_property("opacity_mask_clip_value", 0.08)
                    inst.set_editor_property("base_property_overrides", keep)
                lib.update_material_instance(inst)
                assets.save_asset(full, False)
                name = full
            slots.append(name)
        if slots:
            looks[path] = slots
    unreal.log_warning("SR spruce looks: %d meshes" % len(looks))
    return looks


import oak_looks

TREE_LOOKS = cool_spruces()
TREE_LOOKS.update(oak_looks.looks())
for a in eas.get_all_level_actors():
    label = a.get_actor_label()
    if label.startswith("SR_dress_") or ("houses" in STAGES and label.startswith(("SR_house_", "SR_hall_", "SR_wall_", "SR_tower_", "SR_road_"))):
        eas.destroy_actor(a)

# mesh path -> list of transforms, and per mesh material overrides
batches, mats = {}, {}


HOUSE_CELL = 4000.0
house_circles = {}          # grid cell -> [(x, y, radius)]


def in_house(x, y, pad=0.0):
    ci, cj = int(x // HOUSE_CELL), int(y // HOUSE_CELL)
    return any((x - hx) ** 2 + (y - hy) ** 2 < (hr + pad) ** 2
               for i in (ci - 1, ci, ci + 1) for j in (cj - 1, cj, cj + 1) for hx, hy, hr in house_circles.get((i, j), ()))


walls = []                  # square curtain walls: (centre x, centre y, half side)


def on_wall(x, y, pad=400.0):
    return any(abs(max(abs(x - cx), abs(y - cy)) - r) < pad for cx, cy, r in walls)


def add(path, x, y, z, yaw=0.0, scale=(1, 1, 1), roll=0.0, pitch=0.0, materials=None):
    plant = path.startswith((PLANTS, KIT_PLANTS, ROCKS, DMM, "/Game/Abandoned_Cathedral/Foliage/")) or path in OAKS + PINES
    if plant and (start_town.in_zone(x, y) or in_house(x, y, 100.0) or near_road(x, y, 320.0) or wet(x, y) or on_wall(x, y)):
        return False
    key = (path, tuple(materials or TREE_LOOKS.get(path, ())))
    batches.setdefault(key, []).append(unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(roll, pitch, yaw), unreal.Vector(*scale)))
    return True


# ---------------------------------------------------------------- houses
templates = {}
for name, parts in raw.items():
    kit = [p for p in parts if not p["mesh"].startswith("/Engine/")]
    xs, ys, zs = [p["t"][0] for p in kit], [p["t"][1] for p in kit], [p["t"][2] for p in kit]
    templates[name] = ((min(xs) + max(xs)) / 2.0, (min(ys) + max(ys)) / 2.0, min(zs), kit)


def house(name, x, y, yaw):
    ox, oy, oz, kit = templates[name]
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    # Stand on the lowest ground under the footprint (less a little), so no side hangs in the air on a slope.
    hw = max(abs(p["t"][0] - ox) for p in kit) + 100
    hh = max(abs(p["t"][1] - oy) for p in kit) + 100
    z = min(ground(x + u * hw * c - v * hh * s, y + u * hw * s + v * hh * c) for u in (-1, 0, 1) for v in (-1, 0, 1)) - 20
    for p in kit:
        lx, ly, lz, roll, pitch, pyaw, sx, sy, sz = p["t"]
        dx, dy = lx - ox, ly - oy
        add(p["mesh"].split(".")[0], x + dx * c - dy * s, y + dx * s + dy * c, z + lz - oz, pyaw + yaw, (sx, sy, sz), roll, pitch,
            [m.split(".")[0] for m in p["mats"] if m])


footprints = []
for s in dressed_sites:
    cx, cy, n = s["x"], s["y"], round(s["buildings"] * {"city": 1.7, "town": 1.35, "hold": 1.3}.get(s["kind"], 1.0))
    spacing = {"city": 2050, "town": 2250, "hold": 2350}.get(s["kind"], 2600)
    side = int(math.ceil(math.sqrt(n)))
    # Grid places from the middle outwards, with spare rings for the ones a road runs through.
    cells = sorted(((gi - side / 2.0 + 0.5, gj - side / 2.0 + 0.5) for gi in range(-2, side + 2) for gj in range(-2, side + 2)),
                   key=lambda c: (max(abs(c[0]), abs(c[1])) if s["kind"] in ("hold", "city") else math.hypot(*c), c))      # square inside walls, else round
    placed, spread = 0, 0.0           # spread: how far the outermost house reaches from the middle, along x or y
    for u, v in cells:
        if placed >= n:
            break
        bx, by = cx + u * spacing + rng.uniform(-300, 300), cy + v * spacing + rng.uniform(-300, 300)
        kind = "hall" if placed == 0 and s["kind"] != "hamlet" else ("small" if s["kind"] == "hamlet" else "house")
        name = rng.choice(HOUSE_MAPS[kind])
        yaw = rng.choice((0, 90, 180, 270)) + rng.uniform(-8, 8)
        if "houses" not in STAGES:
            placed += 1
            continue
        ox, oy, _, kit = templates[name]
        reach = math.hypot(max(abs(p["t"][0] - ox) for p in kit), max(abs(p["t"][1] - oy) for p in kit)) + 150
        # road half width, plus room to walk in at a door
        if near_road(bx, by, reach + 350) or in_house(bx, by, reach) or wet(bx, by, reach):
            continue
        house(name, bx, by, yaw)
        house_circles.setdefault((int(bx // HOUSE_CELL), int(by // HOUSE_CELL)), []).append((bx, by, reach))
        spread = max(spread, abs(bx - cx) + reach, abs(by - cy) + reach)
        placed += 1
    if placed < n:
        unreal.log_warning("SR %s: room for %d of %d houses" % (s["id"], placed, n))
    radius = spacing * side / 2.0 + 800
    if s["kind"] in ("hold", "city"):       # houses pushed outwards by a road must still be inside the wall
        radius = max(radius, spread)
    if "houses" in STAGES and s["kind"] in ("city", "town"):               # cottages in the gaps, so there are lanes and not lawns
        ox, oy, _, kit = templates["02"]
        reach = math.hypot(max(abs(p["t"][0] - ox) for p in kit), max(abs(p["t"][1] - oy) for p in kit)) + 60
        more = round(n * 0.45)
        for _ in range(more * 25):
            bx, by = cx + rng.uniform(-1, 1) * (radius - reach), cy + rng.uniform(-1, 1) * (radius - reach)
            if more <= 0:
                break
            if math.dist((bx, by), (cx, cy)) < 2300 or (s["kind"] == "town" and math.dist((bx, by), (cx, cy)) > radius) or near_road(bx, by, reach + 300) or in_house(bx, by, reach) or wet(bx, by, reach):
                continue
            house("02", bx, by, rng.uniform(0, 360))
            house_circles.setdefault((int(bx // HOUSE_CELL), int(by // HOUSE_CELL)), []).append((bx, by, reach))
            more -= 1
    footprints.append((cx, cy, radius))
    if "houses" in STAGES and s["kind"] in ("hold", "city"):   # curtain wall of stone pieces, 4 m each
        r = radius + 900
        walls.append((cx, cy, r))
        wall = unreal.load_asset(WALL_MESH)
        ext = wall.get_bounds().box_extent
        along_x = ext.x >= ext.y
        piece = 2 * max(ext.x, ext.y)
        for edge, yaw in ((0, 0), (1, 90), (2, 180), (3, 270)):
            for t in range(int(2 * r / piece)):
                u = -r + (t + 0.5) * piece
                px, py = [(cx + u, cy - r), (cx + r, cy + u), (cx - u, cy + r), (cx - r, cy - u)][edge]
                if (edge == 0 and abs(u) < 500) or near_road(px, py, 450) or wet(px, py, 200):      # gate gaps
                    continue
                add(WALL_MESH, px, py, ground(px, py) - 60, yaw + (0 if along_x else 90), (1.02, 1.0, 1.8))
        for tx, ty in ((cx - r, cy - r), (cx + r, cy - r), (cx + r, cy + r), (cx - r, cy + r)):
            if near_road(tx, ty, 450):
                continue
            base, half = ground(tx, ty) - 80, piece * 0.75
            for level in range(2):
                for edge, yaw in enumerate((0, 90, 180, 270)):
                    ex_, ey_ = [(0, -half), (half, 0), (0, half), (-half, 0)][edge]
                    add(WALL_MESH, tx + ex_, ty + ey_, base + level * 2 * ext.z * 2.0, yaw + (0 if along_x else 90), (1.55, 1.2, 2.0))

# ---------------------------------------------------------------- walkable area for villagers
# One nav bounds volume per settlement; the mesh itself is built at run time around the player (navigation invoker).
if "houses" in STAGES:
    for s, (cx, cy, r) in zip(dressed_sites, footprints):
        vol = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(cx, cy, ground(cx, cy)))
        vol.set_actor_label("SR_dress_nav")
        half = r + 2500.0
        vol.set_actor_scale3d(unreal.Vector(half / 100.0, half / 100.0, 30.0))       # the default brush is 200 cm a side

# cheap value noise, so trees stand in woods with clearings between them
lattice = {}


def noise(x, y, cell):
    def v(i, j):
        if (i, j) not in lattice:
            lattice[(i, j)] = random.Random(i * 7919 + j * 104729).random()
        return lattice[(i, j)]
    fx, fy = x / cell, y / cell
    i, j = int(math.floor(fx)), int(math.floor(fy))
    a, b = fx - i, fy - j
    a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
    return v(i, j) * (1 - a) * (1 - b) + v(i + 1, j) * a * (1 - b) + v(i, j + 1) * (1 - a) * b + v(i + 1, j + 1) * a * b


# ---------------------------------------------------------------- biomes: trees, bushes, rocks (whole map)
SHRUBS = ["/Game/Abandoned_Cathedral/Foliage/Nanite_Foliage/Bush_1-2/Static_Mesh/SM_Bush_0%d" % n for n in (1, 2)]     # leafy, and still green far off
DEAD_TREES = [DMM + "SM_Tree01_new", DMM + "SM_Tree02_New", DMM + "SM_Tree03_new"]
DRY = [PLANTS + "DryPlant/SM_DryPlant00_V%d" % n for n in (1, 2, 3)] + [PLANTS + "DeadBroomBush/SM_DeadBroomBush_V%d" % n for n in (1, 2, 3)]
FERN = [KIT_PLANTS + "SM_Fern_01", KIT_PLANTS + "SM_Fern_01_Var01"]
ROT = (60000.0, 20000.0, 45000.0)   # centre x, y and radius of the Rootrot patch (matches the mood area below)
# biome -> what grows. woods: share of the ground that is forest; per grid cell: trees in woods, lone trees outside,
# shrubs, undergrowth plants, rocks.  Edit these numbers to make a biome denser or barer.
BIOMES = {
    "mountain":  dict(trees=PINES, woods=0.55, lone=0.06, shrubs=0.10, under=FERN, nunder=0.5, rocks=0.22),
    "heartland": dict(trees=OAKS, woods=0.42, lone=0.07, shrubs=0.30, under=FERN, nunder=0.8, rocks=0.03),
    "moor":      dict(trees=OAKS, woods=0.20, lone=0.05, shrubs=0.55, under=DRY, nunder=0.9, rocks=0.10),
    "steppe":    dict(trees=OAKS, woods=0.08, lone=0.03, shrubs=0.15, under=DRY, nunder=1.6, rocks=0.14),
    "riverside": dict(trees=OAKS, woods=0.30, lone=0.10, shrubs=0.45, under=FERN, nunder=1.4, rocks=0.04),
    "rootrot":   dict(trees=DEAD_TREES, woods=0.60, lone=0.20, shrubs=0.0, under=DRY, nunder=1.2, rocks=0.10),
}


def biome(x, y, z):
    u, v = (x + HALF) / (2 * HALF), (y + HALF) / (2 * HALF)
    if (x - ROT[0]) ** 2 + (y - ROT[1]) ** 2 < ROT[2] ** 2:
        return "rootrot"
    if v > 0.72 or z > 7000:
        return "mountain"
    if z < 900:
        return "riverside"
    if u > 0.65:
        return "steppe"
    if u < 0.35 and v < 0.55:
        return "moor"
    return "heartland"


def place(mesh, x, y, lo, hi, sink):
    k = rng.uniform(lo, hi)
    add(mesh, x, y, ground(x, y) - sink * k, rng.uniform(0, 360), (k, k, k))


landmarks = beautify_world.landmark_circles() + [(x, y, 3000.0) for x, y, _ in beautify_world.Plan().farms]
landmark_grid = {}
for circle in landmarks:
    for i in range(int((circle[0] - circle[2]) // BUCKET), int((circle[0] + circle[2]) // BUCKET) + 1):
        for j in range(int((circle[1] - circle[2]) // BUCKET), int((circle[1] + circle[2]) // BUCKET) + 1):
            landmark_grid.setdefault((i, j), []).append(circle)


def on_landmark(x, y, pad=300.0):
    return any((x - cx) ** 2 + (y - cy) ** 2 < (r + pad) ** 2 for cx, cy, r in landmark_grid.get((int(x // BUCKET), int(y // BUCKET)), ()))


def clear(x, y, road=600, town=300):
    return ground(x, y) > 100 and not on_landmark(x, y) and not start_town.in_zone(x, y) and not in_town(x, y, town) and not near_road(x, y, road) and (x - start[0]) ** 2 + (y - start[1]) ** 2 > 900 ** 2


step = 1600.0
gx = -HALF + 3000
while gx < HALF - 3000:
    gy = -HALF + 3000
    while gy < HALF - 3000:
        cx, cy = gx + rng.uniform(-600, 600), gy + rng.uniform(-600, 600)
        gy += step
        if not clear(cx, cy):
            continue
        b = BIOMES[biome(cx, cy, ground(cx, cy))]
        sl = slope(cx, cy)
        forest = noise(cx, cy, 22000.0) > 1.0 - b["woods"] - 0.12 and sl < 0.6
        if forest or rng.random() < b["lone"]:
            place(rng.choice(b["trees"]), cx, cy, 0.7, 1.4, 25)
        if rng.random() < b["shrubs"]:
            place(rng.choice(SHRUBS), cx + rng.uniform(-700, 700), cy + rng.uniform(-700, 700), 0.6, 1.3, 10)
        n = b["nunder"] * (1.5 if forest else 1.0)
        while n > rng.random():
            n -= 1.0
            x, y = cx + rng.uniform(-750, 750), cy + rng.uniform(-750, 750)
            if not near_road(x, y, 300):
                place(rng.choice(b["under"]), x, y, 0.8, 1.6, 4)
        if rng.random() < b["rocks"] * (3.0 if sl > 0.35 else 1.0):
            big = sl > 0.35 and rng.random() < 0.35
            x, y = cx + rng.uniform(-600, 600), cy + rng.uniform(-600, 600)
            if big:
                place(BOULDERS[0], x, y, 0.8, 2.6, 30)
            else:
                place(BOULDERS[1], x, y, 1.0, 3.0, 8)
    gx += step

# roadside verges: grass and bushes where the player actually walks
for ax, ay, bx, by in segments:
    length = math.hypot(bx - ax, by - ay)
    for t in range(int(length / 180.0)):
        f = (t + rng.random()) * 180.0 / length
        side = rng.choice((-1, 1)) * rng.uniform(360, 1400)
        x = ax + (bx - ax) * f - (by - ay) / length * side
        y = ay + (by - ay) * f + (bx - ax) / length * side
        if ground(x, y) > 0 and not near_road(x, y, 320) and not in_town(x, y):
            place(rng.choice(SHRUBS), x, y, 0.4, 0.8, 8) if rng.random() < 0.04 else place(rng.choice(GRASS), x, y, 0.6, 1.0, 4)


# ---------------------------------------------------------------- grass around the start and every settlement
def meadow(cx, cy, inner, outer, count):
    made = 0
    while made < count:
        made += 1
        r = math.sqrt(rng.uniform(inner * inner, outer * outer))
        a = rng.uniform(0, 2 * math.pi)
        x, y = cx + r * math.cos(a), cy + r * math.sin(a)
        if ground(x, y) < 0 or near_road(x, y, 350) or slope(x, y, 300) > 0.5:
            continue
        clump = noise(x, y, 1800.0)
        k = rng.uniform(0.6, 1.1)
        if clump > 0.45:
            add(rng.choice(GRASS), x, y, ground(x, y) - 4, rng.uniform(0, 360), (k, k, k * 0.8))
        else:
            add(rng.choice(LOW), x, y, ground(x, y) - 2, rng.uniform(0, 360), (k, k, k))


meadow(start[0], start[1], 0, 16000, 40000)
for cx, cy, r in footprints:
    meadow(cx, cy, r * 0.75, r + 9000, 3000)

# ---------------------------------------------------------------- props, lanterns and the night mood (Dark Medieval pack)
DM = "/Game/DarkMedieval/Meshes/"
LAMP = DM + "SM_DM_StreetLamp_01"
PROPS = [DM + n for n in ("SM_DM_Barrel_01", "SM_Wood_Barrel_01", "SM_Crate_01", "SM_Wooden_Crate", "SM_DM_Sack01", "SM_BENCH",
                          "SM_Table01", "SM_WoodCart01", "SM_HorseCart01")]
LANTERNS = {"hamlet": 2, "village": 4, "town": 8, "city": 14, "hold": 6}
lamp_spots = []
MARKET = {"city": 14, "town": 8, "hold": 5}
fit = {}


def stand(key, x, y, z, yaw, size=None):
    """One of the starting town's pieces by the middle of its base, stretched to size (metres) if given."""
    path = start_town.ASSETS[key][0]
    if path not in fit:
        box = unreal.load_asset(path).get_bounds()
        fit[path] = ((box.origin.x, box.origin.y, box.origin.z), (box.box_extent.x, box.box_extent.y, box.box_extent.z))
    o, h = fit[path]
    k = [50.0 * want / max(1.0, have) for want, have in zip(size, h)] if size else (1.0, 1.0, 1.0)
    c, s_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    add(path, x - (o[0] * k[0] * c - o[1] * k[1] * s_), y - (o[0] * k[0] * s_ + o[1] * k[1] * c), z - (o[2] - h[2]) * k[2], yaw, tuple(k))


def stall(x, y, yaw):
    """A market stall: a thatched awning on four posts, a table and the goods."""
    c, s_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    at = lambda a, b: (x + a * c - b * s_, y + a * s_ + b * c)
    z = ground(x, y)
    for a in (-150, 150):
        for b in (-110, 110):
            px, py = at(a, b)
            foot = min(z, ground(px, py)) - 10
            stand("post", px, py, foot, yaw, (0.16, 0.16, (z + 235 - foot) / 100.0))
    stand("awning", x, y, z + 225, yaw, (3.7, 2.9, 0.9))
    stand("table", *at(0, 30), z, yaw)
    for _ in range(rng.randint(2, 4)):
        px, py = at(rng.uniform(-190, 190), rng.choice((-1, 1)) * rng.uniform(150, 210))
        add(rng.choice(PROPS[:5]), px, py, ground(px, py), rng.uniform(0, 360))


if "mood" in STAGES:
    for s, (cx, cy, r) in zip(dressed_sites, footprints):
        for i in range(LANTERNS[s["kind"]]):                      # lamps on a ring round the middle
            a = 2 * math.pi * i / LANTERNS[s["kind"]] + 0.4
            d = min(r * 0.45, 900 + 120 * LANTERNS[s["kind"]])
            x, y = cx + d * math.cos(a), cy + d * math.sin(a)
            if add(LAMP, x, y, ground(x, y), math.degrees(a)):
                lamp_spots.append((x, y, ground(x, y)))
        homes = [c for i in range(int((cx - r) // HOUSE_CELL), int((cx + r) // HOUSE_CELL) + 1) for j in range(int((cy - r) // HOUSE_CELL), int((cy + r) // HOUSE_CELL) + 1)
                 for c in house_circles.get((i, j), ()) if math.dist(c[:2], (cx, cy)) < r * 1.45]
        for hx, hy, hr in homes:                                  # what a household keeps by its wall, a croft fence, a bush or a tree
            for _ in range(rng.randint(1, 4)):
                a = rng.uniform(0, 2 * math.pi)
                x, y = hx + math.cos(a) * (hr + 120), hy + math.sin(a) * (hr + 120)
                if not near_road(x, y, 330):
                    add(rng.choice(PROPS), x, y, ground(x, y) - 3, rng.uniform(0, 360))
            if rng.random() < 0.45:
                far, facing = hr + rng.uniform(150, 350), math.atan2(hy - cy, hx - cx) + rng.uniform(-0.4, 0.4)       # behind the house
                pieces = int(math.radians(170) * far / 212.0)
                for k in range(pieces):
                    a = facing + math.radians(170) * ((k + 0.5) / pieces - 0.5)
                    x, y = hx + math.cos(a) * far, hy + math.sin(a) * far
                    if not (near_road(x, y, 420) or in_house(x, y, 30) or wet(x, y) or on_wall(x, y)):
                        add(DM + "SM_Fence_AA", x, y, ground(x, y) - 8, math.degrees(a) + 90 + rng.uniform(-3, 3))
            a = rng.uniform(0, 2 * math.pi)
            x, y = hx + math.cos(a) * (hr + 330), hy + math.sin(a) * (hr + 330)
            if rng.random() < 0.30 and not near_road(x, y, 700) and not in_house(x, y, 250):
                place(rng.choice(OAKS), x, y, 0.5, 0.95, 20)
            elif rng.random() < 0.6:
                place(rng.choice(SHRUBS), x, y, 0.5, 1.0, 8)
        if s["kind"] in ("city", "town", "hold"):                 # a market round the middle
            stalls = 0
            for ring in (1250, 1900, 2600):
                for i in range(12):
                    a = 2 * math.pi * (i + 0.5 * (ring == 1900)) / 12
                    x, y = cx + math.cos(a) * ring, cy + math.sin(a) * ring
                    if stalls < MARKET[s["kind"]] and not near_road(x, y, 560) and not in_house(x, y, 260) and not wet(x, y, 300):
                        stall(x, y, math.degrees(a) + 90)
                        stalls += 1
        add(DM + "SM_Old_Well_01", cx + 350, cy - 350, ground(cx + 350, cy - 350), rng.uniform(0, 360))
    for x, y, z in lamp_spots:
        lamp = eas.spawn_actor_from_class(unreal.PointLight, unreal.Vector(x, y, z + 320))
        lamp.set_actor_label("SR_dress_lantern")
        lamp.set_editor_property("tags", ["DA.Lantern"])
        c = lamp.point_light_component
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_editor_property("intensity", 0.0)
        c.set_editor_property("attenuation_radius", 1400.0)
        c.set_editor_property("light_color", unreal.Color(r=255, g=166, b=87, a=255))
        c.set_editor_property("cast_shadows", False)
        c.set_editor_property("max_draw_distance", 20000.0)
    mood = eas.spawn_actor_from_class(unreal.load_class(None, "/Script/DA.DAMoodDirector"), unreal.Vector(0, 0, 0))
    mood.set_actor_label("SR_dress_mood")
    area = unreal.DAMoodArea()
    area.center, area.radius = unreal.Vector(60000, 20000, 0), 45000.0     # one Rootrot patch, about 1 km north-east
    mood.set_editor_property("rootrot_areas", [area])

# ---------------------------------------------------------------- the ground, now that the houses' yards are known
material = build_material()
for a in eas.get_all_level_actors():
    if a.get_class().get_name() == "Landscape":
        a.set_editor_property("landscape_material", material)

# ---------------------------------------------------------------- spawn one instanced actor per category
groups = {"houses": [], "trees": [], "rocks": [], "grass": [], "props": [], "shrubs": []}
for key, transforms in batches.items():
    p = key[0]
    g = "grass" if p in GRASS + LOW + FERN + DRY else "rocks" if p.startswith(ROCKS) else "trees" if p in OAKS + PINES + DEAD_TREES else "shrubs" if p in SHRUBS else "props" if p.startswith("/Game/DarkMedieval/") else "houses"
    groups[g].append((key, transforms))
SETTINGS = {"houses": (True, 250000.0), "trees": (True, 250000.0), "rocks": (True, 150000.0), "grass": (False, 9000.0), "props": (True, 40000.0), "shrubs": (False, 40000.0)}
total = 0
for g, items in groups.items():
    actor = eas.spawn_actor_from_class(unreal.load_class(None, "/Script/DA.DAInstancedScatter"), unreal.Vector(0, 0, 0))
    actor.set_actor_label("SR_dress_" + g)
    collision, cull = SETTINGS[g]
    count = 0
    for (path, materials), transforms in items:
        mesh = unreal.load_asset(path)
        if mesh is None:
            unreal.log_warning("SR missing mesh " + path)
            continue
        actor.add_instances(mesh, [unreal.load_asset(m) for m in materials], transforms, collision, cull)
        count += len(transforms)
    total += count
    unreal.log_warning("SR dress %s: %d instances of %d meshes" % (g, count, len(items)))
unreal.log_warning("SR dress total %d" % total)
unreal.log_warning("SR lamp materials %s" % [m.material_interface.get_path_name() if m.material_interface else None for m in unreal.load_asset(LAMP).get_editor_property("static_materials")])
unreal.log_warning("SR save=%s" % world_level.save())
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
unreal.SystemLibrary.quit_editor()
