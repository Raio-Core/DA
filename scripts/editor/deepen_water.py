"""Cuts the world's rivers and lakes deep enough to swim in, leaving the road fords wadeable. Plain Python, no editor needed:
  python scripts/editor/shape_world.py && python scripts/editor/deepen_water.py && python scripts/editor/stamp_start_town.py
The banks within 24 m of the water are eased down to it along the smooth line of shore.py; everything beyond keeps its height. The starting town's own
river, moat and lake are cut by stamp_start_town.py.
"""
import json, math, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import shore
import start_town_layout as town

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
R16 = os.path.join(ROOT, "Saved", "Terrain", "sundered_reach.r16")
N, STEP, HALF = town.N, town.SCALE_XY, town.HALF
RIVER_DEPTH = {"longwater": 5.0, "merewater": 3.5, "brant": 3.2, "saltcreek": 3.0}      # metres in midstream
LAKE_DEPTH = {"greymere": 9.0, "heronstand": 6.0, "drownedbell": 7.0, "saltlick": 3.5}
BANK = 2400.0                           # the land is eased down to the water over this many cm


def ss(a, b, v):
    v = max(0.0, min(1.0, (v - a) / (b - a)))
    return v * v * (3.0 - 2.0 * v)


def bed_shape(depth, wide, gap):
    """How far below the water the bed is, gap cm out from the waterline. It sets off at the bank's own slope, so the ground crosses
    the water evenly and its edge comes out as a curve, not as the steps of the height grid."""
    t = max(0.0, min(1.0, gap / wide))
    return depth * (0.5 * t + 0.5 * t * t * (3.0 - 2.0 * t))


def deepen(raw, water):
    to_cm = town.SCALE_Z / 128.0
    shores, changed = shore.Shores(water["bodies"]), 0
    boxes = set()
    for i, j in shores.grid:
        boxes.add((i, j))
    for body in shores.bodies:
        if body["kind"] == "lake":
            xs, ys = [p[0] for p in body["shore"]], [p[1] for p in body["shore"]]
            boxes |= {(i, j) for i in range(math.floor(min(xs) / shore.BUCKET), math.floor(max(xs) / shore.BUCKET) + 1)
                      for j in range(math.floor(min(ys) / shore.BUCKET), math.floor(max(ys) / shore.BUCKET) + 1)}
    for i, j in boxes:
        for b in range(math.ceil((j * shore.BUCKET + HALF) / STEP), math.ceil(((j + 1) * shore.BUCKET + HALF) / STEP)):
            for a in range(math.ceil((i * shore.BUCKET + HALF) / STEP), math.ceil(((i + 1) * shore.BUCKET + HALF) / STEP)):
                if not (0 <= a < N and 0 <= b < N):
                    continue
                k, x, y = b * N + a, -HALF + a * STEP, -HALF + b * STEP
                spot = shores.at(x, y)
                if spot is None or spot.gap < -BANK or town.in_zone(x, y):
                    continue
                h, river = (raw[k] - 32768) * to_cm, spot.body["kind"] == "river"
                depth = (RIVER_DEPTH if river else LAKE_DEPTH)[spot.body["id"]] * 100.0
                wide = spot.half * 0.8 if river else 6000.0
                if spot.gap >= 0.0:
                    want = min(h, spot.z - bed_shape(depth, wide, spot.gap)) if h < spot.z else spot.z - bed_shape(depth, wide, spot.gap)
                else:
                    slope = max(0.10, min(0.30, 0.5 * depth / wide))
                    want = h + (spot.z - slope * spot.gap - h) * (1.0 - ss(500.0, BANK, -spot.gap))
                    want = max(want, spot.z + min(60.0, slope * -spot.gap))        # never a hollow below the water behind the bank
                for ford in water["fords"]:
                    away = ford["half_width"] + 1400.0 + 1800.0                    # shape_world.py's knee-deep crossing, then a slope down
                    want = h + (want - h) * ss(away, away + 4000.0, math.hypot(x - ford["x"], y - ford["y"]))
                value = max(0, min(65535, round(32768 + want / to_cm)))
                changed += value != raw[k]
                raw[k] = value
    return changed


def main():
    raw = town.load_raw(R16)
    with open(os.path.join(ROOT, "Data", "World", "sundered_reach_water.json"), encoding="utf-8") as f:
        water = json.load(f)
    print("rivers and lakes: lowered %d of %d heights" % (deepen(raw, water), len(raw)))
    with open(R16, "wb") as f:
        raw.tofile(f)


if __name__ == "__main__":
    main()
