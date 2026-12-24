"""Swaps DarkAge's engine-shape stand-ins (cubes, cones, cylinders, spheres) for meshes from the packs on THIS machine,
or for simple meshes it builds itself when no pack has one. Nothing from a pack is copied, moved or committed.

Three kinds of stand-in, all found and handled here:
  actor slots     C++ actors that still draw an engine shape: crafting stations, gather nodes, chests, bells, merchants,
                  job boards, dice tables, market stalls, dungeon gates. The chosen meshes go to Project Settings > Game >
                  DarkAge Placeholder Art and are drawn over the shapes in play (UDAPlaceholderArtSubsystem). Looks only:
                  the shape stays as an invisible box, so prompts, collision and the server are unchanged.
  discovery looks Project Settings > Game > DarkAge Exploration > Looks (the markers for lookouts, barrows, cairns...).
  level groups    plain mesh actors and instanced groups in the OPEN level that use an engine or prototype shape, grouped
                  by label (ST_wall_tips, ST_fields...). These are changed in the level itself, with undo.

Run it in the editor's Output Log (Python), with the map you want dressed open (usually Lvl_SunderedReach):
  py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_placeholders.py" scan
      Looks through every static mesh under /Game and writes, for each slot, the best few matches with a score:
        Saved/DarkAgeArt/placeholder_art_review.json   (edit "chosen" here to pick another, "" to leave a slot alone)
        Saved/DarkAgeArt/placeholder_art_review.md     (the same, easy to read)
      Changes nothing.
  py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_placeholders.py" apply
      Builds any made meshes still missing (Content/DarkAge/Art/Meshes), writes the actor slots and discovery looks to
      Config/DefaultGame.ini, swaps the level groups (Ctrl+Z undoes it) and saves. Run scan first.
  py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_placeholders.py" make
      Only (re)builds the made meshes.
Keywords, sizes and level rules are in Data/Art/placeholder_slots.json. Guide: Docs/TDD/18-Placeholder-Art.md.
Without Unreal:  python dress_placeholders.py selftest   (checks the sums and writes the made meshes as .obj previews)
"""
import json, math, os, re, sys

try:
    import unreal
except ImportError:
    unreal = None

ROOT = "D:/Work Station/Projects/UE/DA"
if unreal is not None:
    ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()).rstrip("/")
MODE = "scan"                      # scan, apply, make; a word after the script path wins
SAVE_AFTER_APPLY = True            # False leaves the level and meshes unsaved, to look first (File > Save All later)
REBUILD_MADE_MESHES = False        # True rebuilds SM_DA_* meshes that already exist
MIN_SCORE = 8                      # below this a pack match is not trusted; a made mesh is used if the slot has one
SLOTS_FILE = ROOT + "/Data/Art/placeholder_slots.json"
OUT_DIR = ROOT + "/Saved/DarkAgeArt"
REVIEW_JSON = OUT_DIR + "/placeholder_art_review.json"
REVIEW_MD = OUT_DIR + "/placeholder_art_review.md"
PLACEHOLDER_ROOTS = ("/Engine/BasicShapes/", "/Game/LevelPrototyping/Meshes/")


# ---------------------------------------------------------------- plain Python: words, scores, sums, made shapes

def words_of(text):
    """'SM_TanningRack_01' -> ['sm', 'tanning', 'rack', '01']"""
    text = re.sub(r"([a-z])([A-Z])", r"\1 \2", text)
    text = re.sub(r"([A-Za-z])([0-9])", r"\1 \2", text)
    return [w for w in re.split(r"[^A-Za-z0-9]+", text.lower()) if w]


def parse_size(text):
    """ApproxSize tag, '200x100x150' -> (200.0, 100.0, 150.0)."""
    try:
        parts = [float(p) for p in str(text).lower().split("x")]
        return tuple(parts) if len(parts) == 3 else None
    except ValueError:
        return None


def score(path, words, avoid, prefer_roots, size_cm=None, approx=None):
    """Higher is better; None when no wanted word is in the name or its folders at all."""
    name = path.rsplit("/", 1)[-1].split(".")[0]
    name_lc = name.lower().replace("_", "").replace("-", "")
    name_words = set(words_of(name))
    folder_words = set(w for part in path.split("/")[:-1] for w in words_of(part))
    total, hit = 0.0, False
    for raw in words:
        w = raw.lower().replace("_", "")
        if w in name_words or raw.lower() in name_words:
            total, hit = total + 10, True
        elif len(w) >= 4 and w in name_lc:
            total, hit = total + 6, True
        elif w in folder_words:
            total, hit = total + 3, True
    if not hit:
        return None
    for raw in avoid:
        w = raw.lower()
        if w in name_words or (len(w) >= 4 and w in name_lc):
            total -= 12
    if any(path.startswith(root + "/") for root in prefer_roots):
        total += 4
    if name.lower().startswith("sm_"):
        total += 1
    if size_cm and approx:
        ratio = max(approx) / max(1.0, max(size_cm))
        if ratio > 0:
            total -= min(8.0, abs(math.log2(ratio)) * 2.5)
    return round(total, 2)


