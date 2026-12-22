"""Shapes the Sundered Reach: turns the empty basin west of the steppe into the country the lore map draws
(Docs/Lore/Maps), and plans its rivers, lakes, settlements, roads and resources. No editor needed.

  python scripts/editor/shape_world.py            unpack the finished heightmap to Saved/Terrain (standard library only)
  python scripts/editor/shape_world.py --build    work everything out again (needs numpy and scipy)

--build starts from gen_heightmap.py's terrain, so run that first. It writes, all under Data/World:
  sundered_reach_height.bin       the finished heightmap, zlib-packed (what the plain command unpacks)
  sundered_reach_sites.json       adds the settlements marked "origin": "shape_world"; the others are kept as they are
  site_names.json                 their names
  sundered_reach_water.json       sea, lakes and rivers: surfaces for place_water.py
  sundered_reach_lands.json       the named lands: biome, weather and mood by area
  sundered_reach_resources.json   salt, ore, stone and clay for survey_land.py
Rules it keeps: old ground above about 9 m is untouched, and so is everything inside start_town_exclusions.json.
Heights are metres here and centimetres in every file. Sea level is 0. The seed makes a run repeatable.
"""
import array, heapq, json, math, os, sys, zlib

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DATA = os.path.join(ROOT, "Data", "World")
R16 = os.path.join(ROOT, "Saved", "Terrain", "sundered_reach.r16")
PACKED = os.path.join(DATA, "sundered_reach_height.bin")
N, CELL = 1009, 8.0                 # samples a side, metres between them
HALF = (N - 1) * CELL / 2.0
SEED = 20261222
ORIGIN = "shape_world"


def unpack():
    os.makedirs(os.path.dirname(R16), exist_ok=True)
    raw = zlib.decompress(open(PACKED, "rb").read())
    if len(raw) != N * N * 2:
        sys.exit("packed heightmap has the wrong size")
    with open(R16, "wb") as f:
        f.write(raw)
    print("wrote", R16)


if "--build" not in sys.argv:
    unpack()
    sys.exit()

import numpy as np
from scipy.ndimage import gaussian_filter, map_coordinates

rng = np.random.default_rng(SEED)
axis = np.arange(N) * CELL - HALF
X, Y = np.meshgrid(axis, axis)      # row = y (north up), column = x (east)


