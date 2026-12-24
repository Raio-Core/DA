"""Jetties and fishing spots along the lakes and rivers of /Game/DarkAge/Maps/Lvl_SunderedReach: one by every settlement that has water
near, more on quiet shores. Each has a barrel at its end, which is the fishing spot (DAFishingSpot): use it with a fishing rod in hand.

Everything it makes is labelled "FI_" and it removes its own "FI_" actors first, so it is safe to re-run. Run it last, after
beautify_world.py, with the editor closed and this file copied to a path WITHOUT spaces:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/place_docks.py"
Without the editor, it prints and checks the plan:  python scripts/editor/place_docks.py
"""
import collections, json, math, os, random, sys

ROOT = "D:/Work Station/Projects/UE/DA"
sys.path.insert(0, ROOT + "/scripts/editor")
import shore
import start_town_layout as town

try:
    import unreal
except ImportError:
    unreal = None

SEED = 41
NEAR = 90000.0          # a settlement's jetty is at most this far from its middle
APART = 6000.0          # no two jetties closer than this
QUIET, QUIET_APART, ALONE = 45, 24000.0, 25000.0    # how many, how far apart, how far from a settlement
ROAD_CLEAR = 500.0
FREEBOARD = 45.0        # deck above the water
# metres long, metres wide, water needed at the end (cm)
BIG, SMALL, LONG = (10.0, 2.4, 160.0), (6.0, 1.5, 90.0), (15.0, 2.0, 100.0)       # long: lakes shelve gently
DECK, POST = town.KIT + "Wood_Floor_03", town.KIT + "Wood_Pillar_02"
BARREL, CRATE = town.DARK + "SM_Wood_Barrel_01", town.DARK + "SM_Wooden_Crate"

Jetty = collections.namedtuple("Jetty", "x y yaw z top long wide water place")     # x, y: where it leaves the land. top: of the deck