def label_prefix(label):
    """'SR_house_12' -> 'SR_house'; 'ST_wall_tips' stays."""
    out = label
    while True:
        cut = re.sub(r"[_\- ]?\d+$", "", out)
        if cut == out:
            return out
        out = cut


def _corners(lo, hi):
    return [(x, y, z) for x in (lo[0], hi[0]) for y in (lo[1], hi[1]) for z in (lo[2], hi[2])]


def _yaw(p, yaw):
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return (p[0] * c - p[1] * s, p[0] * s + p[1] * c, p[2])


def _aabb(points):
    return tuple(min(p[i] for p in points) for i in range(3)), tuple(max(p[i] for p in points) for i in range(3))


def _ratio(want, have):
    return want / have if have > 0.001 and want > 0.001 else 1.0


def dress(shape_lo, shape_hi, shape_scale, mesh_lo, mesh_hi, fit="None", yaw=0.0, scale=1.0, stand=True):
    """Same sums as FDAPlaceholderArtRules::ComputeDressTransform, turning by yaw only. Returns (location, scale):
    location in cm along the shape's axes, scale for the mesh in the world."""
    s = [abs(v) for v in shape_scale]
    lo = tuple(shape_lo[i] * s[i] for i in range(3))
    hi = tuple(shape_hi[i] * s[i] for i in range(3))
    size = [hi[i] - lo[i] for i in range(3)]
    t_lo, t_hi = _aabb([_yaw(p, yaw) for p in _corners(mesh_lo, mesh_hi)])
    t_size = [t_hi[i] - t_lo[i] for i in range(3)]
    fit = fit.lower()
    if fit == "footprint":
        k = _ratio(max(size[0], size[1]), max(t_size[0], t_size[1]))
        f = [k, k, k]
    elif fit == "height":
        k = _ratio(size[2], t_size[2])
        f = [k, k, k]
    elif fit == "stretch":
        f = [_ratio(size[i], t_size[i]) for i in range(3)]
        if round(yaw / 90.0) % 2:      # a quarter turn swaps which of the mesh's own axes faces X
            f[0], f[1] = f[1], f[0]
    else:
        f = [1.0, 1.0, 1.0]
    final = [f[i] * scale for i in range(3)]
    p_lo, p_hi = _aabb([_yaw((c[0] * final[0], c[1] * final[1], c[2] * final[2]), yaw) for c in _corners(mesh_lo, mesh_hi)])
    if not stand:
        return (0.0, 0.0, 0.0), tuple(final)
    loc = ((lo[0] + hi[0]) / 2 - (p_lo[0] + p_hi[0]) / 2, (lo[1] + hi[1]) / 2 - (p_lo[1] + p_hi[1]) / 2, lo[2] - p_lo[2])
    return loc, tuple(final)


def _box(lo, hi):
    """Six quads, outward, UVs in metres so wood and stone tile at their own size, U along the longer side."""
    (x0, y0, z0), (x1, y1, z1) = lo, hi
    faces = [
        [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)],
        [(x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1)],
        [(x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1)],
        [(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)],
        [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)],
        [(x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0)],
    ]
    out = []
    for quad in faces:
        nx = [abs(quad[1][i] - quad[0][i]) + abs(quad[2][i] - quad[1][i]) for i in range(3)]
        flat = nx.index(min(nx))              # the axis this face does not run along
        a, b = sorted((i for i in range(3) if i != flat), key=lambda i: -nx[i])  # the grain follows the longer side
        out.append([(p[0], p[1], p[2], p[a] / 100.0, p[b] / 100.0) for p in quad])
    return out


def made_stake_tip(sides=8):
    """A sharpened palisade log end in the engine cone's box: 100 cm, pivot in the middle, point up."""
    r, faces = 50.0, []
    ring = [(r * math.cos(2 * math.pi * i / sides), r * math.sin(2 * math.pi * i / sides)) for i in range(sides)]
    for i in range(sides):
        (ax, ay), (bx, by) = ring[i], ring[(i + 1) % sides]
        u0, u1 = i / sides * 2.0, (i + 1) / sides * 2.0
        faces.append([(ax, ay, -50, u0, 0.0), (bx, by, -50, u1, 0.0), (bx, by, 5, u1, 0.55), (ax, ay, 5, u0, 0.55)])
        faces.append([(ax, ay, 5, u0, 0.55), (bx, by, 5, u1, 0.55), (0.0, 0.0, 50, (u0 + u1) / 2, 1.0)])
    faces.append([(ring[i][0], ring[i][1], -50, ring[i][0] / 100 + 0.5, ring[i][1] / 100 + 0.5) for i in reversed(range(sides))])
    return faces


