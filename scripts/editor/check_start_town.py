"""Checks the starting town's layout without the editor: room for 100 players, nothing overlapping, no holes in the wall, dry
roads, walkable slopes, and a clear way from the overlook to the square. Plain Python, about a minute:
  python scripts/editor/check_start_town.py [path to an unstamped or stamped sundered_reach.r16]
Prints one line per check and exits with 1 if any fails.
"""
import collections, math, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import start_town_layout as town
import stamp_start_town as stamp

PLAYERS, ROOM_EACH = 100, 60.0          # free square metres inside the walls each player should have at least
failed = 0


def check(name, ok, detail):
    global failed
    failed += not ok
    print("%-4s %s: %s" % ("ok" if ok else "FAIL", name, detail))


def corners(item, pad=0.0):
    (ar, ad), (tr, td), (x, y, _) = town.along(item.yaw), town.along(item.yaw + 90), item.extent()
    x, y = x / 2 + pad, y / 2 + pad
    return [(item.r + ar * u * x + tr * v * y, item.d + ad * u * x + td * v * y) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))]


def apart(a, b):
    """Gap between two convex shapes along their best separating side (negative = overlapping)."""
    best = -1e9
    for shape in (a, b):
        for (px, py), (qx, qy) in zip(shape, shape[1:] + shape[:1]):
            size = math.hypot(qx - px, qy - py)
            nx, ny = (qy - py) / size, (px - qx) / size
            pa, pb = [x * nx + y * ny for x, y in a], [x * nx + y * ny for x, y in b]
            best = max(best, min(pb) - max(pa), min(pa) - max(pb))
    return best


path = sys.argv[1] if len(sys.argv) > 1 else (stamp.BEFORE if os.path.exists(stamp.BEFORE) else stamp.R16)
raw = town.load_raw(path)
stamped = town.Terrain(raw).stamp()
ground = town.Ground(stamped)
place = town.Town(ground)