def ss(a, b, t):
    t = np.clip((t - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def noise(cell, seed):
    """Smooth value noise, -1..1, with features about `cell` metres across. Never repeats inside the map."""
    r = np.random.default_rng(SEED + seed)
    n = int(2 * HALF / cell) + 8
    g = r.uniform(-1, 1, (n, n))
    return map_coordinates(g, [(Y + HALF) / cell + 3, (X + HALF) / cell + 3], order=3, mode="nearest")


def fbm(cell, seed, octaves=4, gain=0.5):
    total, amp, out = 0.0, 1.0, 0.0
    for o in range(octaves):
        out = out + amp * noise(cell / 2 ** o, seed + 31 * o)
        total += amp
        amp *= gain
    return out / total


def blob(cx, cy, rx, ry, soft=0.45, seed=0):
    """1 inside an uneven ellipse, fading to 0 at its edge."""
    d = np.hypot((X - cx) / rx, (Y - cy) / ry) + 0.16 * noise(420.0, 900 + seed)
    return 1.0 - ss(1.0 - soft, 1.0, d)


def lore(px, py):
    """A spot on Docs/Lore/Maps/*.svg in world metres."""
    return (px / 1000.0 - 0.5) * 2 * HALF, (0.5 - (py - 50) / 950.0) * 2 * HALF


# ---------------------------------------------------------------- the old terrain
def generated():
    """gen_heightmap.py's output: rerun it here so a second --build never starts from its own result."""
    here = os.getcwd()
    os.chdir(ROOT)
    try:
        exec(compile(open(os.path.join(ROOT, "scripts", "editor", "gen_heightmap.py")).read(), "gen_heightmap.py", "exec"), {"__name__": "gen"})
    finally:
        os.chdir(here)
    return np.fromfile(R16, "<u2").reshape(N, N)


old_raw = generated()
old = (old_raw.astype(float) - 32768) * 200.0 / 12800.0

plan = json.load(open(os.path.join(DATA, "sundered_reach_sites.json")))
kept_sites = [s for s in plan["sites"] if s.get("origin") != ORIGIN]
kept_roads = [r for r in plan["roads"] if r.get("origin") != ORIGIN]
exclusions = json.load(open(os.path.join(DATA, "start_town_exclusions.json")))["exclusions"]


def clear_of_start(a, b):
    """0 inside the starting town's circles and up to `a` metres outside them, 1 from `b` metres on."""
    out = np.ones((N, N))
    for e in exclusions:
        r = e["radius"] / 100.0
        out = np.minimum(out, ss(r + a, r + b, np.hypot(X - e["x"] / 100.0, Y - e["y"] / 100.0)))
    return out


# The generator's noise wraps at these rows and columns without meeting itself, which leaves ruler-straight steps up to 15 m high.
# Close each one: measure the jump along it and share it out as a gentle lean over the ground on both sides.
def close_seam(ground, k):
    """Ground with the step between rows k-6 and k+6 closed. Transpose to close a column."""
    lo, hi = ground[k - 6], ground[k + 6]
    jump = gaussian_filter(hi - lo - 12 * 0.5 * ((ground[k - 6] - ground[k - 14]) + (ground[min(N - 1, k + 14)] - ground[k + 6])) / 8.0, 3.0)
    off = np.arange(N) - k
    lean = np.where(off < 0, 0.5, -0.5) * np.exp(-(np.maximum(np.abs(off) - 6, 0) / 24.0) ** 2)
    out = ground + lean[:, None] * jump[None, :]
    t = ((off + 6) / 12.0)[:, None]
    inner = np.abs(off) < 6
    out[inner] = (out[k - 6][None, :] * (1 - t) + out[k + 6][None, :] * t)[inner]
    return out


bent = old
for k in (630, 960):
    bent = close_seam(bent, k)
for k in (480, 630, 960):
    bent = close_seam(bent.T, k).T
closed_by = clear_of_start(8, 260)
bent = old * (1 - closed_by) + bent * closed_by

# ---------------------------------------------------------------- water courses (metres): x, y, half width, surface height
RIVERS = {
    "longwater": dict(name="the River Longwater", depth=2.4, pts=[
        (-1068, 1500, 10, 1.5), (-1040, 1330, 12, 1.45), (-900, 1150, 13, 1.35), (-1080, 930, 14, 1.2), (-1010, 700, 15, 1.05),
        (-1230, 480, 16, 0.9), (-1190, 230, 17, 0.75), (-1420, -30, 18, 0.55), (-1720, -40, 19, 0.35), (-1930, -230, 20, 0.15),
        (-2230, -210, 22, 0.05), (-2480, -430, 25, 0.02), (-2800, -400, 30, 0.0), (-3080, -560, 40, 0.0), (-3420, -640, 70, 0.0)]),
    "brant": dict(name="the River Brant", depth=1.5, pts=[
        (-2330, 2010, 6, 11.0), (-2430, 1780, 7, 8.6), (-2280, 1540, 8, 6.8), (-2380, 1260, 9, 5.2), (-2210, 980, 9, 3.9),
        (-2330, 690, 10, 2.7), (-2560, 440, 11, 1.7), (-2480, 160, 12, 0.8), (-2600, -90, 13, 0.25), (-2540, -290, 15, 0.03), (-2520, -430, 16, 0.02)]),
    "merewater": dict(name="the Mere Water", depth=1.6, pts=[
        (1000, 1560, 11, 1.5), (720, 1470, 11, 1.48), (470, 1590, 11, 1.45), (180, 1430, 12, 1.4), (-120, 1480, 12, 1.35),
        (-420, 1290, 12, 1.32), (-660, 1330, 12, 1.3), (-890, 1150, 13, 1.3)]),
    "saltcreek": dict(name="Salt Creek", depth=1.1, pts=[
        (1470, -905, 7, 6.4), (1310, -1080, 7, 5.7), (1370, -1330, 8, 5.0), (1130, -1540, 8, 4.4), (1190, -1840, 9, 3.8),
        (950, -2080, 9, 3.2), (1010, -2400, 10, 2.6), (760, -2650, 11, 1.9), (800, -2960, 12, 1.2), (560, -3180, 14, 0.6),
        (600, -3420, 17, 0.15), (520, -3700, 26, 0.0)]),
}
LAKES = [  # x, y, radius x, radius y, surface, depth
    dict(id="greymere", name="the Grey Mere", x=1420, y=1620, rx=470, ry=300, z=1.5, depth=5.0),
    dict(id="saltlick", name="the Saltlick Springs", x=1510, y=-860, rx=52, ry=40, z=6.4, depth=1.0),
    dict(id="heronstand", name="Heronstand Water", x=-1830, y=560, rx=170, ry=120, z=3.0, depth=2.5),
    dict(id="drownedbell", name="the Drowned Bell Pool", x=-1090, y=-1330, rx=95, ry=70, z=17.0, depth=2.0),
]


def spline(pts, step=22.0):
    """Catmull-Rom through the points, sampled about every `step` metres."""
    p = np.array(pts, float)
    p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    out = []
    for k in range(1, len(p) - 2):
        a, b, c, d = p[k - 1], p[k], p[k + 1], p[k + 2]
        for t in np.linspace(0, 1, max(2, int(np.hypot(*(c - b)[:2]) / step)), endpoint=False):
            out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    out.append(p[-2])
    out = np.array(out)
    out[:, 3] = np.minimum.accumulate(out[:, 3])       # water never runs uphill
    return out


def along(line, reach):
    """For every sample: distance to the line, and the line's own columns 2.. at the nearest point. Far samples stay at 1e9."""
    dist = np.full((N, N), 1e9)
    vals = [np.zeros((N, N)) for _ in range(line.shape[1] - 2)]
    for a, b in zip(line[:-1], line[1:]):
        x0, x1 = min(a[0], b[0]) - reach, max(a[0], b[0]) + reach
        y0, y1 = min(a[1], b[1]) - reach, max(a[1], b[1]) + reach
        i0, i1 = np.clip([(x0 + HALF) // CELL, (x1 + HALF) // CELL + 2], 0, N).astype(int)
        j0, j1 = np.clip([(y0 + HALF) // CELL, (y1 + HALF) // CELL + 2], 0, N).astype(int)
        if i0 >= i1 or j0 >= j1:
            continue
        w = np.s_[j0:j1, i0:i1]
        dx, dy = b[0] - a[0], b[1] - a[1]
        t = np.clip(((X[w] - a[0]) * dx + (Y[w] - a[1]) * dy) / (dx * dx + dy * dy + 1e-9), 0, 1)
        d = np.hypot(X[w] - a[0] - t * dx, Y[w] - a[1] - t * dy)
        m = d < dist[w]
        dist[w] = np.where(m, d, dist[w])
        for k, v in enumerate(vals):
            v[w] = np.where(m, a[2 + k] + t * (b[2 + k] - a[2 + k]), v[w])
    return dist, vals


# ---------------------------------------------------------------- new country
coast = -3330 + 170 * np.interp(axis, np.linspace(-HALF, HALF, 24), rng.uniform(-1, 1, 24))
coast = gaussian_filter(coast, 6)[:, None] + 45 * noise(300.0, 70)
south = -3640 + gaussian_filter(np.interp(axis, np.linspace(-HALF, HALF, 20), rng.uniform(-130, 130, 20)), 6)[None, :] + 40 * noise(260.0, 71)
inland = np.minimum(X - coast, Y - south)                   # metres from the shore, negative at sea
rise = 1.0 - np.exp(-np.maximum(inland, 0) / 700.0)
roll, small = fbm(900.0, 1), fbm(230.0, 2, 3)

land = 3.0 + 13.0 * rise + 9.0 * roll * rise + 2.2 * small * rise                                    # the heartland: broad, gentle
downs = blob(-560, -1650, 1050, 800, 0.6, 1)
ridge = (1 - np.abs(noise(560.0, 11))) ** 2
land += downs * (9 + 24 * ridge + 5 * roll)                                                          # Coinsworn downs
wood = blob(-1395, -1120, 720, 620, 0.5, 2)
land += wood * (7 + 17 * (1 - np.abs(noise(260.0, 12))) ** 2 + 4 * small)                            # the Rootwood: close, broken ground
ward = np.exp(-((Y + 440 - 0.32 * (X + 16) - 60 * noise(500.0, 13)[504:505, :]) / 105.0) ** 2) * ss(-900, -500, X) * (1 - ss(700, 1050, X))
land += ward * (20 + 5 * roll)                                                                       # the Ward: a long bank facing the waste
ash = blob(600, 200, 560, 520, 0.4, 3)
pits = np.maximum(0, noise(120.0, 14) - 0.35)
land = land * (1 - 0.35 * ash) + ash * (3 + 3 * noise(90.0, 15) - 11 * pits)                          # the Ashen Waste: sunk, pitted
red = 1 - ss(-2750, -2150, Y + 190 * noise(700.0, 16))
table = fbm(760.0, 17, 3) + 0.05 * small + 0.04 * noise(60.0, 24)
mesa = 15 * ss(0.20, 0.27, table) + 11 * ss(0.36, 0.42, table) + 8 * ss(0.50, 0.55, table)          # flat-topped, steep-sided, standing apart
dune = 1 - np.abs(np.sin((X * 0.45 + Y + 150 * noise(520.0, 25)) / 62.0))
wadi = np.exp(-(noise(480.0, 18) / 0.13) ** 2) * ss(-0.5, 0.4, noise(700.0, 23))
redland = 3 + rise * (7 + 4 * roll + 1.6 * small + 1.5 * dune * ss(0.0, 0.3, noise(640.0, 26)) + mesa) * (1 - 0.45 * wadi)
land = land * (1 - red) + redland * red                                                              # the Red Waste: benches and dry washes
foot = np.exp(-(np.maximum(0, 2060 - Y) / 420.0) ** 2)
land = land * (1 - foot) + (7.5 + 3.5 * roll + 1.5 * small) * foot                                   # meets the foot of the old northern slopes
marsh = blob(-2380, -420, 940, 760, 0.35, 4)
wet = 0.95 + 1.7 * noise(150.0, 19) + 0.9 * noise(60.0, 20)
land = land * (1 - marsh) + np.clip(wet, -1.6, 3.2) * marsh                                          # the Great Marsh: at the water's level
for hx, hy, r, h in ((-1010, 380, 150, 27), (-420, 860, 210, 24), (330, -1050, 260, 30), (1130, 820, 300, 26), (-2850, 1250, 380, 34), (-3050, 1700, 420, 44)):
    d = np.hypot(X - hx, Y - hy) * (1 + 0.18 * noise(170.0, int(abs(hx))))
    land += h * np.exp(-(d / r) ** 2 * 1.6)                                                          # single hills to steer by
shore = ss(0, 130, inland)
cliff = ss(0.15, 0.6, noise(900.0, 21))                                                              # some shores are cliffs, most are beaches
land = np.where(inland > 0, 0.35 + (land - 0.35) * (shore * (1 - cliff) + ss(0, 26, inland) * cliff), 0.35 + np.maximum(-30.0, inland * 0.045))

# ---------------------------------------------------------------- join old and new
hold = ss(3.0, 9.0, bent) * (1 - ss(-9999, -9998, X) * 0)
hold = np.minimum(1.0, gaussian_filter(hold, 2.0) * 1.05)
hold *= 1 - (1 - ss(-3950, -3300, X)) * (1 - ss(1900, 2700, Y))                                       # the old west rim was only noise
free = clear_of_start(8, 70)
hold = np.maximum(hold, 1 - free)
h = bent * hold + land * (1 - hold)

# The generated map simply stops at its east edge. A last fold of hills hides the end of the world there.
rim = ss(3880, 4010, X) * (0.75 + 0.35 * noise(260.0, 22))
h += rim * 62 * ss(-3500, -3150, Y)


# ---------------------------------------------------------------- settlements of the other powers
E, W, G, F, NW, IR, RW, LW, WK, SH = ("Faction_" + f for f in ("EmberCrown", "Wyrdkin", "GreyCloister", "FreeCompanies", "Netwardens",
                                      "IronholdClans", "Rootwise", "LastWard", "Wellkeepers", "SteppeHosts"))
BUILDINGS = {"city": 45, "hold": 14, "town": 22, "village": 8, "hamlet": 3}
FLAT = {"city": 190, "hold": 130, "town": 150, "village": 85, "hamlet": 55}     # metres levelled round the middle
NEW = [  # id, name, power, x, y (metres; near the lore map's spot, moved to fit this ground), least height
    ("city_03", "Kingshearth", E, -1480, 260, 5), ("town_07", "Bellhouse Prime", G, -60, 560, 8), ("town_08", "Bondwick", F, -580, -1618, 12),
    ("town_09", "Mudhaven", NW, -3020, -310, 3), ("town_10", "Stiltmere", RW, -2180, -640, 2.6), ("town_11", "Firstwell", WK, -580, -3080, 8),
    ("town_12", "Mound of the First Fire", W, 1500, 2230, 8),
    ("hold_03", "Whitewall", LW, 60, -250, 14), ("hold_04", "Gatesharn", IR, -2250, 2430, 20),
    ("village_15", "Emberford", E, -1290, 830, 5), ("village_16", "Stonecross", E, -919, -161, 5), ("village_17", "Barrowgate", E, -560, 1010, 6),
    ("village_18", "Eelford", NW, -2790, 120, 3), ("village_19", "Herringstaithe", NW, -3130, 620, 4), ("village_20", "Saint's Rest", G, 260, 1080, 7),
    ("village_21", "The Muffled Tower", G, 1050, -190, 8), ("village_22", "Oathcoin", F, 210, -1350, 8), ("village_23", "Paymere", F, 690, -2230, 6),
    ("village_24", "Saltpan End", WK, -1500, -3290, 3), ("village_25", "Reedhollow", RW, -1980, -900, 3), ("village_26", "Bittergrass Wells", SH, 1330, 380, 8),
    ("hamlet_21", "Oxbridge", E, -2050, 1130, 6), ("hamlet_22", "Grainthorpe", E, -900, -700, 6), ("hamlet_23", "Ferrywick", NW, -2960, -1180, 3),
    ("hamlet_24", "Sealgate", LW, 420, -500, 8), ("hamlet_25", "The Muster Field", F, -435, -2230, 8), ("hamlet_26", "Final Bond", F, 1290, -2560, 8),
    ("hamlet_27", "Glassmarket", WK, 330, -3290, 4), ("hamlet_28", "The Last Water", SH, 1700, -1620, 6), ("hamlet_29", "Coldforge", IR, -2750, 2150, 14),
    ("hamlet_30", "Last Bell", G, 1010, -760, 8),
]


def at(field, x, y):
    return float(map_coordinates(field, [[(y + HALF) / CELL], [(x + HALF) / CELL]], order=1, mode="nearest")[0])


river_lines = {k: spline(r["pts"]) for k, r in RIVERS.items()}
sites = []
for sid, name, power, x, y, least in NEW:
    kind = sid.split("_")[0]
    r = FLAT[kind]
    d = np.hypot(X - x, Y - y)
    level = max(least, float(np.median(h[d < r])))
    keep = 1 - ss(r, r * 2.1, d)
    h = h * (1 - keep) + (level + 0.22 * (h - level)).clip(level - 1.5, level + 2.5) * keep          # levelled, not ironed flat
    sites.append({"id": sid, "kind": kind, "x": x * 100, "y": y * 100, "z": 0, "faction": power, "buildings": BUILDINGS[kind],
                  "name": name, "origin": ORIGIN})

# ---------------------------------------------------------------- cut the water in
is_water = np.zeros((N, N), bool)
surface = np.zeros((N, N))
for lake in LAKES:
    d = np.hypot((X - lake["x"]) / lake["rx"], (Y - lake["y"]) / lake["ry"]) + 0.13 * noise(210.0 if lake["rx"] > 100 else 60.0, 40)
    lake["shape"] = d
    span = min(lake["rx"], lake["ry"])
    out = (d - 1) * span                                    # metres outside the shore
    bed = lake["z"] - lake["depth"] * ss(0, min(120, span * 0.7), -out) - 0.25
    bank = lake["z"] + 0.7 + np.maximum(out, 0) * 0.05
    reach = np.minimum(1, free * 1.0)
    h = np.where((out < 0) & (reach > 0.5), np.minimum(h, bed), h)
    ring = (1 - ss(0, 150, out)) * (out >= 0) * reach
    h = h * (1 - ring) + np.clip(h, lake["z"] + 0.6, np.maximum(bank + 2.0, lake["z"] + 0.6)) * ring
    is_water |= out < 0
    surface = np.where(out < 0, lake["z"], surface)

for key, r in RIVERS.items():
    d, (half, z) = along(river_lines[key], 420.0)
    near = d < 400
    out = d - half
    # valley sides: ground close to the river is brought down to a slope up from the bank, its edge wandering
    side = np.clip(gaussian_filter(np.minimum(out, 420.0), 7.0) + 70 * fbm(260.0, 60, 3), 0, None) * ss(0, 60, out)
    top = z + 1.1 + side * (0.03 + 0.05 * ss(80, 260, side)) + 1.2 * small * ss(10, 60, out)
    pull = (1 - ss(90, 330, side)) * near * free
    h = h * (1 - pull) + np.minimum(h, top) * pull
    levee = (1 - ss(30, 70, out)) * (out >= 0) * near * free * ~is_water
    h = h * (1 - levee) + np.maximum(h, z + 0.55) * levee
    bed = z - 0.3 - (r["depth"] - 0.3) * np.clip(1 - (d / np.maximum(half, 1)) ** 2, 0, 1)
    h = np.where((out < 2.0) & near & (free > 0.02), np.minimum(h, bed), h)
    wet_here = (out < 4) & near
    surface = np.where(wet_here & ~is_water, z, surface)
    is_water |= wet_here
is_water |= h < 0

# ---------------------------------------------------------------- salt pans: square, shallow, banked, by the shore
PANS = [("pans_south", "the Saltpan End pans", -1500, -3480, 7, 3), ("pans_west", "the Ferrywick pans", -3130, -1330, 3, 6)]
pan_sheets = []
for pid, name, cx, cy, nx, ny in PANS:
    pitch, wide = 48.0, 40.0
    x0, y0 = cx - nx * pitch / 2, cy - ny * pitch / 2
    cx, cy = round(cx / 8) * 8.0, round(cy / 8) * 8.0
    inside = np.maximum(np.abs(X - cx) - nx * pitch / 2 - 8, np.abs(Y - cy) - ny * pitch / 2 - 8)
    keep = 1 - ss(0, 90, inside)
    h = h * (1 - keep) + 1.25 * keep
    for a in range(nx):
        for b in range(ny):
            px, py = cx + (a - (nx - 1) / 2) * pitch, cy + (b - (ny - 1) / 2) * pitch
            cell = (np.abs(X - px) < wide / 2 - 3) & (np.abs(Y - py) < wide / 2 - 3)
            h = np.where(cell, 0.62, h)
            pan_sheets.append({"id": "%s_%d_%d" % (pid, a, b), "kind": "pan", "x": px * 100, "y": py * 100, "rx": wide * 50, "ry": wide * 50,
                               "z": 85 if (a + b) % 3 else 72})

h = np.where((free <= 0.001), bent, h)
smooth = gaussian_filter(h, 0.8)
calm = (free > 0.5) & ~is_water & (hold < 0.5)
h = np.where(calm, 0.5 * h + 0.5 * smooth, h)

# ---------------------------------------------------------------- roads: the easiest way over the ground
STEP = 3                                                    # path cells are 24 m
gh = h[::STEP, ::STEP]
gw = is_water[::STEP, ::STEP] | (gh < 0.4)
sea = gh < -2.6
M = gh.shape[0]
closed = np.zeros_like(gw)
for e in exclusions:
    closed |= np.hypot(X[::STEP, ::STEP] - e["x"] / 100.0, Y[::STEP, ::STEP] - e["y"] / 100.0) < e["radius"] / 100.0 + 10


def cellof(s):
    return int(round((s["y"] / 100.0 + HALF) / (CELL * STEP))), int(round((s["x"] / 100.0 + HALF) / (CELL * STEP)))


worn = np.zeros((M, M), bool)


def route(a, b):
    start, goal = cellof(a), cellof(b)
    best, came, heap = {start: 0.0}, {}, [(0.0, start)]
    while heap:
        f, c = heapq.heappop(heap)
        if c == goal:
            break
        g = best[c]
        if f > g + 1.0001 * 24 * 0.55 * math.hypot(c[0] - goal[0], c[1] - goal[1]):
            continue
        for dj in (-1, 0, 1):
            for di in (-1, 0, 1):
                n = (c[0] + dj, c[1] + di)
                if n == c or not (4 < n[0] < M - 5 and 4 < n[1] < M - 5) or sea[n] or closed[n]:
                    continue
                run = 24.0 * math.hypot(dj, di)
                grade = abs(gh[n] - gh[c]) / run
                cost = run * (1 + 60 * grade * grade + (9 if grade > 0.3 else 0) + (7 if gw[n] else 0)) * (0.55 if worn[n] and worn[c] else 1)
                if g + cost < best.get(n, 1e18):
                    best[n] = g + cost
                    came[n] = c
                    heapq.heappush(heap, (g + cost + 24 * 0.55 * math.hypot(n[0] - goal[0], n[1] - goal[1]), n))
    if goal not in came:
        return None
    path = [goal]
    while path[-1] != start:
        path.append(came[path[-1]])
    path.reverse()
    for c in path:
        worn[c] = True
    p = np.array([(c[1] * CELL * STEP - HALF, c[0] * CELL * STEP - HALF) for c in path], float)
    p[0], p[-1] = (a["x"] / 100.0, a["y"] / 100.0), (b["x"] / 100.0, b["y"] / 100.0)
    if len(p) > 4:
        q = np.stack([gaussian_filter(p[:, 0], 1.6, mode="nearest"), gaussian_filter(p[:, 1], 1.6, mode="nearest")], 1)
        q[0], q[-1] = p[0], p[-1]
        p = q
    keep = [0]                                              # drop points that lie on a line (within 3 m)

    def thin(i, j):
        if j <= i + 1:
            return
        d = p[j] - p[i]
        off = np.abs(d[0] * (p[i + 1:j, 1] - p[i, 1]) - d[1] * (p[i + 1:j, 0] - p[i, 0])) / (np.hypot(*d) + 1e-9)
        k = int(np.argmax(off))
        if off[k] > 3.0:
            thin(i, i + 1 + k)
            keep.append(i + 1 + k)
            thin(i + 1 + k, j)
    thin(0, len(p) - 1)
    keep.append(len(p) - 1)
    return [[int(round(v * 100)) for v in p[k]] for k in keep]


everyone = kept_sites + sites
by_id = {s["id"]: s for s in everyone}
ROADS = [  # the Salt Road first, then the king's road, then the rest
    ("village_24", "town_11"), ("town_11", "hamlet_25"), ("hamlet_25", "town_08"), ("town_08", "hamlet_22"), ("hamlet_22", "village_16"),
    ("village_16", "city_03"), ("city_03", "village_15"), ("village_15", "village_17"), ("village_17", "town_07"), ("town_07", "village_20"),
    ("village_16", "hold_03"), ("hold_03", "town_07"), ("hold_03", "hamlet_24"), ("hamlet_24", "hamlet_30"), ("hamlet_30", "village_21"),
    ("village_21", "city_01"), ("hamlet_30", "town_04"), ("village_21", "village_26"), ("village_26", "village_05"), ("village_20", "village_26"),
    ("town_08", "village_22"), ("village_22", "hamlet_24"), ("village_22", "village_23"), ("village_23", "hamlet_26"), ("village_23", "hamlet_27"),
    ("hamlet_27", "town_11"), ("hamlet_26", "hamlet_28"), ("hamlet_28", "town_04"), ("city_03", "village_18"), ("village_18", "town_09"),
    ("village_18", "village_19"), ("town_10", "village_25"), ("village_25", "hamlet_22"), ("village_25", "hamlet_23"), ("town_10", "town_09"),
    ("city_03", "hamlet_21"), ("hamlet_21", "hold_04"), ("hold_04", "hamlet_29"), ("hold_04", "hamlet_01"), ("town_12", "village_02"),
    ("town_12", "town_05"),
]
roads = []
for a, b in ROADS:
    pts = route(by_id[a], by_id[b])
    if pts is None:
        print("NO ROAD", a, b)
        continue
    length = sum(math.dist(p, q) for p, q in zip(pts, pts[1:])) / 100.0
    roads.append({"from": a, "to": b, "length_m": round(length), "points": pts, "origin": ORIGIN})
# Old straight roads that ran through the basin get a real route too; the rest keep their line.
for r in kept_roads:
    a, b = by_id[r["from"]], by_id[r["to"]]
    line = [(a["x"] + (b["x"] - a["x"]) * t / 60.0, a["y"] + (b["y"] - a["y"]) * t / 60.0) for t in range(61)]
    r.pop("points", None)
    if {r["from"], r["to"]} != {"hamlet_14", "hamlet_01"} and (min(at(h, x / 100, y / 100) for x, y in line) < 0.6 or r["from"] == "town_05" and r["to"] == "village_02"):
        pts = route(a, b)
        if pts:
            r["points"] = pts
            print("rerouted", r["from"], r["to"])

# ---------------------------------------------------------------- fords where a road meets a river
fords = []
for r in roads + kept_roads:
    a, b = by_id[r["from"]], by_id[r["to"]]
    pts = [(p[0] / 100.0, p[1] / 100.0) for p in r.get("points") or [(a["x"], a["y"]), (b["x"], b["y"])]]
    for key, line in river_lines.items():
        for p, q in zip(pts, pts[1:]):
            for c, d in zip(line, line[1:]):
                den = (q[0] - p[0]) * (d[1] - c[1]) - (q[1] - p[1]) * (d[0] - c[0])
                if abs(den) < 1e-9:
                    continue
                t = ((c[0] - p[0]) * (d[1] - c[1]) - (c[1] - p[1]) * (d[0] - c[0])) / den
                u = ((c[0] - p[0]) * (q[1] - p[1]) - (c[1] - p[1]) * (q[0] - p[0])) / den
                if 0 <= t <= 1 and 0 <= u <= 1:
                    x, y = p[0] + t * (q[0] - p[0]), p[1] + t * (q[1] - p[1])
                    if any(math.hypot(x - f["x"] / 100, y - f["y"] / 100) < 60 for f in fords):
                        continue
                    yaw = math.degrees(math.atan2(q[1] - p[1], q[0] - p[0]))
                    fords.append({"river": key, "x": round(x * 100), "y": round(y * 100), "z": round((c[3] + u * (d[3] - c[3])) * 100),
                                  "yaw": round(yaw, 1), "half_width": round((c[2] + u * (d[2] - c[2])) * 100), "road": [r["from"], r["to"]]})
for f in fords:
    d = np.hypot(X - f["x"] / 100, Y - f["y"] / 100)
    wide = f["half_width"] / 100 + 14                       # past both banks, so the whole crossing is knee deep
    keep = (1 - ss(wide, wide + 18, d)) * free
    s = f["z"] / 100
    h = h * (1 - keep) + np.clip(h, s - 0.42, None) * keep

# ---------------------------------------------------------------- write it all out
edge = np.maximum(np.maximum(-X, X), np.maximum(-Y, Y))
out = np.clip(np.round(32768 + h * 12800.0 / 200.0), 0, 65535).astype("<u2")
out = np.where(free <= 0.001, old_raw, out)                 # inside the starting town's circles: bit for bit as it was
untouched = (hold > 0.999) & (np.abs(out.astype(int) - old_raw) <= 1)
out = np.where(untouched, old_raw, out).astype("<u2")
with open(PACKED, "wb") as f:
    f.write(zlib.compress(out.tobytes(), 9))
unpack()
final = (out.astype(float) - 32768) * 200.0 / 12800.0
for s in sites:
    s["z"] = round(at(final, s["x"] / 100, s["y"] / 100) * 100)
moved = 0
for s in kept_sites:
    z = round(at(final, s["x"] / 100, s["y"] / 100) * 100)
    if abs(z - s["z"]) > 30:
        moved += 1
        print("old site moved", s["id"], s["z"], "->", z)
        s["z"] = z


def dump(name, value, indent=1):
    with open(os.path.join(DATA, name), "w", newline="\n") as f:
        json.dump(value, f, indent=indent, ensure_ascii=False)
        f.write("\n")


class Flat(list):
    pass


text = json.dumps({"seed": plan["seed"], "sites": kept_sites + sites, "roads": kept_roads + roads}, indent=1, ensure_ascii=False)
import re
text = re.sub(r"\[\s+(-?\d+),\s+(-?\d+)\s+\]", r"[\1, \2]", text)      # road points on one line each
open(os.path.join(DATA, "sundered_reach_sites.json"), "w", newline="\n").write(text + "\n")

names = json.load(open(os.path.join(DATA, "site_names.json")))
pack = {r["Name"]: r for r in json.load(open(os.path.join(ROOT, "Content", "DarkAge", "Data", "World.json")))["Regions"]}
KNOWN = {
    "city_03": "Seat of the Hearthcrown, between the river ford and the black oak hall.", "town_07": "Mother house of the Order; its bells are rung each dusk toward the waste.",
    "town_08": "Where the Coinsworn sign, seal and settle every contract.", "town_09": "Net-lofts and tide-stairs at the mouth of the Longwater.",
    "town_10": "Built on stilts, because the ground here belongs to the water.", "town_11": "The oldest well in the Red Waste, and the law that guards it.",
    "town_12": "The clans' first hearth, never let go out.", "hold_03": "The last wall between the waste and the farms.", "hold_04": "The Ironhold's gate, shut every night since the order fell.",
    "village_24": "The pans where the Salt Road begins.",
}
for s in sites:
    names[s["id"]] = {"Name": s["name"], "Region": pack.get(s["name"], {}).get("Id", "Region_" + "".join(c for c in s["name"].title() if c.isalnum())),
                      "Faction": s["faction"], "Kind": s["kind"], "KnownFor": KNOWN.get(s["id"], "")}
    if s["name"] not in pack:
        print("not in World.json:", s["name"])
dump("site_names.json", names)

water = {"comment": "Water surfaces of Lvl_SunderedReach (world cm), made by shape_world.py and built by place_water.py.",
         "bodies": [{"id": "sea", "name": "the Widow Sea", "kind": "sea", "z": 0, "x": 0, "y": 0, "rx": 1600000, "ry": 1600000}], "fords": fords}
for lake in LAKES:
    ring = []                                               # shoreline, 6 m past the edge so the sheet runs into the bank
    for k in range(72):
        a = 2 * math.pi * k / 72
        lo, hi = 0.2, 2.0
        for _ in range(24):
            mid = (lo + hi) / 2
            if at(lake["shape"], lake["x"] + math.cos(a) * lake["rx"] * mid, lake["y"] + math.sin(a) * lake["ry"] * mid) < 1:
                lo = mid
            else:
                hi = mid
        q = lo + 6.0 / min(lake["rx"], lake["ry"])
        ring.append([round((lake["x"] + math.cos(a) * lake["rx"] * q) * 100), round((lake["y"] + math.sin(a) * lake["ry"] * q) * 100)])
    water["bodies"].append({"id": lake["id"], "name": lake["name"], "kind": "lake", "x": lake["x"] * 100, "y": lake["y"] * 100, "z": round(lake["z"] * 100), "shore": ring})
for key, r in RIVERS.items():
    pts = [[round(p[0] * 100), round(p[1] * 100), round(p[3] * 100, 1), round(p[2] * 100 + 500)] for p in river_lines[key]]
    if pts[-1][2] <= 2:                                     # it reaches the sea: dip the last of it under the sea's own sheet and stop
        pts = pts[:next(i for i, p in enumerate(pts) if p[2] < 6) + 1]
        pts[-1][2] = -10
    water["bodies"].append({"id": key, "name": r["name"], "kind": "river", "points": pts})
water["bodies"] += pan_sheets
text = json.dumps(water, indent=1, ensure_ascii=False)
text = re.sub(r"\[\s+(-?[\d.]+(?:,\s+-?[\d.]+)+)\s+\]", lambda m: "[" + re.sub(r"\s+", " ", m.group(1)) + "]", text)
open(os.path.join(DATA, "sundered_reach_water.json"), "w", newline="\n").write(text + "\n")

LANDS = [  # id, name, biome, weather climate, centre, radii (metres). First match wins for biomes; weather blends between centres.
    ("Region_AshenWaste", "the Ashen Waste", "rootrot", "blight", 600, 200, 450, 450),
    ("Region_RootwoodHeart", "the Rootwood Heart", "rootrot", "blight", -1330, -1190, 260, 230),
    ("Region_GreatMarsh", "the Great Marsh", "marsh", "marsh", -2380, -420, 900, 720),
    ("Region_Rootwood", "the Rootwood", "rootwood", "wood", -1395, -1120, 760, 660),
    ("Region_RedWaste", "the Red Waste", "redwaste", "dry", -100, -3150, 4200, 800),
    ("Region_WidowCoast", "the Widow Coast", "coast", "coast", -3250, 300, 330, 1900),
    ("Region_IronPeaks", "the Iron Peaks", "mountain", "mountain", -1900, 3100, 2300, 1000),
    ("Region_CairnHills", "the Cairn Hills", "mountain", "mountain", 1500, 3000, 1700, 900),
    ("Region_WolfbackHills", "the Wolfback Hills", "mountain", "hills", 3300, 2400, 900, 800),
    ("Region_CoinswornDowns", "the Coinsworn Downs", "downs", "heartland", -450, -1700, 1250, 760),
    ("Region_LongwaterVale", "the Longwater Vale", "heartland", "heartland", -1250, 500, 1500, 1200),
    ("Region_BellwardMoor", "the Bellward Moor", "moor", "moor", 500, 700, 1000, 1200),
    ("Region_SaltgrassSteppe", "the Saltgrass Steppe", "steppe", "steppe", 2900, -300, 1900, 2300),
]
dump("sundered_reach_lands.json", {"comment": "Named lands of Lvl_SunderedReach (world cm), made by shape_world.py. Used for what grows, the weather and the mood.",
     "lands": [dict(id=i, name=n, biome=b, climate=c, x=x * 100, y=y * 100, rx=rx * 100, ry=ry * 100) for i, n, b, c, x, y, rx, ry in LANDS]})
RES = [("salt", "the Saltpan End pans", -1500, -3480, 200, 1.0), ("salt", "the Ferrywick pans", -3130, -1330, 170, 0.8), ("salt", "the Saltlick Springs", 1510, -860, 90, 0.5),
       ("ore", "the Gatesharn deeps", -2330, 2800, 160, 0.9), ("ore", "the Coldforge pits", -2950, 2330, 120, 0.7), ("ore", "the Bondwick bell-pits", -850, -1830, 120, 0.5),
       ("ore", "the Red Bench diggings", 60, -2880, 130, 0.6), ("ore", "the Hundred Step seam", 2480, 1010, 150, 0.5), ("ore", "the Mound levels", 1620, 2620, 140, 0.6),
       ("stone", "the Whitewall quarry", 330, -160, 110, 0.8), ("stone", "the Barrowgate quarry", -420, 860, 120, 0.7), ("stone", "the Staithe cliffs", -3050, 1000, 130, 0.6),
       ("clay", "the Eelford clay banks", -2600, 200, 120, 0.8), ("clay", "the Reedhollow clay", -1900, -760, 90, 0.6)]
dump("sundered_reach_resources.json", [dict(id="%s_%02d" % (k, i + 1), kind=k, name=n, x=x * 100, y=y * 100, radius=r * 100, richness=q)
                                       for i, (k, n, x, y, r, q) in enumerate(RES)])
print("land above sea: %.0f%% (was %.0f%%)" % (100 * (final > 0).mean(), 100 * (old > 0).mean()))
print("sites", len(kept_sites), "+", len(sites), " roads", len(kept_roads), "+", len(roads), " new road km %.1f" % (sum(r["length_m"] for r in roads) / 1000),
      " fords", len(fords), " packed KB", os.path.getsize(PACKED) // 1024)