def made_furrow(steps=8):
    """A ploughed ridge in the engine sphere's box: runs along Y, as the fields lay them, flat underneath, crest at the top."""
    faces = []
    arc = [(-50.0 * math.cos(math.pi * i / steps), -50.0 + 100.0 * math.sin(math.pi * i / steps)) for i in range(steps + 1)]
    for i in range(steps):
        (ay, az), (by, bz) = arc[i], arc[i + 1]
        v0, v1 = i / steps, (i + 1) / steps
        faces.append([(ay, -50, az, 0.0, v0), (ay, 50, az, 1.0, v0), (by, 50, bz, 1.0, v1), (by, -50, bz, 0.0, v1)])
    for y in (-50.0, 50.0):
        cap = [(x, y, z, x / 100 + 0.5, z / 100 + 0.5) for x, z in arc]
        faces.append(cap if y < 0 else list(reversed(cap)))
    faces.append([(-50, 50, -50, 0, 1), (50, 50, -50, 1, 1), (50, -50, -50, 1, 0), (-50, -50, -50, 0, 0)])
    return faces


def made_notice_board():
    """Two posts, a board and a cap, real size (1.8 m wide, 2.2 m tall), pivot on the ground in the middle."""
    faces = []
    for x in (-75.0, 75.0):
        faces += _box((x - 6, -6, 0), (x + 6, 6, 220))
    faces += _box((-80, -2, 90), (80, 2, 190))
    faces += _box((-90, -15, 214), (90, 15, 222))
    return faces


def made_papers():
    """Five notices nailed to the board, a little askew."""
    faces = []
    for x, z, w, h, turn in ((-52, 150, 26, 34, 3), (-16, 158, 22, 30, -4), (14, 138, 30, 38, 2), (50, 156, 24, 30, -2), (48, 116, 20, 26, 6)):
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        corners = [(-w / 2, -h / 2, 0, 1), (w / 2, -h / 2, 1, 1), (w / 2, h / 2, 1, 0), (-w / 2, h / 2, 0, 0)]
        faces.append([(x + a * c - b * s, -2.6, z + a * s + b * c, u, v) for a, b, u, v in corners])
    return faces


def _loft(rings):
    """Boxes stacked on each other: (z, x from, x to, half depth) for every level, sides joined, ends capped."""
    faces = []
    at = lambda r: [(r[1], -r[3], r[0]), (r[2], -r[3], r[0]), (r[2], r[3], r[0]), (r[1], r[3], r[0])]
    uv = lambda p: (p[0], p[1], p[2], (p[0] + p[1]) / 60.0, p[2] / 60.0)
    for low, high in zip(rings, rings[1:]):
        a, b = at(low), at(high)
        for i in range(4):
            j = (i + 1) % 4
            faces.append([uv(a[i]), uv(a[j]), uv(b[j]), uv(b[i])])
    flat = lambda p: (p[0], p[1], p[2], p[0] / 60.0, p[1] / 60.0)
    faces.append([flat(p) for p in reversed(at(rings[0]))])
    faces.append([flat(p) for p in at(rings[-1])])
    return faces


def made_anvil():
    """A smith's anvil, 66 cm long with its horn along +X, 28 cm tall, pivot under the middle."""
    faces = _loft([(0, -19, 19, 13), (4, -19, 19, 13), (8, -11, 11, 8), (15, -10, 10, 7), (20, -24, 20, 7.5), (28, -26, 20, 8)])
    ring = lambda x, r, z: [(x, r * math.cos(2 * math.pi * i / 10), z + r * 0.8 * math.sin(2 * math.pi * i / 10)) for i in range(10)]
    steps = [ring(20, 7.0, 21.5), ring(28, 5.6, 22.6), ring(35, 3.6, 24.0), ring(40, 0.6, 25.5)]
    for a, b in zip(steps, steps[1:]):
        for i in range(10):
            j = (i + 1) % 10
            faces.append([(p[0], p[1], p[2], p[0] / 60.0, k / 10.0) for p, k in ((a[i], i), (b[i], i), (b[j], i + 1), (a[j], i + 1))])
    return faces


def made_anvil_block(sides=12):
    """The sawn log an anvil stands on: 52 cm tall."""
    ring = lambda r, z: [(r * (1 + 0.05 * math.sin(3 * a)) * math.cos(a), r * (1 + 0.05 * math.sin(3 * a)) * math.sin(a), z) for a in (2 * math.pi * i / sides for i in range(sides))]
    a, b, faces = ring(27, 0), ring(24, 52), []
    for i in range(sides):
        j = (i + 1) % sides
        faces.append([a[i] + (i / 4.0, 0.0), a[j] + ((i + 1) / 4.0, 0.0), b[j] + ((i + 1) / 4.0, 0.52), b[i] + (i / 4.0, 0.52)])
    faces.append([p + (p[0] / 100 + 0.5, p[1] / 100 + 0.5) for p in b])
    return faces


def made_awning_frame():
    """Four poles and two rails for a stall 3 m wide (along Y) and 2.2 m deep, higher at the front (+X)."""
    faces = []
    for y in (-150.0, 150.0):
        faces += _box((-114, y - 5, 0), (-104, y + 5, 205))
        faces += _box((104, y - 5, 0), (114, y + 5, 255))
    faces += _box((-113, -160, 199), (-105, 160, 207))
    faces += _box((105, -160, 249), (113, 160, 257))
    return faces


