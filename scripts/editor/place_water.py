"""Fills the Sundered Reach with water: the sea, four lakes, four rivers and the salt pans, from Data/World/sundered_reach_water.json,
with volumes players swim in wherever it can be deep. Everything it makes is labelled "WT_", and it removes its own "WT_" actors
first, so it is safe to re-run. The starting town's river, moat and lake are build_start_town.py's.

Run after deepen_water.py and import_terrain.py, with the editor closed and this file copied to a path WITHOUT spaces:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/place_water.py"
Without the editor, it prints and checks the plan:  python scripts/editor/place_water.py
"""
import collections, json, math, os, sys

ROOT = "D:/Work Station/Projects/UE/DA"
sys.path.insert(0, ROOT + "/scripts/editor")
import shore
import start_town_layout as town

try:
    import unreal
except ImportError:
    unreal = None

MESH = "/Game/WaterMaterials/Meshes/SM_Water_Plane"
MATERIALS = {k: ["/Game/WaterMaterials/Materials/M_%s_Cheaper" % v, "/Game/WaterMaterials/Materials/M_%s" % v]
             for k, v in (("river", "River"), ("lake", "Lake"), ("pan", "Lake"), ("sea", "Ocean"))}
TILE = 1600.0                           # lakes, pans and strips of river, cm
SEA_TILE = 9600.0
RIVER_SPARE = 500.0                     # sheets run on under the bank, so the ground makes the edge and never the sheet
SEA_REACH = 600000.0                    # the sea goes on this far past the edge of the land
SWIM_DEPTH = 1000.0                     # the volumes go this far below the surface
SEA_DEPTH = 3500.0                      # and in the sea below its deepest bed
N, STEP, HALF = town.N, town.SCALE_XY, town.HALF

Tile = collections.namedtuple("Tile", "x y z yaw pitch long wide")      # a flat sheet; pitch in degrees, positive where it climbs along yaw