outside = sum(1 for k, (a, b) in enumerate(zip(raw, stamped))
              if a != b and not town.in_zone(-town.HALF + (k % town.N) * town.SCALE_XY, -town.HALF + (k // town.N) * town.SCALE_XY, town.RIM))
check("terrain outside the town's area", outside == 0, "%d heights changed" % outside)

# Buildings
shapes = [corners(h) for h in place.homes]
pairs = [(apart(a, b), i, j) for i, a in enumerate(shapes) for j, b in enumerate(shapes[:i])]
check("houses apart", min(pairs)[0] >= 1.5, "closest pair %.1f m (houses %d and %d)" % min(pairs))
wall_gap = min((town.nearest(town.WALL, r, d, closed=True)[0] if town.inside(town.WALL, r, d) else -1.0, i) for i, s in enumerate(shapes) for r, d in s)
check("houses inside the wall", wall_gap[0] >= 1.0, "closest corner %.1f m from it (house %d)" % wall_gap)
square = min((town.nearest(s, *town.SQUARE, closed=True)[0], i) for i, s in enumerate(shapes))
check("square clear", square[0] >= town.SQUARE_CLEAR, "%.1f m to the nearest house (%d), needs %.0f" % (square + (town.SQUARE_CLEAR,)))
solid = [i for i in place.items if town.ASSETS[i.key][2] == "props" and i.key != "torch"]
patch = [i.key for i in solid + place.homes if any(town.in_garden(*c) for c in corners(i) + [(i.r, i.d)])]
check("town garden clear", not patch, "in the plots: %s" % (patch or "nothing"))
gates = min((town.nearest(s, *g, closed=True)[0], n, i) for i, s in enumerate(shapes) for n, g, _ in town.GATES)
check("gates clear", gates[0] >= 7.0, "%.1f m from the %s gate to house %d" % gates)
clash = [(i.key, k) for i in solid for k, s in enumerate(shapes) if apart(corners(i), s) < 0.0]
check("props clear of houses", not clash, clash or "none inside a house")

doors = []
for n, (inner, outer, floor) in enumerate(place.doors):
    step = floor - ground.height(*outer)
    shut = [i.key for i in solid if math.dist((i.r, i.d), outer) < 0.7 + 0.4 * max(i.extent()[:2])] + [k for k, s in enumerate(shapes) if k != n and town.inside(s, *outer)]
    if step > 0.42 or shut:
        doors.append((n, round(step, 2), shut))
check("doors reachable", not doors, doors or "%d doors, highest step %.2f m" % (len(place.doors), max(f - ground.height(*o) for _, o, f in place.doors)))
buried = [(n, round(min(h.z - ground.height(*c) for c in corners(h)), 2)) for n, h in enumerate(place.homes) if min(h.z - ground.height(*c) for c in corners(h)) < 0.0]
check("no ground through a floor", not buried, buried or "every floor is above the ground under it")

# Bell
spot, plan = place.bell, town.BUILDINGS["bell"]
hang = spot.z - ground.height(spot.r, spot.d) - plan["mesh_height"]
near = min(town.nearest(s, spot.r, spot.d, closed=True)[0] for s in shapes)
check("bell clear of the ground", 0.9 <= hang <= 2.6, "%.1f m under it" % hang)
check("room to gather at the bell", near >= plan["gather_to"] and not town.in_garden(spot.r, spot.d, 100.0 * plan["gather_from"]), "nearest house %.1f m away, people stand up to %.0f m out" % (near, plan["gather_to"]))
kit = [(0, 0), (0, -350), (400, 0), (-400, 0), (0, 400), (250, 250), (-250, -250), (-250, 250), (220, 220)]     # SpawnSettlementKit and the job board, cm from the square
(cx, cy), (bx, by) = town.to_world(*town.SQUARE), town.to_world(spot.r, spot.d)
free = min(math.hypot(cx + x - bx, cy + y - by) / 100.0 for x, y in kit) - plan["frame_width"] / 2 - plan["incense_gap"]
check("bell clear of the square's stations", free >= 2.0, "%.1f m between them" % free)

# Plots
grounds = [corners(p) for p in place.plots]
crossed = [(town.PLOTS[a]["id"], what) for a, p in enumerate(grounds) for what, others in (("house", shapes), ("plot", grounds[:a])) for o in others if apart(p, o) < 1.5]
check("plots apart", not crossed, crossed or "%d plots clear of houses and each other" % len(grounds))
spots = [(plot, [(p.r + a * p.extent()[0] / 8 * c[0] + b * p.extent()[1] / 8 * s[0], p.d + a * p.extent()[0] / 8 * c[1] + b * p.extent()[1] / 8 * s[1])
                 for c, s in [(town.along(p.yaw), town.along(p.yaw + 90))] for a in range(-4, 5) for b in range(-4, 5)]) for plot, p in zip(town.PLOTS, place.plots)]
poor = [plot["id"] for plot, at in spots if any(town.road_gap(*q) < 2 or town.Terrain._water(*q) < 4 or town.in_field(*q) or town.in_garden(*q)
                                                or (plot["for"] == "npc") != town.inside(town.WALL, *q) for q in at)
        or max(ground.height(*q) for q in at) - min(ground.height(*q) for q in at) > 1.5]
check("plots buildable", not poor, poor or "level, dry and off the roads")
near_home = [plot["id"] for plot in town.PLOTS if plot["for"] == "player" and (math.dist(plot["at"], town.SQUARE) < 150 or min(math.dist(plot["at"], s) for s in place.starts) < 300)]
check("homesteads where the rules allow them", not near_home, near_home or "150 m from the town, 300 m from the player starts")

# Wall
holes = []
solids = [place.tower] + place.piers
for a, b in zip(place.logs, place.logs[1:] + place.logs[:1]):
    steps = max(1, round(math.dist(a, b) / 0.1))
    open_run = longest = 0
    for k in range(1, steps):
        p = (a[0] + (b[0] - a[0]) * k / steps, a[1] + (b[1] - a[1]) * k / steps)
        shut = min(math.dist(p, a), math.dist(p, b)) < town.LOG * 0.6 or any(town.covers(s, *p) for s in solids)
        open_run = 0 if shut else open_run + 0.1
        longest = max(longest, open_run)
    gate = min(math.dist(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2), g) for _, g, _ in town.GATES) < 3.0
    if longest > (town.GATE_WIDTH + 0.3 if gate else 0.15):
        holes.append((round(longest, 1), round(a[0]), round(a[1])))
check("wall closed", not holes, holes or "%d logs, open only between the piers of the %d gates" % (len(place.logs), len(town.GATES)))

# Roads, bridges, water
wet = [(n, round(r), round(d)) for n, (_, line) in town.ROADS.items() for r, d in line if ground.height(r, d) < town.WATER + 0.5 and town.bridge_gap(r, d) > 0
       and town.in_zone(*town.to_world(r, d))]
check("roads dry", not wet, wet[:6] or "above water everywhere except on bridges")
steep = max((abs(ground.height(*a) - ground.height(*b)) / math.dist(a, b), n, round(a[0]), round(a[1]))
            for n, (_, line) in town.ROADS.items() for a, b in zip(line[::2], line[2::2]) if town.bridge_gap(*a) > 3)
check("road slopes", steep[0] < 0.36, "steepest %.0f%% on '%s' at (%d, %d)" % ((steep[0] * 100,) + steep[1:]))
for name, a, b in town.BRIDGES:
    top = max(ground.height(*a), ground.height(*b), town.PLAIN - 0.1) + 0.12
    lips = [top - ground.height(*a), top - ground.height(*b)]
    middle = ground.height((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
    check("bridge " + name, max(lips) <= 0.4 and middle < town.WATER, "%.0f m long, step %.2f / %.2f m, bed at %.1f m" % (math.dist(a, b), *lips, middle))
depth = [town.WATER - ground.height(*p) for line, _ in town.CHANNELS for p in line if town.OUTLET_NEAR.find(*p)[0] > 86.0]
check("river and moat deep", min(depth) > 4.0, "%.1f to %.1f m deep" % (min(depth), max(depth)))
shore = [(math.degrees(math.atan(ground.slope(r, d, 1.0))), round(r), round(d)) for offset in (28.0, 28.7, 29.4, 30.1) for r, d in town._outline(offset, 6.0)
         if abs(ground.height(r, d) - town.WATER) < 0.8]
easy = sum(s[0] < 40.0 for s in shore)
check("moat banks climbable", easy > 0.9 * len(shore), "%d of %d spots at the waterline under 40 degrees, steepest %.0f" % (easy, len(shore), max(shore)[0]))
tiles = {(math.floor(r / 15), math.floor(d / 15)) for r, d in place.water}
bare = [(round(r), round(d)) for line, half in town.CHANNELS for r, d in line for s in (-half, 0, half) for r, d in [(r + s, d), (r, d + s)]
        if ground.height(r, d) < town.WATER and (math.floor(r / 15), math.floor(d / 15)) not in tiles]
check("water covers the river", not bare, bare[:5] or "%d tiles" % len(tiles))
hanging = 0
for r, d in place.water:                    # a tile's outer edge must be underground or meet another tile
    for ar, ad in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        if (math.floor(r / 15) + ar, math.floor(d / 15) + ad) not in tiles:
            hanging += math.dist((r, d), town.JOIN) > 60.0 and sum(ground.height(r + ar * 7.5 + ad * t, d + ad * 7.5 + ar * t) < town.WATER for t in (-7, -3.5, 0, 3.5, 7))
check("no open water edges", hanging == 0, "%d edge points in the air (the Longwater takes over at the lake's outlet)" % hanging)

# Walking: one metre grid, from the player starts to the square; deep water counts as closed, so it must use the roads and bridges
blocked = set()
for item in place.items:
    if item.key in ("log", "tower", "boulder") or town.ASSETS[item.key][2] == "houses" or item in solid or (item.key == "stone" and item.extent()[2] > 2) or item.key == "pine":
        if abs(item.r) < 220 and -60 < item.d < 460:
            shape = corners(item, 0.35) if item.key != "pine" else [(item.r - 0.6, item.d - 0.6), (item.r + 0.6, item.d - 0.6), (item.r + 0.6, item.d + 0.6), (item.r - 0.6, item.d + 0.6)]
            lo = [math.floor(min(c[k] for c in shape)) for k in (0, 1)]
            hi = [math.ceil(max(c[k] for c in shape)) for k in (0, 1)]
            blocked.update((a, b) for a in range(lo[0], hi[0] + 1) for b in range(lo[1], hi[1] + 1) if town.inside(shape, a, b))


def flood(start, bridges=True):
    begin = (round(start[0]), round(start[1]))
    reached, queue = {begin}, collections.deque([begin])
    while queue:
        a, b = queue.popleft()
        for p in ((a + 1, b), (a - 1, b), (a, b + 1), (a, b - 1)):
            if p in reached or p in blocked or not (-220 < p[0] < 220 and -60 < p[1] < 460):
                continue
            deck = bridges and town.bridge_gap(*p) < -0.6
            if not deck and (ground.height(*p) < town.WATER or abs(ground.height(*p) - ground.height(a, b)) > 0.8 and town.bridge_gap(a, b) > 0):
                continue
            reached.add(p)
            queue.append(p)
    return reached


goal = (round(town.SQUARE[0]), round(town.SQUARE[1]))
walk = flood(place.starts[0])
stuck = [s for s in place.starts if (round(s[0]), round(s[1])) not in walk]
check("overlook to square", goal in walk and not stuck, "reachable from %d of %d starts" % (len(place.starts) - len(stuck), len(place.starts)))
check("water rings the town", goal not in flood(place.starts[0], bridges=False), "without its bridges the town cannot be reached dry")
inside = [p for p in walk if town.inside(town.WALL, *p)]
check("room for %d players" % PLAYERS, len(inside) >= PLAYERS * ROOM_EACH, "%d m2 of open ground inside the walls, %.0f m2 each" % (len(inside), len(inside) / PLAYERS))

# Player starts
tilt = max(ground.slope(r, d, 2.0) for r, d in place.starts)
near = min(math.dist(a, b) for i, a in enumerate(place.starts) for b in place.starts[:i])
crowd = [i.key for i in place.items if town.ASSETS[i.key][2] in ("rocks", "trees") and min(math.dist((i.r, i.d), s) for s in place.starts) < 1.2 + 0.4 * max(i.extent()[:2]) * (i.key != "pine")]
check("player starts", len(place.starts) >= PLAYERS and near >= 1.5 and tilt < 0.25 and not crowd, "%d starts, %.1f m apart, slope up to %.0f%%, blocked by %s" % (len(place.starts), near, tilt * 100, crowd or "nothing"))
hidden = [n for n, p in [("tower", town.TOWER), ("square", town.SQUARE)] + [(n, g) for n, g, _ in town.GATES[:2]]
          if any(ground.height(p[0] * f, p[1] * f) > town.EYE + (town.PLAIN + 5 - town.EYE) * f for f in [k / 60 for k in range(1, 59)])]
check("town in view from the overlook", not hidden, hidden or "nothing in the ground blocks it")
print("%d checks failed" % failed)
sys.exit(1 if failed else 0)
