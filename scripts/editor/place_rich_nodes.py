"""Seasoned and master gathering nodes for /Game/DarkAge/Maps/Lvl_SunderedReach: small stands of black oak, barrow yew,
deep iron, pale ore, moonwort and mandrake in the open country, far from the settlements of
Data/World/sundered_reach_sites.json. Master stands lie furthest out and each has a pack of beasts (or Rootrot) on it.
Safe to re-run: it removes its own "RN_" actors first and touches nothing else. Run it after place_settlements.py and
whenever the terrain, settlements or water change. The lands, ore deposits, water and starting-town files are used when
they exist (they come with the new terrain); without them any dry, gentle ground far enough out will do.
Editor must be CLOSED. Copy this script to a path WITHOUT spaces, set ROOT below, then:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/place_rich_nodes.py"
To see the plan without Unreal:  python place_rich_nodes.py --plan [project folder]
"""
import array, json, math, os, random, sys

try:
    import unreal
except ImportError:
    unreal = None

ROOT = "D:/Work Station/Projects/UE/DA"
if unreal is None and len(sys.argv) > 2:
    ROOT = sys.argv[2]
MAP = "/Game/DarkAge/Maps/Lvl_SunderedReach"
if unreal is not None:
    sys.path.insert(0, ROOT + "/scripts/editor")
    import world_level
N, SCALE_XY, SCALE_Z = 1009, 800.0, 200.0
HALF = (N - 1) * SCALE_XY / 2.0
SEED = 83
EDGE_MARGIN = 20000.0           # cm kept clear of the map edge
MIN_BETWEEN = 9000.0            # cm between any two stands
MIN_FROM_ROAD = 4000.0          # cm; nobody stumbles on one from the road
STAND_RADIUS = (700.0, 2200.0)  # cm from the middle of a stand to its nodes
MIN_IN_STAND = 500.0            # cm between nodes of one stand
SEASONED_FROM_TOWN, MASTER_FROM_TOWN = 25000.0, 50000.0     # cm: 250 m and 500 m
GUARD_RADIUS = 3000.0

OAKS = "/Game/Medieval_Environment/Real_Landscape/Default/Meshes/Trees/SM_White_Oak_01"
PINE = "/Game/MedievalVillage/Meshes/Scatter/SM_Pine_01"
ROCK = "/Game/Megascans/3D_Assets/MossyRock/SM_MossyRock"
BOULDER = "/Game/Megascans/3D_Assets/IcelandicBoulder/SM_IcelandicBoulder"
CYLINDER, SPHERE = "/Engine/BasicShapes/Cylinder", "/Engine/BasicShapes/Sphere"

# kind (EDAGatherNodeKind): stands, nodes in each, master tier, steepest ground, lands it grows in (biome of
# sundered_reach_lands.json), near an ore deposit, pack mesh and scale, engine shape and scale when the pack is missing.
# Engine shapes are 100 cm across with the origin in the middle. Herbs use a shape: pack ferns have nothing for the
# prompt's sweep to hit.
KINDS = {
    "BLACK_OAK":      dict(stands=12, nodes=4, master=False, slope=0.35, biomes={"rootwood", "heartland", "downs", "moor"}, ore=False,
                           mesh=(OAKS, 1.15), shape=(CYLINDER, (0.9, 0.9, 3.0))),
    "BARROW_YEW":     dict(stands=7, nodes=4, master=True, slope=0.40, biomes={"downs", "moor", "mountain"}, ore=False,
                           mesh=(PINE, 0.8), shape=(CYLINDER, (1.2, 1.2, 2.6))),
    "DEEP_VEIN":      dict(stands=12, nodes=4, master=False, slope=0.60, biomes=set(), ore=True,
                           mesh=(ROCK, 1.0), shape=(SPHERE, (1.6, 1.6, 1.4))),
    "PALE_VEIN":      dict(stands=7, nodes=4, master=True, slope=0.70, biomes={"mountain"}, ore=False,
                           mesh=(BOULDER, 1.0), shape=(SPHERE, (1.4, 1.4, 1.8))),
    "MOONWORT_PATCH": dict(stands=12, nodes=4, master=False, slope=0.30, biomes={"heartland", "downs", "moor", "steppe"}, ore=False,
                           mesh=None, shape=(SPHERE, (0.7, 0.7, 0.4))),
    "MANDRAKE_PATCH": dict(stands=7, nodes=4, master=True, slope=0.30, biomes={"marsh", "rootrot", "rootwood"}, ore=False,
                           mesh=None, shape=(SPHERE, (0.6, 0.6, 0.5))),
}


