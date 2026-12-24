"""Barrow chests and buried bells for /Game/DarkAge/Maps/Lvl_SunderedReach. Chests stand in the open country, well away
from the settlements of Data/World/sundered_reach_sites.json; each bell lies in the fields just outside a settlement.
Safe to re-run: it removes its own "TR_" actors first and touches nothing else. New actors get new save IDs, so after a
re-run every chest is full and every bell is back in the ground. Run it after place_settlements.py and whenever the
terrain or settlements change. The water and starting-town files are used when they exist.
Difficulty, contents and refill times are properties of each placed actor (category Treasure).
Editor must be CLOSED. Copy this script to a path WITHOUT spaces, set ROOT below, then:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/place_chests_and_bells.py"
To see the plan without Unreal:  python place_chests_and_bells.py --plan [project folder]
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
SEED = 84

CHEST_COUNT = 24
CHEST_FROM_TOWN = 30000.0       # cm (300 m)
CHEST_BETWEEN = 40000.0         # cm between chests
CHEST_SLOPE = 0.30              # rise over run
BELL_COUNT = 14
BELL_FROM_EDGE = (3000.0, 15000.0)  # cm outside the houses
BELL_SLOPE = 0.20
# cm; roughly how far the houses reach, by the size place_settlements.py builds them.
TOWN_RADIUS = {"hamlet": 3500.0, "village": 5500.0, "town": 8500.0, "hold": 6500.0, "city": 11000.0}
MIN_FROM_ROAD = 2500.0          # cm
EDGE_MARGIN = 20000.0           # cm kept clear of the map edge

# Engine shapes, 100 cm across with the origin in the middle. Swap for pack meshes once some are picked.
CHEST_SHAPE = ("/Engine/BasicShapes/Cube", (1.0, 0.6, 0.6))
BELL_SHAPE = ("/Engine/BasicShapes/Sphere", (1.6, 1.6, 0.8))
BELL_NAMES = ["Old Marget", "The Drowned Tongue", "Saint Osyth's Bell", "Black Harry", "The Widow", "Evensong",
              "Great Aldith", "The Hearth Bell", "Little Wulf", "The Harvest Bell", "Sorrow", "Old Bede",
              "The Ferry Bell", "Long Edith"]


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
water = load("sundered_reach_water.json", {"bodies": []})["bodies"]
keep_out = load("start_town_exclusions.json", {"exclusions": []})["exclusions"]
sites = plan["sites"]
by_id = {s["id"]: s for s in sites}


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


def wet(x, y, pad=1500.0):
    if water and ground(x, y) < 100.0:      # only the new terrain has its sea level at z = 0
        return True
    for b in water:
        if b["kind"] == "river":
            if any(off_line(x, y, p, q) < max(p[3], q[3]) + pad for p, q in zip(b["points"], b["points"][1:])):
                return True
        elif b["kind"] == "pan":
            if abs(x - b["x"]) < b["rx"] + pad and abs(y - b["y"]) < b["ry"] + pad:
                return True
        elif b["kind"] == "lake":
            ring, inside = b["shore"], False
            for p, q in zip(ring, ring[1:] + ring[:1]):
                if (p[1] > y) != (q[1] > y) and x < p[0] + (q[0] - p[0]) * (y - p[1]) / (q[1] - p[1]):
                    inside = not inside
            if inside:
                return True
    return False


def town_gap(x, y):
    return min(math.hypot(s["x"] - x, s["y"] - y) - TOWN_RADIUS.get(s["kind"], 5500.0) for s in sites)


def suits(x, y, steepest):
    edge = HALF - EDGE_MARGIN
    return (abs(x) < edge and abs(y) < edge and slope(x, y) <= steepest
            and not any(math.hypot(x - e["x"], y - e["y"]) < e["radius"] for e in keep_out)
            and not wet(x, y) and not any(off_line(x, y, p[:2], q[:2]) < MIN_FROM_ROAD for p, q in roads))


def make_plan():
    """([(x, y, yaw)] chests, [(x, y, yaw, settlement id)] bells), the same every time for the same data."""
    edge = HALF - EDGE_MARGIN
    rng, chests = random.Random("%d_chest" % SEED), []
    for _ in range(20000):
        if len(chests) == CHEST_COUNT:
            break
        x, y = rng.uniform(-edge, edge), rng.uniform(-edge, edge)
        if town_gap(x, y) >= CHEST_FROM_TOWN and all(math.hypot(x - c[0], y - c[1]) >= CHEST_BETWEEN for c in chests) and suits(x, y, CHEST_SLOPE):
            chests.append((x, y, rng.uniform(0, 360)))
    rng, bells = random.Random("%d_bell" % SEED), []
    order = list(sites)
    rng.shuffle(order)
    for s in order:
        if len(bells) == BELL_COUNT:
            break
        for _ in range(200):
            a, r = rng.uniform(0, 2 * math.pi), TOWN_RADIUS.get(s["kind"], 5500.0) + rng.uniform(*BELL_FROM_EDGE)
            x, y = s["x"] + math.cos(a) * r, s["y"] + math.sin(a) * r
            if town_gap(x, y) >= BELL_FROM_EDGE[0] and suits(x, y, BELL_SLOPE):
                bells.append((x, y, rng.uniform(0, 360), s["id"]))
                break
    return chests, bells


def place(chests, bells):
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not world_level.open_level(MAP):
        unreal.log_error("TR could not load %s; nothing placed" % MAP)
        return
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith("TR_"):
            eas.destroy_actor(a)

    def spawn(actor_class, label, x, y, yaw, shape, sunk):
        path, scale = shape
        z = ground(x, y) + scale[2] * 50.0 - sunk
        actor = eas.spawn_actor_from_class(actor_class, unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=yaw))
        actor.set_actor_label(label)
        actor.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(unreal.load_asset(path))
        actor.set_actor_scale3d(unreal.Vector(*scale))
        return actor

    for n, (x, y, yaw) in enumerate(chests):
        spawn(unreal.DABarrowChest, "TR_Chest_%02d" % n, x, y, yaw, CHEST_SHAPE, 5.0)
    for n, (x, y, yaw, site_id) in enumerate(bells):
        # Half sunk: only a mound shows.
        bell = spawn(unreal.DABuriedBell, "TR_Bell_%s" % site_id, x, y, yaw, BELL_SHAPE, 40.0)
        bell.set_editor_property("bell_name", BELL_NAMES[n % len(BELL_NAMES)])
    unreal.log_warning("TR placed %d chests and %d bells" % (len(chests), len(bells)))
    unreal.log_warning("TR save=%s" % world_level.save())
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)


chest_plan, bell_plan = make_plan()
if unreal is None:
    print("TR chests: %d of %d, bells: %d of %d" % (len(chest_plan), CHEST_COUNT, len(bell_plan), BELL_COUNT))
    for name, spots in (("chests", chest_plan), ("bells", bell_plan)):
        gaps = [town_gap(p[0], p[1]) / 100.0 for p in spots]
        if gaps:
            print("TR %s: %.0f to %.0f m outside the nearest settlement" % (name, min(gaps), max(gaps)))
else:
    place(chest_plan, bell_plan)
    unreal.SystemLibrary.quit_editor()
