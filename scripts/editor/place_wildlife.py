"""Hunting grounds for /Game/DarkAge/Maps/Lvl_SunderedReach: DAEnemySpawnRegion actors in the open country between the
settlements of Data/World/sundered_reach_sites.json, each using a built-in starter table (no assets needed):
  HuntingGrounds  lowland: deer herds, hares, boar, foxes, the odd bear and wolves
  Uplands         high ground: wolf packs, a few deer, foxes, the odd bear
Safe to re-run: it removes its own "WL_" actors first (place_settlements.py only removes "SR_" ones).
Editor must be CLOSED. Copy this script to a path WITHOUT spaces, set ROOT below, then:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/place_wildlife.py"
Tune with the constants below and re-run; the animals' looks come from Content/DarkAge/Data/CreatureLooks.json.
"""
import array, json, math, random
import unreal

ROOT = "D:/Work Station/Projects/UE/DA"
MAP = "/Game/DarkAge/Maps/Lvl_SunderedReach"
SITES = ROOT + "/Data/World/sundered_reach_sites.json"
R16 = ROOT + "/Saved/Terrain/sundered_reach.r16"
N, SCALE_XY, SCALE_Z = 1009, 800.0, 200.0
HALF = (N - 1) * SCALE_XY / 2.0

REGION_COUNT = 28          # how many hunting grounds
REGION_RADIUS = 4000.0     # cm; animals roam inside this
MIN_FROM_SETTLEMENT = 50000.0   # cm (500 m): wildlife keeps clear of towns
MIN_BETWEEN = 60000.0      # cm between hunting grounds
MAX_SLOPE = 0.35           # rise over run; no cliffs
UPLAND_FRACTION = 0.3      # the highest 30% of candidate ground counts as upland
EDGE_MARGIN = 20000.0      # cm kept clear of the map edge
SEED = 41

data = array.array("H")
with open(R16, "rb") as f:
    data.fromfile(f, N * N)


def ground(x, y):
    fi, fj = (x + HALF) / SCALE_XY, (y + HALF) / SCALE_XY
    i0, j0 = max(0, min(N - 2, int(fi))), max(0, min(N - 2, int(fj)))
    a, b = fi - i0, fj - j0
    h = lambda i, j: (data[j * N + i] - 32768) * SCALE_Z / 128.0
    return (h(i0, j0) * (1 - a) * (1 - b) + h(i0 + 1, j0) * a * (1 - b) + h(i0, j0 + 1) * (1 - a) * b + h(i0 + 1, j0 + 1) * a * b)


def slope(x, y, d=1600.0):
    dzx = ground(x + d, y) - ground(x - d, y)
    dzy = ground(x, y + d) - ground(x, y - d)
    return math.hypot(dzx, dzy) / (2 * d)


with open(SITES) as f:
    sites = json.load(f)["sites"]

rng = random.Random(SEED)
candidates = []
for _ in range(6000):
    x = rng.uniform(-HALF + EDGE_MARGIN, HALF - EDGE_MARGIN)
    y = rng.uniform(-HALF + EDGE_MARGIN, HALF - EDGE_MARGIN)
    nearest = min(sites, key=lambda s: math.hypot(s["x"] - x, s["y"] - y))
    if math.hypot(nearest["x"] - x, nearest["y"] - y) < MIN_FROM_SETTLEMENT or slope(x, y) > MAX_SLOPE:
        continue
    candidates.append((x, y, ground(x, y), nearest["id"]))

heights = sorted(c[2] for c in candidates)
upland_z = heights[int(len(heights) * (1 - UPLAND_FRACTION))] if heights else 0.0

chosen = []
for c in candidates:
    if all(math.hypot(c[0] - o[0], c[1] - o[1]) >= MIN_BETWEEN for o in chosen):
        chosen.append(c)
    if len(chosen) >= REGION_COUNT:
        break

els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
els.load_level(MAP)
for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith("WL_"):
        eas.destroy_actor(a)

counts = {"HuntingGrounds": 0, "Uplands": 0}
for k, (x, y, z, site_id) in enumerate(chosen):
    upland = z >= upland_z
    table = unreal.DAStarterSpawnTable.UPLANDS if upland else unreal.DAStarterSpawnTable.HUNTING_GROUNDS
    actor = eas.spawn_actor_from_class(unreal.DAEnemySpawnRegion, unreal.Vector(x, y, z + 100.0), unreal.Rotator(0, 0, 0))
    kind = "Uplands" if upland else "HuntingGrounds"
    actor.set_actor_label("WL_%s_%02d" % (kind, k))
    # Quests and rumours key off the region name: use the nearest settlement's region.
    actor.set_editor_property("region_name", "Region_%s" % site_id)
    actor.set_editor_property("starter_table", table)
    actor.set_editor_property("use_starter_table_when_empty", True)
    actor.set_editor_property("radius", REGION_RADIUS)
    actor.set_editor_property("layout_seed", SEED + k)
    counts[kind] += 1

unreal.log_warning("WL placed %d hunting grounds (%s), upland above z=%.0f" % (len(chosen), counts, upland_z))
unreal.log_warning("WL save=%s" % els.save_current_level())
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
unreal.SystemLibrary.quit_editor()
