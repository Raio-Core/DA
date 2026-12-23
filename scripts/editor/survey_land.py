"""Works out what the land around each Sundered Reach settlement can give, from the heightmap and the site plan (no editor):
  python scripts/editor/shape_world.py        (once, writes Saved/Terrain/sundered_reach.r16)
  python scripts/editor/survey_land.py
Writes Data/World/sundered_reach_land.json, which place_settlements.py copies onto each DASettlement (FDATownLand).

Everything is read from the shape of the ground, because the map has no forest, rock or ore data yet: fields and woods
within REACH metres of the site, stone, ore and salt within QUARRY_REACH. Shares are 0..1 of the ground surveyed:
  fertility  flat, low ground near water              field_room  30 m strips that fit on dry, gentle ground
  woodland   gentle to middling slopes above the plain  stone       steep ground
  ore        steep ground high up                     salt        low ground by the sea on the west and south edges
  water_m    metres to the nearest ground at or below water level (-1 = none within WATER_REACH)
  road_links roads that end here
Named deposits: if Data/World/sundered_reach_resources.json exists, a list of {"id", "kind", "x", "y", "radius", "richness", "name"}
(kind salt, ore or stone; world cm; richness 0..1), a site whose centre is within QUARRY_REACH of a deposit's edge has at least that
much of it. Stone and ore still come from the ground as well. Salt then comes from the deposits only, because the low-shore
guess would find it all along a low coast. Kinds the towns do not use yet (clay) are listed and left out.
"""
import array, json, math, os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
R16 = os.path.join(ROOT, "Saved", "Terrain", "sundered_reach.r16")
SITES = os.path.join(ROOT, "Data", "World", "sundered_reach_sites.json")
DEPOSITS = os.path.join(ROOT, "Data", "World", "sundered_reach_resources.json")
OUT = os.path.join(ROOT, "Data", "World", "sundered_reach_land.json")
N, SCALE_XY, SCALE_Z = 1009, 800.0, 200.0
HALF = (N - 1) * SCALE_XY / 2.0
CELL_M = SCALE_XY / 100.0
REACH = 200.0          # metres; FDAFarmRules::WorkRadius, how far people walk to work
QUARRY_REACH = 600.0   # metres; a quarry or salt pan can be a longer walk or a cart ride
WATER_REACH = 800.0    # metres searched for water
WATER_Z = 0.0          # cm; sea level. Rivers and lakes above it come from sundered_reach_water.json
SEA_MARGIN = 0.12      # share of the map's width that counts as coast on the west and south edges
STRIP_CELLS = 14       # 8 m cells per field strip of about 30 x 30 m

data = array.array("H")
with open(R16, "rb") as f:
    data.fromfile(f, N * N)
if sys.byteorder == "big":
    data.byteswap()


def z_at(i, j):
    i, j = max(0, min(N - 1, i)), max(0, min(N - 1, j))
    return (data[j * N + i] - 32768) * SCALE_Z / 128.0


def cell(v):
    return round((v + HALF) / SCALE_XY)


def inside(x, y, ring):
    hit = False
    for (ax, ay), (bx, by) in zip(ring, ring[1:] + ring[:1]):
        if (ay > y) != (by > y) and x < ax + (bx - ax) * (y - ay) / (by - ay):
            hit = not hit
    return hit


# Cells under a river or lake whose surface stands above sea level.
WATER = os.path.join(ROOT, "Data", "World", "sundered_reach_water.json")
inland = set()
for body in json.load(open(WATER, encoding="utf-8"))["bodies"] if os.path.exists(WATER) else ():
    if body["kind"] == "river":
        for x, y, _, half in body["points"]:
            r = max(1, int(half / SCALE_XY))
            inland.update((cell(x) + di, cell(y) + dj) for di in range(-r, r + 1) for dj in range(-r, r + 1) if di * di + dj * dj <= r * r)
    elif body["kind"] == "lake":
        xs, ys = [p[0] for p in body["shore"]], [p[1] for p in body["shore"]]
        inland.update((i, j) for i in range(cell(min(xs)), cell(max(xs)) + 1) for j in range(cell(min(ys)), cell(max(ys)) + 1)
                      if inside(i * SCALE_XY - HALF, j * SCALE_XY - HALF, body["shore"]))