def made_awning(across=16, deep=8):
    """The cloth over the frame: sags between the poles, with a hanging front edge."""
    def point(i, j):
        u, v = i / across, j / deep
        x, y = -122 + 250 * v, -165 + 330 * u
        z = 208 + 54 * v - 15 * math.sin(math.pi * v) * (0.4 + 0.6 * math.sin(math.pi * u)) - 5 * math.sin(math.pi * u)
        return (x, y, z, u * 3.0, v * 2.4)
    faces = [[point(i, j), point(i, j + 1), point(i + 1, j + 1), point(i + 1, j)] for i in range(across) for j in range(deep)]
    for i in range(across):
        a, b = point(i, deep), point(i + 1, deep)
        drop = lambda n: 20 + 5 * math.cos(n * math.pi)
        faces.append([a, (a[0] + 2, a[1], a[2] - drop(i), a[3], a[4] + 0.2), (b[0] + 2, b[1], b[2] - drop(i + 1), b[3], b[4] + 0.2), b])
    return faces


def made_hide_frame():
    """A tanner's stretching frame, 1.7 m wide (along Y) and 1.9 m tall, on two feet, with the lacing."""
    faces = []
    for y in (-85.0, 85.0):
        faces += _box((-4, y - 4, 0), (4, y + 4, 190))
        faces += _box((-35, y - 5, 0), (35, y + 5, 8))
    for z in (22.0, 176.0):
        faces += _box((-3.5, -92, z - 3.5), (3.5, 92, z + 3.5))
    for k in range(6):
        y = -52 + k * 21
        faces += _box((-0.6, y - 0.6, 160), (0.6, y + 0.6, 176)) + _box((-0.6, y - 0.6, 22), (0.6, y + 0.6, 40))
    for k in range(5):
        z = 50 + k * 25
        faces += _box((-0.6, -84, z - 0.6), (0.6, -62, z + 0.6)) + _box((-0.6, 62, z - 0.6), (0.6, 84, z + 0.6))
    return faces


def made_hide(steps=40):
    """The hide itself: neck up, four legs pulled out, belly bowed a little."""
    edge = []
    for i in range(steps):
        a = 2 * math.pi * i / steps
        pull = 1.0 + 0.16 * math.cos(4 * (a - math.pi / 4)) + 0.05 * math.sin(7 * a)
        edge.append((62 * pull * math.cos(a), 98 + 64 * pull * math.sin(a)))
    faces, uv = [], lambda y, z: (y / 130 + 0.5, z / 160)
    for i in range(steps):
        (ay, az), (by, bz) = edge[i], edge[(i + 1) % steps]
        faces.append([(3.0, 0.0, 98.0) + uv(0.0, 98.0), (0.0, ay, az) + uv(ay, az), (0.0, by, bz) + uv(by, bz)])
    return faces


MADE = {"StakeTip": made_stake_tip, "Furrow": made_furrow, "NoticeBoard": made_notice_board, "Papers": made_papers, "Anvil": made_anvil, "AnvilBlock": made_anvil_block,
        "AwningFrame": made_awning_frame, "Awning": made_awning, "HideFrame": made_hide_frame, "Hide": made_hide}


def mesh_bounds(faces):
    return _aabb([(p[0], p[1], p[2]) for face in faces for p in face])


def write_obj(path, faces):
    with open(path, "w") as f:
        f.write("# DarkAge made mesh preview, Z up, cm\n")
        n = 1
        for face in faces:
            for p in face:
                f.write("v %.3f %.3f %.3f\nvt %.4f %.4f\n" % (p[0], p[1], p[2], p[3], p[4]))
            f.write("f " + " ".join("%d/%d" % (n + i, n + i) for i in range(len(face))) + "\n")
            n += len(face)


def selftest():
    loc, sc = dress((-50, -50, -50), (50, 50, 50), (1, 1, 1), (-100, -50, 0), (100, 50, 150))
    assert sc == (1.0, 1.0, 1.0) and abs(loc[2] + 50) < 1e-6, (loc, sc)
    loc, sc = dress((-50, -50, -50), (50, 50, 50), (1, 1, 1), (-100, -50, 0), (100, 50, 150), "footprint")
    assert abs(sc[0] - 0.5) < 1e-6, sc
    loc, sc = dress((-50, -50, -50), (50, 50, 50), (1, 1, 3), (-100, -50, 0), (100, 50, 150), "height")
    assert abs(sc[0] - 2.0) < 1e-6 and abs(loc[2] + 150) < 1e-6, (loc, sc)
    loc, sc = dress((-50, -50, -50), (50, 50, 50), (1, 1, 1), (-100, -50, 0), (100, 50, 150), "stretch", 90)
    assert abs(sc[0] - 0.5) < 1e-6 and abs(sc[1] - 1.0) < 1e-6, sc
    assert words_of("SM_TanningRack_01") == ["sm", "tanning", "rack", "01"]
    assert label_prefix("SR_house_12") == "SR_house" and label_prefix("ST_wall_tips") == "ST_wall_tips"
    forge = score("/Game/ResourcePack/Meshes/SM_Forge_01.SM_Forge_01", ["forge", "anvil"], ["lod"], ["/Game/ResourcePack"], [180, 120, 150], (190, 110, 160))
    store = score("/Game/DarkMedieval/Meshes/SM_Store_01.SM_Store_01", ["ore", "iron"], [], [])
    assert forge and forge > 10 and store is None, (forge, store)
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "DarkAgeArt", "obj")
    os.makedirs(out, exist_ok=True)
    for name, build in MADE.items():
        faces = build()
        lo, hi = mesh_bounds(faces)
        print("%-12s %3d faces, box %s to %s" % (name, len(faces), tuple(round(v, 1) for v in lo), tuple(round(v, 1) for v in hi)))
        write_obj(os.path.join(out, "SM_DA_%s.obj" % name), faces)
    print("selftest ok; previews in", os.path.normpath(out))


