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
HOUSES = "/Game/Medieval_Environment/Medieval_Houses_Vol2/"

# Grass and ferns are the ready-made ones from the Medieval Houses kit's landscape; Megascans only for low ground cover.
KIT_PLANTS = "/Game/Medieval_Environment/Real_Landscape/Default/Meshes/Plants/"
GRASS = [KIT_PLANTS + "SM_Grass_01", KIT_PLANTS + "SM_Grass_01_Var01", KIT_PLANTS + "SM_Grass_Long_01", KIT_PLANTS + "SM_Grass_Long_01_Var01"]
LOW = [KIT_PLANTS + "SM_Fern_01", PLANTS + "LeafyDandelions/SM_LeafyDandelions_00", PLANTS + "LeafyDandelions/SM_LeafyDandelions_02",
       PLANTS + "GroundCoverA/SM_GroundCover_02", PLANTS + "GroundCoverA/SM_GroundCover_06"]
OAKS = ["/Game/Medieval_Environment/Real_Landscape/Default/Meshes/Trees/SM_White_Oak_01",
        "/Game/Medieval_Environment/Real_Landscape/Default/Meshes/Trees/SM_White_Oak_02"]
PINES = ["/Game/MedievalVillage/Meshes/Scatter/SM_Pine_01"]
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
    """Red = closeness to a road centre line (1 on it, 0 at MASK_REACH), green = inside a town or city (cobbles)."""
    red, green = bytearray(MASK_N * MASK_N), bytearray(MASK_N * MASK_N)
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
    # The starting town's roads, trodden yard and ploughed fields (all earth, no cobbles).
    spots = [start_town.to_world(*p) for _, line in start_town.ROADS.values() for p in line if start_town.in_zone(*start_town.to_world(*p))]
    spots += [start_town.to_world(*p) for p in start_town.WALL]
    for k, x, y in pixels(min(p[0] for p in spots) - 2000, min(p[1] for p in spots) - 2000, max(p[0] for p in spots) + 2000, max(p[1] for p in spots) + 2000):
        if start_town.in_zone(x, y):
            red[k] = max(red[k], int(255 * start_town.dirt(*start_town.to_local(x, y))))
    for site in dressed_sites:
        if site["kind"] in ("town", "city", "hold"):
            reach = 6000.0 if site["kind"] == "city" else 4500.0
            for k, x, y in pixels(site["x"] - reach, site["y"] - reach, site["x"] + reach, site["y"] + reach):
                if math.hypot(x - site["x"], y - site["y"]) < reach:
                    green[k] = 255
    rows = bytearray()
    for j in range(MASK_N):
        line = bytearray(MASK_N * 3)
        line[0::3] = red[j * MASK_N:(j + 1) * MASK_N]
        line[1::3] = green[j * MASK_N:(j + 1) * MASK_N]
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
        t.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal
                              else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        link(coords, t, "UVs")
        return t

    near, far = uv(400.0, -300), uv(2900.0, 300)
    forest = tex(SURF + "ForestGround/T_ForestGround_A", near, -500)
    moss = tex(SURF + "MossyGround/T_MossyGround_A", near, -250)
    macro = tex(SURF + "MossyGround/T_MossyGround_A", far, 0)        # large-scale patches break up the tiling
    steep = tex(SURF + "HeavyMud/T_HeavyMud_A", near, 250)
    patch = node(unreal.MaterialExpressionComponentMask, -650, 0, r=False, g=True, b=False, a=False)
    link(macro, patch, "", "RGB")
    sharp = node(unreal.MaterialExpressionSmoothStep, -500, 0, const_min=0.08, const_max=0.22)
    link(patch, sharp, "Value")
    flat = node(unreal.MaterialExpressionLinearInterpolate, -300, -350)
    link(forest, flat, "A", "RGB"); link(moss, flat, "B", "RGB"); link(sharp, flat, "Alpha")
    vn = node(unreal.MaterialExpressionVertexNormalWS, -900, 550)
    up = node(unreal.MaterialExpressionComponentMask, -750, 550, r=False, g=False, b=True, a=False)
    link(vn, up, "")
    rocky = node(unreal.MaterialExpressionSmoothStep, -550, 550, const_min=0.93, const_max=0.80)
    link(up, rocky, "Value")
    grey = node(unreal.MaterialExpressionDesaturation, -500, 250)
    link(steep, grey, "", "RGB")
    colour = node(unreal.MaterialExpressionLinearInterpolate, -100, -100)
    link(flat, colour, "A"); link(grey, colour, "B"); link(rocky, colour, "Alpha")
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
    link(mud, road_colour, "A", "RGB"); link(cobbles, road_colour, "B", "RGB"); link(in_town_paint, road_colour, "Alpha")
    painted = node(unreal.MaterialExpressionLinearInterpolate, 100, -100)
    link(colour, painted, "A"); link(road_colour, painted, "B"); link(on_road, painted, "Alpha")
    lib.connect_material_property(painted, "", unreal.MaterialProperty.MP_BASE_COLOR)
    nrm = tex(SURF + "ForestGround/T_ForestGround_N", near, 750, normal=True)
    lib.connect_material_property(nrm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    rough = node(unreal.MaterialExpressionConstant, -200, 400, r=0.9)
    lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_asset(full)
    return mat


eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not world_level.open_level(MAP):
    raise RuntimeError("SR could not open " + MAP)
material = build_material()
for a in eas.get_all_level_actors():
    label = a.get_actor_label()
    if label.startswith("SR_dress_") or ("houses" in STAGES and label.startswith(("SR_house_", "SR_hall_", "SR_wall_", "SR_tower_", "SR_road_"))):
        eas.destroy_actor(a)
    elif a.get_class().get_name() == "Landscape":
        a.set_editor_property("landscape_material", material)

# mesh path -> list of transforms, and per mesh material overrides
batches, mats = {}, {}


HOUSE_CELL = 4000.0
house_circles = {}          # grid cell -> [(x, y, radius)]


def in_house(x, y, pad=0.0):
    ci, cj = int(x // HOUSE_CELL), int(y // HOUSE_CELL)
    return any((x - hx) ** 2 + (y - hy) ** 2 < (hr + pad) ** 2
               for i in (ci - 1, ci, ci + 1) for j in (cj - 1, cj, cj + 1) for hx, hy, hr in house_circles.get((i, j), ()))


def add(path, x, y, z, yaw=0.0, scale=(1, 1, 1), roll=0.0, pitch=0.0, materials=None):
    plant = path.startswith((PLANTS, KIT_PLANTS, ROCKS, DMM)) or path in OAKS + PINES
    if plant and (start_town.in_zone(x, y) or in_house(x, y, 100.0) or near_road(x, y, 320.0) or wet(x, y)):
        return False
    key = (path, tuple(materials or ()))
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
    cx, cy, n = s["x"], s["y"], s["buildings"]
    spacing = 2600 if s["kind"] in ("city", "town") else 2800
    side = int(math.ceil(math.sqrt(n)))
    # Grid places from the middle outwards, with spare rings for the ones a road runs through.
    cells = sorted(((gi - side / 2.0 + 0.5, gj - side / 2.0 + 0.5) for gi in range(-2, side + 2) for gj in range(-2, side + 2)),
                   key=lambda c: (max(abs(c[0]), abs(c[1])), c))
    placed = 0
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
        placed += 1
    if placed < n:
        unreal.log_warning("SR %s: room for %d of %d houses" % (s["id"], placed, n))
    radius = spacing * side / 2.0 + 800
    footprints.append((cx, cy, radius))
    if "houses" in STAGES and s["kind"] in ("hold", "city"):   # curtain wall of stone pieces, 4 m each
        r = radius + 900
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
SHRUBS = [DMM + "SM_Tall_Bush_0%d" % n for n in (1, 2, 3, 4)]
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


def clear(x, y, road=600, town=300):
    return ground(x, y) > 100 and not start_town.in_zone(x, y) and not in_town(x, y, town) and not near_road(x, y, road) and (x - start[0]) ** 2 + (y - start[1]) ** 2 > 900 ** 2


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
if "mood" in STAGES:
    for s, (cx, cy, r) in zip(dressed_sites, footprints):
        for i in range(LANTERNS[s["kind"]]):                      # lamps on a ring round the middle
            a = 2 * math.pi * i / LANTERNS[s["kind"]] + 0.4
            d = min(r * 0.45, 900 + 120 * LANTERNS[s["kind"]])
            x, y = cx + d * math.cos(a), cy + d * math.sin(a)
            if add(LAMP, x, y, ground(x, y), math.degrees(a)):
                lamp_spots.append((x, y, ground(x, y)))
        for i in range(s["buildings"] * 2):                       # clutter between the houses
            x, y = cx + rng.uniform(-r, r) * 0.8, cy + rng.uniform(-r, r) * 0.8
            add(rng.choice(PROPS), x, y, ground(x, y), rng.uniform(0, 360))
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
