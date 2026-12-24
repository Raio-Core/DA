"""Landmarks, farms and flowers for the Sundered Reach: ruined keeps and chapels at the named places of Discoveries.json, barrows,
cairns and standing stones, windmills, barns, rye and hay by the villages, flower meadows, young conifers and berry bushes.
Everything it makes is labelled "BW_", and it removes its own "BW_" actors first, so it is safe to re-run.

Run last, after dress_world.py (which keeps its trees and rocks out of these places), with this file copied to a path WITHOUT spaces:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/beautify_world.py"
Without the editor, it prints and checks the plan:  python scripts/editor/beautify_world.py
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

N, STEP, HALF = town.N, town.SCALE_XY, town.HALF
CATH = "/Game/Abandoned_Cathedral/Assets/"
MILL = "/Game/Windmills/Meshes/"
FAN = "/Game/Windmills/Blueprints/BP_SpinningWindmillFan"
STONE = "/Game/Megascans/3D_Assets/IcelandicBoulder/SM_IcelandicBoulder"
MOSSY = "/Game/Megascans/3D_Assets/MossyRock/SM_MossyRock"
REEDS = ["/Game/DarkMedieval/Meshes/SM_Reeds0%d" % n for n in (1, 2, 3, 4, 5)]
KEEP_RADIUS = {"Keep": 4200.0, "SunkenChapel": 4200.0, "Lookout": 900.0, "Barrow": 1500.0, "LastKingsGrave": 1600.0, "StandingRing": 2200.0, "Cairn": 500.0}
SETTLED = {"hamlet": 5500.0, "village": 7000.0, "town": 9500.0, "city": 15000.0, "hold": 9000.0}      # a generous reach of the houses and walls, cm
FARMS = {"hamlet": 1, "village": 2, "town": 2}
CULL = {"stone": 300000.0, "farm": 200000.0, "crop": 14000.0, "flowers": 14000.0, "bushes": 16000.0, "reeds": 20000.0}


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f)


def landmark_circles():
    """(x, y, radius) that dress_world.py keeps free of trees and rocks."""
    out = []
    for p in load("Content", "DarkAge", "Data", "Discoveries.json")["Places"]:
        r = KEEP_RADIUS.get(p["Id"][5:], KEEP_RADIUS.get(p["Kind"]))
        if r:
            out.append((p["X"], p["Y"], r))
    return out


class Plan:
    def __init__(self):
        self.raw = town.load_raw(ROOT + "/Saved/Terrain/sundered_reach.r16")
        self.rng = random.Random(20261224)
        self.kits, self.batches, self.fans, self.notes = load("Data", "World", "landmark_kits.json"), collections.defaultdict(list), [], []
        self.sites = load("Data", "World", "sundered_reach_sites.json")
        self._lines()
        self.free = landmark_circles()
        self._places()
        self._farms()
        self._flowers()
        self._shores()

    # ------------------------------------------------------------ the land
    def ground(self, x, y):
        fi, fj = (x + HALF) / STEP, (y + HALF) / STEP
        i, j = max(0, min(N - 2, int(fi))), max(0, min(N - 2, int(fj)))
        a, b, r = fi - i, fj - j, self.raw
        k = j * N + i
        return ((r[k] * (1 - a) + r[k + 1] * a) * (1 - b) + (r[k + N] * (1 - a) + r[k + N + 1] * a) * b - 32768) * town.SCALE_Z / 128.0

    def slope(self, x, y, d=600.0):
        return math.hypot(self.ground(x + d, y) - self.ground(x - d, y), self.ground(x, y + d) - self.ground(x, y - d)) / (2 * d)

    def _lines(self):
        by_id = {s["id"]: s for s in self.sites["sites"]}
        self.grid = collections.defaultdict(list)           # (ax, ay, bx, by, half width) of roads and rivers by 80 m square
        water = load("Data", "World", "sundered_reach_water.json")["bodies"]
        lines = [([(p[0], p[1]) for p in r.get("points") or [(by_id[r[k]]["x"], by_id[r[k]]["y"]) for k in ("from", "to")]], 0.0) for r in self.sites["roads"]]
        lines += [([(p[0], p[1]) for p in b["points"]], max(p[3] for p in b["points"])) for b in water if b["kind"] == "river"]
        lines += [([(p[0], p[1]) for p in b["shore"] + b["shore"][:1]], 300.0) for b in water if b["kind"] == "lake"]
        self.lakes = [[tuple(p) for p in b["shore"]] for b in water if b["kind"] == "lake"]
        self.pans = [b for b in water if b["kind"] == "pan"]
        for line, half in lines:
            for (ax, ay), (bx, by) in zip(line, line[1:]):
                for i in range(int((min(ax, bx) - 8000) // 8000), int((max(ax, bx) + 8000) // 8000) + 1):
                    for j in range(int((min(ay, by) - 8000) // 8000), int((max(ay, by) + 8000) // 8000) + 1):
                        self.grid[i, j].append((ax, ay, bx, by, half))

    def dry(self, x, y, pad):
        """Off roads, water, settlements, the starting town's own ground and the landmarks."""
        if max(abs(x), abs(y)) > HALF - 3000 or self.ground(x, y) < 60 or town.in_zone(x, y):
            return False
        for ax, ay, bx, by, half in self.grid.get((int(x // 8000), int(y // 8000)), ()):
            dx, dy = bx - ax, by - ay
            t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy + 1e-6)))
            if math.hypot(x - ax - t * dx, y - ay - t * dy) < half + pad:
                return False
        return not any(town.inside(l, x, y) for l in self.lakes) and not any(abs(x - b["x"]) < b["rx"] + pad and abs(y - b["y"]) < b["ry"] + pad for b in self.pans)

    # ------------------------------------------------------------ building blocks
    def put(self, group, mesh, x, y, z, yaw=0.0, scale=1.0, roll=0.0, pitch=0.0):
        self.batches[group, mesh].append((x, y, z, roll, pitch, yaw, *(scale if isinstance(scale, tuple) else (scale,) * 3)))

    def scatter(self, group, meshes, x, y, lo, hi, sink=3.0):
        k = self.rng.uniform(lo, hi)
        self.put(group, self.rng.choice(meshes), x, y, self.ground(x, y) - sink * k, self.rng.uniform(0, 360), k)

    def kit(self, group, name, x, y, z, yaw, scale=1.0, standing=None):
        """Puts a kit down. standing(kx, ky) is the height (cm) up to which that part of a ruin still stands."""
        kit, c, s, made = self.kits[name], math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0
        for m, px, py, pz, roll, pitch, turn, sx, sy, sz in kit["parts"]:
            if standing and pz > standing(px, py):
                continue
            self.put(group, kit["meshes"][m], x + (px * c - py * s) * scale, y + (px * s + py * c) * scale, z + pz * scale, turn + yaw, (sx * scale, sy * scale, sz * scale), roll, pitch)
            made += 1
        return made

    def level(self, x, y, reach):
        """Highest and lowest ground under a footprint."""
        hs = [self.ground(x + a * reach / 2, y + b * reach / 2) for a in (-2, -1, 0, 1, 2) for b in (-2, -1, 0, 1, 2) if a * a + b * b < 6]
        return max(hs), min(hs)

    # ------------------------------------------------------------ named places
    def ruin(self, x, y, seed, low, high, drop=0.0):
        """The cathedral, worn down unevenly: some walls to the roof, some to the first course."""
        def standing(px, py):
            return low + (high - low) * town.smooth(0.25, 0.75, town.noise(px / 100.0, py / 100.0, 13.0, seed))
        top, bottom = self.level(x, y, 2600.0)
        z = min(top + 10.0, bottom + 620.0) - drop           # its foundations reach about 8 m down
        yaw = self.rng.choice((0, 90, 180, 270)) + self.rng.uniform(-20, 20)
        made = self.kit("stone", "cathedral", x, y, z, yaw, 1.0, standing)
        for i in range(14):                                   # what fell down
            a, d = self.rng.uniform(0, 2 * math.pi), self.rng.uniform(2300, 3900)
            px, py = x + d * math.cos(a), y + d * math.sin(a)
            self.put("stone", CATH + "debris/Static_Mesh/SM_debris_%d" % self.rng.randint(1, 3), px, py, self.ground(px, py) - 45, self.rng.uniform(0, 360), self.rng.uniform(0.35, 0.8))
        return made, round((top - bottom) / 100, 1)

    def find(self, name):
        """The full path of a cathedral mesh, by its name."""
        if not hasattr(self, "paths"):
            self.paths = {p.split("/")[-1].lower(): p for p in self.kits["cathedral"]["meshes"]}
        return self.paths.get(name.lower())

    def _places(self):
        for p in load("Content", "DarkAge", "Data", "Discoveries.json")["Places"]:
            x, y, key, kind, rng = p["X"], p["Y"], p["Id"][5:], p["Kind"], self.rng
            z = self.ground(x, y)
            if kind == "Keep":
                self.notes.append((key,) + self.ruin(x, y, len(self.notes) + 40, -200.0, 3600.0))
            elif key == "SunkenChapel":
                self.notes.append((key,) + self.ruin(x, y, 77, 900.0, 3800.0, drop=800.0))
            elif kind == "Lookout":                           # the stump of a watchtower beside the lookout's own spot
                a = rng.uniform(0, 2 * math.pi)
                tx, ty = x + 1000 * math.cos(a), y + 1000 * math.sin(a)
                top, bottom = self.level(tx, ty, 380.0)
                self.put("stone", self.find("SM_tower_1"), tx, ty, bottom - 120, math.degrees(a), 1.0)
                for i in range(3):
                    self.put("stone", CATH + "debris/Static_Mesh/SM_debris_%d" % (i + 1), tx + rng.uniform(-700, 700), ty + rng.uniform(-700, 700), self.ground(tx, ty) - 60, rng.uniform(0, 360), 0.5)
            elif kind == "Barrow" or key == "StandingRing":
                count, away, tall = (14, 1500.0, (2.4, 3.6)) if key == "StandingRing" else (11, 950.0, (1.0, 1.7))
                for i in range(count):
                    a = 2 * math.pi * (i + rng.uniform(-0.12, 0.12)) / count
                    sx, sy = x + away * math.cos(a), y + away * math.sin(a)
                    k = rng.uniform(*tall)
                    self.put("stone", MOSSY, sx, sy, self.ground(sx, sy) - 25, math.degrees(a), (0.9, 1.3, k * 1.7), rng.uniform(-7, 7), rng.uniform(-7, 7))
            elif kind == "Cairn":
                for i, (away, up, k) in enumerate([(130, 0, 1.0)] * 6 + [(75, 45, 0.85)] * 4 + [(25, 95, 0.7)] * 2 + [(0, 135, 0.55)]):
                    a = i * 1.1 + rng.uniform(-0.2, 0.2)
                    self.put("stone", MOSSY, x + 260 + away * math.cos(a), y + 200 + away * math.sin(a), self.ground(x + 260, y + 200) - 12 + up, rng.uniform(0, 360), k)

    # ------------------------------------------------------------ farmland
    def _farms(self):
        self.farms, rng = [], self.rng
        all_sites = [(s["x"], s["y"], SETTLED[s["kind"]]) for s in self.sites["sites"]]
        for s in self.sites["sites"]:
            for turn in range(FARMS.get(s["kind"], 0) if not s.get("layout") else 0):
                best = None
                for _ in range(160):
                    a, d = rng.uniform(0, 2 * math.pi), SETTLED[s["kind"]] + rng.uniform(5000, 12000)
                    x, y = s["x"] + d * math.cos(a), s["y"] + d * math.sin(a)
                    if self.slope(x, y, 1800) > 0.09 or not self.dry(x, y, 3300) or any(math.hypot(x - o[0], y - o[1]) < o[2] + 5000 for o in all_sites) \
                            or any(math.hypot(x - o[0], y - o[1]) < o[2] + 3500 for o in self.free) or any(math.hypot(x - o[0], y - o[1]) < 7000 for o in self.farms):
                        continue
                    top, bottom = self.level(x, y, 2000.0)
                    if best is None or top - bottom < best[0]:
                        best = (top - bottom, x, y)
                if best is None:
                    continue
                self._farm(best[1], best[2], rng.uniform(0, 360), turn == 0 and s["kind"] != "hamlet")
        self.farm_circles = [(x, y, 3200.0) for x, y, _ in self.farms]

    def _farm(self, x, y, yaw, mill):
        rng, c, s = self.rng, math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        at = lambda f, r: (x + f * c - r * s, y + f * s + r * c)
        bx, by = at(-1500, 0)
        self.kit("farm", "barn", bx, by, self.level(bx, by, 700.0)[1] - 8, yaw)
        if mill:
            mx, my = at(-900, 2100)
            z, k = self.level(mx, my, 350.0)[1] - 10, 1.6
            self.kit("farm", "windmill", mx, my, z, yaw, k)
            fx, fy, fz, fyaw = self.kits["windmill"]["fan"]
            self.fans.append((mx + (fx * c - fy * s) * k, my + (fx * s + fy * c) * k, z + fz * k, yaw + fyaw, k))
        for i in range(-13, 14):                              # a standing field of rye
            for j in range(-10, 11):
                px, py = at(1100 + i * 105 + rng.uniform(-25, 25), j * 125 + rng.uniform(-25, 25))
                if town.noise(px / 100, py / 100, 9.0, 61) > 0.2:
                    self.scatter("crop", [MILL + "SM_Rye"], px, py, 0.85, 1.15)
        for i in range(9):                                    # hay by the barn
            px, py = at(rng.uniform(-900, -500), rng.uniform(-1700, 1200))
            self.scatter("farm", [MILL + "SM_HayBale01", MILL + "SM_HayBale02"], px, py, 0.8, 1.0, 5)
        for side in (-1, 1):                                  # fences along the field
            for i in range(7):
                px, py = at(-300 + i * 400, side * 1420)
                self.put("farm", MILL + "SM_FencePrefab01", px, py, self.ground(*at(-100 + i * 400, side * 1420)), yaw)
        self.farms.append((x, y, yaw))

    # ------------------------------------------------------------ flowers and bushes
    def _flowers(self):
        rng = self.rng
        flower = lambda *kinds: ["/Game/PN_MeadowFlowers/Meshes/flowerMesh/flower_%02d_%02d" % (k, n) for k in kinds for n in (1, 2, 3, 4)]
        self.beds = [flower(1, 2), flower(4, 5), flower(2, 6), flower(1, 4), flower(5, 6)]
        berries = ["/Game/PN_WildBerries/Meshes/%s/%s_0%d" % (b, b, n) for b in ("Blackberry", "Blueberry", "Raspberry") for n in (3, 4, 5)]
        young = ["/Game/PN_coniferBushes_I/Meshes/%s/%s_0%d" % (b, b, n) for b in ("Spruce", "Pine", "Larch") for n in (5, 6, 7)]
        spots = [(s["x"], s["y"], SETTLED[s["kind"]]) for s in self.sites["sites"]]
        near = [(s[0], s[1], s[2] * 0.8, s[2] + 9000) for s in spots] + [(0.0, -80800.0, 0.0, 15000.0)] + [(x, y, 2500.0, 8000.0) for x, y, _ in self.farms] + [(x, y, r, r + 3500) for x, y, r in self.free if r > 1000]
        for r in self.sites["roads"]:                         # and beside every road
            pts = r.get("points") or ()
            near += [(p[0], p[1], 350.0, 3000.0) for p in pts[::3]]
        for x0, y0, inner, outer in near:
            for _ in range(6 if outer < 3500 else 16):        # patches
                a, d = rng.uniform(0, 2 * math.pi), math.sqrt(rng.uniform(inner * inner, outer * outer))
                x, y = x0 + d * math.cos(a), y0 + d * math.sin(a)
                if not self.dry(x, y, 350) or self.slope(x, y) > 0.45 or any(math.hypot(x - o[0], y - o[1]) < o[2] * 0.72 for o in spots):
                    continue
                bed, size = rng.choice(self.beds), rng.uniform(250, 900)
                for _ in range(int(size / 9)):
                    px, py = x + rng.gauss(0, size / 2), y + rng.gauss(0, size / 2)
                    if self.dry(px, py, 280):
                        self.scatter("flowers", bed, px, py, 0.9, 1.5, 1)
                for _ in range(rng.randint(0, 4)):
                    px, py = x + rng.gauss(0, size), y + rng.gauss(0, size)
                    if self.dry(px, py, 380):
                        self.scatter("bushes", berries if rng.random() < 0.55 else young, px, py, 0.9, 1.6)

    # ------------------------------------------------------------ the waterside
    def off_road(self, x, y, pad):
        for ax, ay, bx, by, half in self.grid.get((int(x // 8000), int(y // 8000)), ()):
            if half == 0.0:
                dx, dy = bx - ax, by - ay
                t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy + 1e-6)))
                if math.hypot(x - ax - t * dx, y - ay - t * dy) < pad:
                    return False
        return True

    def _shores(self):
        """Reeds in the shallows, thick in some bays and absent from others."""
        rng, self.shores = self.rng, shore.Shores()
        for x, y, ox, oy, body in self.shores.walk(500.0):
            if town.in_zone(x, y, 500.0) or not self.off_road(x, y, 900.0):
                continue
            if town.noise(x / 100.0, y / 100.0, 45.0, 612) > 0.52:
                for _ in range(rng.randint(3, 8)):
                    away, along_ = rng.uniform(-260.0, 60.0), rng.uniform(-260.0, 260.0)
                    px, py = x + ox * away - oy * along_, y + oy * away + ox * along_
                    spot = self.shores.at(px, py)
                    if spot and self.ground(px, py) > spot.z - 80.0:
                        self.scatter("reeds", REEDS, px, py, 0.7, 1.2, 6.0)


