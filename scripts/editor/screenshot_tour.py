"""Screenshot tour: flies a camera to every town, crafting station, gather node, chest, merchant, marker and dungeon in
the open map and saves one picture of each, plus a contact sheet, so the look can be checked without playing.

Looks only. It never changes the level, the settings or any actor: it moves the editor camera (or, while playing, a
camera of its own) and takes pictures. Nothing it writes goes into git (everything lands under Saved/).

Run it in the editor's Output Log (Python) with the map open, usually Lvl_SunderedReach:

  py "D:/Work Station/Projects/UE/DA/scripts/editor/screenshot_tour.py" plan
      Lists every stop it would take and writes Saved/DarkAgeArt/Tour/plan.md. Changes nothing, takes no pictures.
  py "D:/Work Station/Projects/UE/DA/scripts/editor/screenshot_tour.py" shoot
      Takes the pictures. Leave the editor alone until the Output Log says "tour done" (about half a second a stop).
      Writes Saved/DarkAgeArt/Tour/<date-time>/ with one .png per stop, index.html (contact sheet), tour.json
      (every stop: what, where, camera, file) and summary.md. Open index.html in a browser.
  py "D:/Work Station/Projects/UE/DA/scripts/editor/screenshot_tour.py" stop
      Stops a tour that is running and puts the camera back.
  py "D:/Work Station/Projects/UE/DA/scripts/editor/screenshot_tour.py" compare
      Side by side of the last two tours (compare.html in the newer one). compare <older> <newer> picks two folders.

Narrow a plan or a tour with words after the mode: category names (towns stations nodes treasure town_props markers
battle_and_siege dungeons settlements), max=N (at most N of each kind), near=city_01 (only stops within 300 m of
that site; near=city_01:800 for 800 m). Example: shoot stations nodes max=2

Where the actors come from:
  * In the editor (no play): towns from Data/World/sundered_reach_sites.json, plus actors placed in the level.
  * In Simulate (Alt+S) or Play: also everything the server spawns at begin play (most stations, nodes, merchants,
    job boards and shrines are spawned by DAWorldPopulatorSubsystem). Simulate is best: the editor camera is used and
    no player body is in the way. In Play the tour adds its own camera and gives the view back afterwards.
What to photograph, how far back and from which side: Data/Art/screenshot_tour.json. Guide: Docs/TDD/23-Screenshot-Tour.md.
Without Unreal:  python screenshot_tour.py selftest   (checks the framing sums and writes a sample contact sheet)
                 python screenshot_tour.py compare    (works without Unreal too)
"""
import datetime, glob, html, json, math, os, re, shutil, sys, time

try:
    import unreal
except ImportError:
    unreal = None

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")).replace("\\", "/")
if unreal is not None:
    ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()).rstrip("/")
MODE = "plan"                      # plan, shoot, stop, compare, selftest; a word after the script path wins
CONFIG_FILE = ROOT + "/Data/Art/screenshot_tour.json"
NEAR_DEFAULT_M = 300.0


# ---------------------------------------------------------------- plain Python: framing, naming, planning, pages

def forward(pitch, yaw):
    p, y = math.radians(pitch), math.radians(yaw)
    return (math.cos(p) * math.cos(y), math.cos(p) * math.sin(y), math.sin(p))


def look_at(cam, target):
    """(pitch, yaw) in degrees for a camera at cam looking at target. Unreal: yaw 0 = +X, pitch < 0 looks down."""
    dx, dy, dz = target[0] - cam[0], target[1] - cam[1], target[2] - cam[2]
    flat = math.hypot(dx, dy)
    if flat < 1e-6 and abs(dz) < 1e-6:
        return 0.0, 0.0
    return math.degrees(math.atan2(dz, flat)), math.degrees(math.atan2(dy, dx))


def frame(center, radius, yaw, pitch, distance, min_distance, fov=90.0):
    """Where the camera stands to see a sphere of radius around center, looking along (pitch, yaw).
    distance is in radii; the result is never closer than min_distance, nor so close that the sphere overflows fov."""
    fits = radius / max(0.05, math.sin(math.radians(fov) / 2.0))
    d = max(float(min_distance), radius * float(distance), fits)
    f = forward(pitch, yaw)
    cam = (center[0] - f[0] * d, center[1] - f[1] * d, center[2] - f[2] * d)
    return cam, (float(pitch), float(yaw)), d


