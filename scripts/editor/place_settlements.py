"""Stage 2 of the world: grey-box settlements and roads in /Game/DarkAge/Maps/Lvl_SunderedReach, from
Data/World/sundered_reach_sites.json (made by plan_settlements.py). Safe to re-run: it removes its own "SR_" actors first.
Editor must be CLOSED. Copy this script to a path WITHOUT spaces, set ROOT below, then:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/place_settlements.py"
Everything visual is in the PLACEHOLDERS table: point a kind at a different mesh, material or scale and re-run; the
layout data and the level script do not change. Meshes are the prototype kit's (swap for the medieval kits later).
Each site also gets one DASettlement actor (label "SR_Settlement_<id>", region "Region_<id>") that founds its NPCs on the
server the first time the world runs; who lives there is the PEOPLE table below. Re-running keeps the region names, so a
saved world keeps its people.
"""
import array, json, math, os, random
import unreal

ROOT = "D:/Work Station/Projects/UE/DA"
MAP = "/Game/DarkAge/Maps/Lvl_SunderedReach"
SITES = ROOT + "/Data/World/sundered_reach_sites.json"
R16 = ROOT + "/Saved/Terrain/sundered_reach.r16"
N, SCALE_XY, SCALE_Z = 1009, 800.0, 200.0
HALF = (N - 1) * SCALE_XY / 2.0

# name -> (mesh path, material path, (x, y, z) size in cm)
PLACEHOLDERS = {
    "house":  ("/Game/LevelPrototyping/Meshes/SM_Cube", "/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray", (800, 600, 450)),
    "hall":   ("/Game/LevelPrototyping/Meshes/SM_Cube", "/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray", (1800, 900, 700)),
    "wall":   ("/Game/LevelPrototyping/Meshes/SM_Cube", "/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray", (100, 100, 700)),
    "tower":  ("/Game/LevelPrototyping/Meshes/SM_Cube", "/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray", (500, 500, 1400)),
    "road":   ("/Game/LevelPrototyping/Meshes/SM_Cube", "/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray", (100, 450, 10)),
}
MESH, MAT = {}, {}

# site kind -> founding population as (role, count); roles are DANpcArchetypePresets roles. Edit and re-run to change.
PEOPLE = {
    "hamlet":  [("Labourer", 2), ("Cook", 1), ("Carpenter", 1)],
    "village": [("Labourer", 3), ("Cook", 1), ("Carpenter", 1), ("Tanner", 1), ("Smith", 1), ("Soldier", 1)],
    "town":    [("Labourer", 4), ("Cook", 2), ("Carpenter", 1), ("Tanner", 1), ("Smith", 2), ("Soldier", 3)],
    "hold":    [("Labourer", 2), ("Cook", 1), ("Smith", 1), ("Soldier", 8)],
    "city":    [("Labourer", 6), ("Cook", 3), ("Carpenter", 2), ("Tanner", 2), ("Smith", 2), ("Soldier", 6)],
}
# How far homes scatter around the site centre, in cm, by kind.
SETTLEMENT_RADIUS = {"hamlet": 2000, "village": 3000, "town": 4500, "hold": 3500, "city": 6000}

# Optional local Fab pack props (placed only when EditorAssetLibrary finds the asset locally; never committed to git).
DARKMEDIEVAL_PROPS = {
    "well":   "/Game/DarkMedieval/Meshes/SM_Old_Well_01",
    "cart":   "/Game/DarkMedieval/Meshes/SM_HorseCart01",
    "wcart":  "/Game/DarkMedieval/Meshes/SM_WoodCart01",
    "lamp":   "/Game/DarkMedieval/Meshes/SM_DM_StreetLamp_01",
    "barrel": "/Game/DarkMedieval/Meshes/SM_DM_Barrel_01",
    "crate":  "/Game/DarkMedieval/Meshes/SM_Crate_01",
}
PROP_MESH = {}


def put_settlement(s):
    """One DASettlement at the site centre. It adds NPCs to the simulation only if the region has no living NPC yet."""
    actor = eas.spawn_actor_from_class(unreal.DASettlement, unreal.Vector(s["x"], s["y"], ground(s["x"], s["y"])), unreal.Rotator(0, 0, 0))
    actor.set_actor_label("SR_Settlement_" + s["id"])
    actor.set_editor_property("region", "Region_" + s["id"])
    actor.set_editor_property("faction_id", s.get("faction") or "Faction_EmberCrown")
    actor.set_editor_property("radius", float(SETTLEMENT_RADIUS.get(s["kind"], 3000)))
    roles = []
    for role, n in PEOPLE.get(s["kind"], PEOPLE["village"]):
        r = unreal.DASettlementRole()
        r.set_editor_property("role", role)
        r.set_editor_property("count", n)
        roles.append(r)
    actor.set_editor_property("roles", roles)
    return actor

data = array.array("H")
with open(R16, "rb") as f:
    data.fromfile(f, N * N)


def ground(x, y):
    fi, fj = (x + HALF) / SCALE_XY, (y + HALF) / SCALE_XY
    i0, j0 = max(0, min(N - 2, int(fi))), max(0, min(N - 2, int(fj)))
    a, b = fi - i0, fj - j0
    h = lambda i, j: (data[j * N + i] - 32768) * SCALE_Z / 128.0
    return (h(i0, j0) * (1 - a) * (1 - b) + h(i0 + 1, j0) * a * (1 - b) + h(i0, j0 + 1) * (1 - a) * b + h(i0 + 1, j0 + 1) * a * b)