def under_water(i, j):
    return z_at(i, j) <= WATER_Z or (i, j) in inland


def slope(i, j, r=2):
    dx = (z_at(i + r, j) - z_at(i - r, j)) / (2 * r * SCALE_XY)
    dy = (z_at(i, j + r) - z_at(i, j - r)) / (2 * r * SCALE_XY)
    return math.hypot(dx, dy)


def disc(ci, cj, metres):
    r = int(metres / CELL_M)
    for dj in range(-r, r + 1):
        for di in range(-r, r + 1):
            if di * di + dj * dj <= r * r and 0 <= ci + di < N and 0 <= cj + dj < N:
                yield ci + di, cj + dj, math.hypot(di, dj) * CELL_M


plan = json.load(open(SITES))
links = {}
for rd in plan["roads"]:
    for end in (rd["from"], rd["to"]):
        links[end] = links.get(end, 0) + 1

deposits = json.load(open(DEPOSITS)) if os.path.exists(DEPOSITS) else None
KINDS = ("salt", "ore", "stone")
for d in deposits or ():
    if not 0.0 <= d["richness"] <= 1.0:
        sys.exit("%s: richness %s is not 0..1" % (d["id"], d["richness"]))
unused = sorted({d["kind"] for d in deposits or ()} - set(KINDS))
if unused:
    print("not used by towns yet:", ", ".join(unused))


def richest(site, kind):
    """The best deposit of this kind in reach, 0 if none."""
    return max((d["richness"] for d in deposits or () if d["kind"] == kind
                and math.hypot(d["x"] - site["x"], d["y"] - site["y"]) - d["radius"] <= QUARRY_REACH * 100.0), default=0.0)


land = {}
for s in plan["sites"]:
    ci, cj = round((s["x"] + HALF) / SCALE_XY), round((s["y"] + HALF) / SCALE_XY)
    # A river above sea level cannot be read from the heights, so a hand-made site states its own distance.
    water = s["water_m"] if "water_m" in s else min((d for i, j, d in disc(ci, cj, WATER_REACH) if under_water(i, j)), default=-1.0)
    cells = flat = wood = 0
    for i, j, _ in disc(ci, cj, REACH):
        z, g = z_at(i, j), slope(i, j)
        cells += 1
        if under_water(i, j):
            continue
        flat += g < 0.08
        wood += 0.05 <= g < 0.35 and z > 500
    quarry_cells = steep = high_steep = shore = 0
    for i, j, _ in disc(ci, cj, QUARRY_REACH):
        z, g = z_at(i, j), slope(i, j)
        quarry_cells += 1
        if under_water(i, j):
            continue
        steep += g >= 0.25
        high_steep += g >= 0.25 and z > 4000
        shore += z < 800 and min(i, j) < SEA_MARGIN * N
    # Flat ground is the start of good soil; water close by makes it better and height makes it thinner.
    near_water = 0.0 if water < 0 else max(0.0, 1.0 - water / WATER_REACH)
    height = max(0.0, min(1.0, s["z"] / 8000.0))
    fertility = (flat / cells) * (0.6 + 0.4 * near_water) * (1.0 - 0.4 * height)
    ground = {"stone": steep / quarry_cells, "ore": high_steep / quarry_cells, "salt": shore / quarry_cells if deposits is None else 0.0}
    has = {kind: round(max(ground[kind], richest(s, kind)), 2) for kind in KINDS}
    land[s["id"]] = {
        "fertility": round(fertility, 2), "field_room": flat // STRIP_CELLS, "woodland": round(wood / cells, 2),
        "stone": has["stone"], "ore": has["ore"], "salt": has["salt"],
        "water_m": round(water), "road_links": links.get(s["id"], 0),
    }
with open(OUT, "w", newline="\n") as f:
    json.dump({"reach_m": REACH, "quarry_reach_m": QUARRY_REACH, "land": land}, f, indent=1)
    f.write("\n")
for k in ("fertility", "field_room", "woodland", "stone", "ore", "salt", "water_m", "road_links"):
    v = sorted(l[k] for l in land.values())
    print("%-10s min %s  median %s  max %s  zero at %d" % (k, v[0], v[len(v) // 2], v[-1], sum(x == 0 for x in v)))