def pull_in(cam, target, hit, keep_cm=60.0):
    """A wall or hill at hit stands between target and cam: move the camera to just in front of it."""
    dx, dy, dz = target[0] - hit[0], target[1] - hit[1], target[2] - hit[2]
    length = math.sqrt(dx * dx + dy * dy + dz * dz)
    if length < 1e-6:
        return tuple(hit)
    k = min(keep_cm, length * 0.5) / length
    return (hit[0] + dx * k, hit[1] + dy * k, hit[2] + dz * k)


def safe_name(text, limit=48):
    text = re.sub(r"[^A-Za-z0-9]+", "_", str(text)).strip("_")
    return (text or "x")[:limit]


def short_value(text):
    """'(TagName="Station.Forge")' -> 'Forge'; 'EDAGatherNodeKind::IronVein' -> 'IronVein'."""
    text = str(text)
    m = re.search(r'TagName="([^"]+)"', text)
    if m:
        text = m.group(1)
    text = text.split("::")[-1]
    return text.rsplit(".", 1)[-1] if "." in text else text


def distance_m(a, b):
    return math.sqrt(sum((a[i] - b[i]) ** 2 for i in range(3))) / 100.0


def nearest_site(loc, sites):
    best, best_d = "", None
    for s in sites:
        d = math.hypot(loc[0] - s["x"], loc[1] - s["y"]) / 100.0
        if best_d is None or d < best_d:
            best, best_d = s["id"], d
    return best, (round(best_d) if best_d is not None else None)


def parse_args(words, category_names):
    """Words after the mode -> (set of categories or None for all, max per group or None, near (site, metres) or None)."""
    cats, cap, near = set(), None, None
    for w in words:
        lw = w.lower()
        if lw.startswith("max="):
            cap = int(lw[4:])
        elif lw.startswith("near="):
            site, _, metres = w[5:].partition(":")
            near = (site, float(metres) if metres else NEAR_DEFAULT_M)
        elif lw in category_names:
            cats.add(lw)
        else:
            raise ValueError("unknown word %r: use category names (%s), max=N or near=site" % (w, ", ".join(sorted(category_names))))
    return (cats or None), cap, near


def plan_stops(targets, cfg, sites, cats=None, cap=None, near=None):
    """targets: dicts with category, group, name, center, radius. Returns ordered stops with camera and file name."""
    by_name = {c["name"]: c for c in cfg["categories"]}
    order = [c["name"] for c in cfg["categories"]]
    fov = float(cfg["output"].get("fov_degrees", 90))
    near_site = None
    if near:
        near_site = next((s for s in sites if s["id"].lower() == near[0].lower()), None)
        if near_site is None:
            raise ValueError("near=%s: no such site in the site list" % near[0])
    picked, counts = [], {}
    for t in sorted(targets, key=lambda t: (order.index(t["category"]) if t["category"] in order else 99, t["group"].lower(), t["name"].lower())):
        c = by_name.get(t["category"])
        if c is None or (cats and t["category"] not in cats):
            continue
        site, site_m = nearest_site(t["center"], sites)
        if near_site and math.hypot(t["center"][0] - near_site["x"], t["center"][1] - near_site["y"]) / 100.0 > near[1]:
            continue
        limit = cap if cap is not None else int(c.get("max_per_group", 0))
        key = (t["category"], t["group"])
        if limit and counts.get(key, 0) >= limit:
            continue
        counts[key] = counts.get(key, 0) + 1
        for yaw in c.get("yaws", [210]):
            cam, rot, d = frame(t["center"], t["radius"], yaw, c.get("pitch", -15), c.get("distance", 3.0), c.get("min_distance_cm", 300), fov)
            n = counts[key]
            side = "" if len(c.get("yaws", [])) <= 1 else "_y%03d" % (int(yaw) % 360)
            file = "%s/%s_%02d%s%s.png" % (t["category"], safe_name(t["group"]), n, ("_" + safe_name(site)) if site else "", side)
            picked.append(dict(t, site=site, site_m=site_m, yaw=yaw, camera=list(cam), rotation=list(rot), distance_cm=round(d),
                               key="%s/%s/%s/%d%s" % (t["category"], t["group"], site, n, side), file=file))
    return picked