def load(name, default):
    path = os.path.join(ROOT, "Data", "World", name)
    if not os.path.exists(path):
        return default
    with open(path, encoding="utf-8") as f:
        return json.load(f)


heights = array.array("H")
with open(ROOT + "/Saved/Terrain/sundered_reach.r16", "rb") as f:
    heights.fromfile(f, N * N)
plan = load("sundered_reach_sites.json", None)
lands = load("sundered_reach_lands.json", {"lands": []})["lands"]
deposits = [d for d in load("sundered_reach_resources.json", []) if d["kind"] == "ore"]
water = load("sundered_reach_water.json", {"bodies": []})["bodies"]
keep_out = load("start_town_exclusions.json", {"exclusions": []})["exclusions"]
sites = plan["sites"]
by_id = {s["id"]: s for s in sites}
HAS_SEA = bool(water)           # only the new terrain has its sea level at z = 0


def ground(x, y):
    fi, fj = (x + HALF) / SCALE_XY, (y + HALF) / SCALE_XY
    i, j = max(0, min(N - 2, int(fi))), max(0, min(N - 2, int(fj)))
    a, b = fi - i, fj - j
    h = lambda p, q: (heights[q * N + p] - 32768) * SCALE_Z / 128.0
    return h(i, j) * (1 - a) * (1 - b) + h(i + 1, j) * a * (1 - b) + h(i, j + 1) * (1 - a) * b + h(i + 1, j + 1) * a * b


def slope(x, y, d=800.0):
    return math.hypot(ground(x + d, y) - ground(x - d, y), ground(x, y + d) - ground(x, y - d)) / (2 * d)