class Plan:
    def __init__(self):
        self.ground = town.Ground(town.load_raw(ROOT + "/Saved/Terrain/sundered_reach.r16"))
        self.shores = shore.Shores()
        with open(ROOT + "/Data/World/sundered_reach_sites.json", encoding="utf-8") as f:
            data = json.load(f)
        self.sites = data["sites"]
        at = {s["id"]: (s["x"], s["y"]) for s in self.sites}
        self.roads = [(at[r["from"]], at[r["to"]]) for r in data["roads"] if r["from"] in at and r["to"] in at]
        self.square = town.to_world(*town.SQUARE)
        self.spots = [(x, y, ox, oy, "RIVER" if body["kind"] == "river" else "LAKE") for x, y, ox, oy, body in self.shores.walk(700.0)]
        self.town_spots = list(self._town_shore())

    def height(self, x, y):
        return self.ground.height(*town.to_local(x, y)) * 100.0

    def water(self, x, y):
        """(cm into the water, its level); negative on land."""
        r, d = town.to_local(x, y)
        gap = -town.Terrain._water(r, d) * 100.0
        if gap > -5900.0:
            return gap, town.WATER * 100.0
        spot = self.shores.at(x, y)
        return (spot.gap, spot.z) if spot else (-1e9, 0.0)

    def _town_shore(self):
        """Points on the starting town's lake shore, each with the way out of the water."""
        (r, d), size = town.LAKE
        for n in range(90):
            a = 2 * math.pi * n / 90
            out = (math.cos(a), math.sin(a))
            reach = next((m for m in range(int(size * 1.4), 10, -1) if town.Terrain._water(r + out[0] * m, d + out[1] * m) < 0), None)
            if reach:
                x, y = town.to_world(r + out[0] * reach, d + out[1] * reach)
                bx, by = town.to_world(r + out[0] * (reach + 1), d + out[1] * (reach + 1))
                yield x, y, (bx - x) / 100.0, (by - y) / 100.0, "LAKE"

    def road_gap(self, x, y):
        return min(town.nearest([a, b], x, y)[0] for a, b in self.roads)

    def jetty(self, spot, size, place):
        """A jetty from this bit of shore, or None where the bank or the water will not do."""
        x, y, ox, oy, water = spot
        long, wide, deep = size
        z = self.water(x - ox * 300.0, y - oy * 300.0)[1]
        bank = [self.height(x + ox * m + oy * s, y + oy * m - ox * s) for m in (100.0, 250.0) for s in (-120.0, 0.0, 120.0)]
        if min(bank) < z - 25.0 or max(bank) > z + 170.0:
            return None
        end = long * 100.0 - 250.0
        for m in (0.6, 1.0, 1.25):                                          # open water, with room beyond the end
            for s in (-150.0, 150.0):
                px, py = x - ox * end * m + oy * s, y - oy * end * m - ox * s
                if self.water(px, py)[0] < 120.0 or self.height(px, py) > z - (deep if m == 1.0 else 60.0):
                    return None
        if self.road_gap(x, y) < ROAD_CLEAR:
            return None
        sx, sy = x + ox * 250.0, y + oy * 250.0
        return Jetty(sx, sy, math.degrees(math.atan2(-oy, -ox)), z, max(z + FREEBOARD, max(bank[3:]) + 6.0), long, wide, water, place)

    def candidates(self):
        """[(place, [jetties, best first])] for every place that should have one."""
        rng = random.Random(SEED)
        out = [("start_town", [j for size in (BIG, LONG) for s in sorted(self.town_spots, key=lambda s: math.dist(s[:2], self.square)) for j in [self.jetty(s, size, "start_town")] if j])]
        for site in self.sites:
            home = (site["x"], site["y"])
            near = sorted((s for s in self.spots if math.dist(s[:2], home) < NEAR), key=lambda s: math.dist(s[:2], home))
            found = [j for size in (BIG, SMALL, LONG) for s in near for j in [self.jetty(s, size, site["id"])] if j]
            if found:
                out.append((site["id"], found))
        quiet = [s for s in self.spots if all(math.dist(s[:2], (t["x"], t["y"])) > ALONE for t in self.sites)]
        rng.shuffle(quiet)
        out.append(("quiet", [j for s in quiet for j in [self.jetty(s, LONG if s[4] == "LAKE" else SMALL, "quiet")] if j]))
        return out

    def pick(self, clear=lambda j: True):
        """The jetties to build. clear() says whether nothing already stands there."""
        chosen = []
        for place, options in self.candidates():
            left, apart = (QUIET, QUIET_APART) if place == "quiet" else (2 if place == "start_town" else 1, APART)
            for j in options:
                if not left:
                    break
                if all(math.dist(j[:2], o[:2]) > apart for o in chosen) and clear(j):
                    chosen.append(j)
                    left -= 1
        return chosen


def along(j, out, side=0.0):
    c, s = math.cos(math.radians(j.yaw)), math.sin(math.radians(j.yaw))
    return j.x + c * out - s * side, j.y + s * out + c * side


def pieces(plan, j):
    """[(mesh, middle x, y, z, yaw, (long, wide, high))], all in cm."""
    out, long, wide = [], j.long * 100.0, j.wide * 100.0
    rng = random.Random("%d_%d" % (j.x, j.y))
    count = max(2, round(long / 250.0))
    for n in range(count):
        out.append((DECK, *along(j, (n + 0.5) * long / count), j.top - 11.0, j.yaw, (long / count + 2.0, wide, 22.0)))
    for n in range(1, count + 1):
        for side in (-1, 1):
            x, y = along(j, n * long / count - 15.0, side * (wide / 2 + 6.0))
            low, high = plan.height(x, y) - 60.0, j.top + (rng.uniform(55.0, 80.0) if n % 2 == 0 or n == count else -4.0)
            out.append((POST, x, y, (low + high) / 2, j.yaw + rng.uniform(-6, 6), (20.0, 20.0, high - low)))
    if j.wide == BIG[1]:
        out.append((CRATE, *along(j, long * 0.62, wide / 2 - 38.0), j.top + 27.0, j.yaw + 12.0, (62.0, 48.0, 54.0)))
    return out