def plan_md(stops, cfg, note=""):
    lines = ["# Screenshot tour plan", "", note, "", "| # | Category | Kind | Name | Near | File |", "| --- | --- | --- | --- | --- | --- |"]
    for i, s in enumerate(stops, 1):
        near = "%s (%s m)" % (s["site"], s["site_m"]) if s.get("site") else ""
        lines.append("| %d | %s | %s | %s | %s | %s |" % (i, s["category"], s["group"], s["name"], near, s["file"]))
    counts = {}
    for s in stops:
        counts[s["category"]] = counts.get(s["category"], 0) + 1
    lines += ["", "Stops by category: " + ", ".join("%s %d" % kv for kv in counts.items()) if counts else "No stops."]
    return "\n".join(lines) + "\n"


def contact_sheet(run, cfg):
    """index.html: every picture, grouped by category, with what and where under it."""
    labels = {c["name"]: c.get("label", c["name"]) for c in cfg["categories"]}
    width = int(cfg["output"].get("thumbnail_width", 380))
    esc = html.escape
    out = ["<!doctype html><meta charset='utf-8'><title>DarkAge tour %s</title>" % esc(run["started"]),
           "<style>body{font:14px system-ui,sans-serif;background:#16181b;color:#e6e6e6;margin:20px}"
           "h1{font-size:20px}h2{font-size:16px;margin-top:28px;border-bottom:1px solid #333;padding-bottom:4px}"
           ".grid{display:flex;flex-wrap:wrap;gap:12px}.card{width:%dpx;background:#202328;border-radius:6px;overflow:hidden}"
           ".card img{width:100%%;display:block}.card div{padding:6px 8px;font-size:12px;line-height:1.4}"
           ".miss{height:%dpx;display:flex;align-items:center;justify-content:center;color:#d77}"
           "a{color:#9cf}</style>" % (width, int(width * 9 / 16)),
           "<h1>DarkAge screenshot tour</h1>",
           "<p>%s &middot; map %s &middot; %s &middot; %d stop(s), %d picture(s) missing</p>" % (
               esc(run["started"]), esc(run.get("map", "")), esc(run.get("world", "")), len(run["stops"]),
               sum(1 for s in run["stops"] if not s.get("ok"))),
           "<p><a href='summary.md'>summary.md</a> &middot; <a href='tour.json'>tour.json</a></p>"]
    current = None
    for s in run["stops"]:
        if s["category"] != current:
            if current is not None:
                out.append("</div>")
            current = s["category"]
            out.append("<h2>%s</h2><div class='grid'>" % esc(labels.get(current, current)))
        img = ("<a href='%s'><img loading='lazy' src='%s'></a>" % (esc(s["file"]), esc(s["file"]))) if s.get("ok") \
            else "<div class='miss'>no picture: %s</div>" % esc(s.get("error", "not taken"))
        loc = ", ".join("%d" % round(v) for v in s["center"])
        near = " &middot; near %s (%s m)" % (esc(s["site"]), s["site_m"]) if s.get("site") else ""
        out.append("<div class='card'>%s<div><b>%s</b> &middot; %s%s<br>%s<br><span style='color:#888'>at %s</span></div></div>" % (
            img, esc(s["group"]), esc(s["category"]), near, esc(s["name"]), loc))
    if current is not None:
        out.append("</div>")
    return "\n".join(out) + "\n"


def summary_md(run):
    lines = ["# DarkAge screenshot tour, %s" % run["started"], "",
             "- Map: %s" % run.get("map", ""), "- World: %s" % run.get("world", ""),
             "- Stops: %d, missing pictures: %d" % (len(run["stops"]), sum(1 for s in run["stops"] if not s.get("ok"))),
             "- Open index.html for the contact sheet. tour.json lists every stop with its camera, so a stop can be shot again.",
             "", "| Category | Kind | Pictures |", "| --- | --- | --- |"]
    groups = {}
    for s in run["stops"]:
        k = (s["category"], s["group"])
        ok, total = groups.get(k, (0, 0))
        groups[k] = (ok + (1 if s.get("ok") else 0), total + 1)
    for (cat, grp), (ok, total) in groups.items():
        lines.append("| %s | %s | %d of %d |" % (cat, grp, ok, total))
    missing = [s for s in run["stops"] if not s.get("ok")]
    if missing:
        lines += ["", "## Missing", ""] + ["- %s: %s" % (s["file"], s.get("error", "not taken")) for s in missing]
    if run.get("notes"):
        lines += ["", "## Notes", ""] + ["- " + n for n in run["notes"]]
    return "\n".join(lines) + "\n"


