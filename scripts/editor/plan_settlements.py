"""Plans where the Sundered Reach's settlements and roads go, from the heightmap alone (no editor needed):
  python scripts/editor/plan_settlements.py
Writes Data/World/sundered_reach_sites.json. Sites sit on flat dry ground (slope and height limits below), keep their
distance from each other, and are joined by roads (nearest-neighbour tree plus a few loops). Names are placeholders
(the content pass renames them); the faction follows the region. Re-run with a new SEED for a different layout.
The starting town is not planned here: start_town_layout.py fixes it, and it is added at the end.
"""
import array, json, math, os, random, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import start_town_layout

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
R16 = os.path.join(ROOT, "Saved", "Terrain", "sundered_reach.r16")
OUT = os.path.join(ROOT, "Data", "World", "sundered_reach_sites.json")
N, SCALE_XY, SCALE_Z, SEED = 1009, 800.0, 200.0, 17
HALF = (N - 1) * SCALE_XY / 2.0
data = array.array("H")
with open(R16, "rb") as f:
    data.fromfile(f, N * N)


def z_at(i, j):  # cm
    return (data[j * N + i] - 32768) * SCALE_Z / 128.0


def to_world(i, j):
    return -HALF + i * SCALE_XY, -HALF + j * SCALE_XY


def slope(i, j, r=3):  # rise over run across +-r quads
    dx = (z_at(i + r, j) - z_at(i - r, j)) / (2 * r * SCALE_XY)
    dy = (z_at(i, j + r) - z_at(i, j - r)) / (2 * r * SCALE_XY)
    return math.hypot(dx, dy)


# kind: (count, min spacing m, footprint buildings, max slope, faction rule)
KINDS = [
    ("city", 2, 30000, 45, 0.05),
    ("hold", 2, 24000, 14, 0.07),
    ("town", 5, 16000, 22, 0.06),
    ("village", 14, 9000, 8, 0.07),
    ("hamlet", 20, 5000, 3, 0.08),
]
FACTIONS = ["Faction_EmberCrown", "Faction_Wyrdkin", "Faction_GreyCloister", "Faction_SteppeHosts", "Faction_FreeCompanies"]


def faction_for(x, y):
    u, v = (x + HALF) / (2 * HALF), (y + HALF) / (2 * HALF)
    if v > 0.72:
        return FACTIONS[1]          # northern ranges: clans
    if u > 0.65:
        return FACTIONS[3]          # eastern plateau: steppe hosts
    if u < 0.35 and v < 0.55:
        return FACTIONS[2]          # south-west: the order
    if v < 0.3 and u > 0.35:
        return FACTIONS[4]          # southern coast road: free companies
    return FACTIONS[0]              # the heartland


rng = random.Random(SEED)
cands = []
for j in range(40, N - 40, 6):
    for i in range(40, N - 40, 6):
        z = z_at(i, j)
        if z < 500 or z > 12000:     # 5 m .. 120 m: above the flood plain, below the high ground
            continue
        cands.append((i, j, z, slope(i, j)))
rng.shuffle(cands)

sites, taken = [], []
for kind, count, spacing, houses, max_slope in KINDS:
    made = 0
    for i, j, z, s in cands:
        if made >= count:
            break
        if s > max_slope:
            continue
        x, y = to_world(i, j)
        if any(math.hypot(x - tx, y - ty) < max(spacing, tsp) for tx, ty, tsp in taken):
            continue
        # keep the middle 120 m of the footprint flat enough for the buildings
        if max(abs(z_at(i + a, j + b) - z) for a in (-8, 0, 8) for b in (-8, 0, 8)) > 1200:
            continue
        taken.append((x, y, spacing))
        sites.append({"id": "%s_%02d" % (kind, made + 1), "kind": kind, "x": round(x), "y": round(y), "z": round(z),
                      "faction": faction_for(x, y), "buildings": houses})
        made += 1
    print(kind, made, "of", count)

# Roads: connect each site to its nearest already-connected site (a tree), then add a few short loops.
edges, joined = [], [0]
rest = list(range(1, len(sites)))


def dist(a, b):
    return math.hypot(sites[a]["x"] - sites[b]["x"], sites[a]["y"] - sites[b]["y"])


while rest:
    a, b = min(((a, b) for a in joined for b in rest), key=lambda e: dist(*e))
    edges.append((a, b)); joined.append(b); rest.remove(b)
for a in range(len(sites)):
    near = sorted((b for b in range(len(sites)) if b != a and (min(a, b), max(a, b)) not in set((min(e), max(e)) for e in edges)), key=lambda b: dist(a, b))
    if near and dist(a, near[0]) < 60000 and rng.random() < 0.25:
        edges.append((a, near[0]))
roads = [{"from": sites[a]["id"], "to": sites[b]["id"], "length_m": round(dist(a, b) / 100)} for a, b in edges]
os.makedirs(os.path.dirname(OUT), exist_ok=True)
with open(OUT, "w") as f:
    json.dump(start_town_layout.add_to_plan({"seed": SEED, "sites": sites, "roads": roads}), f, indent=1)
print("sites", len(sites), "roads", len(roads), "total road km", round(sum(r["length_m"] for r in roads) / 1000))