# ---------------------------------------------------------------- Unreal

def log(msg):
    unreal.log("[dress] " + msg)


def warn(msg):
    unreal.log_warning("[dress] " + msg)


def tag_value(asset, tag):
    try:
        got = unreal.AssetRegistryHelpers.get_tag_value(asset, tag)
    except Exception:
        return None
    if isinstance(got, tuple):
        return got[1] if got[0] else None
    return got or None


def all_pack_meshes(cfg):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath("/Script/Engine", "StaticMesh")],
                          package_paths=cfg["search"]["roots"], recursive_paths=True)
    skip = tuple(r + "/" for r in cfg["search"]["skip_roots"])
    out = []
    for a in registry.get_assets(flt):
        pkg = str(a.package_name)
        if pkg.startswith(skip):
            continue
        out.append((pkg + "." + str(a.asset_name), parse_size(tag_value(a, "ApproxSize"))))
    return out


def rank(meshes, cfg, words, avoid, size_cm):
    search = cfg["search"]
    found = []
    for path, approx in meshes:
        s = score(path, words, list(search["avoid_words"]) + list(avoid), search["prefer_roots"], size_cm, approx)
        if s is not None:
            found.append({"path": path, "score": s, "size_cm": list(approx) if approx else None})
    found.sort(key=lambda c: (-c["score"], c["path"]))
    return found[:search["candidates_per_slot"]]


def made_path(cfg, name):
    folder = cfg["made_meshes"]["folder"]
    return "%s/SM_DA_%s.SM_DA_%s" % (folder, name, name)


def hand_pick(slot):
    """A pick made by hand in the slots file wins over the scores, on every machine that has the mesh."""
    path = (slot.get("pick") or {}).get("mesh", "")
    if not path:
        return ""
    if "/SM_DA_" in path or unreal.EditorAssetLibrary.does_asset_exist(path):
        return path + "." + path.rsplit("/", 1)[-1]
    warn("the pick %s is not on this machine" % path)
    return ""


def choose(cands, cfg, made=None):
    if cands and cands[0]["score"] >= MIN_SCORE:
        return cands[0]["path"]
    if made:
        return made_path(cfg, made)
    return cands[0]["path"] if cands else ""


def class_named(class_path):
    return getattr(unreal, class_path.rsplit(".", 1)[-1], None)


def shape_of(component):
    mesh = component.get_editor_property("static_mesh")
    return mesh.get_path_name() if mesh else ""


def is_placeholder(path):
    return path.startswith(PLACEHOLDER_ROOTS)


def level_groups(cfg):
    """Placeholder meshes in the open level, by label, leaving out actors dressed in play."""
    runtime = [c for c in (class_named(s["class"]) for s in cfg["actor_slots"]) if c]
    groups, runtime_count = {}, 0
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for actor in eas.get_all_level_actors():
        comps = [c for c in actor.get_components_by_class(unreal.StaticMeshComponent) if is_placeholder(shape_of(c))]
        if not comps:
            continue
        if any(isinstance(actor, cls) for cls in runtime):
            runtime_count += 1
            continue
        prefix = label_prefix(actor.get_actor_label())
        for comp in comps:
            key = "%s | %s | %s" % (prefix, comp.get_name(), shape_of(comp).rsplit("/", 1)[-1].split(".")[0])
            g = groups.setdefault(key, {"label_prefix": prefix, "component": comp.get_name(), "shape": shape_of(comp), "actors": 0, "instances": 0})
            g["actors"] += 1
            if isinstance(comp, unreal.InstancedStaticMeshComponent):
                g["instances"] += comp.get_instance_count()
    return groups, runtime_count


