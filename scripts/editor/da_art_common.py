"""Shared by the DarkAge art scripts (dress_stations.py, dress_spent.py): ranking pack assets by name, listing them,
writing review files and building simple meshes. Plain Python where it can be, so selftests run without Unreal.

Same ranking as dress_placeholders.py (kept in step by hand; that script stays standalone so it runs on its own).
"""
import json, math, os, re

try:
    import unreal
except ImportError:
    unreal = None


def project_root():
    if unreal is not None:
        return unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()).rstrip("/")
    return os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")).replace("\\", "/")


ROOT = project_root()
OUT_DIR = ROOT + "/Saved/DarkAgeArt"
PLACEHOLDER_REVIEW = OUT_DIR + "/placeholder_art_review.json"


# ---------------------------------------------------------------- plain Python

def words_of(text):
    """'SM_TanningRack_01' -> ['sm', 'tanning', 'rack', '01']"""
    text = re.sub(r"([a-z])([A-Z])", r"\1 \2", text)
    text = re.sub(r"([A-Za-z])([0-9])", r"\1 \2", text)
    return [w for w in re.split(r"[^A-Za-z0-9]+", text.lower()) if w]


def parse_size(text):
    try:
        parts = [float(p) for p in str(text).lower().split("x")]
        return tuple(parts) if len(parts) == 3 else None
    except ValueError:
        return None


def score(path, words, avoid, prefer_roots, size_cm=None, approx=None, bonus_words=()):
    """Higher is better; None when no wanted word is in the name or its folders at all. bonus_words add a little
    (e.g. 'loop' for a sound that should loop)."""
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
    for raw in bonus_words:
        w = raw.lower()
        if w in name_words or (len(w) >= 4 and w in name_lc):
            total += 3
    if any(path.startswith(root + "/") for root in prefer_roots):
        total += 4
    if size_cm and approx:
        ratio = max(approx) / max(1.0, max(size_cm))
        if ratio > 0:
            total -= min(8.0, abs(math.log2(ratio)) * 2.5)
    return round(total, 2)


def rank(assets, search, words, avoid=(), size_cm=None, bonus_words=()):
    """assets: [(path, approx_size or None)]. Best first, at most search['candidates_per_slot']."""
    found = []
    for path, approx in assets:
        s = score(path, words, list(search.get("avoid_words", [])) + list(avoid), search.get("prefer_roots", []), size_cm, approx, bonus_words)
        if s is not None:
            found.append({"path": path, "score": s})
    found.sort(key=lambda c: (-c["score"], c["path"]))
    return found[:int(search.get("candidates_per_slot", 6))]


def choose(cands, min_score):
    return cands[0]["path"] if cands and cands[0]["score"] >= min_score else ""


def short(path):
    return path.rsplit("/", 1)[-1].split(".")[0] if path else "(none)"


def load_json(path):
    with open(path) as f:
        return json.load(f)


