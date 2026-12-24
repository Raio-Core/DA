"""The starting town, laid out from Raioix's reference picture. Plain Python (no unreal, no numpy), so the same numbers feed
the terrain stamp (stamp_start_town.py), the editor build (build_start_town.py) and the checks (check_start_town.py).

How the picture becomes ground: the picture is treated as a photo taken from the overlook. A pixel (u, v) below the horizon
is one spot on the valley floor, see pix(). So the wall, gates, bridges, roads and fields below are pixel positions read off
the picture, and new players, who start on the overlook, see the picture's view.

Local frame, in metres: r = to the right of the overlook, d = away from it (the way the picture looks). Heights are metres
above the landscape's zero. to_world() gives Unreal centimetres. Change SCALE to make the town bigger or smaller.
"""
import array, json, math, os, random

# ---------------------------------------------------------------- knobs
SCALE = 1.6                         # town size compared with the picture (1.0 = as drawn)
ORIGIN = (-83200.0, 206400.0)       # world cm of the overlook
YAW = 63.0                          # world yaw the overlook faces; the dawn sun then comes up on the right, as in the picture
PLAIN, WATER, BED = 4.0, 1.5, -5.0  # valley floor, water surface, bed of the river, moat and lake (6 m deep: players swim, see build_swimming)
JOIN_BED = -3.3                     # bed where it runs out into the Longwater, see deepen_water.py
WALL_HEIGHT, LOG = 4.4, 0.42        # palisade height and log thickness
GATE_WIDTH, BRIDGE_WIDTH = 6.0, 6.0
STARTS = (12, 10, 3.0)              # player starts: columns, rows, spacing
SQUARE_CLEAR = 15.0                 # kept free around the square: shrine, bank, stations and gather nodes spawn there
SEED = 20261222
SITE_ID, SITE_NAME, SITE_FACTION = "town_06", "Lower Brant", "Faction_EmberCrown"
SITE_KNOWN_FOR = "A river port of barges, ropewalks, and warehouses smelling of tar."
GARDEN = (1350.0, -1500.0, 2550.0, 1500.0)      # world cm from the square: where FDASettlementPlanner::PlanFarm puts a town's plots

N, SCALE_XY, SCALE_Z = 1009, 800.0, 200.0
HALF = (N - 1) * SCALE_XY / 2.0
FOCAL, HORIZON, CENTRE = 1164.0, 290.0, 672.0   # the picture's camera, in pixels of the 1344 x 756 image
EYE = PLAIN + 21.0 * SCALE                      # eye height
GROUND_AT_EYE = EYE - 2.0

_c, _s = math.cos(math.radians(YAW)), math.sin(math.radians(YAW))


def to_world(r, d):
    return ORIGIN[0] + 100.0 * (d * _c - r * _s), ORIGIN[1] + 100.0 * (d * _s + r * _c)


def to_local(x, y):
    x, y = (x - ORIGIN[0]) / 100.0, (y - ORIGIN[1]) / 100.0
    return -x * _s + y * _c, x * _c + y * _s


def world_yaw(dr, dd):
    """World yaw in degrees of a local direction."""
    return (YAW + math.degrees(math.atan2(dr, dd))) % 360.0


def pix(u, v, height=PLAIN):
    """The spot (r, d) at this height that the picture shows at pixel (u, v)."""
    d = FOCAL * (EYE - height) / (v - HORIZON)
    return (u - CENTRE) / FOCAL * d, d


# ---------------------------------------------------------------- small maths
def smooth(a, b, t):
    t = max(0.0, min(1.0, (t - a) / (b - a)))
    return t * t * (3 - 2 * t)


def table(rows, x):
    """Linear lookup in rows of (x, a, b, ...)."""
    if x <= rows[0][0]:
        return rows[0][1:]
    for p, q in zip(rows, rows[1:]):
        if x <= q[0]:
            f = (x - p[0]) / (q[0] - p[0])
            return tuple(a + (b - a) * f for a, b in zip(p[1:], q[1:]))
    return rows[-1][1:]


def curve(points, step=3.0, closed=False):
    """Catmull-Rom curve through the points, sampled about every `step` metres."""
    n, out = len(points), []
    for i in range(n if closed else n - 1):
        if closed:
            p0, p1, p2, p3 = (points[(i + k - 1) % n] for k in range(4))
        else:
            p0, p1, p2, p3 = points[max(0, i - 1)], points[i], points[i + 1], points[min(n - 1, i + 2)]
        count = max(1, int(math.dist(p1, p2) / step))
        for k in range(count):
            t = k / count
            out.append(tuple(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - e) * t * t + (3 * b - a - 3 * c + e) * t ** 3)
                             for a, b, c, e in zip(p0, p1, p2, p3)))
    if not closed:
        out.append(tuple(points[-1]))
    return out


def nearest(line, r, d, closed=False):
    """(distance, position along the line as index + fraction) of the closest point of a polyline."""
    best, where = 1e18, 0.0
    for i in range(len(line) if closed else len(line) - 1):
        (ax, ay), (bx, by) = line[i][:2], line[(i + 1) % len(line)][:2]
        dx, dy = bx - ax, by - ay
        t = max(0.0, min(1.0, ((r - ax) * dx + (d - ay) * dy) / (dx * dx + dy * dy + 1e-9)))
        q = (r - ax - t * dx) ** 2 + (d - ay - t * dy) ** 2
        if q < best:
            best, where = q, i + t
    return math.sqrt(best), where