def compare_page(older_dir, newer_dir):
    """compare.html in newer_dir: the same stop from both tours side by side, matched by stop key."""
    def load(d):
        with open(os.path.join(d, "tour.json")) as f:
            return json.load(f)
    a, b = load(older_dir), load(newer_dir)
    rel = os.path.relpath(older_dir, newer_dir).replace("\\", "/")
    old_by_key = {s["key"]: s for s in a["stops"]}
    esc = html.escape
    rows, seen = [], set()
    for s in b["stops"]:
        o = old_by_key.get(s["key"])
        seen.add(s["key"])
        left = "<img loading='lazy' src='%s/%s'>" % (esc(rel), esc(o["file"])) if o and o.get("ok") else "<i>not in the older tour</i>"
        right = "<img loading='lazy' src='%s'>" % esc(s["file"]) if s.get("ok") else "<i>no picture</i>"
        rows.append("<tr><td>%s<br><small>%s</small></td><td>%s</td><td>%s</td></tr>" % (esc(s["group"]), esc(s["key"]), left, right))
    gone = [s for s in a["stops"] if s["key"] not in seen]
    page = ["<!doctype html><meta charset='utf-8'><title>DarkAge tour compare</title>",
            "<style>body{font:14px system-ui,sans-serif;background:#16181b;color:#e6e6e6;margin:20px}td{vertical-align:top;padding:6px}"
            "img{width:520px;display:block}small{color:#888}</style>",
            "<h1>Older %s &rarr; newer %s</h1>" % (esc(a["started"]), esc(b["started"])),
            "<table><tr><th>Stop</th><th>Older</th><th>Newer</th></tr>"] + rows + ["</table>"]
    if gone:
        page.append("<h2>Only in the older tour</h2><ul>%s</ul>" % "".join("<li>%s</li>" % esc(s["key"]) for s in gone))
    path = os.path.join(newer_dir, "compare.html")
    with open(path, "w") as f:
        f.write("\n".join(page) + "\n")
    return path, len(rows), len(gone)


def tour_runs(base):
    return sorted(d for d in glob.glob(os.path.join(base, "*")) if os.path.isfile(os.path.join(d, "tour.json")))


def load_config():
    with open(CONFIG_FILE) as f:
        return json.load(f)


def load_sites(cfg):
    town = next((c for c in cfg["categories"] if c.get("source") == "sites"), None)
    if not town:
        return [], None
    path = os.path.join(ROOT, town["sites_file"])
    if not os.path.exists(path):
        return [], town
    with open(path) as f:
        data = json.load(f)
    return data.get("sites", []), town


def site_targets(sites, town):
    out = []
    radius = town.get("radius_by_kind_cm", {})
    for s in sites:
        if s.get("kind") not in town.get("kinds", []):
            continue
        out.append({"category": town["name"], "group": s["kind"], "name": s["id"],
                    "center": [float(s["x"]), float(s["y"]), float(s.get("z", 0)) + 300.0],
                    "radius": float(radius.get(s["kind"], 4000))})
    return out