class Plan:
    def __init__(self, raw, water):
        self.raw, self.sheets, self.swim = raw, {"river": [], "lake": [], "pan": [], "sea": []}, []
        self.shores = shore.Shores(water["bodies"])
        for body in water["bodies"]:
            getattr(self, "_" + body["kind"])(body)

    def height(self, x, y):
        fi, fj = (x + HALF) / STEP, (y + HALF) / STEP
        i, j = max(0, min(N - 2, int(fi))), max(0, min(N - 2, int(fj)))
        a, b = max(0.0, min(1.0, fi - i)), max(0.0, min(1.0, fj - j))
        h = lambda p, q: (self.raw[q * N + p] - 32768) * town.SCALE_Z / 128.0
        return h(i, j) * (1 - a) * (1 - b) + h(i + 1, j) * a * (1 - b) + h(i, j + 1) * (1 - a) * b + h(i + 1, j + 1) * a * b

    def _under(self, x, y, size, z):
        """True where any of the square's ground is below z."""
        return any(self.height(x + a * size / 2, y + b * size / 2) < z for a in (-1, -0.5, 0, 0.5, 1) for b in (-1, -0.5, 0, 0.5, 1))

    def _boxes(self, cells, size, z):
        """The square cells merged into few swimming boxes."""
        left = set(cells)
        while left:
            a, b = min(left, key=lambda t: (t[1], t[0]))
            wide = tall = 1
            while (a + wide, b) in left:
                wide += 1
            while all((a + i, b + tall) in left for i in range(wide)):
                tall += 1
            left -= {(a + i, b + j) for i in range(wide) for j in range(tall)}
            self.swim.append(Tile((a + wide / 2) * size, (b + tall / 2) * size, z, 0.0, 0.0, wide * size, tall * size))

    def _near(self, x, y):
        spot = self.shores.at(x, y)
        return spot is not None and spot.gap > -TILE

    def _lake(self, body):
        ring, z = body["shore"], body["z"]
        xs, ys = [p[0] for p in ring], [p[1] for p in ring]
        cells = []
        for a in range(math.floor(min(xs) / TILE), math.floor(max(xs) / TILE) + 1):
            for b in range(math.floor(min(ys) / TILE), math.floor(max(ys) / TILE) + 1):
                x, y = (a + 0.5) * TILE, (b + 0.5) * TILE
                spots = [(x + p * TILE / 2, y + q * TILE / 2) for p in (-1, 0, 1) for q in (-1, 0, 1)]
                if (any(town.inside(ring, *s) for s in spots) or self._near(x, y)) and self._under(x, y, TILE, z) and not town.in_zone(x, y):
                    cells.append((a, b))
                    self.sheets["lake"].append(Tile(x, y, z, 0.0, 0.0, TILE, TILE))
        self._boxes(cells, TILE, z)

    def _river(self, body):
        points, made = body["points"], 0
        for a, b in zip(points, points[1:]):
            long, half = math.dist(a[:2], b[:2]), (a[3] + b[3]) / 2.0 + RIVER_SPARE
            yaw, pitch = math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])), math.degrees(math.atan2(b[2] - a[2], long))
            x, y, z = (a[0] + b[0]) / 2.0, (a[1] + b[1]) / 2.0, (a[2] + b[2]) / 2.0
            if town.in_zone(x, y, -1500.0):
                continue
            c, s, strips = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), max(1, math.ceil(2 * half / 2000.0))
            wide = 2 * half / strips
            for k in range(strips):
                off = (k + 0.5) * wide - half
                self.sheets["river"].append(Tile(x - s * off, y + c * off, z, yaw, pitch, long * 1.3, wide))     # overlaps, so bends stay closed
            self.swim.append(Tile(x, y, z, yaw, pitch, long * 1.3, 2 * half))

    def _pan(self, body):
        self.sheets["pan"].append(Tile(body["x"], body["y"], body["z"], 0.0, 0.0, 2 * body["rx"], 2 * body["ry"]))      # ankle deep

    def _sea(self, body):
        """Everything below sea level that the edge of the map can reach, and open water beyond the edge."""
        z, low = body["z"], 32768 + body["z"] * 128.0 / town.SCALE_Z
        edge = [k for i in range(N) for k in (i, (N - 1) * N + i, i * N, i * N + N - 1) if self.raw[k] < low]
        seen, queue = set(edge), collections.deque(edge)
        while queue:
            k = queue.popleft()
            i, j = k % N, k // N
            for m, ok in ((k - 1, i > 0), (k + 1, i < N - 1), (k - N, j > 0), (k + N, j < N - 1)):
                if ok and m not in seen and self.raw[m] < low:
                    seen.add(m)
                    queue.append(m)
        self.sea_part = len(seen) / float(N * N)
        cells = set()
        for k in seen:
            x, y = -HALF + (k % N) * STEP, -HALF + (k // N) * STEP
            for p in (-1, 1):
                for q in (-1, 1):
                    cells.add((math.floor((x + p * STEP) / SEA_TILE), math.floor((y + q * STEP) / SEA_TILE)))
        self._boxes(cells, SEA_TILE, z)
        self.sheets["sea"] = [Tile((a + 0.5) * SEA_TILE, (b + 0.5) * SEA_TILE, z, 0.0, 0.0, SEA_TILE, SEA_TILE) for a, b in cells]
        open_side = {side: sum(self.raw[k] < low for k in ks) / float(N) for side, ks in
                     (("w", range(0, N * N, N)), ("e", range(N - 1, N * N, N)), ("n", range((N - 1) * N, N * N)), ("s", range(N)))}
        self.open_side = open_side
        mid, long = HALF + SEA_REACH / 2.0, 2 * HALF + 2 * SEA_REACH
        for side, spot, size in (("w", (-mid, 0), (SEA_REACH, long)), ("e", (mid, 0), (SEA_REACH, long)), ("s", (0, -mid), (2 * HALF, SEA_REACH)), ("n", (0, mid), (2 * HALF, SEA_REACH))):
            if open_side[side] > 0.15:
                self.sheets["sea"].append(Tile(*spot, z, 0.0, 0.0, *size))


def load_plan():
    with open(os.path.join(ROOT, "Data", "World", "sundered_reach_water.json"), encoding="utf-8") as f:
        return Plan(town.load_raw(ROOT + "/Saved/Terrain/sundered_reach.r16"), json.load(f))


def check(plan):
    """Counts and faults of the plan: sheet edges that hang in the air, settlements under water."""
    print({k: len(v) for k, v in plan.sheets.items()}, "swimming volumes", len(plan.swim), "sea covers %.1f%% of the land" % (100 * plan.sea_part), plan.open_side)
    hang = []
    for t in plan.sheets["river"] + plan.sheets["lake"]:
        c, s = math.cos(math.radians(t.yaw)), math.sin(math.radians(t.yaw))
        for side in (-1, 1):
            x, y = t.x - s * side * t.wide / 2, t.y + c * side * t.wide / 2
            if plan.height(x, y) < t.z - 30 and not any(o is not t and covers(o, x - s * side * 60, y + c * side * 60) for o in near(plan, x, y)):
                hang.append((round(x), round(y), round((t.z - plan.height(x, y)) / 100, 1)))
    with open(os.path.join(ROOT, "Data", "World", "sundered_reach_sites.json"), encoding="utf-8") as f:
        sites = json.load(f)["sites"]
    flooded = [s["id"] for s in sites if any(covers(o, s["x"], s["y"]) and o.z > plan.height(s["x"], s["y"]) for o in near(plan, s["x"], s["y"]))]
    print("open sheet edges", len(hang), hang[:12])
    print("settlements under water", flooded)


def covers(t, x, y):
    c, s, dx, dy = math.cos(math.radians(t.yaw)), math.sin(math.radians(t.yaw)), x - t.x, y - t.y
    return abs(dx * c + dy * s) <= t.long / 2 and abs(-dx * s + dy * c) <= t.wide / 2


def near(plan, x, y):
    if not hasattr(plan, "grid"):
        plan.grid = collections.defaultdict(list)
        for kind, tiles in plan.sheets.items():
            for t in tiles:
                r = min(math.hypot(t.long, t.wide) / 2, 20000.0)
                for a in range(math.floor((t.x - r) / 8000), math.floor((t.x + r) / 8000) + 1):
                    for b in range(math.floor((t.y - r) / 8000), math.floor((t.y + r) / 8000) + 1):
                        plan.grid[a, b].append(t)
    return plan.grid.get((math.floor(x / 8000), math.floor(y / 8000)), ())


def build():
    import world_level
    if not world_level.open_level():
        raise RuntimeError("could not open the map")
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith("WT_"):
            eas.destroy_actor(a)

    def spawn(cls, x, y, z, label, rotator=None):
        actor = eas.spawn_actor_from_class(cls, unreal.Vector(x, y, z), rotator or unreal.Rotator(0, 0, 0))
        actor.set_actor_label("WT_" + label)
        return actor

    import water_material
    ours = water_material.build()
    plan, mesh = load_plan(), unreal.load_asset(MESH)
    box = mesh.get_bounds()
    for kind, tiles in plan.sheets.items():
        material = water_material.get(kind, make=False) if ours else None
        material = material or next((m for m in (unreal.load_asset(p) for p in MATERIALS[kind] if unreal.EditorAssetLibrary.does_asset_exist(p)) if m), None)
        if material is None:
            unreal.log_warning("WT no material for " + kind)
        moves = []
        for t in tiles:
            turn = unreal.Rotator(roll=0.0, pitch=t.pitch, yaw=t.yaw)
            scale = unreal.Vector(t.long / (2 * box.box_extent.x), t.wide / (2 * box.box_extent.y), 1.0)
            off = turn.quaternion().rotate_vector(unreal.Vector(box.origin.x * scale.x, box.origin.y * scale.y, box.origin.z))
            moves.append(unreal.Transform(unreal.Vector(t.x - off.x, t.y - off.y, t.z - off.z), turn, scale))
        actor = spawn(unreal.load_class(None, "/Script/DA.DAInstancedScatter"), 0, 0, 0, kind)
        actor.add_instances(mesh, [material] if material else [], moves, False, 0.0)
    for t in plan.swim:
        turn = unreal.Rotator(roll=0.0, pitch=t.pitch, yaw=t.yaw)
        deep = SEA_DEPTH if t.z == 0.0 and t.pitch == 0.0 and t.yaw == 0.0 else SWIM_DEPTH
        volume = spawn(unreal.PhysicsVolume, t.x, t.y, t.z - 5.0 - deep / 2, "swim", turn)
        volume.set_actor_scale3d(unreal.Vector(t.long / 200.0, t.wide / 200.0, deep / 200.0))      # the default brush is 2 m a side
        volume.set_editor_property("water_volume", True)
        volume.set_editor_property("priority", 10)
        volume.set_editor_property("fluid_friction", 0.6)
        volume.set_editor_property("terminal_velocity", 400.0)
    unreal.log_warning("WT %s sheets, %d swimming volumes, save=%s" % ({k: len(v) for k, v in plan.sheets.items()}, len(plan.swim), world_level.save()))


def main():
    if unreal is None:
        check(load_plan())
        return
    build()
    unreal.SystemLibrary.quit_editor()


if __name__ == "__main__":
    main()