class Near:
    """Fast "how far is the closest of these lines" for short distances: samples hashed into cells."""

    def __init__(self, lines, reach):
        self.reach, self.cells = reach, {}
        for k, line in enumerate(lines):
            for i, p in enumerate(line):
                self.cells.setdefault((int(p[0] // reach), int(p[1] // reach)), []).append((p[0], p[1], k, i))

    def find(self, r, d):
        """(distance, line number, sample number) or (reach, None, None) when nothing is that close."""
        best, line, sample = self.reach ** 2, None, None
        ci, cj = int(r // self.reach), int(d // self.reach)
        for i in (ci - 1, ci, ci + 1):
            for j in (cj - 1, cj, cj + 1):
                for pr, pd, k, n in self.cells.get((i, j), ()):
                    q = (pr - r) ** 2 + (pd - d) ** 2
                    if q < best:
                        best, line, sample = q, k, n
        return math.sqrt(best), line, sample


def inside(poly, r, d):
    hit = False
    for i in range(len(poly)):
        (ax, ay), (bx, by) = poly[i - 1], poly[i]
        if (ay > d) != (by > d) and r < (bx - ax) * (d - ay) / (by - ay) + ax:
            hit = not hit
    return hit


_lattice = {}


def noise(x, y, cell, salt=0):
    def v(i, j):
        key = (i, j, salt)
        if key not in _lattice:
            _lattice[key] = random.Random(i * 7919 + j * 104729 + salt * 15485863 + SEED).random()
        return _lattice[key]
    fx, fy = x / cell, y / cell
    i, j = math.floor(fx), math.floor(fy)
    a, b = fx - i, fy - j
    a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
    return v(i, j) * (1 - a) * (1 - b) + v(i + 1, j) * a * (1 - b) + v(i, j + 1) * (1 - a) * b + v(i + 1, j + 1) * a * b


def crags(r, d):
    """Ridged noise, 0..1, for rocky high ground."""
    total = 0.0
    for cell, weight, salt in ((170.0, 0.5, 1), (75.0, 0.3, 2), (32.0, 0.2, 3)):
        total += weight * (1.0 - abs(2.0 * noise(r, d, cell, salt) - 1.0))
    return total


# ---------------------------------------------------------------- the town, read off the picture
# Foot of the palisade, clockwise from the watchtower along the back.
WALL_POINTS = [pix(u, v) for u, v in ((690, 443), (697, 425), (706, 408), (730, 398), (800, 391), (890, 387), (1000, 389), (1105, 398),
                                      (1165, 415), (1190, 437), (1188, 462), (1135, 488), (1065, 503), (960, 500), (860, 496), (805, 489), (745, 468))]
WALL = curve(WALL_POINTS, 1.0, closed=True)
TOWER = pix(686, 443)
SQUARE = (62.0, 300.0)
# name, middle of the opening (pixel), far end of its bridge (pixel)
GATES = [("main", pix(806, 490), pix(712, 516)), ("east", pix(1065, 503), pix(1192, 556)), ("west", pix(704, 411), pix(588, 416))]


def _snap(p):
    """Moves a gate onto the wall line."""
    _, w = nearest(WALL, p[0], p[1], closed=True)
    i = int(w) % len(WALL)
    a, b, f = WALL[i], WALL[(i + 1) % len(WALL)], w - int(w)
    return a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f


GATES = [(name, _snap(p), q) for name, p, q in GATES]


def _outline(offset, step=4.0):
    """The wall line moved outward."""
    mid = (sum(p[0] for p in WALL) / len(WALL), sum(p[1] for p in WALL) / len(WALL))
    ring = [_push(i, offset) for i in range(0, len(WALL), 4)]
    keep = [p for p in ring if nearest(WALL, p[0], p[1], closed=True)[0] > offset * 0.93 and not inside(WALL, *p)]
    keep.sort(key=lambda p: math.atan2(p[0] - mid[0], p[1] - mid[1]))
    return curve(keep, step, closed=True)


def _push(i, offset):
    a, b = WALL[i - 3], WALL[(i + 3) % len(WALL)]
    dr, dd = b[0] - a[0], b[1] - a[1]
    size = math.hypot(dr, dd)
    p = (WALL[i][0] - dd / size * offset, WALL[i][1] + dr / size * offset)
    return p if not inside(WALL, *p) else (WALL[i][0] + dd / size * offset, WALL[i][1] - dr / size * offset)


# ---------------------------------------------------------------- water: (centre line, half width)
MOAT = _outline(20.0)
RIVER_IN = curve([(95.0, 1330.0), (70.0, 1180.0)] + [pix(u, v, WATER) for u, v in ((742, 330), (752, 341), (742, 352), (722, 366))]
                 + [MOAT[min(range(len(MOAT)), key=lambda i: math.dist(MOAT[i], pix(692, 392, WATER)))]], 4.0)
_leave = MOAT[min(range(len(MOAT)), key=lambda i: math.dist(MOAT[i], pix(1262, 520, WATER)))]
RIVER_OUT = curve([_leave, (124.0, 160.0), (142.0, 110.0), (150.0, 50.0), (146.0, -40.0), (128.0, -130.0), (100.0, -230.0), (66.0, -330.0), (44.0, -405.0)], 4.0)
LAKE = ((40.0, -440.0), 62.0)
# The lake empties into the River Longwater (sundered_reach_water.json), whose own water starts at JOIN; past it only the bed is ours.
JOIN = to_local(-106800.0, 150000.0)
OUTLET = curve([LAKE[0], JOIN], 4.0)
OUTLET_BED = curve([JOIN] + [to_local(x, y) for x, y in ((-106498.0, 147580.0), (-106327.0, 145172.0), (-106188.0, 142767.0))], 4.0)
CHANNELS = [(MOAT, 9.5), (RIVER_IN, 10.5), (RIVER_OUT, 11.0), (OUTLET, 14.0)]
BEDS = CHANNELS + [(OUTLET_BED, 15.0)]


def lake_distance(r, d):
    a = math.atan2(r - LAKE[0][0], d - LAKE[0][1])
    return math.dist((r, d), LAKE[0]) - LAKE[1] * (1.0 + 0.14 * math.sin(3 * a + 1.0) + 0.09 * math.sin(5 * a)) + 10.0


def _to_dry(gate, far):
    """Lengthens a bridge until its far end stands on dry, level ground."""
    length = math.dist(gate, far)
    ur, ud = (far[0] - gate[0]) / length, (far[1] - gate[1]) / length
    gap = lambda m: min(nearest(line, gate[0] + ur * m, gate[1] + ud * m, closed=line is MOAT)[0] - half for line, half in CHANNELS)
    while gap(length) < 12.0:
        length += 0.5
    return gate[0] + ur * length, gate[1] + ud * length


GATES = [(name, gate, _to_dry(gate, far)) for name, gate, far in GATES]
_MAIN, _EAST, _WEST = (far for _, _, far in GATES)

# ---------------------------------------------------------------- roads (drawn on the picture; ends join the map's roads)
HAMLET_14, HAMLET_01 = to_local(8000.0, 200000.0), to_local(-169600.0, 238400.0)
CROSS = pix(622, 560)
_P = lambda *uv: [pix(u, v) for u, v in uv]
ROADS = {
    # name: (half width, points)
    "main":   (4.0, [CROSS, _MAIN]),
    "west":   (4.5, [CROSS] + _P((572, 545), (520, 525), (440, 500), (385, 470), (372, 445), (400, 424), (440, 410))),
    "bridge": (3.5, _P((440, 410), (500, 411)) + [_WEST]),
    "valley": (3.0, _P((440, 410), (432, 392), (418, 372), (430, 356), (462, 342)) + [(-150.0, 900.0)]),
    "left":   (4.0, [CROSS] + _P((540, 584), (400, 598), (270, 606)) + [(-95.0, 135.0), (-190.0, 140.0), (-330.0, 180.0), (-560.0, 290.0), HAMLET_14]),
    "right":  (4.0, [CROSS] + _P((668, 575), (720, 602), (800, 625), (960, 650), (1120, 676), (1344, 712))
               + [(88.0, 82.0), (128.0, 74.0), (172.0, 70.0), (225.0, 40.0), (300.0, -70.0), (430.0, -180.0), (600.0, -250.0), (760.0, -220.0), HAMLET_01]),
    "east":   (3.5, [_EAST] + _P((1190, 640), (1120, 676))),
    "path":   (1.5, [(34.0, -18.0), (62.0, -14.0), (88.0, 4.0), (100.0, 32.0), (103.0, 60.0), (108.0, 77.0)]),       # footpath from the overlook
}
ROADS = {name: (w, curve(p, 4.0)) for name, (w, p) in ROADS.items()}
ROAD_NEAR = Near([line for _, line in ROADS.values()], 40.0)
ROAD_WIDTHS = [w for w, _ in ROADS.values()]


def road_gap(r, d):
    """Metres from the edge of the nearest road (negative on it, 40 when none is near)."""
    dist, k, _ = ROAD_NEAR.find(r, d)
    return 40.0 if k is None else dist - ROAD_WIDTHS[k]


def _crossing(line, water, half):
    """Where a road crosses a channel: (from, to) with dry ground at both ends."""
    wet = [i for i, p in enumerate(line) if nearest(water, p[0], p[1])[0] < half + 6.0]
    return line[max(0, wet[0] - 1)], line[min(len(line) - 1, wet[-1] + 1)]


BRIDGES = [(name, gate, far) for name, gate, far in GATES] + [("right",) + _crossing(ROADS["right"][1], RIVER_OUT, 11.0)]


def bridge_gap(r, d):
    return min(nearest([a, b], r, d)[0] for _, a, b in BRIDGES) - BRIDGE_WIDTH / 2.0


# ---------------------------------------------------------------- terrain
CHANNEL_NEAR = Near([line for line, _ in BEDS], 60.0)
OUTLET_NEAR = Near([OUTLET_BED], 90.0)
# d, middle of the valley floor (r), half width of the floor, height of the floor
VALLEY = [(60, 20, 150, PLAIN), (150, 25, 165, PLAIN), (330, 25, 165, PLAIN), (600, 20, 135, PLAIN), (900, 40, 105, PLAIN), (1250, 85, 80, PLAIN),
          (1500, 105, 60, 14), (1900, 118, 50, 78), (2300, 130, 50, 100)]
WALLS = [(0, 0), (30, 5), (90, 24), (200, 66), (300, 130), (400, 225), (520, 340), (700, 420)]        # metres past the floor's edge -> height


def seen(u, v, d):
    """(r, height) of something the picture shows at pixel (u, v), if it stands d metres away."""
    return (u - CENTRE) / FOCAL * d, EYE + (HORIZON - v) / FOCAL * d


def _peak(u, v, d, width):
    r, h = seen(u, v, d)
    return r, d, h, width


# Mountain crests: lines of (r, d, height, half width at the foot). The named peaks sit where the picture shows them.
RIDGES = [
    [(-520, 560, 70, 200), (-440, 800, 130, 260), _peak(95, 170, 1050, 330), _peak(250, 78, 1300, 460), _peak(330, 120, 1360, 360), _peak(375, 146, 1420, 330), _peak(480, 163, 1500, 300),
     _peak(560, 200, 1700, 260), _peak(600, 192, 1900, 300)],
    [_peak(640, 212, 2000, 260), _peak(690, 206, 2050, 200)],
    [_peak(1344, 130, 1100, 330), _peak(1222, 90, 1300, 440), _peak(1130, 158, 1400, 300), _peak(1060, 155, 1550, 330), _peak(980, 192, 1700, 260), _peak(905, 178, 1900, 300),
     _peak(840, 215, 2000, 240)],
]
# Rock outcrops with a steep face: middle (r, d), top height, radius, how wide the face is
OUTCROPS = [(*seen(60, 183, 470)[:1], 470, seen(60, 183, 470)[1], 62, 26), (*seen(150, 186, 430)[:1], 430, seen(150, 205, 430)[1], 26, 20),
            (*seen(1290, 236, 520)[:1], 520, seen(1290, 236, 520)[1], 62, 28), (*seen(1185, 262, 480)[:1], 480, seen(1185, 262, 480)[1], 24, 18)]
# World cm: x, y, radius, width of the soft edge. Heights change only inside these (same as Data/World/start_town_exclusions.json).
ZONES = [(-74900.0, 234700.0, 60000.0, 6000.0), (-28700.0, 324500.0, 95000.0, 15000.0), (-106800.0, 169000.0, 25000.0, 6000.0)]

RIM = 16000.0           # how far past the zones (cm) leftover basin floor may be filled


class Terrain:
    """Heights in metres. raw is the array from sundered_reach.r16 before the town is stamped into it."""

    def __init__(self, raw):
        self.source, self.raw = raw, self._filled(raw)
        self.grade = [self._smooth_line(line) for _, line in ROADS.values()]

    @staticmethod
    def _filled(raw, low=3.0, sweeps=400):
        """The old basin floor in our area (below `low` metres), and the strip shape_world.py left at its rim, drawn smoothly
        between the higher ground around them. The Longwater's bed is left alone."""
        out, limit = [float(v) for v in raw], 32768 + low * 12800.0 / SCALE_Z
        holes = [j * N + i for j in range(1, N - 1) for i in range(1, N - 1) if raw[j * N + i] < limit and in_zone(-HALF + i * SCALE_XY, -HALF + j * SCALE_XY, RIM)
                 and nearest(OUTLET_BED, *to_local(-HALF + i * SCALE_XY, -HALF + j * SCALE_XY))[0] > 26.0]
        for _ in range(sweeps):
            for k in holes:
                out[k] += 1.85 * ((out[k - 1] + out[k + 1] + out[k - N] + out[k + N]) / 4.0 - out[k])
        return out

    def base(self, r, d):
        x, y = to_world(r, d)
        fi, fj = (x + HALF) / SCALE_XY, (y + HALF) / SCALE_XY
        i, j = max(0, min(N - 2, int(fi))), max(0, min(N - 2, int(fj)))
        a, b = min(1.0, fi - i), min(1.0, fj - j)
        h = lambda p, q: (self.raw[q * N + p] - 32768) * SCALE_Z / 12800.0
        return h(i, j) * (1 - a) * (1 - b) + h(i + 1, j) * a * (1 - b) + h(i, j + 1) * (1 - a) * b + h(i + 1, j + 1) * a * b

    def land(self, r, d):
        """Valley, mountains and overlook, without roads and water."""
        ground = self.base(r, d)
        mid, half, floor = table(VALLEY, d)
        past = abs(r - mid) - half + 26.0 * (noise(r, d, 120.0, 5) - 0.5)
        crest = ground
        for ridge in RIDGES:
            dist, w = nearest(ridge, r, d)
            i = min(int(w), len(ridge) - 2)
            f = w - i
            top, width = (ridge[i][k] + (ridge[i + 1][k] - ridge[i][k]) * f for k in (2, 3))
            if dist < width:
                crest = max(crest, top * (1.0 - dist / width) ** 1.15)
        rugged = smooth(35.0, 150.0, crest)
        crest *= 1.0 + 0.30 * rugged * (crags(r, d) - 0.72)
        crest = max(crest, floor - 0.03 * max(0.0, past))
        h = min(crest, floor + table(WALLS, past)[0] * (0.8 + 0.4 * noise(r, d, 90.0, 6))) if past > 0 else floor
        for cr, cd, top, radius, face in OUTCROPS:
            dist = math.dist((r, d), (cr, cd)) + 22.0 * (noise(r, d, 26.0, 7) - 0.5)
            if dist < radius + face:
                h = max(h, h + (top + 6.0 * (crags(r, d) - 0.6) - h) * (1.0 - smooth(radius, radius + face, dist)))
        h += 0.5 * (noise(r, d, 22.0, 8) - 0.5) * smooth(-5.0, 25.0, past)
        h = ground + (h - ground) * smooth(-60.0, 60.0, d)
        # The overlook: a flat top for the player starts, falling to the crossroads at the angle the picture's foreground shows.
        dr, dd = max(0.0, abs(r) - 24.0), max(0.0, abs(d + 17.0) - 21.0)
        fall = GROUND_AT_EYE - 0.272 * math.hypot(dr, dd) + 0.8 * (noise(r, d, 14.0, 9) - 0.5) * smooth(2.0, 20.0, math.hypot(dr, dd))
        return max(h, fall)

    def _smooth_line(self, line):
        raw = [max(PLAIN, self._banks(self.land(*p), *p)) for p in line]
        out = raw
        for _ in range(3):
            out = [sum(out[max(0, i - 5):i + 6]) / len(out[max(0, i - 5):i + 6]) for i in range(len(out))]
        level = [smooth(8.0, 45.0, min(math.dist(p, end) for _, *ends in BRIDGES for end in ends)) for p in line]      # flat at the bridges
        return [PLAIN + (h - PLAIN) * f for h, f in zip(out, level)]

    @staticmethod
    def _water(r, d):
        """Metres from the nearest shore (negative in the water)."""
        dist, k, _ = CHANNEL_NEAR.find(r, d)
        gap = 60.0 if k is None else dist - BEDS[k][1]
        return min(gap, lake_distance(r, d) - 10.0)

    def _banks(self, h, r, d):
        """Opens the ground beside the river, and keeps low ground there just above the water."""
        gap = self._water(r, d)
        if gap < 60.0:
            h = min(h, PLAIN + 0.55 * max(0.0, gap - 9.0) + 40.0 * smooth(40.0, 60.0, gap))
            h = max(h, PLAIN - 0.6 - 0.12 * max(0.0, gap - 25.0))
        return h

    def height(self, r, d):
        x, y = to_world(r, d)
        weight = max(1.0 - smooth(rad - soft, rad, math.hypot(x - cx, y - cy)) for cx, cy, rad, soft in ZONES)
        ground = self.base(r, d)
        h = self._banks(self.land(r, d), r, d)
        dist, k, i = ROAD_NEAR.find(r, d)
        if k is not None:
            h += (self.grade[k][i] - h) * (1.0 - smooth(ROAD_WIDTHS[k] + 3.0, ROAD_WIDTHS[k] + 15.0, dist))
        h = ground + (h - ground) * weight
        dist, k, _ = CHANNEL_NEAR.find(r, d)
        pool = lake_distance(r, d) - 10.0
        if min(pool, 60.0 if k is None else dist - BEDS[k][1]) >= 9.0:
            return h
        deep = smooth(20.0, 85.0, OUTLET_NEAR.find(r, d)[0])             # 1 everywhere but at the Longwater
        depth = WATER - (JOIN_BED + (BED - JOIN_BED) * deep)
        # An even slope through the waterline, so the edge of the water is a clean curve and not the steps of the height grid.
        for gap, run in ([] if k is None else [(dist - BEDS[k][1], 0.8 * BEDS[k][1])]) + [(pool, 30.0)]:
            fall = depth / run
            h = min(h, WATER - min(depth, fall * -gap) if gap < 0.0 else WATER + max(fall, 0.30) * gap)
        return h

    def stamp(self):
        """A copy of the raw heights with the starting valley in it."""
        out = array.array("H", self.source)
        for j in range(N):
            for i in range(N):
                x, y = -HALF + i * SCALE_XY, -HALF + j * SCALE_XY
                if any((x - cx) ** 2 + (y - cy) ** 2 < rad * rad for cx, cy, rad, _ in ZONES):
                    out[j * N + i] = max(0, min(65535, round(32768 + self.height(*to_local(x, y)) * 12800.0 / SCALE_Z)))
                elif self.raw[j * N + i] != self.source[j * N + i]:
                    out[j * N + i] = max(0, min(65535, round(self.raw[j * N + i])))
        return out


class Ground:
    """Heights as the landscape has them after stamping (bilinear), in metres, by local position."""

    def __init__(self, stamped):
        self.raw = stamped

    height = Terrain.base

    def slope(self, r, d, e=6.0):
        return math.hypot(self.height(r + e, d) - self.height(r - e, d), self.height(r, d + e) - self.height(r, d - e)) / (2 * e)

    def hit(self, u, v, far=2200.0):
        """Where the picture's line of sight through pixel (u, v) meets the stamped ground, or None for sky."""
        d = 6.0
        while d < far:
            r, h = seen(u, v, d)
            if self.height(r, d) >= h:
                return r, d
            d += 1.0 + d * 0.004
        return None


# ---------------------------------------------------------------- art
KIT = "/Game/Medieval_Environment/Medieval_Houses_Vol2/Meshes/SM_MH_02_"             # "Medieval Houses Modular Vol 2"
LANDSCAPE = "/Game/Medieval_Environment/Real_Landscape/Default/Meshes/"
DARK, SCANS, VILLAGE = "/Game/DarkMedieval/Meshes/", "/Game/Megascans/", "/Game/MedievalVillage/Meshes/"
SPRUCES = "/Game/PN_interactiveSpruceForest/Meshes/full/low/"
LEAFY = "/Game/Abandoned_Cathedral/Foliage/Nanite_Foliage/Bush_1-2/Static_Mesh/"
DUNGEON, MILLS = "/Game/Dungeon_Modular_V1/Meshes/", "/Game/Windmills/Meshes/"
GROUND_MATERIAL = "/Game/DarkAge/World/M_SR_Ground"

# Houses, plots, tower, lights and effects are data: designers edit this file, not the code. See Docs/TDD/16-Starting-Town.md.
BUILDINGS_FILE = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Data", "World", "start_town_buildings.json")
with open(BUILDINGS_FILE, encoding="utf-8") as _f:
    BUILDINGS = json.load(_f)
DESIGNS, HOUSES, PLOTS = BUILDINGS["designs"], BUILDINGS["houses"], BUILDINGS["plots"]
TOWER_SIZE, TOWER_HEIGHT, TOWER_GALLERY, TOWER_ROOF = (BUILDINGS["tower"][k] for k in ("size", "height", "gallery", "roof"))
STOREY, CELL = 3.0, 3.0             # the kit's own module, metres

# key: mesh, its size in metres (x, y, z; used for the checks, the build measures the real mesh), group. Every mesh here must
# be one the PC has. Kit walls: +x along the wall, +y is the outside. Roof panels: +y is the low side. A gable_l rises along +x.
ASSETS = {
    "wall_stone":   (KIT + "Stone_Wall_01", (3.0, 0.46, 3.0), "houses"),
    "door_stone":   (KIT + "Stone_Wall_Door_01", (3.0, 0.46, 3.0), "houses"),
    "window_stone": (KIT + "Stone_Wall_Window_01", (3.0, 0.46, 3.0), "houses"),
    "wall_wood":    (KIT + "Wood_Wall_01", (3.0, 0.17, 3.0), "houses"),
    "door_wood":    (KIT + "Wood_Wall_Door_01", (3.0, 0.20, 3.0), "houses"),
    "window_wood":  (KIT + "Wood_Wall_Window_01", (3.0, 0.21, 3.0), "houses"),
    "gable_l":      (KIT + "Wood_Wall_Roof_L_01", (3.0, 0.16, 3.0), "houses"),
    "gable_r":      (KIT + "Wood_Wall_Roof_R_01", (3.0, 0.16, 3.0), "houses"),
    "floor_stone":  (KIT + "Stone_Floor_02", (3.0, 3.0, 0.1), "houses"),
    "floor_wood":   (KIT + "Wood_Floor_03", (3.0, 3.0, 0.25), "houses"),
    "roof_thatch":  (KIT + "Thatch_Roof_01", (3.0, 3.0, 3.4), "houses"),
    "roof_slate":   (KIT + "Slate_Roof_01", (3.0, 3.0, 3.3), "houses"),
    "roof_corner":  (KIT + "Thatch_Roof_Corner_01", (3.0, 3.0, 3.4), "houses"),        # low corner at +x +y
    "chimney":      (KIT + "Stone_Wall_01", (3.0, 0.46, 3.0), "houses"),
    "trim_post":    (KIT + "Wood_Pillar_04", (0.24, 0.21, 3.0), "trim"),
    "trim_beam":    (KIT + "Wood_Beam_06", (3.0, 0.2, 0.2), "trim"),
    "stake":        (KIT + "Wood_Pillar_04", (0.24, 0.21, 3.0), "plots"),
    "timber":       (KIT + "Wood_Beam_06", (3.0, 0.2, 0.2), "plots"),
    "log":          (KIT + "Wood_Pillar_02", (0.24, 0.24, 3.02), "wall"),
    "tip":          ("/Engine/BasicShapes/Cone", (1.0, 1.0, 1.0), "wall_tips"),
    "footing":      (KIT + "Stone_Wall_01", (3.0, 0.46, 3.0), "wall"),
    "masonry":      (KIT + "Stone_Wall_01", (3.0, 0.46, 3.0), "wall"),
    "cap":          (KIT + "Stone_Floor_01", (3.0, 3.0, 0.1), "wall"),
    "beam":         (KIT + "Wood_Beam_01", (3.0, 0.40, 0.38), "wall"),
    "post":         (KIT + "Wood_Pillar_02", (0.24, 0.24, 3.02), "wall"),
    "gate_leaf":    (KIT + "Wood_Wall_01", (3.0, 0.17, 3.0), "wall"),
    "gate_roof":    (KIT + "Slate_Roof_01", (3.0, 3.0, 3.3), "wall"),
    "deck":         (KIT + "Wood_Floor_03", (3.0, 3.0, 0.25), "wall"),
    "rail":         (KIT + "Wood_GuardRail_03", (3.06, 0.17, 1.16), "wall"),
    "awning":       (KIT + "Thatch_Roof_01", (3.0, 3.0, 3.4), "props"),
    "table":        (DARK + "SM_Table01", (3.05, 1.33, 0.82), "props"),
    "hay":          (MILLS + "SM_Haystack_01", (0.48, 1.0, 0.30), "props"),
    "torch":        (DUNGEON + "SM_Torch_Sconce_01", (0.22, 0.44, 0.86), "props"),
    "brazier":      (DUNGEON + "SM_StandingBrazier_01", (0.54, 0.54, 1.36), "props"),
    "incense":      (DUNGEON + "SM_FireBowl_01", (2.19, 2.19, 2.18), "props"),
    "lamp":         (DARK + "SM_DM_StreetLamp_01", (1.61, 0.29, 3.46), "props"),
    "well":         (DARK + "SM_Old_Well_01", (1.40, 1.18, 2.10), "props"),
    "barrel":       (DARK + "SM_Wood_Barrel_01", (0.70, 0.70, 0.90), "props"),
    "crate":        (DARK + "SM_Crate_01", (0.73, 0.73, 0.73), "props"),
    "cart":         (DARK + "SM_WoodCart01", (1.19, 2.42, 1.03), "props"),
    "bench":        (DARK + "SM_BENCH", (2.01, 0.54, 0.48), "props"),
    "fence":        (DARK + "SM_Fence_AA", (2.19, 0.11, 1.11), "fences"),
    "furrow":       ("/Engine/BasicShapes/Sphere", (1.0, 1.0, 1.0), "fields"),
    "boulder":      (SCANS + "3D_Assets/IcelandicBoulder/SM_IcelandicBoulder", (1.87, 2.69, 1.59), "rocks"),
    "reeds":        (DARK + "SM_Reeds01", (1.0, 1.0, 1.5), "grass"),
    "reeds2":       (DARK + "SM_Reeds03", (1.0, 1.0, 1.5), "grass"),
    "stones":       (SCANS + "3D_Assets/MossyRock/SM_MossyRock", (1.0, 1.0, 0.6), "rocks"),
    "pine":         (VILLAGE + "Scatter/SM_Pine_01", (7.90, 7.92, 13.55), "trees"),
    "spruce1":      (SPRUCES + "spruce_full_01_low", (4.9, 5.3, 9.8), "trees"),
    "spruce2":      (SPRUCES + "spruce_full_02_low", (7.0, 6.8, 11.6), "trees"),
    "spruce3":      (SPRUCES + "spruce_full_03_low", (6.5, 7.4, 12.4), "trees"),
    "oak":          (LANDSCAPE + "Trees/SM_White_Oak_01", (9.0, 9.0, 11.0), "trees"),
    "bush":         (LEAFY + "SM_Bush_01", (1.8, 1.7, 1.6), "shrubs"),
    "bush2":        (LEAFY + "SM_Bush_02", (2.4, 2.5, 2.4), "shrubs"),
    "fern":         (LANDSCAPE + "Plants/SM_Fern_01", (1.0, 1.0, 0.6), "shrubs"),
    "grass":        (LANDSCAPE + "Plants/SM_Grass_01", (0.8, 0.8, 0.5), "grass"),
    "grass_long":   (LANDSCAPE + "Plants/SM_Grass_Long_01", (0.8, 0.8, 0.9), "grass"),
}
# group: (collision, draw distance in cm; 0 = always)
GROUPS = {"houses": (True, 0), "trim": (False, 60000), "plots": (False, 30000), "wall": (True, 0), "wall_tips": (False, 60000), "props": (True, 40000), "fences": (True, 60000), "fields": (False, 60000),
          "rocks": (True, 150000), "trees": (True, 250000), "shrubs": (False, 50000), "grass": (False, 20000)}

STALLS = [200, 222, 244, 20, 42]                    # market stalls around the square, by angle

# Ploughed fields and fence lines, in picture pixels.
FIELDS = [_P((245, 502), (372, 487), (418, 512), (262, 532)), _P((474, 384), (556, 362), (606, 370), (520, 396)), _P((975, 585), (1085, 574), (1105, 608), (985, 620))]
FENCES = [_P((235, 487), (300, 484), (365, 479), (432, 502), (500, 532)), _P((500, 548), (430, 566), (360, 574), (270, 582)),
          _P((462, 384), (556, 356), (618, 368)), _P((410, 455), (480, 488), (590, 524), (688, 514)),
          _P((722, 538), (748, 574)), _P((800, 588), (905, 606), (1040, 633), (1108, 646)), _P((497, 588), (565, 574), (640, 586)),
          _P((960, 580), (1090, 566))]
# Trees that frame the picture: (pixel u, distance, height)
FRAME_TREES = [(52, 25, 10.5), (118, 48, 11.0), (205, 40, 8.8), (333, 46, 5.8), (1138, 41, 5.6), (1292, 31, 9.8), (-40, 34, 11.0), (20, 60, 12.0), (1390, 26, 10.0)]
LONE_TREES = [("oak", pix(576, 462), 0.75), ("oak", (44.0, 393.0), 0.8), ("oak", (150.0, 330.0), 0.9), ("oak", (97.0, 356.0), 0.7)]
# Rocks in the foreground: (pixel, width in pixels)
ROCKS = [((425, 690), 190), ((370, 655), 70), ((165, 625), 80), ((240, 632), 90), ((602, 602), 62), ((312, 452), 40), ((905, 680), 110), ((770, 742), 200),
         ((480, 742), 120), ((160, 402), 45), ((130, 424), 50), ((640, 738), 90), ((340, 640), 40)]


class Placed:
    """One mesh. yaw is local: 0 points its +x away from the overlook, 90 to the right. z is where its lowest point sits."""
    __slots__ = ("key", "r", "d", "z", "yaw", "scale", "size", "tilt")

    def __init__(self, key, r, d, z, yaw=0.0, scale=1.0, size=None, tilt=0.0):
        self.key, self.r, self.d, self.z, self.yaw, self.scale, self.size, self.tilt = key, r, d, z, yaw, scale, size, tilt

    def extent(self):
        """Size in metres: the fitted size if one is given, otherwise the mesh's own size times the scale."""
        return self.size or tuple(v * self.scale for v in ASSETS[self.key][1])


def along(yaw):
    """Unit vector (r, d) of a local yaw."""
    return math.sin(math.radians(yaw)), math.cos(math.radians(yaw))


def yaw_to(a, b):
    return math.degrees(math.atan2(b[0] - a[0], b[1] - a[1]))


def covers(item, r, d, pad=0.0):
    """True inside an item's footprint, grown by pad metres."""
    (ar, ad), (tr, td), (x, y, _) = along(item.yaw), along(item.yaw + 90), item.extent()
    r, d = r - item.r, d - item.d
    return abs(r * ar + d * ad) < x / 2 + pad and abs(r * tr + d * td) < y / 2 + pad


def plot_yaw(plot):
    """A plot's front looks at the square unless it has its own yaw."""
    return plot.get("yaw", yaw_to(plot["at"], SQUARE))


def in_plot(r, d, pad=0.0):
    return any(covers(Placed("stake", *p["at"], 0.0, plot_yaw(p), size=(*p["size"], 1.0)), r, d, pad) for p in PLOTS)


def packed(r, d):
    """True on the trodden earth inside the walls; a strip of grass is left along the palisade."""
    return inside(WALL, r, d) and nearest(WALL, r, d, closed=True)[0] > 4.0 + 5.0 * noise(r, d, 14.0, 31)


def in_garden(r, d, pad=0.0):
    """True in the kitchen garden by the square, where the town's own plots are."""
    (x, y), (cx, cy) = to_world(r, d), to_world(*SQUARE)
    return GARDEN[0] - pad < x - cx < GARDEN[2] + pad and GARDEN[1] - pad < y - cy < GARDEN[3] + pad


def dirt(r, d):
    """How bare the ground is, 0..1, the way M_SR_Ground's road mask stores it: 1 is bare, below about 0.87 grass takes over."""
    if packed(r, d) or in_field(r, d):
        return 1.0
    dist, k, _ = ROAD_NEAR.find(r, d)
    return 0.0 if k is None else max(0.0, min(1.0, 1.0 - (dist - ROAD_WIDTHS[k] + 2.4) / 20.0))


def bare(r, d):
    """dirt() for painting: the edge of the yards and fields is eased over a few metres, so it does not show the mask's squares."""
    spots = [(r + a, d + b) for a in (-4.0, 0.0, 4.0) for b in (-4.0, 0.0, 4.0)]
    share = sum(1.0 for p in spots if packed(*p) or in_field(*p)) / 9.0
    dist, k, _ = ROAD_NEAR.find(r, d)
    road = 0.0 if k is None else max(0.0, min(1.0, 1.0 - (dist - ROAD_WIDTHS[k] + 2.4) / 20.0))
    return max(road, max(0.0, min(1.0, 0.88 + 0.5 * (share - 0.5)))) if share > 0.0 else road


def in_zone(x, y, pad=0.0):
    """True where this layout owns the ground and its plants (world cm)."""
    return any((x - cx) ** 2 + (y - cy) ** 2 < (rad + pad) ** 2 for cx, cy, rad, _ in ZONES)


def in_field(r, d):
    return any(inside(f, r, d) for f in FIELDS)


class Town:
    """Every mesh, light, smoke spot, water tile and player start of the starting area, on the stamped ground."""

    def __init__(self, ground):
        self.g, self.rng = ground, random.Random(SEED)
        self.items, self.lights, self.flames, self.smoke, self.piers, self.doors = [], [], [], [], [], []
        self._tower()
        for name, gate, far in GATES:
            self._gate(gate, far)
        self._wall()                                             # last, so it can meet the tower and the piers
        for name, a, b in BRIDGES:
            self._bridge(a, b, name != "right")
        self._houses()
        self._square()
        self._bell()
        self._plots()
        self._fields()
        self._rocks()
        self._trees()
        self._meadow()
        self.starts = self._starts()
        self.water = self._water_tiles()

    def put(self, key, r, d, yaw=0.0, scale=1.0, size=None, lift=0.0, z=None, tilt=0.0):
        item = Placed(key, r, d, (self.g.height(r, d) if z is None else z) + lift, yaw, scale, size, tilt)
        self.items.append(item)
        return item

    # -------------------------------------------------------- buildings
    def _face(self, key, spot, normal, along_wall, z, size):
        """A kit wall, roof or gable panel: its outside (or low side) looks along `normal`, its middle is `along_wall` m along its own +x."""
        ar, ad = along(normal - 90)
        return self.put(key, spot[0] + ar * along_wall, spot[1] + ad * along_wall, normal - 90, size=size, z=z)

    def _block(self, spot, yaw, size, z, high, key="masonry", door=None, windows=(), lid=True):
        """A square of stone walls. door = the side (0 front, 1 right, 2 back, 3 left) whose first ground cell is a doorway;
        windows = the storeys with a window in every side."""
        levels = max(1, round(high / STOREY))
        for side in range(4):
            normal, (reach, run) = yaw + 90 * side, (size if side % 2 == 0 else size[::-1])
            (nr, nd), cells = along(normal), max(1, round(run / CELL))
            middle = (spot[0] + nr * (reach / 2 - 0.23), spot[1] + nd * (reach / 2 - 0.23))
            for level in range(levels):
                for i in range(cells):
                    piece = "door_stone" if door == side and level == 0 and i == 0 else "window_stone" if level in windows and i == 0 else key
                    self._face(piece, middle, normal, (i + 0.5) * run / cells - run / 2, z + level * high / levels, (run / cells, 0.46, high / levels))
        if lid:
            self.put("cap", *spot, yaw=yaw, size=(size[0], size[1], 0.12), z=z + high - 0.06)

    def _solid(self, spot, yaw, size, z=0.0):
        """The outline of something built from many pieces, for the checks."""
        return Placed("wall_stone", spot[0], spot[1], z, yaw, size=size)

    def _tower(self):
        """Stone watchtower with an open timber gallery and a hipped roof; its door looks at the square."""
        yaw, half = yaw_to(TOWER, SQUARE), TOWER_SIZE / 2
        (fr, fd), (sr, sd) = along(yaw), along(yaw + 90)
        at = lambda f, s: (TOWER[0] + fr * f + sr * s, TOWER[1] + fd * f + sd * s)
        rim = [self.g.height(*at(f * half, s * half)) for f in (-1, 0, 1) for s in (-1, 0, 1)]
        z = max(rim) + 0.05
        self.tower = self._solid(TOWER, yaw, (TOWER_SIZE, TOWER_SIZE, TOWER_HEIGHT), z)
        self._block(TOWER, yaw, (TOWER_SIZE + 0.4, TOWER_SIZE + 0.4), min(rim) - 0.5, z - min(rim) + 0.5)
        self._block(TOWER, yaw, (TOWER_SIZE, TOWER_SIZE), z, TOWER_HEIGHT, "wall_stone", door=0, windows=(2,), lid=False)
        top, reach = z + TOWER_HEIGHT, half + 0.8
        for f in (-0.5, 0.5):
            for s in (-0.5, 0.5):
                self.put("floor_wood", *at(f * reach, s * reach), yaw=yaw, size=(reach, reach, 0.3), z=top - 0.1)
        for side in range(4):
            normal = yaw + 90 * side
            (nr, nd), (tr, td) = along(normal), along(normal - 90)
            edge = (TOWER[0] + nr * (reach - 0.2), TOWER[1] + nd * (reach - 0.2))
            for t in (-0.5, 0.5):
                self._face("rail", edge, normal, t * (reach - 0.2), top + 0.2, (reach - 0.2, 0.17, 1.1))
            for t in (-1, 0):                                    # each corner once
                self.put("post", edge[0] + tr * t * (reach - 0.2), edge[1] + td * t * (reach - 0.2), normal, size=(0.3, 0.3, TOWER_GALLERY + 0.3), z=top)
            self._face("beam", edge, normal, 0.0, top + TOWER_GALLERY, (2 * reach, 0.3, 0.3))
        wide = reach + 0.7
        for side, (f, s) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
            self.put("roof_corner", *at(f * wide / 2, s * wide / 2), yaw=yaw + 90 * side, size=(wide, wide, TOWER_ROOF * 1.13), z=top + TOWER_GALLERY - 0.1)
        self.put("brazier", *TOWER, yaw=yaw, z=top + 0.2)
        self._fire(*TOWER, top + 1.6, "brazier")

    def _fire(self, r, d, z, kind):
        """A light, with a flame effect if that kind of light has one."""
        self.lights.append((r, d, z + 0.3, kind))
        if BUILDINGS["lights"][kind].get("flame"):
            self.flames.append((r, d, z, kind))

    def _wall(self):
        rng, walked, length = self.rng, 0.0, 0.0
        spots = []
        for i, a in enumerate(WALL):
            b = WALL[(i + 1) % len(WALL)]
            step, yaw = math.dist(a, b), yaw_to(a, b)
            while walked < length + step:
                f = (walked - length) / step
                spots.append((a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f, yaw, walked))
                walked += LOG * 0.94
            length += step
        self.logs, last = [], -9.0
        solids = [self.tower] + self.piers
        for r, d, yaw, at in spots:
            # The wall runs a little way into the tower and the gate piers, so nothing stays open beside them.
            if any(covers(s, r, d, -0.35) for s in solids) or any(math.dist((r, d), g) < GATE_WIDTH / 2 for _, g, _ in GATES):
                continue
            tall = WALL_HEIGHT + rng.uniform(-0.28, 0.28)
            thick = LOG * rng.uniform(0.94, 1.1)
            z = self.g.height(r, d)
            self.put("log", r, d, yaw + rng.uniform(-9, 9), size=(thick, thick, tall + 0.6), z=z - 0.6)
            self.put("tip", r, d, 0, size=(thick * 1.05, thick * 1.05, 0.5), z=z + tall - 0.02)
            self.logs.append((r, d))
            if at - last > 3.7 and min(math.dist((r, d), g) for _, g, _ in GATES) > GATE_WIDTH / 2 + 4.2:       # inner rails and stone footing
                last = at
                nr, nd = along(yaw + 90)
                if inside(WALL, r + nr, d + nd):
                    nr, nd = -nr, -nd
                for high in (1.3, 3.2):
                    self.put("beam", r - nr * 0.34, d - nd * 0.34, yaw, size=(3.9, 0.22, 0.22), z=z + high)
                self.put("footing", r + nr * 0.42, d + nd * 0.42, yaw, size=(4.3, 0.7, 1.35), z=z - 0.45)

    def _gate(self, gate, far):
        """Stone piers, open doors, a beam across and a shingle roof, facing its bridge; braziers inside, lamps where the bridge lands."""
        out = yaw_to(gate, far)
        (nr, nd), (tr, td) = along(out), along(out + 90)
        z = min(self.g.height(gate[0] + tr * t, gate[1] + td * t) for t in (-5, 0, 5)) - 0.3
        at = lambda t, n: (gate[0] + tr * t + nr * n, gate[1] + td * t + nd * n)
        for side in (-1, 1):
            t = side * (GATE_WIDTH / 2 + 1.15)
            self._block(at(t, 0), out, (3.8, 2.3), z, 4.3)
            self.piers.append(self._solid(at(t, 0), out, (3.8, 2.3, 4.3), z))
            for n in (-1.6, 1.6):
                self.put("post", *at(side * (GATE_WIDTH / 2 + 0.15), n), yaw=out, size=(0.35, 0.35, 5.9), z=z)
                self.put("post", *at(side * (GATE_WIDTH / 2 + 2.0), n), yaw=out, size=(0.3, 0.3, 1.7), z=z + 4.2)
            for n in (-2.0, 2.0):
                spot = at(t, n)
                self.put("torch", *spot, yaw=out if n > 0 else out + 180, scale=1.1, z=z + 2.4)
                self._fire(*at(t, n * 1.1), z + 3.2, "torch")
            self.put("gate_leaf", *at(side * (GATE_WIDTH / 2 - 0.12), -3.4), yaw=out, size=(2.9, 0.18, 3.9), z=z + 0.35)     # swung open, inwards
            self._brazier(*at(side * (GATE_WIDTH / 2 + 2.6), -5.5))
            (lr, ld), land = along(yaw_to(gate, far) + 90), (far[0] + nr * 1.5, far[1] + nd * 1.5)
            self._lamp(land[0] + lr * side * (BRIDGE_WIDTH / 2 + 1.0), land[1] + ld * side * (BRIDGE_WIDTH / 2 + 1.0), out - 90 * side)
        for n in (-1.6, 1.6):
            for high in (4.75, 5.7):
                self.put("beam", *at(0, n), yaw=out + 90, size=(GATE_WIDTH + 4.6, 0.36, 0.36), z=z + high)
        self._roof(gate, out, GATE_WIDTH + 4.6, 4.0, 0.8, z + 5.9, "gate_roof", "beam", 0.75)

    def _brazier(self, r, d):
        self._fire(r, d, self.put("brazier", r, d).z + 1.4, "brazier")

    def _lamp(self, r, d, yaw):
        self.put("lamp", r, d, yaw)
        self.lights.append((r, d, self.g.height(r, d) + 3.2, "lantern"))

    def _roof(self, spot, yaw, length, depth, over, eaves, panel, pole, pitch):
        """Two slopes, front and back, with a ridge pole. The roof hangs `over` metres past the walls. Returns the ridge's height."""
        run, count = depth / 2 + over, max(1, round(length / CELL))
        tall, wide = run * pitch * ASSETS[panel][1][2] / 3.0, (length + 2 * over) / count
        for normal in (yaw, yaw + 180):
            nr, nd = along(normal)
            for i in range(count):
                self._face(panel, (spot[0] + nr * run / 2, spot[1] + nd * run / 2), normal, (i + 0.5 - count / 2) * wide,
                           eaves - over * pitch - (tall - run * pitch) / 2, (wide, run, tall))
        ridge = eaves + depth / 2 * pitch
        self._face(pole, spot, yaw, 0.0, ridge + 0.05, (length + 2 * over + 0.3, 0.26, 0.26))
        return ridge

    def _bridge(self, a, b, from_gate):
        """Timber deck on posts with rails, from a to b."""
        yaw, length = yaw_to(a, b), math.dist(a, b)
        (ar, ad), (tr, td) = along(yaw), along(yaw + 90)
        begin = 1.4 if from_gate else 0.0
        count = max(1, round((length - begin) / 3.0))
        piece = (length - begin) / count
        top = max(self.g.height(*a), self.g.height(*b), PLAIN - 0.1) + 0.12
        for i in range(count):
            m = begin + (i + 0.5) * piece
            for side in (-1, 1):
                self.put("deck", a[0] + ar * m + tr * side * BRIDGE_WIDTH / 4, a[1] + ad * m + td * side * BRIDGE_WIDTH / 4, yaw,
                         size=(piece * 1.02, BRIDGE_WIDTH / 2, 0.3), z=top - 0.3)
                edge = side * (BRIDGE_WIDTH / 2 - 0.12)
                if not (from_gate and i == 0):
                    self.put("rail", a[0] + ar * m + tr * edge, a[1] + ad * m + td * edge, yaw, size=(piece, 0.19, 1.05), z=top)
                if i % 2 == 0:
                    self.put("post", a[0] + ar * m + tr * edge, a[1] + ad * m + td * edge, yaw, size=(0.4, 0.4, top + 1.0 - BED + 0.6), z=BED - 0.9)
        for side in (-1, 1):
            self.put("beam", a[0] + ar * (begin + length) / 2 + tr * side * 2.2, a[1] + ad * (begin + length) / 2 + td * side * 2.2, yaw,
                     size=(length - begin, 0.4, 0.4), z=top - 0.68)

    def _house(self, plan):
        """One house from the kit's panels, door towards the square (plus the plan's `turn`), on a stone base that reaches down to the lowest ground."""
        design, spot = DESIGNS[plan["design"]], tuple(plan["at"])
        yaw = yaw_to(spot, SQUARE) + plan.get("turn", 0.0)
        long, deep = design["cells"][0] * CELL, design["cells"][1] * CELL
        (fr, fd), (sr, sd) = along(yaw), along(yaw + 90)
        at = lambda f, s: (spot[0] + fr * f + sr * s, spot[1] + fd * f + sd * s)
        under = [self.g.height(*at(f * (deep / 2 + 0.3), s * (long / 2 + 0.3))) for f in (-1, -0.5, 0, 0.5, 1) for s in (-1, -0.5, 0, 0.5, 1)]
        base, low = max(under) + 0.12, min(under)
        half = {0: deep / 2, 1: long / 2, 2: deep / 2, 3: long / 2}
        door = design["door"]
        for side in range(4):                                    # stone base
            normal, run, cells = yaw + 90 * side, 2 * half[(side + 1) % 4] + 0.7, design["cells"][side % 2]
            nr, nd = along(normal)
            for i in range(cells):
                self._face("wall_stone", (spot[0] + nr * (half[side] + 0.06), spot[1] + nd * (half[side] + 0.06)), normal, (i + 0.5 - cells / 2) * run / cells,
                           low - 0.5, (run / cells, 0.62, base - low + 0.49))
        for a in range(design["cells"][1]):
            for b in range(design["cells"][0]):
                f, s = (a + 0.5) * CELL - deep / 2, (b + 0.5) * CELL - long / 2
                self.put("floor_stone", *at(f, s), yaw=yaw, size=(CELL, CELL, 0.1), z=base - 0.1)
                for level in range(1, len(design["storeys"])):
                    self.put("floor_wood", *at(f, s), yaw=yaw, size=(CELL, CELL, 0.25), z=base + level * STOREY - 0.2)
        out = 0.0
        for level, look in enumerate(design["storeys"]):
            z, thick = base + level * STOREY, ASSETS["wall_" + look][1][1]
            out = design.get("jetty", 0.0) if level else 0.0      # upper floors lean out over the street
            for side in range(4):
                normal, reach, run, cells = yaw + 90 * side, half[side] + out, 2 * (half[(side + 1) % 4] + out), design["cells"][side % 2]
                (nr, nd), (tr, td) = along(normal), along(normal - 90)
                line = (spot[0] + nr * reach, spot[1] + nd * reach)
                for i in range(cells):
                    piece = "door_" if side == 0 and level == 0 and i == door else "window_" if [side, level, i] in design["windows"] else "wall_"
                    self._face(piece + look, line, normal, (i + 0.5 - cells / 2) * run / cells, z, (run / cells, thick, STOREY))
                for i in range(cells + 1 if look == "wood" else 1):     # timber frame; each corner once
                    if i < cells:
                        t, big = (i - cells / 2) * run / cells, 0.5 if look == "stone" else 0.26
                        self.put("trim_post", line[0] + nr * 0.04 + tr * t, line[1] + nd * 0.04 + td * t, normal, size=(big, big, STOREY), z=z)
                self._face("trim_beam", (line[0] + nr * 0.06, line[1] + nd * 0.06), normal, 0.0, z + STOREY - 0.42, (run + 0.3, 0.28, 0.28))
        eaves, pitch, over = base + len(design["storeys"]) * STOREY, design["pitch"], design["overhang"]
        ridge = self._roof(spot, yaw, long + 2 * out, deep + 2 * out, over, eaves, "roof_" + design["roof"], "trim_beam", pitch)
        for normal in (yaw + 90, yaw - 90):                       # gable ends
            (nr, nd), wide = along(normal), deep / 2 + out
            line = (spot[0] + nr * (long / 2 + out), spot[1] + nd * (long / 2 + out))
            self._face("gable_l", line, normal, -wide / 2, eaves, (wide, 0.16, ridge - eaves))
            self._face("gable_r", line, normal, wide / 2, eaves, (wide, 0.16, ridge - eaves))
        if design.get("chimney"):
            f, s, top = -deep / 4, long / 2 + out + 0.45, ridge + 0.9
            for i in range(2):
                tall = (top - low + 0.5) / 2
                self.put("chimney", *at(f, s), yaw=yaw + 90, size=(0.9, 1.3 - 0.3 * i, tall), z=low - 0.5 + i * tall)
            if plan.get("smoke"):
                self.smoke.append((*at(f, s), top))
        # by the door: a lantern on one side, a few things along the front
        beside = long / 2 - (door + 0.5) * CELL                   # cells count along the front wall's own +x, which runs to the left
        side = -1.05 if beside > 0 else 1.05
        self.put("torch", *at(deep / 2 + 0.3, beside + side), yaw=yaw, z=base + 1.7)
        self._fire(*at(deep / 2 + 0.6, beside + side), base + 2.4, "door")
        self.doors.append((at(deep / 2, beside), at(deep / 2 + 1.2, beside), base))
        clutter = random.Random("%s %s" % spot)
        for key, s in ((clutter.choice(("barrel", "crate", "hay")), long / 2 - 0.5), (clutter.choice(("barrel", "crate")), 0.6 - long / 2)):
            if abs(s - beside) > 1.3:
                self.put(key, *at(deep / 2 + out + 1.2, s), yaw=clutter.uniform(0, 360))
        return self._solid(spot, yaw, (deep + 2 * out + 0.6, long + 2 * out + 0.6 + (1.2 if design.get("chimney") else 0.0), ridge - base), base)

    def _houses(self):
        self.homes = [self._house(plan) for plan in HOUSES]
        for key, r, d, yaw in (("crate", 98, 262, 40), ("hay", 99, 263, 10), ("hay", 30, 246, 70), ("cart", 36, 220, 160), ("cart", 92, 318, 25), ("hay", 72, 374, 20), ("barrel", 48, 362, 80)):
            self.put(key, r, d, yaw, 1.2)

    def _square(self):
        for angle in STALLS:
            (ar, ad), (tr, td), away = along(angle), along(angle + 90), SQUARE_CLEAR + 2.6
            r, d, yaw = SQUARE[0] + ar * away, SQUARE[1] + ad * away, angle + 180
            z = self.g.height(r, d)
            self.put("table", r - ar * 0.4, d - ad * 0.4, yaw + 90, size=(2.6, 0.9, 0.85))
            for t in (-1.35, 1.35):
                for n, tall in ((-1.0, 2.2), (1.0, 2.9)):
                    self.put("trim_post", r + ar * n + tr * t, d + ad * n + td * t, yaw, size=(0.14, 0.14, tall + 0.2), z=z - 0.2)
            self._face("awning", (r, d), yaw, 0.0, z + 2.0, (3.2, 2.7, 1.05))
            self.put("crate", r + ar * 0.9 + tr * 0.8, d + ad * 0.9 + td * 0.8, angle + 12)
        for angle in (70, 160, 270, 340):
            (ar, ad), away = along(angle), SQUARE_CLEAR + 1.0
            r, d = SQUARE[0] + ar * away, SQUARE[1] + ad * away
            if not in_garden(r, d, 80.0):
                self._lamp(r, d, angle + 180)
        for r, d in BUILDINGS["braziers"]:
            self._brazier(r, d)
        self.put("well", SQUARE[0] + 22, SQUARE[1] + 8, 30, 1.15)

    def _bell(self):
        """The town bell's timber frame, facing the square, with an incense bowl on each side. The bell itself is an actor (build_bell)."""
        plan = BUILDINGS["bell"]
        spot, high, half = tuple(plan["at"]), plan["frame_height"], plan["frame_width"] / 2
        yaw = yaw_to(spot, SQUARE)
        (sr, sd), z = along(yaw + 90), self.g.height(*spot)
        for side in (-1, 1):
            r, d = spot[0] + sr * side * half, spot[1] + sd * side * half
            self.put("post", r, d, yaw, size=(0.32, 0.32, high + 0.6), z=self.g.height(r, d) - 0.6)
        self.put("beam", *spot, yaw=yaw + 90, size=(2 * half + 0.9, 0.34, 0.34), z=z + high - 0.1)
        self.bell = Placed("post", spot[0], spot[1], z + high - 0.1, yaw)       # where it hangs: under the beam
        self.incense = []
        for side in (-1, 1):
            away = half + plan["incense_gap"]
            bowl = self.put("incense", spot[0] + sr * side * away, spot[1] + sd * side * away, yaw, size=plan["incense_size"])
            self.incense.append((bowl.r, bowl.d, bowl.z + plan["incense_size"][2]))

    def _plots(self):
        """Staked building ground: corner and middle stakes, with a pile of timber on the ones kept for the town."""
        self.plots = []
        for plot in PLOTS:
            spot, yaw, (x, y) = tuple(plot["at"]), plot_yaw(plot), plot["size"]
            (fr, fd), (sr, sd) = along(yaw), along(yaw + 90)
            for f in (-1, 0, 1):
                for s in (-1, 0, 1):
                    if f or s:
                        self.put("stake", spot[0] + fr * f * x / 2 + sr * s * y / 2, spot[1] + fd * f * x / 2 + sd * s * y / 2, yaw,
                                 size=(0.14, 0.14, 1.5 if f and s else 0.9), lift=-0.4)
            if plot["for"] == "npc":
                for i, (s, high) in enumerate(((-0.3, 0), (0, 0), (0.3, 0), (-0.15, 0.22), (0.15, 0.22))):
                    self.put("timber", spot[0] + sr * (y / 2 - 1.5 + s), spot[1] + sd * (y / 2 - 1.5 + s), yaw + 2 * i - 4, size=(3.2, 0.24, 0.24), lift=high)
            self.plots.append(self._solid(spot, yaw, (x, y, 1.0), self.g.height(*spot)))

    # -------------------------------------------------------- country
    def _fence(self, line):
        for a, b in zip(line, line[1:]):
            count = max(1, round(math.dist(a, b) / 2.15))
            for i in range(count):
                f = (i + 0.5) / count
                r, d = a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f
                if road_gap(r, d) > 0.9 and bridge_gap(r, d) > 0.8:
                    self.put("fence", r, d, yaw_to(a, b) + self.rng.uniform(-3, 3), size=(math.dist(a, b) / count * 1.03, 0.12, 1.15), lift=-0.08)

    def _fields(self):
        for line in FENCES:
            self._fence(line)
        for field in FIELDS:
            a, b = field[0], field[1]
            yaw = yaw_to(a, b)
            (ar, ad), (tr, td) = along(yaw), along(yaw + 90)
            for row in range(-60, 61):
                run = [m * 0.5 for m in range(-160, 161) if inside(field, a[0] + ar * m * 0.5 + tr * row * 1.3, a[1] + ad * m * 0.5 + td * row * 1.3)]
                for start in range(0, len(run), 12):                    # 6 m pieces, so furrows follow the ground
                    part = run[start:start + 12]
                    m, long = (part[0] + part[-1]) / 2, part[-1] - part[0] + 0.5
                    if long > 1.0:
                        self.put("furrow", a[0] + ar * m + tr * row * 1.3, a[1] + ad * m + td * row * 1.3, yaw + 90, size=(0.85, long * 1.2, 0.6), lift=-0.36)

    def _rocks(self):
        rng = self.rng
        for (u, v), wide in ROCKS:
            spot = self.g.hit(u, v)
            size = wide / FOCAL * spot[1]
            self.put("boulder", *spot, yaw=rng.uniform(0, 360), scale=size / 2.4, lift=-0.28 * size / 2.4 * 1.59)
        # The banks' boulders lie where the water has washed them out: in loose groups on the waterline, bedded in, some all but drowned.
        for i in range(0, len(WALL)):
            self._washed(_push(i, 5.0), _push(i, 6.0), 0.36)
        for line, half in CHANNELS[1:]:
            for (ar, ad), (br, bd) in zip(line, line[1:]):
                long = max(0.01, math.dist((ar, ad), (br, bd)))
                for side in (-1, 1):
                    nr, nd = (bd - ad) / long * side, -(br - ar) / long * side
                    far = half + 9.0
                    self._washed((ar - nr * far, ad - nd * far), (ar - nr * (far - 1.0), ad - nd * (far - 1.0)), 0.22)

    def _washed(self, start, step, chance):
        """Perhaps a boulder and some reeds on the waterline met by walking from start (on land) a metre at a time towards the water."""
        rng, (r, d) = self.rng, start
        nr, nd = step[0] - r, step[1] - d
        out = next((m / 4.0 for m in range(0, 72) if self.g.height(r + nr * m / 4.0, d + nd * m / 4.0) < WATER), None)
        if out in (None, 0.0):
            return
        wr, wd = r + nr * out, d + nd * out
        if bridge_gap(wr, wd) < 3.0 or road_gap(wr, wd) < 2.5:
            return
        stony = smooth(0.45, 0.70, noise(wr, wd, 26.0, 621))
        if rng.random() < chance * stony:
            k = 0.3 + 0.9 * rng.random() ** 2
            away = rng.uniform(-0.5, 1.3)
            self.put("boulder", wr + nr * away, wd + nd * away, rng.uniform(0, 360), k, lift=-rng.uniform(0.45, 0.75) * k, tilt=rng.uniform(-8, 8))
        if stony < 0.3 and noise(wr, wd, 19.0, 622) > 0.5:
            for _ in range(rng.randint(1, 3)):
                away = rng.uniform(-0.3, 1.2)
                self.put(rng.choice(("reeds", "reeds2")), wr + nr * away + rng.uniform(-1, 1), wd + nd * away + rng.uniform(-1, 1), rng.uniform(0, 360), rng.uniform(0.7, 1.1), lift=-0.06)

    def open_ground(self, r, d, road=2.5, water=4.0):
        """True where plants may stand: off roads, water, bridges, fields, the town and the player starts."""
        return (road_gap(r, d) > road and Terrain._water(r, d) > water and bridge_gap(r, d) > 2.0 and not in_field(r, d) and not in_plot(r, d, 1.0)
                and nearest(WALL, r, d, closed=True)[0] > 4.0 and not inside(WALL, r, d) and not (abs(r) < 19 and -36 < d < 5))

    def _trees(self):
        rng, g = self.rng, self.g
        for u, d, tall in FRAME_TREES:
            r = (u - CENTRE) / FOCAL * d
            self.put(rng.choice(("spruce2", "spruce3")), r, d, rng.uniform(0, 360), tall / 12.0, lift=-0.2)
        for key, spot, k in LONE_TREES:
            self.put("spruce3" if key == "pine" else key, *spot, yaw=rng.uniform(0, 360), scale=k, lift=-0.2)
        lo, hi = -900, 2300
        step = 9.5
        for a in range(int(lo / step), int(hi / step)):
            for b in range(int(-1400 / step), int(1400 / step)):
                r, d = (b + rng.random()) * step, (a + rng.random()) * step
                x, y = to_world(r, d)
                if not any((x - cx) ** 2 + (y - cy) ** 2 < rad * rad for cx, cy, rad, _ in ZONES) or max(abs(x), abs(y)) > HALF - 3000:
                    continue
                mid, half, _ = table(VALLEY, d)
                past, wood = abs(r - mid) - half, noise(r, d, 95.0, 11) + 0.35 * (noise(r, d, 30.0, 12) - 0.5)
                if abs(r) < 0.62 * d + 6 and d < 170:             # the opening view stays open in front
                    continue
                if past < -15 or d < 60:                          # valley floor: strips of wood away from the town
                    dense = d > 545 and wood > 0.64
                    lone = 0.012
                else:
                    dense = wood > 0.36
                    lone = 0.10
                if not dense and rng.random() > lone:
                    continue
                h = g.height(r, d)
                if h < 2.6 or h > 175 + 60 * (noise(r, d, 60.0, 13) - 0.5) or not self.open_ground(r, d, 4.0, 6.0) or g.slope(r, d) > 0.75:
                    continue
                # Full green spruces, and here and there an old bare pine.
                key = "pine" if rng.random() < 0.03 else rng.choice(("spruce1", "spruce2", "spruce3"))
                self.put(key, r, d, rng.uniform(0, 360), rng.uniform(0.75, 1.55), lift=-0.35)

    def _meadow(self):
        """Grass, ferns, bushes and stones near the overlook, the roads and the town."""
        rng, g = self.rng, self.g
        for _ in range(60000):
            d = rng.uniform(-45, 340) if rng.random() < 0.5 else rng.uniform(-40, 130)
            r = rng.uniform(-60, 60) if d < 60 else rng.uniform(-170, 175)
            if (inside(WALL, r, d) and (packed(r, d) or nearest(WALL, r, d, closed=True)[0] < 0.6)) or not (inside(WALL, r, d) or self.open_ground(r, d, 0.6, 1.5)):
                continue
            clump = noise(r, d, 16.0, 21)
            key = ("grass_long" if clump > 0.66 else "grass") if rng.random() < 0.93 else "fern"
            k = rng.uniform(0.7, 1.25) * (0.55 if math.hypot(r, d) < 12 else 1.0)       # short grass where the new players stand
            self.put(key, r, d, rng.uniform(0, 360), k, lift=-0.04)
        for _ in range(1500):
            r, d = rng.uniform(-190, 190), rng.uniform(-60, 460)
            if self.open_ground(r, d, 1.8, 2.0) and noise(r, d, 28.0, 22) > 0.55 and not (abs(r) < 0.45 * d + 4 and d < 45):
                self.put(rng.choice(("bush", "bush2")), r, d, rng.uniform(0, 360), rng.uniform(0.4, 0.95), lift=-0.1)
        for _ in range(420):
            r, d = rng.uniform(-190, 190), rng.uniform(5, 460)
            if self.open_ground(r, d, 1.5, 2.0):
                k = rng.uniform(0.5, 1.6)
                self.put("stones", r, d, rng.uniform(0, 360), k, lift=-0.15 * k)

    def _starts(self):
        cols, rows, gap = STARTS
        return [((c - (cols - 1) / 2) * gap, -3.0 - w * gap) for w in range(rows) for c in range(cols)]

    def _water_tiles(self, size=15.0):
        """Middles of the square water sheets (at height WATER) that cover the river, the moat and the lake."""
        seen_tiles = set()
        for line, half in CHANNELS:
            for r, d in line:
                reach = int((half + 7.0) / size) + 1
                for a in range(-reach, reach + 1):
                    for b in range(-reach, reach + 1):
                        seen_tiles.add((math.floor(r / size) + a, math.floor(d / size) + b))
        reach = int(LAKE[1] * 1.3 / size) + 2
        for a in range(-reach, reach + 1):
            for b in range(-reach, reach + 1):
                seen_tiles.add((math.floor(LAKE[0][0] / size) + a, math.floor(LAKE[0][1] / size) + b))
        out = []
        for a, b in sorted(seen_tiles):
            r, d = (a + 0.5) * size, (b + 0.5) * size
            probes = [(r + u * size / 6, d + v * size / 6) for u in range(-3, 4) for v in range(-3, 4)]
            if any(Terrain._water(*p) < 3.0 and self.g.height(*p) < WATER for p in probes):
                out.append((r, d))
        return out


def load_raw(path):
    raw = array.array("H")
    with open(path, "rb") as f:
        raw.fromfile(f, N * N)
    return raw


# ---------------------------------------------------------------- the town's entry in Data/World/sundered_reach_sites.json
def _thin(line, slack=1.5):
    """Drops points that lie within `slack` metres of the simplified line."""
    if len(line) < 3:
        return list(line)
    far, at = max((nearest([line[0], line[-1]], *p)[0], i) for i, p in enumerate(line))
    return [line[0], line[-1]] if far < slack else _thin(line[:at + 1], slack)[:-1] + _thin(line[at:], slack)


def add_to_plan(plan):
    """Puts the town (last, so the other sites keep their dressing) and its two roads into the site plan. Safe to repeat."""
    plan["sites"] = [s for s in plan["sites"] if s["id"] != SITE_ID]
    if not {"hamlet_14", "hamlet_01"} <= {s["id"] for s in plan["sites"]}:
        raise SystemExit("hamlet_14 and hamlet_01 are gone from the plan: re-aim the 'left' and 'right' roads in start_town_layout.py")
    plan["roads"] = [r for r in plan["roads"] if SITE_ID not in (r["from"], r["to"]) and {r["from"], r["to"]} != {"hamlet_14", "hamlet_01"}]
    x, y = to_world(*SQUARE)
    plan["sites"].append({"id": SITE_ID, "kind": "town", "x": round(x), "y": round(y), "z": round(PLAIN * 100), "faction": SITE_FACTION,
                          "buildings": len(HOUSES) + 1, "name": SITE_NAME, "layout": "start_town", "water_m": 45})
    into_town = [GATES[0][2], GATES[0][1], SQUARE]
    for other, road in (("hamlet_14", "left"), ("hamlet_01", "right")):
        line = _thin(ROADS[road][1][::-1] + ROADS["main"][1] + into_town)
        length = sum(math.dist(a, b) for a, b in zip(line, line[1:]))
        plan["roads"].append({"from": other, "to": SITE_ID, "length_m": round(length), "points": [[round(v) for v in to_world(*p)] for p in line]})
    return plan


def add_name(names):
    """The town's entry in Data/World/site_names.json."""
    names[SITE_ID] = {"Name": SITE_NAME, "Region": "Region_" + SITE_NAME.replace(" ", ""), "Faction": SITE_FACTION, "Kind": "town", "KnownFor": SITE_KNOWN_FOR}
    return names