def off_line(x, y, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = max(0.0, min(1.0, ((x - a[0]) * dx + (y - a[1]) * dy) / (dx * dx + dy * dy + 1e-6)))
    return math.hypot(x - a[0] - t * dx, y - a[1] - t * dy)


roads = []
for r in plan["roads"]:
    line = r.get("points") or [(by_id[r[k]]["x"], by_id[r[k]]["y"]) for k in ("from", "to") if r[k] in by_id]
    roads += list(zip(line, line[1:]))
rivers = [(p, q, max(p[3], q[3])) for b in water if b["kind"] == "river" for p, q in zip(b["points"], b["points"][1:])]


def wet(x, y, pad):
    if HAS_SEA and ground(x, y) < 100.0:
        return True
    if any(off_line(x, y, p, q) < half + pad for p, q, half in rivers):
        return True
    for b in water:
        if b["kind"] == "pan" and abs(x - b["x"]) < b["rx"] + pad and abs(y - b["y"]) < b["ry"] + pad:
            return True
        if b["kind"] == "lake":
            ring, inside = b["shore"], False
            for (ax, ay), (bx, by) in zip(ring, ring[1:] + ring[:1]):
                if (ay > y) != (by > y) and x < ax + (bx - ax) * (y - ay) / (by - ay):
                    inside = not inside
            if inside:
                return True
    return False


def biome(x, y):
    """The land a point lies in: the first match, as the file lists the small lands inside big ones first."""
    for land in lands:
        if ((x - land["x"]) / land["rx"]) ** 2 + ((y - land["y"]) / land["ry"]) ** 2 <= 1.0:
            return land["biome"]
    return None


def nearest_site(x, y):
    return min(sites, key=lambda s: math.hypot(s["x"] - x, s["y"] - y))


def suits(kind, x, y):
    k = KINDS[kind]
    if any(math.hypot(x - e["x"], y - e["y"]) < e["radius"] for e in keep_out):
        return False
    near = nearest_site(x, y)
    if math.hypot(near["x"] - x, near["y"] - y) < (MASTER_FROM_TOWN if k["master"] else SEASONED_FROM_TOWN):
        return False
    if slope(x, y) > k["slope"]:
        return False
    if k["ore"] and deposits:
        if not any(math.hypot(x - d["x"], y - d["y"]) < d["radius"] * 1.5 for d in deposits):
            return False
    elif k["biomes"] and lands and biome(x, y) not in k["biomes"]:
        return False
    return not wet(x, y, 1500.0) and not any(off_line(x, y, p, q) < MIN_FROM_ROAD for p, q in roads)


def spot(rng, kind):
    """A random point to try. Ore stands are drawn round the deposits, which are a small part of the map."""
    if KINDS[kind]["ore"] and deposits:
        d = rng.choice(deposits)
        a, r = rng.uniform(0, 2 * math.pi), d["radius"] * 1.5 * math.sqrt(rng.random())
        return d["x"] + math.cos(a) * r, d["y"] + math.sin(a) * r
    edge = HALF - EDGE_MARGIN
    return rng.uniform(-edge, edge), rng.uniform(-edge, edge)


def make_plan():
    """[(kind, stand number, x, y, [(node x, node y, yaw)])], the same every time for the same data."""
    stands = []
    for kind, k in KINDS.items():
        rng = random.Random("%d_%s" % (SEED, kind))
        placed = 0
        for _ in range(20000):
            if placed == k["stands"]:
                break
            x, y = spot(rng, kind)
            if any(math.hypot(x - s[2], y - s[3]) < MIN_BETWEEN for s in stands) or not suits(kind, x, y):
                continue
            nodes = []
            for _ in range(200):
                if len(nodes) == k["nodes"]:
                    break
                a, r = rng.uniform(0, 2 * math.pi), rng.uniform(*STAND_RADIUS)
                nx, ny = x + math.cos(a) * r, y + math.sin(a) * r
                if all(math.hypot(nx - n[0], ny - n[1]) >= MIN_IN_STAND for n in nodes) and slope(nx, ny) <= k["slope"] * 1.3 and not wet(nx, ny, 300.0):
                    nodes.append((nx, ny, rng.uniform(0, 360)))
            if len(nodes) == k["nodes"]:
                stands.append((kind, placed, x, y, nodes))
                placed += 1
    return stands


def place(stands):
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not world_level.open_level(MAP):
        unreal.log_error("RN could not load %s; nothing placed" % MAP)
        return
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith("RN_"):
            eas.destroy_actor(a)
    library = unreal.EditorAssetLibrary
    count = guards = 0
    for kind, number, x, y, nodes in stands:
        k = KINDS[kind]
        real = k["mesh"] is not None and library.does_asset_exist(k["mesh"][0])
        mesh = unreal.load_asset(k["mesh"][0] if real else k["shape"][0])
        scale = (k["mesh"][1],) * 3 if real else k["shape"][1]
        for n, (nx, ny, yaw) in enumerate(nodes):
            z = ground(nx, ny) + (-10.0 if real else scale[2] * 50.0 - 20.0)
            actor = eas.spawn_actor_from_class(unreal.DAGatherNode, unreal.Vector(nx, ny, z), unreal.Rotator(roll=0, pitch=0, yaw=yaw))
            actor.set_actor_label("RN_%s_%02d_%d" % (kind, number, n))
            actor.set_editor_property("kind", getattr(unreal.DAGatherNodeKind, kind))
            body = actor.get_component_by_class(unreal.StaticMeshComponent)
            body.set_static_mesh(mesh)
            actor.set_actor_scale3d(unreal.Vector(*scale))
            count += 1
        if k["master"]:
            guard = eas.spawn_actor_from_class(unreal.DAEnemySpawnRegion, unreal.Vector(x, y, ground(x, y) + 100.0), unreal.Rotator(0, 0, 0))
            guard.set_actor_label("RN_GUARD_%s_%02d" % (kind, number))
            guard.set_editor_property("region_name", "Region_%s" % nearest_site(x, y)["id"])
            rotten = biome(x, y) in ("rootrot", "rootwood")
            guard.set_editor_property("starter_table", unreal.DAStarterSpawnTable.ROOTROT if rotten else unreal.DAStarterSpawnTable.UPLANDS)
            guard.set_editor_property("use_starter_table_when_empty", True)
            guard.set_editor_property("radius", GUARD_RADIUS)
            guard.set_editor_property("layout_seed", SEED + guards)
            guards += 1
    unreal.log_warning("RN placed %d nodes in %d stands, %d of them guarded" % (count, len(stands), guards))
    unreal.log_warning("RN save=%s" % world_level.save())
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)


result = make_plan()
for name in KINDS:
    mine = [s for s in result if s[0] == name]
    line = "RN %s: %d of %d stands, %d nodes" % (name, len(mine), KINDS[name]["stands"], sum(len(s[4]) for s in mine))
    if unreal is None:
        gaps = [math.hypot(nearest_site(s[2], s[3])["x"] - s[2], nearest_site(s[2], s[3])["y"] - s[3]) / 100.0 for s in mine]
        print(line + (", %.0f to %.0f m from the nearest settlement" % (min(gaps), max(gaps)) if gaps else ""))
    elif len(mine) < KINDS[name]["stands"]:
        unreal.log_warning(line + " (not enough suitable ground)")
if unreal is not None:
    place(result)
    unreal.SystemLibrary.quit_editor()
