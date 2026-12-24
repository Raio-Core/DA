"""Cuts the cathedral, windmill and barn out of the packs' demo maps (exported part lists) into Data/World/landmark_kits.json.
  python scripts/editor/make_landmark_kits.py <folder with abbey.json and windmills.json>
Each part: [mesh index, x, y, z, roll, pitch, yaw, sx, sy, sz], cm from the kit's middle at ground level."""
import json, math, os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SKIP = ("bottle", "candle", "forniture", "tree", "bush", "leaves", "ivy", "glass", "cube", "plane", "skeleton", "plank", "tomb", "wooden", "sphere")


def cut(parts, origin, keep):
    meshes, out = [], []
    for p in parts:
        if keep(p):
            if p["mesh"] not in meshes:
                meshes.append(p["mesh"])
            t = p["t"]
            out.append([meshes.index(p["mesh"])] + [round(t[i] - origin[i], 1) for i in range(3)] + [round(v, 2) for v in t[3:6]] + [round(v, 3) for v in t[6:]])
    return {"meshes": meshes, "parts": out}


def main(folder):
    abbey, mill = (json.load(open(os.path.join(folder, n + ".json"))) for n in ("abbey", "windmills"))
    name = lambda p: p["mesh"].split("/")[-1].lower()
    near = lambda p, x, y, r: math.hypot(p["t"][0] - x, p["t"][1] - y) < r
    kits = {
        "cathedral": cut(abbey, (117800.0, -14950.0, -830.0), lambda p: "Abandoned_Cathedral/Assets" in p["mesh"] and p["t"][0] > 115000 and -17400 < p["t"][1] < -12000
                         and not any(k in name(p) for k in SKIP)),
        "windmill": cut(mill, (-4516.6, 1854.0, 1620.0), lambda p: "windmill" in name(p) and "fan" not in name(p) and near(p, -4516.6, 1854.0, 700)),
        "barn": cut(mill, (-2863.0, -954.9, 1550.0), lambda p: near(p, -2863.0, -954.9, 1000) and any(k in name(p) for k in ("barn", "door", "roof", "boards", "board4m", "beamvert"))),
    }
    kits["windmill"]["fan"] = [-145.6, -87.1, 600.0, 30.0]
    with open(os.path.join(ROOT, "Data", "World", "landmark_kits.json"), "w", newline="\n") as f:
        json.dump(kits, f, separators=(",", ":"))
    print({k: (len(v["parts"]), len(v["meshes"])) for k, v in kits.items()})


if __name__ == "__main__":
    main(sys.argv[1])