def selftest():
    cam, rot, d = frame((0, 0, 0), 100, 0, 0, 3.0, 50)
    assert abs(cam[0] + 300) < 1e-6 and abs(cam[1]) < 1e-6 and d == 300, (cam, d)
    cam, rot, d = frame((0, 0, 0), 100, 90, -30, 1.0, 50, 90)     # sphere must still fit: 100 / sin(45) = 141
    assert abs(d - 141.42) < 0.1, d
    p, y = look_at(cam, (0, 0, 0))
    assert abs(p + 30) < 1e-6 and abs(y - 90) < 1e-6, (p, y)
    assert pull_in((0, -1000, 0), (0, 0, 0), (0, -400, 0)) == (0, -340, 0)
    assert short_value('(TagName="Station.Forge")') == "Forge" and short_value("EDAGatherNodeKind::IronVein") == "IronVein"
    assert safe_name("Station.Forge / 2") == "Station_Forge_2"
    cfg = load_config()
    names = set(c["name"] for c in cfg["categories"])
    assert parse_args(["stations", "max=2", "near=city_01:800"], names) == ({"stations"}, 2, ("city_01", 800.0))
    sites = [{"id": "city_01", "kind": "city", "x": 0, "y": 0, "z": 0}, {"id": "hamlet_02", "kind": "hamlet", "x": 100000, "y": 0, "z": 0}]
    targets = site_targets(sites, next(c for c in cfg["categories"] if c.get("source") == "sites")) + [
        {"category": "stations", "group": "Forge", "name": "Forge_A", "center": [500.0, 0.0, 50.0], "radius": 90.0},
        {"category": "stations", "group": "Forge", "name": "Forge_B", "center": [99000.0, 0.0, 50.0], "radius": 90.0},
        {"category": "nodes", "group": "Tree", "name": "Tree_A", "center": [800.0, 300.0, 300.0], "radius": 500.0}]
    stops = plan_stops(targets, cfg, sites)
    assert [s["category"] for s in stops][:2] == ["towns", "towns"], stops
    forge = [s for s in stops if s["group"] == "Forge"]
    assert len(forge) == 4 and forge[0]["site"] == "city_01" and forge[-1]["site"] == "hamlet_02", forge   # two yaws each
    assert len(plan_stops(targets, cfg, sites, cap=1)) == len(stops) - 2
    assert all(s["site"] == "city_01" for s in plan_stops(targets, cfg, sites, near=("city_01", 50.0)))
    assert len(set(s["file"] for s in stops)) == len(stops), "file names must not repeat"
    real_sites, town = load_sites(cfg)
    print("site list: %d sites, %d towns to shoot" % (len(real_sites), len(site_targets(real_sites, town))) if town else "no site list")
    out = os.path.join(ROOT, "Saved", "DarkAgeArt", "Tour", "selftest")
    os.makedirs(out, exist_ok=True)
    run = {"started": "selftest", "map": "none", "world": "none", "stops": [dict(s, ok=False, error="selftest") for s in stops]}
    with open(os.path.join(out, "tour.json"), "w") as f:
        json.dump(run, f, indent=2)
    with open(os.path.join(out, "index.html"), "w") as f:
        f.write(contact_sheet(run, cfg))
    with open(os.path.join(out, "summary.md"), "w") as f:
        f.write(summary_md(run))
    path, matched, gone = compare_page(out, out)
    assert matched == len(stops) and gone == 0
    print("selftest ok; sample pages in", os.path.normpath(out))


# ---------------------------------------------------------------- Unreal

def log(msg):
    unreal.log("[tour] " + msg)


def warn(msg):
    unreal.log_warning("[tour] " + msg)


def worlds():
    ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    game = None
    try:
        game = ues.get_game_world()
    except Exception:
        game = None
    return (game or ues.get_editor_world()), game is not None


def class_named(class_path):
    return getattr(unreal, class_path.rsplit(".", 1)[-1], None)


def vec(v):
    return [float(v.x), float(v.y), float(v.z)]


def read_property(actor, name):
    snake = re.sub(r"(?<!^)(?=[A-Z])", "_", name).lower()
    for n in (snake, name):
        try:
            value = actor.get_editor_property(n)
        except Exception:
            continue
        try:
            return str(value.get_editor_property("tag_name"))
        except Exception:
            pass
        return getattr(value, "name", None) or str(value)
    return None