def scan():
    cfg = json.load(open(SLOTS_FILE))
    meshes = all_pack_meshes(cfg)
    log("%d static meshes to choose from" % len(meshes))
    review = {"about": "Edit 'chosen' (an asset path, or \"\" to leave the slot alone), 'fit' (None, Footprint, Height, Stretch), "
                       "'yaw' and 'scale', then run the script with apply.", "actor_slots": [], "discovery_looks": [], "level_groups": []}
    for s in cfg["actor_slots"]:
        cands = rank(meshes, cfg, s["words"], s.get("avoid", []), s.get("size_cm"))
        review["actor_slots"].append({
            "slot": s["slot"], "class": s["class"], "class_here": class_named(s["class"]) is not None,
            "match_property": s.get("match_property", ""), "match_value": s.get("match_value", ""),
            "chosen": hand_pick(s) or choose(cands, cfg, s.get("made_mesh")),
            **dict({"fit": s.get("fit", "None"), "yaw": 0.0, "roll": 0.0, "scale": 1.0, "offset": [0, 0, 0], "materials": [], "parts": []},
                   **{k: v for k, v in (s.get("pick") or {}).items() if k != "mesh" and hand_pick(s)}),
            "note": s.get("note", ""), "candidates": cands})
    for kind, s in cfg["discovery_looks"].items():
        if kind == "about":
            continue
        cands = rank(meshes, cfg, s["words"], s.get("avoid", []), s.get("size_cm"))
        review["discovery_looks"].append({"kind": kind, "chosen": "" if s.get("leave") else hand_pick(s) or choose(cands, cfg), "candidates": cands})
    groups, runtime_count = level_groups(cfg)
    for key, g in sorted(groups.items()):
        hint = next((h for h in cfg["level_hints"] if g["label_prefix"].startswith(h["label_starts"])), {})
        name_words = [w for w in words_of(g["label_prefix"].split("_", 1)[-1]) if not w.isdigit()]
        cands = rank(meshes, cfg, name_words, [], None) if name_words and not hint.get("made_mesh") else []
        chosen = made_path(cfg, hint["made_mesh"]) if hint.get("made_mesh") else choose(cands, cfg)
        review["level_groups"].append(dict(g, group=key, skip=hint.get("skip", ""), chosen="" if hint.get("skip") else chosen,
                                           fit=hint.get("fit", "Footprint"), yaw=0.0, scale=1.0, candidates=cands))
    review["level_name"] = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).get_current_level().get_outer().get_name()
    review["actors_dressed_in_play"] = runtime_count
    review["not_swapped_here"] = cfg["not_swapped_here"]
    os.makedirs(OUT_DIR, exist_ok=True)
    json.dump(review, open(REVIEW_JSON, "w"), indent=2)
    write_md(review)
    picked = sum(1 for r in review["actor_slots"] + review["discovery_looks"] + review["level_groups"] if r["chosen"])
    log("review written: %s (%d of %d slots have a pick)" % (REVIEW_MD, picked,
        len(review["actor_slots"]) + len(review["discovery_looks"]) + len(review["level_groups"])))


def write_md(review):
    def short(p):
        return p.rsplit("/", 1)[-1].split(".")[0] if p else "(left alone)"
    lines = ["# Placeholder art review (%s)" % review.get("level_name", ""), "",
             "Edit `chosen` in placeholder_art_review.json, then run the script with `apply`.", "",
             "## Actors dressed in play", "", "| Slot | Chosen | Score | Next best |", "| --- | --- | --- | --- |"]
    for r in review["actor_slots"]:
        c = r["candidates"]
        top = next((x["score"] for x in c if x["path"] == r["chosen"]), "made" if "/SM_DA_" in r["chosen"] else "")
        nxt = ", ".join(short(x["path"]) for x in c if x["path"] != r["chosen"])[:120]
        flag = "" if r["class_here"] else " (class not built yet)"
        lines.append("| %s%s | %s | %s | %s |" % (r["slot"], flag, short(r["chosen"]), top, nxt))
    lines += ["", "## Discovery markers", "", "| Kind | Chosen | Next best |", "| --- | --- | --- |"]
    for r in review["discovery_looks"]:
        lines.append("| %s | %s | %s |" % (r["kind"], short(r["chosen"]), ", ".join(short(x["path"]) for x in r["candidates"][1:4])))
    lines += ["", "## Level groups", "", "| Group | Count | Chosen | Note |", "| --- | --- | --- | --- |"]
    for r in review["level_groups"]:
        count = "%d actors, %d instances" % (r["actors"], r["instances"]) if r["instances"] else "%d actors" % r["actors"]
        lines.append("| %s | %s | %s | %s |" % (r["group"], count, short(r["chosen"]), r["skip"] or r["fit"]))
    lines += ["", "%d actor(s) in this level are dressed in play by DarkAge Placeholder Art." % review.get("actors_dressed_in_play", 0),
              "", "## Not swapped here", ""] + ["- " + n for n in review["not_swapped_here"]]
    open(REVIEW_MD, "w").write("\n".join(lines) + "\n")


def find_material(words):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    best, best_score = None, 0
    for cls in ("MaterialInstanceConstant", "Material"):
        flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath("/Script/Engine", cls)], package_paths=["/Game"], recursive_paths=True)
        for a in registry.get_assets(flt):
            path = str(a.package_name) + "." + str(a.asset_name)
            s = score(path, words, ["decal", "ui", "water", "glass", "emissive", "master", "parent"], [])
            if s and s > best_score:
                best, best_score = path, s
    return best


