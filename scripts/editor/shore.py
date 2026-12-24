"""Where the world's lakes and rivers meet the land. The ground (deepen_water.py), the water sheets (place_water.py), the painted mud
and pebbles (dress_world.py) and the rocks and reeds (beautify_world.py) all take the waterline from here, so they agree.
World positions and lengths in cm. The starting town's river, moat and lake are start_town_layout.py's.
"""
import collections, json, math, os

import start_town_layout as town

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BUCKET = 6000.0
REACH = 5000.0                          # gap() is only worked out this near a shore
INSET = {"river": 200.0, "lake": 500.0}  # the water file's widths and shores reach a little into the bank

Spot = collections.namedtuple("Spot", "gap z half body")      # cm into the water (negative on land), its level, half its width


def ss(a, b, v):
    v = max(0.0, min(1.0, (v - a) / (b - a)))
    return v * v * (3.0 - 2.0 * v)


class Shores:
    def __init__(self, bodies=None):
        if bodies is None:
            with open(os.path.join(ROOT, "Data", "World", "sundered_reach_water.json"), encoding="utf-8") as f:
                bodies = json.load(f)["bodies"]
        self.bodies = [b for b in bodies if b["kind"] in INSET]
        self.grid = collections.defaultdict(list)
        for body in self.bodies:
            points = body["points"] if body["kind"] == "river" else body["shore"]
            for a, b in zip(points, points[1:] if body["kind"] == "river" else points[1:] + points[:1]):
                pad = REACH + (max(a[3], b[3]) if body["kind"] == "river" else 0.0)
                for i in range(math.floor((min(a[0], b[0]) - pad) / BUCKET), math.floor((max(a[0], b[0]) + pad) / BUCKET) + 1):
                    for j in range(math.floor((min(a[1], b[1]) - pad) / BUCKET), math.floor((max(a[1], b[1]) + pad) / BUCKET) + 1):
                        self.grid[i, j].append((body, a, b))

    @staticmethod
    def _wander(x, y, kind):
        """Little bays and points, so no bank runs dead straight."""
        size = 260.0 if kind == "river" else 620.0
        return size * (town.noise(x / 100.0, y / 100.0, 31.0, 601) - 0.5) * 2.0 + 0.4 * size * (town.noise(x / 100.0, y / 100.0, 13.0, 602) - 0.5) * 2.0

    def at(self, x, y):
        """The water that is nearest, or deepest where two meet. None if no shore is near and this is not in a lake."""
        near = {}
        for body, a, b in self.grid.get((math.floor(x / BUCKET), math.floor(y / BUCKET)), ()):
            dx, dy = b[0] - a[0], b[1] - a[1]
            f = max(0.0, min(1.0, ((x - a[0]) * dx + (y - a[1]) * dy) / max(1.0, dx * dx + dy * dy)))
            dist = math.hypot(x - a[0] - f * dx, y - a[1] - f * dy)
            if body["id"] not in near or dist < near[body["id"]][0]:
                near[body["id"]] = (dist, body, a, b, f)
        best = None
        for dist, body, a, b, f in near.values():
            kind = body["kind"]
            if kind == "river":
                half = a[3] + (b[3] - a[3]) * f - INSET[kind]
                spot = Spot(half - dist + self._wander(x, y, kind), a[2] + (b[2] - a[2]) * f, half, body)
            else:
                spot = Spot((dist if town.inside(body["shore"], x, y) else -dist) - INSET[kind] + self._wander(x, y, kind), body["z"], 1e9, body)
            if best is None or spot.gap > best.gap:
                best = spot
        if best is None or best.gap < 0.0:
            for body in self.bodies:                                   # the middle of a lake is far from any shore
                if body["kind"] == "lake" and body["id"] not in near and town.inside(body["shore"], x, y):
                    return Spot(REACH, body["z"], 1e9, body)
        return best

    def walk(self, step):
        """Points along every waterline: (x, y, outward x, outward y, body). Fine enough to stand rocks and reeds on."""
        for body in self.bodies:
            river = body["kind"] == "river"
            points = body["points"] if river else body["shore"] + body["shore"][:1]
            for a, b in zip(points, points[1:]):
                long = math.dist(a[:2], b[:2])
                if long < 1.0:
                    continue
                ux, uy = (b[0] - a[0]) / long, (b[1] - a[1]) / long
                for n in range(max(1, int(long / step))):
                    f = (n + 0.5) / max(1, int(long / step))
                    x, y = a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f
                    for side in ((-1, 1) if river else (1,)):
                        ox, oy = -uy * side, ux * side
                        if not river and town.inside(body["shore"], x + ox * 50.0, y + oy * 50.0):
                            ox, oy = -ox, -oy
                        away = a[3] + (b[3] - a[3]) * f - INSET["river"] if river else -INSET["lake"]
                        px, py = x + ox * away, y + oy * away
                        for _ in range(3):                                # step onto the wandering line
                            spot = self.at(px, py)
                            if spot is None:
                                break
                            px, py = px + ox * spot.gap * 0.9, py + oy * spot.gap * 0.9
                        spot = self.at(px, py)
                        if spot and spot.body is body and abs(spot.gap) < 120.0:
                            yield px, py, ox, oy, body
