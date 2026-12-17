"""Writes Saved/Terrain/sundered_reach.r16: a 1009x1009 16-bit heightmap (little endian), deterministic by SEED.
Plain Python, no numpy. Run:  python scripts/editor/gen_heightmap.py
Layout (x east, y north, 0..1): rolling lowlands in the middle, a river valley running south-west to north-east,
a mountain range along the north edge, a rugged highland in the east, and a gentle fall to sea level at the west/south edges.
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


octaves = [(5, 1.0), (11, 0.5), (23, 0.25), (47, 0.125), (97, 0.0625)]
grids = [(make_grid(s + 1), w) for s, w in octaves]
total = sum(w for _, w in grids)


def fbm(u, v):
    return sum(sample(g, u, v) * w for g, w in grids) / total


def smooth(a, b, t):
    t = max(0.0, min(1.0, (t - a) / (b - a)))
    return t * t * (3 - 2 * t)


out = array.array('H')
lo, hi = 1.0, 0.0
for j in range(N):
    v = j / (N - 1)
    for i in range(N):
        u = i / (N - 1)
        h = fbm(u, v)                       # 0..1 rolling base
        h = 0.5 + (h - 0.5) * 0.55          # tame it: the lowlands should be walkable
        h += 0.55 * smooth(0.70, 1.0, v) * (0.6 + 0.8 * fbm(u * 1.7 + 3, v * 1.7))  # northern range
        h += 0.30 * smooth(0.65, 1.0, u) * smooth(0.2, 0.7, v) * fbm(u * 2.3 + 7, v * 2.3 + 5)  # eastern highland
        # River valley: a meandering carve along the diagonal.
        d = abs((v - 0.22) - 0.62 * u + 0.08 * math.sin(u * 9.0))
        h -= 0.22 * (1.0 - smooth(0.0, 0.05, d))
        # Fall to the sea on the west and south edges.
        h -= 0.45 * (1.0 - smooth(0.0, 0.10, min(u, v)))
        lo, hi = min(lo, h), max(hi, h)
        out.append(0)  # placeholder, normalised below
        out[-1] = int(max(0, min(65535, 32768 + (h - 0.48) * 60000)))

os.makedirs(os.path.join("Saved", "Terrain"), exist_ok=True)
path = os.path.join("Saved", "Terrain", "sundered_reach.r16")
if sys.byteorder == "big":
    out.byteswap()
with open(path, "wb") as f:
    out.tofile(f)
print("wrote", path, "raw height range %.3f..%.3f" % (lo, hi), "min/max stored", min(out), max(out))