def save_json(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        json.dump(data, f, indent=2)


def save_text(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)


# ---- simple mesh shapes: lists of faces, each face a list of (x, y, z, u, v); Z up, centimetres

def box(lo, hi):
    """Six quads, outward, UVs in metres so wood and stone tile at their own size."""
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
        flat = nx.index(min(nx))
        a, b = [i for i in range(3) if i != flat]
        out.append([(p[0], p[1], p[2], p[a] / 100.0, p[b] / 100.0) for p in quad])
    return out


def transform(faces, yaw=0.0, pitch_about_x=0.0, pivot=(0.0, 0.0, 0.0), move=(0.0, 0.0, 0.0)):
    """Turns faces about pivot (roll about X first, then yaw about Z) and moves them. UVs are kept."""
    cr, sr = math.cos(math.radians(pitch_about_x)), math.sin(math.radians(pitch_about_x))
    cy, sy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    out = []
    for face in faces:
        nf = []
        for x, y, z, u, v in face:
            x, y, z = x - pivot[0], y - pivot[1], z - pivot[2]
            y, z = y * cr - z * sr, y * sr + z * cr
            x, y = x * cy - y * sy, x * sy + y * cy
            nf.append((x + pivot[0] + move[0], y + pivot[1] + move[1], z + pivot[2] + move[2], u, v))
        out.append(nf)
    return out


def cylinder(radius, z0, z1, sides=10, wobble=0.0, seed=1, top_tilt=0.0):
    """Sides, top and bottom. wobble roughens the top edge (a sawn or broken stump); top_tilt slopes the top (cm)."""
    faces, ring = [], []
    for i in range(sides):
        a = 2 * math.pi * i / sides
        ring.append((radius * math.cos(a), radius * math.sin(a)))
    tops = []
    for i, (x, y) in enumerate(ring):
        jitter = wobble * math.sin(seed * 12.9898 + i * 78.233) * 0.5
        tilt = top_tilt * (x / radius) * 0.5
        tops.append(z1 + jitter + tilt)
    for i in range(sides):
        j = (i + 1) % sides
        (ax, ay), (bx, by) = ring[i], ring[j]
        u0, u1 = i / sides * 2.0, (i + 1) / sides * 2.0
        faces.append([(ax, ay, z0, u0, 0.0), (bx, by, z0, u1, 0.0), (bx, by, tops[j], u1, (tops[j] - z0) / 100.0), (ax, ay, tops[i], u0, (tops[i] - z0) / 100.0)])
    faces.append([(ring[i][0], ring[i][1], tops[i], ring[i][0] / 100.0 + 0.5, ring[i][1] / 100.0 + 0.5) for i in range(sides)])
    faces.append([(ring[i][0], ring[i][1], z0, ring[i][0] / 100.0 + 0.5, ring[i][1] / 100.0 + 0.5) for i in reversed(range(sides))])
    return faces


def bounds(faces):
    pts = [(p[0], p[1], p[2]) for f in faces for p in f]
    return tuple(min(p[i] for p in pts) for i in range(3)), tuple(max(p[i] for p in pts) for i in range(3))


def write_obj(path, faces):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write("# DarkAge made mesh preview, Z up, cm\n")
        n = 1
        for face in faces:
            for p in face:
                f.write("v %.3f %.3f %.3f\nvt %.4f %.4f\n" % (p[0], p[1], p[2], p[3], p[4]))
            f.write("f " + " ".join("%d/%d" % (n + i, n + i) for i in range(len(face))) + "\n")
            n += len(face)


# ---------------------------------------------------------------- Unreal

def log(tag, msg):
    unreal.log("[%s] %s" % (tag, msg))


def warn(tag, msg):
    unreal.log_warning("[%s] %s" % (tag, msg))


def tag_value(asset, tag):
    try:
        got = unreal.AssetRegistryHelpers.get_tag_value(asset, tag)
    except Exception:
        return None
    if isinstance(got, tuple):
        return got[1] if got[0] else None
    return got or None


def list_assets(class_paths, roots, skip_roots, with_size=False):
    """class_paths: ['/Script/Engine.StaticMesh', ...]. Returns [(object path, approx size or None)]; a class whose
    module is not loaded (Niagara off, MetaSound off) just finds nothing."""
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    tops = []
    for cp in class_paths:
        package, _, name = cp.partition(".")
        tops.append(unreal.TopLevelAssetPath(package, name))
    flt = unreal.ARFilter(class_paths=tops, package_paths=list(roots), recursive_paths=True)
    skip = tuple(r + "/" for r in skip_roots)
    out = []
    for a in registry.get_assets(flt):
        pkg = str(a.package_name)
        if pkg.startswith(skip):
            continue
        out.append((pkg + "." + str(a.asset_name), parse_size(tag_value(a, "ApproxSize")) if with_size else None))
    return out


def class_named(class_path):
    return getattr(unreal, class_path.rsplit(".", 1)[-1], None)


def load(path, cls=None):
    obj = unreal.load_asset(path) if path else None
    if obj is not None and cls is not None and not isinstance(obj, cls):
        return None
    return obj


def find_material(words, avoid=("decal", "ui", "water", "glass", "emissive", "master", "parent")):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    best, best_score = None, 0
    for cls in ("MaterialInstanceConstant", "Material"):
        flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath("/Script/Engine", cls)], package_paths=["/Game"], recursive_paths=True)
        for a in registry.get_assets(flt):
            path = str(a.package_name) + "." + str(a.asset_name)
            s = score(path, words, list(avoid), [])
            if s and s > best_score:
                best, best_score = path, s
    return best


def make_mesh(asset_path, faces, material_words, rebuild=False, tag="art"):
    """Builds a static mesh at asset_path (/Game/...) from faces, with a material found by words. Returns its object path
    or "" if it could not be made. Faces are built facing both ways so a winding slip never leaves a hole."""
    eal = unreal.EditorAssetLibrary
    name = asset_path.rsplit("/", 1)[-1]
    object_path = "%s.%s" % (asset_path, name)
    if eal.does_asset_exist(asset_path) and not rebuild:
        return object_path
    if not eal.does_asset_exist(asset_path) and not eal.duplicate_asset("/Engine/BasicShapes/Cube", asset_path):
        warn(tag, "could not create %s" % asset_path)
        return ""
    mesh = eal.load_asset(asset_path)
    sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    settings = sms.get_lod_build_settings(mesh, 0)
    settings.set_editor_property("recompute_normals", True)
    settings.set_editor_property("recompute_tangents", True)
    sms.set_lod_build_settings(mesh, 0, settings)
    desc = unreal.StaticMesh.create_static_mesh_description(mesh)
    group = desc.create_polygon_group()
    slots = mesh.get_editor_property("static_materials")
    if slots:
        desc.set_polygon_group_material_slot_name(group, slots[0].get_editor_property("material_slot_name"))
    for face in faces:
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
    material = find_material(material_words)
    if material:
        mesh.set_material(0, unreal.load_asset(material))
    eal.save_asset(asset_path, only_if_is_dirty=False)
    log(tag, "made %s (material %s)" % (asset_path, material or "engine default"))
    return object_path


def save_settings(cdo):
    """Writes a DarkAge settings object (its class default) to Config/DefaultGame.ini."""
    return unreal.DAPlaceholderArtSettings.save_settings_object(cdo)


def placeholder_pick(slot):
    """The mesh dress_placeholders.py picked for a slot (Forge, Hearth, Tree...), or "" before it has been run."""
    if not os.path.exists(PLACEHOLDER_REVIEW):
        return ""
    for r in load_json(PLACEHOLDER_REVIEW).get("actor_slots", []):
        if r.get("slot") == slot:
            return r.get("chosen") or ""
    return ""