def fishing(j):
    """Where the barrel stands: (x, y, z of its foot)."""
    return (*along(j, j.long * 100.0 - 45.0, -(j.wide * 50.0 - 40.0)), j.top)


def report(jetties, say):
    kinds = collections.Counter("quiet" if j.place == "quiet" else "home" for j in jetties)
    say("FI %d jetties by settlements, %d on quiet shores (%s), deck %.0f to %.0f cm above the water"
        % (kinds["home"], kinds["quiet"], dict(collections.Counter(j.water for j in jetties)), min(j.top - j.z for j in jetties), max(j.top - j.z for j in jetties)))


def build():
    import world_level
    eas, lib = unreal.get_editor_subsystem(unreal.EditorActorSubsystem), unreal.EditorAssetLibrary
    if not world_level.open_level():
        unreal.log_error("FI could not open the level; nothing changed")
        return
    for a in world_level.actors():
        if a.get_actor_label().startswith("FI_"):
            eas.destroy_actor(a)
    plan, world = Plan(), world_level.world()

    def clear(j):
        for out in (-100.0, 150.0, 400.0, j.long * 100.0):
            x, y = along(j, out)
            hit = unreal.SystemLibrary.sphere_trace_single(world, unreal.Vector(x, y, j.top + 1500.0), unreal.Vector(x, y, j.top + 90.0), 70.0,
                                                           unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
            if hit and hit.to_tuple()[0]:
                return False
        return True

    jetties = plan.pick(clear)
    boxes = {}
    for path in (DECK, POST, CRATE, BARREL):
        mesh = unreal.load_asset(path) if lib.does_asset_exist(path) else None
        if not mesh:
            unreal.log_error("FI missing %s; nothing placed" % path)
            return
        box = mesh.get_bounding_box()
        boxes[path] = (mesh, [(getattr(box.min, k) + getattr(box.max, k)) / 2 for k in "xyz"], [getattr(box.max, k) - getattr(box.min, k) for k in "xyz"])
    moves = collections.defaultdict(list)
    for j in jetties:
        for path, x, y, z, yaw, size in pieces(plan, j):
            _, mid, full = boxes[path]
            k = [size[i] / full[i] for i in range(3)]
            c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
            mx, my = mid[0] * k[0], mid[1] * k[1]
            moves[path].append(unreal.Transform(unreal.Vector(x - mx * c + my * s, y - mx * s - my * c, z - mid[2] * k[2]), unreal.Rotator(roll=0, pitch=0, yaw=yaw), unreal.Vector(*k)))
    wood = eas.spawn_actor_from_class(unreal.load_class(None, "/Script/DA.DAInstancedScatter"), unreal.Vector(0, 0, 0))
    wood.set_actor_label("FI_jetties")
    for path, items in moves.items():
        wood.add_instances(boxes[path][0], [], items, True, 45000.0)
    mesh, mid, full = boxes[BARREL]
    k = 78.0 / full[2]
    for n, j in enumerate(jetties):
        x, y, z = fishing(j)
        spot = eas.spawn_actor_from_class(unreal.DAFishingSpot, unreal.Vector(x - mid[0] * k, y - mid[1] * k, z + (full[2] / 2 - mid[2]) * k), unreal.Rotator(0, 0, 0))
        spot.set_actor_label("FI_%s_%02d" % (j.place, n))
        spot.set_editor_property("water", getattr(unreal.DAFishingWater, j.water))
        spot.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(mesh)
        spot.set_actor_scale3d(unreal.Vector(k, k, k))
    report(jetties, unreal.log_warning)
    unreal.log_warning("FI %d pieces, save=%s" % (sum(map(len, moves.values())), world_level.save()))


if unreal is not None:
    build()
    unreal.SystemLibrary.quit_editor()
elif __name__ == "__main__":
    plan = Plan()
    jetties = plan.pick()
    report(jetties, print)
    print("FI without one: %s" % ", ".join(sorted({s["id"] for s in plan.sites} - {j.place for j in jetties})))
    for j in jetties[:4]:
        print(j)
