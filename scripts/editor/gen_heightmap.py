"""Writes Saved/Terrain/sundered_reach.r16: a 1009x1009 16-bit heightmap (little endian), deterministic by SEED.
Plain Python, no numpy. Run:  python scripts/editor/gen_heightmap.py
Layout (x east, y north, 0..1): rolling lowlands in the middle, a river valley with a flat flood plain, a ridged mountain range along the north edge, a terraced eastern plateau, and a gentle fall to sea
level at the west/south edges. Lowlands are deliberately subdued: real country is mostly gentle slopes, not rolling sine hills.
32768 is the landscape's Z origin (the plain); the builder sets the Z scale.
"""
import array, math, os, random, sys

N = 1009
SEED = 20261217
rng = random.Random(SEED)


def make_grid(size):
    return [[rng.random() for _ in range(size)] for _ in range(size)]


def sample(grid, u, v):
    size = len(grid) - 1
    u, v = u % 1.0, v % 1.0
    x, y = u * size, v * size
    x0, y0 = min(int(x), size - 1), min(int(y), size - 1)
    fx, fy = x - x0, y - y0
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a = grid[y0][x0] * (1 - fx) + grid[y0][x0 + 1] * fx
    b = grid[y0 + 1][x0] * (1 - fx) + grid[y0 + 1][x0 + 1] * fx
    return a * (1 - fy) + b * fy


octaves = [(3, 1.0), (7, 0.5), (17, 0.25), (41, 0.12), (97, 0.05)]
grids = [(make_grid(s + 1), w) for s, w in octaves]
total = sum(w for _, w in grids)


def fbm(u, v):
    return sum(sample(g, u, v) * w for g, w in grids) / total


def smooth(a, b, t):
    t = max(0.0, min(1.0, (t - a) / (b - a)))
    return t * t * (3 - 2 * t)


# 1. Raw relief in world-ish units (1.0 = the full +-512 m the landscape can hold at Z scale 200; 0.05 = about 25 m).
H = [[0.0] * N for _ in range(N)]
for j in range(N):
    v = j / (N - 1)
    for i in range(N):
        u = i / (N - 1)
        h = 0.04 * (fbm(u, v) - 0.5)                                 # lowlands: a few tens of metres of relief at most
        n = fbm(u * 2.1 + 4, v * 2.1 + 9)
        ridge = (1.0 - abs(2.0 * n - 1.0)) ** 2                      # ridged noise gives crests and spurs, not blobs
        h += 0.55 * smooth(0.72, 1.0, v) * (0.25 + ridge)            # northern range
        plateau = fbm(u * 1.6 + 7, v * 1.6 + 2)
        terr = math.floor(plateau * 7) / 7.0                         # terraces: stepped mesas and benches in the east
        h += 0.22 * smooth(0.62, 0.95, u) * smooth(0.15, 0.6, v) * (0.6 * terr + 0.4 * plateau)
        # River: carve a valley, but keep a flat flood plain either side so towns can sit near water.
        d = abs((v - 0.22) - 0.62 * u + 0.05 * math.sin(u * 7.0))
        h -= 0.035 * (1.0 - smooth(0.0, 0.012, d))                   # the channel
        h -= 0.012 * (1.0 - smooth(0.012, 0.06, d))                  # the flood plain
        h -= 0.20 * (1.0 - smooth(0.0, 0.10, min(u, v)))             # down to the sea on the west and south
        H[j][i] = h

# 2. Thermal erosion: where a slope is steeper than rock can stand, slump material downhill. A few passes smooth
# unnatural spikes and leave believable ridges, aprons of scree and gentle valley floors.
TALUS = 0.0022   # max height difference between neighbours (about 1.1 m over 8 m) before material slides
for _ in range(6):
    for j in range(1, N - 1):
        row, up, dn = H[j], H[j - 1], H[j + 1]
        for i in range(1, N - 1):
            c = row[i]
            lowest = min(row[i - 1], row[i + 1], up[i], dn[i])
            excess = c - lowest - TALUS
            if excess > 0:
                move = excess * 0.35
                row[i] -= move
                # give it to the lowest neighbour
                if row[i - 1] == lowest:
                    row[i - 1] += move
                elif row[i + 1] == lowest:
                    row[i + 1] += move
                elif up[i] == lowest:
                    up[i] += move
                else:
                    dn[i] += move

out = array.array('H')
lo, hi = 1e9, -1e9
for j in range(N):
    for i in range(N):
        h = H[j][i]
        lo, hi = min(lo, h), max(hi, h)
        out.append(int(max(0, min(65535, 32768 + h * 32768))))   # 1.0 = 32768 stored units = 512 m

os.makedirs(os.path.join("Saved", "Terrain"), exist_ok=True)
path = os.path.join("Saved", "Terrain", "sundered_reach.r16")
if sys.byteorder == "big":
    out.byteswap()
with open(path, "wb") as f:
    out.tofile(f)
print("wrote", path, "relief %.3f..%.3f (~%.0f m..%.0f m)" % (lo, hi, lo * 512, hi * 512))