def make_meshes(cfg, only=None):
    folder = cfg["made_meshes"]["folder"]
    eal = unreal.EditorAssetLibrary
    sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for name, build in MADE.items():
        if only is not None and name not in only:
            continue
        path = "%s/SM_DA_%s" % (folder, name)
        if eal.does_asset_exist(path) and not REBUILD_MADE_MESHES:
            continue
        if not eal.does_asset_exist(path) and not eal.duplicate_asset("/Engine/BasicShapes/Cube", path):
            warn("could not create %s" % path)
            continue
        mesh = eal.load_asset(path)
        settings = sms.get_lod_build_settings(mesh, 0)
        settings.set_editor_property("recompute_normals", True)
        settings.set_editor_property("recompute_tangents", True)
        sms.set_lod_build_settings(mesh, 0, settings)
        desc = unreal.StaticMesh.create_static_mesh_description(mesh)
        group = desc.create_polygon_group()
        slots = mesh.get_editor_property("static_materials")
        if slots:
            desc.set_polygon_group_material_slot_name(group, slots[0].get_editor_property("material_slot_name"))
        for face in build():
            # Each face gets its own corners (flat shading) and is built facing both ways, so a winding mistake can
            # never leave a hole: from outside only the outward copy is drawn.
            for ordered in (face, list(reversed(face))):
                ids = []
                for x, y, z, u, v in ordered:
                    vid = desc.create_vertex()
                    desc.set_vertex_position(vid, unreal.Vector(x, y, z))
                    vi = desc.create_vertex_instance(vid)
                    desc.set_vertex_instance_uv(vi, unreal.Vector2D(u, v), 0)
                    ids.append(vi)
                for i in range(1, len(ids) - 1):
                    desc.create_triangle(group, [ids[0], ids[i], ids[i + 1]])
        mesh.build_from_static_mesh_descriptions([desc], True, False)
        look = cfg["made_meshes"][name]
        material = next((m for m in look.get("materials", []) if eal.does_asset_exist(m)), None) or find_material(look.get("material_words", []))
        if material:
            mesh.set_material(0, unreal.load_asset(material))
        eal.save_asset(path, only_if_is_dirty=False)
        log("made %s (material %s)" % (path, material or "engine default"))


def load_mesh(path):
    mesh = unreal.load_asset(path) if path else None
    if path and not isinstance(mesh, unreal.StaticMesh):
        warn("not a static mesh on this machine: %s" % path)
        return None
    return mesh


def box_of(mesh):
    b = mesh.get_bounding_box()
    return (b.min.x, b.min.y, b.min.z), (b.max.x, b.max.y, b.max.z)


def fit_enum(name):
    return getattr(unreal.DAPlaceholderFit, (name or "None").upper(), unreal.DAPlaceholderFit.NONE)


def part_of(p):
    """{"mesh", "at": [x, y, z], "yaw", "pitch", "roll", "scale", "material"} -> FDAPlaceholderPart, or None if the mesh is not here."""
    mesh = load_mesh(p["mesh"])
    if not mesh:
        return None
    part = unreal.DAPlaceholderPart()
    part.set_editor_property("mesh", mesh)
    if p.get("material"):
        part.set_editor_property("material", unreal.load_asset(p["material"]))
    part.set_editor_property("location", unreal.Vector(*[float(v) for v in p.get("at", (0, 0, 0))]))
    part.set_editor_property("rotation", unreal.Rotator(roll=float(p.get("roll", 0)), pitch=float(p.get("pitch", 0)), yaw=float(p.get("yaw", 0))))
    k = float(p.get("scale", 1.0))
    part.set_editor_property("scale", unreal.Vector(k, k, k))
    return part


def apply_actor_slots(review):
    swaps = []
    for r in review["actor_slots"]:
        cls = class_named(r["class"])
        mesh = load_mesh(r["chosen"])
        if not cls or not mesh:
            if r["chosen"]:
                log("%s left out (%s not on this machine)" % (r["slot"], "class" if not cls else "mesh"))
            continue
        s = unreal.DAPlaceholderArt()
        s.set_editor_property("slot", r["slot"])
        s.set_editor_property("actor_class", unreal.load_class(None, r["class"]))
        s.set_editor_property("match_property", r["match_property"] or "None")
        s.set_editor_property("match_value", r["match_value"] or "")
        s.set_editor_property("mesh", mesh)
        s.set_editor_property("fit", fit_enum(r["fit"]))
        s.set_editor_property("rotation", unreal.Rotator(roll=float(r.get("roll", 0.0)), pitch=0.0, yaw=float(r["yaw"])))
        s.set_editor_property("offset", unreal.Vector(*[float(v) for v in r.get("offset", (0, 0, 0))]))
        s.set_editor_property("materials", [m for m in map(unreal.load_asset, r.get("materials", [])) if m])
        s.set_editor_property("parts", [p for p in map(part_of, r.get("parts", [])) if p])
        k = float(r["scale"])
        s.set_editor_property("scale", unreal.Vector(k, k, k))
        swaps.append(s)
    ok = unreal.DAPlaceholderArtSettings.save_swaps(swaps)
    log("%d actor swap(s) written to DefaultGame.ini%s" % (len(swaps), "" if ok else " -- FAILED, is DefaultGame.ini read-only?"))