els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
els.load_level(MAP)
for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith("SR_"):
        eas.destroy_actor(a)


def put(kind, cx, cy, base_z, yaw, label, size=None):
    """Place a prototype cube by its CENTRE (its pivot is at a corner) at ground level base_z, rotated by yaw degrees."""
    if kind not in MESH:
        m, mat, _ = PLACEHOLDERS[kind]
        MESH[kind], MAT[kind] = unreal.load_asset(m), unreal.load_asset(mat)
    sx, sy, sz = size or PLACEHOLDERS[kind][2]
    r = math.radians(yaw)
    ox, oy = sx / 2.0, sy / 2.0
    px, py = cx - (ox * math.cos(r) - oy * math.sin(r)), cy - (ox * math.sin(r) + oy * math.cos(r))
    actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(px, py, base_z), unreal.Rotator(0, 0, yaw))
    actor.set_actor_label("SR_" + label)
    comp = actor.static_mesh_component
    comp.set_static_mesh(MESH[kind])
    comp.set_material(0, MAT[kind])
    actor.set_actor_scale3d(unreal.Vector(sx / 100.0, sy / 100.0, sz / 100.0))
    return actor


def put_prop(kind, cx, cy, base_z, yaw, label):
    """Place an optional local medieval kit prop if available on disk; no-op when absent."""
    if kind not in PROP_MESH:
        path = DARKMEDIEVAL_PROPS.get(kind)
        PROP_MESH[kind] = unreal.load_asset(path) if path and unreal.EditorAssetLibrary.does_asset_exist(path) else None
    mesh = PROP_MESH[kind]
    if not mesh:
        return None
    actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(cx, cy, base_z), unreal.Rotator(0, 0, yaw))
    actor.set_actor_label("SR_Prop_" + label)
    actor.static_mesh_component.set_static_mesh(mesh)
    return actor


plan = json.load(open(SITES))
by_id = {s["id"]: s for s in plan["sites"]}
rng = random.Random(plan.get("seed", 1))
count = 0
for s in plan["sites"]:
    cx, cy = s["x"], s["y"]
    n = s["buildings"]
    spacing = 1500 if s["kind"] in ("city", "town") else 1800
    side = int(math.ceil(math.sqrt(n)))
    placed = 0
    for gi in range(side):
        for gj in range(side):
            if placed >= n:
                break
            bx = cx + (gi - side / 2.0) * spacing + rng.uniform(-250, 250)
            by = cy + (gj - side / 2.0) * spacing + rng.uniform(-250, 250)
            kind = "hall" if placed == 0 and s["kind"] != "hamlet" else "house"
            put(kind, bx, by, ground(bx, by), rng.choice((0, 90)) + rng.uniform(-8, 8), "%s_%s_%02d" % (kind, s["id"], placed))
            placed += 1
            count += 1
    put_settlement(s)
    count += 1
    if put_prop("well", cx + 350, cy + 250, ground(cx + 350, cy + 250), rng.uniform(0, 360), "well_" + s["id"]):
        count += 1
    for p_idx, (pk, ox, oy) in enumerate((("lamp", -450, 300), ("cart", 550, -350), ("barrel", -250, -400), ("crate", -310, -430))):
        px, py = cx + ox, cy + oy
        if put_prop(pk, px, py, ground(px, py), rng.uniform(0, 360), "%s_%s_%d" % (pk, s["id"], p_idx)):
            count += 1
    if s["kind"] in ("hold", "city"):
        r = spacing * side / 2.0 + 1500          # a curtain wall of 1 m posts every 3 m with towers at the corners
        for t in range(int(8 * r / 300.0)):
            u = (t * 300.0) / (8 * r)
            side_i, f = int(u * 4) % 4, (u * 4) % 1.0
            px = cx + (-r + 2 * r * f if side_i in (0, 2) else (r if side_i == 1 else -r)) * 1.0
            py = cy + ((-r if side_i == 0 else r) if side_i in (0, 2) else -r + 2 * r * f)
            put("wall", px, py, ground(px, py), 0, "wall_%s_%03d" % (s["id"], t), (330, 330, 700))
            count += 1
        for k, (sx_, sy_) in enumerate(((-r, -r), (r, -r), (r, r), (-r, r))):
            put("tower", cx + sx_, cy + sy_, ground(cx + sx_, cy + sy_), 0, "tower_%s_%d" % (s["id"], k))
            count += 1

for k, rd in enumerate(plan["roads"]):
    a, b = by_id[rd["from"]], by_id[rd["to"]]
    dx, dy = b["x"] - a["x"], b["y"] - a["y"]
    length = math.hypot(dx, dy)
    steps = max(1, int(length // 1000))
    yaw = math.degrees(math.atan2(dy, dx))
    for t in range(steps):
        mx, my = a["x"] + dx * (t + 0.5) / steps, a["y"] + dy * (t + 0.5) / steps
        put("road", mx, my, ground(mx, my) + 5, yaw, "road_%03d_%03d" % (k, t), (length / steps + 40, 450, 10))
        count += 1
unreal.log_warning("SR placed %d actors" % count)
unreal.log_warning("SR save=%s" % els.save_current_level())
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
unreal.SystemLibrary.quit_editor()