def actor_targets(world, cfg, notes):
    skip = tuple(cfg.get("skip_label_starts", []))
    seen, out = set(), []
    for c in cfg["categories"]:
        for path in c.get("classes", []):
            cls = class_named(path)
            if cls is None:
                notes.append("%s: class %s is not built in this project yet, skipped" % (c["name"], path))
                continue
            for actor in unreal.GameplayStatics.get_all_actors_of_class(world, cls):
                ident = actor.get_path_name()
                if ident in seen:
                    continue
                seen.add(ident)
                try:
                    label = actor.get_actor_label()
                except Exception:
                    label = actor.get_name()
                if label.startswith(skip):
                    continue
                origin, extent = actor.get_actor_bounds(False)
                radius = max(60.0, min(30000.0, math.sqrt(extent.x ** 2 + extent.y ** 2 + extent.z ** 2)))
                if c.get("radius_property"):
                    r = read_property(actor, c["radius_property"])
                    try:
                        radius = max(radius, float(r))
                    except (TypeError, ValueError):
                        pass
                group = None
                if c.get("sub_property"):
                    value = read_property(actor, c["sub_property"])
                    group = short_value(value) if value else None
                group = group or cls.__name__.replace("DA", "", 1)
                out.append({"category": c["name"], "group": group, "name": label, "center": vec(origin), "radius": radius,
                            "actor": ident})
    return out


def collect(words):
    cfg = load_config()
    names = set(c["name"] for c in cfg["categories"])
    cats, cap, near = parse_args(words, names)
    world, playing = worlds()
    notes = []
    sites, town = load_sites(cfg)
    if town and not sites:
        notes.append("site list %s not found: towns skipped" % town["sites_file"])
    targets = (site_targets(sites, town) if town else []) + actor_targets(world, cfg, notes)
    if not playing:
        notes.append("In the editor only placed actors are found. Start Simulate (Alt+S) and run again to include the "
                     "stations, nodes, merchants and boards the server spawns at begin play.")
    stops = plan_stops(targets, cfg, sites, cats, cap, near)
    return cfg, world, playing, stops, notes


def map_name(world):
    try:
        return world.get_name()
    except Exception:
        return ""


def plan(words):
    cfg, world, playing, stops, notes = collect(words)
    base = os.path.join(ROOT, cfg["output"]["folder"])
    os.makedirs(base, exist_ok=True)
    path = os.path.join(base, "plan.md")
    with open(path, "w") as f:
        f.write(plan_md(stops, cfg, "Map %s, %s. %s" % (map_name(world), "playing" if playing else "editor", " ".join(notes))))
    for n in notes:
        log(n)
    log("%d stop(s) planned; list in %s" % (len(stops), path))


def hit_location(result):
    """line_trace_single's answer -> hit location or None, across the shapes the Python binding has used."""
    if result is None:
        return None
    hit = result
    if isinstance(result, tuple):
        hit = next((r for r in result if isinstance(r, unreal.HitResult)), None)
        if hit is None:
            return None
    try:
        t = hit.to_tuple()
        if not t[0]:
            return None
        loc = t[4]
        return (loc.x, loc.y, loc.z)
    except Exception:
        return None


def trace(world, start, end, ignore):
    try:
        result = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(*start), unreal.Vector(*end),
                                                        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ignore,
                                                        unreal.DrawDebugTrace.NONE, True)
    except Exception:
        return None
    return hit_location(result)


def find_actor(world, path):
    if not path:
        return None
    try:
        return unreal.find_object(None, path)
    except Exception:
        return None


def clear_camera(world, stop, ignore):
    """The planned camera, moved in front of anything between it and the target and lifted above the ground."""
    target = stop["center"]
    cam = tuple(stop["camera"])
    hit = trace(world, target, cam, ignore)
    if hit is not None:
        cam = pull_in(cam, target, hit)
    ground = trace(world, (cam[0], cam[1], cam[2] + 50000.0), (cam[0], cam[1], cam[2] - 50000.0), ignore)
    if ground is not None and ground[2] > cam[2] - 120.0:
        cam = (cam[0], cam[1], ground[2] + 160.0)
    pitch, yaw = look_at(cam, target)
    return cam, (pitch, yaw)