def apply_discovery_looks(review):
    picks = {r["kind"].upper(): load_mesh(r["chosen"]) for r in review["discovery_looks"] if r["chosen"]}
    cdo = unreal.get_default_object(unreal.load_class(None, "/Script/DAExploration.DAExplorationSettings"))

    def update(look, mesh):
        lo, _ = box_of(mesh)
        look.set_editor_property("mesh", mesh)
        look.set_editor_property("scale", unreal.Vector(1.0, 1.0, 1.0))
        look.set_editor_property("pivot_height", float(-lo[2]))
        return look

    looks, changed = list(cdo.get_editor_property("looks")), 0
    for i, look in enumerate(looks):
        mesh = picks.get(str(look.get_editor_property("kind").name).upper())
        if mesh:
            looks[i], changed = update(look, mesh), changed + 1
    cdo.set_editor_property("looks", looks)
    if picks.get("BUILT"):
        cdo.set_editor_property("BuiltLook", update(cdo.get_editor_property("BuiltLook"), picks["BUILT"]))
        changed += 1
    ok = unreal.DAPlaceholderArtSettings.save_settings_object(cdo)
    log("%d discovery marker(s) written%s" % (changed, "" if ok else " -- FAILED"))


def compose(base, loc, final, yaw):
    """The shape's transform plus the dress sums -> the mesh's transform, in the same space as base."""
    q = base.rotation
    world_loc = base.translation + q.rotate_vector(unreal.Vector(*loc))
    rot = unreal.MathLibrary.compose_rotators(unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), q.rotator())
    return unreal.Transform(world_loc, rot, unreal.Vector(*final))


def instance_transform(ism, i):
    got = ism.get_instance_transform(i, False)
    return got[1] if isinstance(got, tuple) else got


def apply_level_groups(review):
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    picks = {}
    for r in review["level_groups"]:
        if r["chosen"] and not r["skip"]:
            mesh = load_mesh(r["chosen"])
            if mesh:
                picks[r["group"]] = (r, mesh)
    if not picks:
        return 0
    swapped = 0
    with unreal.ScopedEditorTransaction("Dress placeholder shapes"):
        for actor in eas.get_all_level_actors():
            prefix = label_prefix(actor.get_actor_label())
            for comp in actor.get_components_by_class(unreal.StaticMeshComponent):
                shape = shape_of(comp)
                key = "%s | %s | %s" % (prefix, comp.get_name(), shape.rsplit("/", 1)[-1].split(".")[0])
                if key not in picks or not is_placeholder(shape):
                    continue
                r, mesh = picks[key]
                old_lo, old_hi = box_of(comp.get_editor_property("static_mesh"))
                new_lo, new_hi = box_of(mesh)
                yaw, k = float(r["yaw"]), float(r["scale"])
                actor.modify()
                comp.modify()
                if isinstance(comp, unreal.InstancedStaticMeshComponent):
                    for i in range(comp.get_instance_count()):
                        t = instance_transform(comp, i)
                        s = t.scale3d
                        loc, final = dress(old_lo, old_hi, (s.x, s.y, s.z), new_lo, new_hi, r["fit"], yaw, k)
                        comp.update_instance_transform(i, compose(t, loc, final, yaw), False, i == comp.get_instance_count() - 1, True)
                    swapped += comp.get_instance_count()
                else:
                    t = comp.get_world_transform()
                    s = t.scale3d
                    loc, final = dress(old_lo, old_hi, (s.x, s.y, s.z), new_lo, new_hi, r["fit"], yaw, k)
                    new_t = compose(t, loc, final, yaw)
                    if comp == actor.get_editor_property("root_component"):
                        actor.set_actor_transform(new_t, False, True)
                    else:
                        comp.set_world_transform(new_t, False, True)
                    swapped += 1
                comp.set_static_mesh(mesh)
    log("%d placed shape(s) swapped in the level (Ctrl+Z undoes it)" % swapped)
    return swapped


def apply():
    cfg = json.load(open(SLOTS_FILE))
    if not os.path.exists(REVIEW_JSON):
        warn("no review yet: run the script with scan first")
        return
    review = json.load(open(REVIEW_JSON))
    wanted = set()
    for r in review["actor_slots"] + review["discovery_looks"] + review["level_groups"]:
        for path in [r.get("chosen") or ""] + [p["mesh"] for p in r.get("parts", [])]:
            m = re.search(r"/SM_DA_(\w+)", path)
            if m:
                wanted.add(m.group(1))
    if wanted:
        make_meshes(cfg, wanted)
    apply_actor_slots(review)
    apply_discovery_looks(review)
    apply_level_groups(review)
    if SAVE_AFTER_APPLY:
        unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
        log("saved")
    log("done. Restart play-in-editor to see the actor swaps; Project Settings > Game > DarkAge Placeholder Art lists them.")


def main():
    mode = sys.argv[1].lower() if len(sys.argv) > 1 else MODE
    if mode == "selftest" or unreal is None:
        selftest()
        return
    if mode == "scan":
        scan()
    elif mode == "apply":
        apply()
    elif mode == "make":
        make_meshes(json.load(open(SLOTS_FILE)))
    else:
        warn("unknown mode %r: use scan, apply or make" % mode)


main()