def check(plan):
    count = collections.Counter()
    for (group, _), items in plan.batches.items():
        count[group] += len(items)
    print(dict(count), "farms", len(plan.farms), "windmills", len(plan.fans))
    print("ruins (parts, metres of fall under them):", plan.notes)
    bad = [(k, m) for k, m in plan.batches if not m or not os.path.exists(ROOT + "/Content" + m[5:] + ".uasset")]
    print("missing meshes:", bad)
    sites = [(s["id"], s["x"], s["y"], SETTLED[s["kind"]]) for s in plan.sites["sites"]]
    print("landmarks touching settlements:", [(round(x), round(y), i) for x, y, r in plan.free if r > 1000 for i, a, b, q in sites if math.hypot(x - a, y - b) < r + q * 0.7])
    print("landmarks on roads or water:", [(round(x), round(y), r) for x, y, r in plan.free if not plan.dry(x, y, r * 0.6)])


def build():
    import world_level
    if not world_level.open_level():
        raise RuntimeError("could not open the map")
    eas, lib = unreal.get_editor_subsystem(unreal.EditorActorSubsystem), unreal.EditorAssetLibrary
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith("BW_"):
            eas.destroy_actor(a)
    plan, total, actors = Plan(), collections.Counter(), {}
    for (group, path), items in plan.batches.items():
        mesh = unreal.load_asset(path) if lib.does_asset_exist(path) else None
        if mesh is None:
            unreal.log_warning("BW missing %s" % path)
            continue
        if group not in actors:
            actors[group] = eas.spawn_actor_from_class(unreal.load_class(None, "/Script/DA.DAInstancedScatter"), unreal.Vector(0, 0, 0))
            actors[group].set_actor_label("BW_" + group)
        moves = [unreal.Transform(unreal.Vector(*i[:3]), unreal.Rotator(roll=i[3], pitch=i[4], yaw=i[5]), unreal.Vector(*i[6:])) for i in items]
        actors[group].add_instances(mesh, [], moves, group in ("stone", "farm"), CULL[group])
        total[group] += len(moves)
    fan = lib.load_blueprint_class(FAN)
    for x, y, z, yaw, k in plan.fans:
        a = eas.spawn_actor_from_class(fan, unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw))
        a.set_actor_scale3d(unreal.Vector(k, k, k))
        a.set_actor_label("BW_fan")
        hub = a.get_component_by_class(unreal.StaticMeshComponent).get_world_location()
        a.set_actor_location(unreal.Vector(2 * x - hub.x, 2 * y - hub.y, 2 * z - hub.z), False, False)
    unreal.log_warning("BW %s, %d farms, %d windmills, save=%s" % (dict(total), len(plan.farms), len(plan.fans), world_level.save()))


def main():
    if unreal is None:
        check(Plan())
        return
    build()
    unreal.SystemLibrary.quit_editor()


if __name__ == "__main__":
    main()