class Tour(object):
    """Steps through the stops one frame at a time from the editor's tick, so the viewport can draw between moves."""

    def __init__(self, cfg, world, playing, stops, notes):
        self.cfg, self.world, self.stops, self.notes = cfg, world, stops, notes
        out = cfg["output"]
        self.res = out["resolution"]
        self.settle = int(out.get("settle_frames", 12))
        self.timeout = float(out.get("shot_timeout_seconds", 20))
        stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H%M%S")
        self.dir = os.path.join(ROOT, out["folder"], stamp).replace("\\", "/")
        self.started = stamp
        self.index, self.phase, self.frames, self.wait_since, self.request_time = 0, "move", 0, 0.0, 0.0
        self.method, self.any_ok = "automation", False
        self.handle = None
        self.ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.camera_actor, self.controller, self.old_view = None, None, None
        self.saved_viewport = None
        if playing:
            self.controller = unreal.GameplayStatics.get_player_controller(world, 0)
        if self.controller is not None:
            self.use_own_camera()
        else:
            try:
                self.saved_viewport = self.ues.get_level_viewport_camera_info()
            except Exception:
                self.saved_viewport = None

    def use_own_camera(self):
        t = unreal.Transform()
        actor = unreal.GameplayStatics.begin_deferred_actor_spawn_from_class(self.world, unreal.CameraActor, t)
        self.camera_actor = unreal.GameplayStatics.finish_spawning_actor(actor, t)
        try:
            self.camera_actor.camera_component.set_field_of_view(float(self.cfg["output"].get("fov_degrees", 90)))
        except Exception:
            pass
        self.old_view = self.controller.get_view_target()
        self.controller.set_view_target_with_blend(self.camera_actor, 0.0)
        self.notes.append("Playing: the tour used a camera of its own and gave the view back afterwards.")

    def start(self):
        os.makedirs(self.dir, exist_ok=True)
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        log("tour started: %d stop(s) into %s. Leave the editor alone until it says done." % (len(self.stops), self.dir))

    def ignore_for(self, stop):
        found = find_actor(self.world, stop.get("actor"))
        return [a for a in (found, self.camera_actor) if a is not None]

    def place(self, cam, rot):
        loc = unreal.Vector(*cam)
        r = unreal.Rotator(roll=0.0, pitch=rot[0], yaw=rot[1])
        if self.camera_actor is not None:
            self.camera_actor.set_actor_location_and_rotation(loc, r, False, True)
        else:
            self.ues.set_level_viewport_camera_info(loc, r)

    def request(self, path):
        self.request_time = time.time()
        if self.method == "automation":
            try:
                unreal.AutomationLibrary.take_high_res_screenshot(self.res[0], self.res[1], path, camera=self.camera_actor,
                                                                   force_game_view=True)
                return
            except Exception as e:
                self.switch_to_console("take_high_res_screenshot failed (%s)" % e)
        unreal.SystemLibrary.execute_console_command(self.world, 'HighResShot %dx%d filename="%s"' % (self.res[0], self.res[1], path))

    def switch_to_console(self, why):
        self.method = "console"
        self.notes.append("%s; the rest were taken with the HighResShot console command" % why)
        warn(self.notes[-1])

    def produced(self, path):
        """The picture once it is written: where asked, or wherever this engine version put it (then moved there)."""
        base = os.path.splitext(os.path.basename(path))[0]
        shots = unreal.Paths.convert_relative_path_to_full(unreal.Paths.screen_shot_dir())
        candidates = [path, path + ".png"] + glob.glob(os.path.join(shots, "**", base + "*"), recursive=True)
        if self.method == "console":
            # Older HighResShot ignores filename= and writes HighresScreenshot00000.png: take the newest picture.
            fresh = [c for c in glob.glob(os.path.join(shots, "**", "*.png"), recursive=True) if os.path.getmtime(c) >= self.request_time - 1.0]
            candidates += sorted(fresh, key=os.path.getmtime, reverse=True)[:1]
        for c in candidates:
            if os.path.isfile(c) and os.path.getmtime(c) >= self.request_time - 1.0 and os.path.getsize(c) > 0:
                if os.path.normpath(c) != os.path.normpath(path):
                    shutil.move(c, path)
                return True
        return False

    def tick(self, delta):
        try:
            self.step()
        except Exception as e:
            warn("tour stopped by an error: %s" % e)
            self.finish()

    def step(self):
        if self.index >= len(self.stops):
            self.finish()
            return
        stop = self.stops[self.index]
        path = os.path.join(self.dir, stop["file"]).replace("\\", "/")
        if self.phase == "move":
            cam, rot = clear_camera(self.world, stop, self.ignore_for(stop))
            stop["camera_used"], stop["rotation_used"] = list(cam), list(rot)
            self.place(cam, rot)
            self.phase, self.frames = "settle", 0
        elif self.phase == "settle":
            self.frames += 1
            if self.frames >= self.settle:
                os.makedirs(os.path.dirname(path), exist_ok=True)
                self.request(path)
                self.phase = "wait"
        elif self.phase == "wait":
            if self.produced(path):
                stop["ok"], self.any_ok = True, True
                self.next()
            elif self.method == "automation" and not self.any_ok and time.time() - self.request_time > min(8.0, self.timeout):
                # The first picture never came: this engine's automation call did nothing here. Same stop, other way.
                self.switch_to_console("take_high_res_screenshot wrote nothing")
                self.phase, self.frames = "settle", self.settle
            elif time.time() - self.request_time > self.timeout:
                stop["ok"], stop["error"] = False, "no file after %d s" % self.timeout
                self.next()

    def next(self):
        self.index += 1
        self.phase = "move"
        if self.index % 25 == 0:
            log("%d of %d" % (self.index, len(self.stops)))

    def finish(self):
        if self.handle is not None:
            unreal.unregister_slate_post_tick_callback(self.handle)
            self.handle = None
        if self.camera_actor is not None:
            if self.controller is not None and self.old_view is not None:
                self.controller.set_view_target_with_blend(self.old_view, 0.0)
            self.camera_actor.destroy_actor()
            self.camera_actor = None
        elif self.saved_viewport:
            try:
                self.ues.set_level_viewport_camera_info(self.saved_viewport[0], self.saved_viewport[1])
            except Exception:
                pass
        run = {"started": self.started, "map": map_name(self.world), "world": "playing" if self.controller or self.camera_actor else
               ("simulating" if worlds()[1] else "editor"), "resolution": self.res, "notes": self.notes, "stops": self.stops}
        with open(os.path.join(self.dir, "tour.json"), "w") as f:
            json.dump(run, f, indent=2)
        with open(os.path.join(self.dir, "index.html"), "w") as f:
            f.write(contact_sheet(run, self.cfg))
        with open(os.path.join(self.dir, "summary.md"), "w") as f:
            f.write(summary_md(run))
        ok = sum(1 for s in self.stops if s.get("ok"))
        log("tour done: %d of %d picture(s). Open %s/index.html" % (ok, len(self.stops), self.dir))
        import builtins
        if getattr(builtins, "_darkage_tour", None) is self:
            builtins._darkage_tour = None


def shoot(words):
    import builtins
    if getattr(builtins, "_darkage_tour", None) is not None:
        warn("a tour is already running; run the script with stop first")
        return
    cfg, world, playing, stops, notes = collect(words)
    for n in notes:
        log(n)
    if not stops:
        warn("nothing to photograph with those words")
        return
    tour = Tour(cfg, world, playing, stops, notes)
    builtins._darkage_tour = tour
    tour.start()


def stop_tour():
    import builtins
    tour = getattr(builtins, "_darkage_tour", None)
    if tour is None:
        log("no tour is running")
        return
    tour.stops = tour.stops[:tour.index]
    tour.finish()


def compare(words):
    cfg = load_config()
    base = os.path.join(ROOT, cfg["output"]["folder"])
    if len(words) >= 2:
        older, newer = (w if os.path.isabs(w) else os.path.join(base, w) for w in words[:2])
    else:
        runs = [r for r in tour_runs(base) if not r.endswith("selftest")]
        if len(runs) < 2:
            print("[tour] compare needs two tours in %s" % base)
            return
        older, newer = runs[-2], runs[-1]
    path, matched, gone = compare_page(older, newer)
    print("[tour] %d stop(s) side by side, %d only in the older tour: %s" % (matched, gone, path))


def main():
    args = sys.argv[1:]
    mode = args[0].lower() if args else MODE
    words = args[1:]
    if mode == "selftest":
        selftest()
    elif mode == "compare":
        compare(words)
    elif unreal is None:
        print("Run %s inside the Unreal editor (plan, shoot, stop), or with selftest or compare here." % os.path.basename(__file__))
    elif mode == "plan":
        plan(words)
    elif mode == "shoot":
        shoot(words)
    elif mode == "stop":
        stop_tour()
    else:
        warn("unknown mode %r: use plan, shoot, stop, compare or selftest" % mode)


main()
