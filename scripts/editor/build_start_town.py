"""Builds the starting town (start_town_layout.py) in /Game/DarkAge/Maps/Lvl_SunderedReach: palisade, gates, bridges, houses,
river water, fields, woods and the overlook where new players start. Everything it makes is labelled "ST_", and it removes its
own "ST_" actors first, so it is safe to re-run. No other script touches them.

Needs, in this order: stamp_start_town.py (plain Python), import_terrain.py, place_settlements.py, dress_world.py. Then, with
the editor closed and this script copied to a path WITHOUT spaces:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/build_start_town.py"
Needs the packs listed in Docs/TDD/16-Starting-Town.md (local only, never in git). A missing mesh is logged as "ST missing" and
left out; the rest is still built. Houses, plots, lights and effects are in Data/World/start_town_buildings.json; the rest of the
layout is in start_town_layout.py. Edit those, not this file.
"""
import importlib, math, sys
import unreal

ROOT = "D:/Work Station/Projects/UE/DA"
MAP = "/Game/DarkAge/Maps/Lvl_SunderedReach"
KEEP_OPEN = False                       # True leaves the editor open afterwards, to look around
sys.path.insert(0, ROOT + "/scripts/editor")
import start_town_layout as town
import world_level
importlib.reload(town)                  # an open editor would otherwise keep an older layout

WATER_MESH = "/Game/WaterMaterials/Meshes/SM_Water_Plane"
WATER_MATERIALS = ["/Game/WaterMaterials/Materials/M_River_Cheaper", "/Game/WaterMaterials/Materials/M_River", "/Game/WaterMaterials/Materials/M_Lake_Cheaper"]
WATER_TILE = 1500.0                     # cm; matches the layout's 15 m tiles
FIRE = unreal.Color(r=255, g=150, b=66, a=255)

els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
missing = set()


def load(path):
    asset = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if asset is None and path not in missing:
        missing.add(path)
        unreal.log_warning("ST missing " + path)
    return asset


def spawn(cls, x, y, z, label, yaw=0.0):
    actor = eas.spawn_actor_from_class(cls, unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw))
    actor.set_actor_label("ST_" + label)
    return actor


def transform(item, bounds, by_pivot):
    """Plants stand on their pivot; everything else is placed by the middle and the bottom of its bounds, wherever its pivot is."""
    origin, half = bounds
    if item.size:
        scale = [100.0 * want / max(1.0, 2.0 * have) for want, have in zip(item.size, half)]
    else:
        scale = [item.scale] * 3
    yaw = town.YAW + item.yaw
    x, y = town.to_world(item.r, item.d)
    z = item.z * 100.0
    if not by_pivot:
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        ox, oy = origin[0] * scale[0], origin[1] * scale[1]
        x, y, z = x - (ox * c - oy * s), y - (ox * s + oy * c), z - (origin[2] - half[2]) * scale[2]
    return unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw), unreal.Vector(*scale))


def build_meshes(place):
    by_group = {}
    for item in place.items:
        by_group.setdefault(town.ASSETS[item.key][2], {}).setdefault(item.key, []).append(item)
    log_mesh = load(town.ASSETS["log"][0])
    materials = {"tip": [log_mesh.get_material(0)] if log_mesh else [], "furrow": [load(town.GROUND_MATERIAL)]}
    for key in ("spruce1", "spruce2", "spruce3"):                       # dress_world.py's greener needles, slot by slot
        mesh = load(town.ASSETS[key][0])
        if mesh:
            slots = [s.material_interface for s in mesh.get_editor_property("static_materials")]
            ours = ["/Game/DarkAge/World/MI_SR_" + s.get_name() if s else "" for s in slots]
            materials[key] = [unreal.load_asset(o) if o and unreal.EditorAssetLibrary.does_asset_exist(o) else s for o, s in zip(ours, slots)]
    total = 0
    for group, keys in by_group.items():
        collision, cull = town.GROUPS[group]
        actor = spawn(unreal.load_class(None, "/Script/DA.DAInstancedScatter"), 0, 0, 0, group)
        for key, items in keys.items():
            mesh = load(town.ASSETS[key][0])
            if mesh is None:
                continue
            box = mesh.get_bounds()
            bounds = ((box.origin.x, box.origin.y, box.origin.z), (box.box_extent.x, box.box_extent.y, box.box_extent.z))
            by_pivot = group in ("trees", "shrubs", "grass")
            actor.add_instances(mesh, [m for m in materials.get(key, []) if m], [transform(i, bounds, by_pivot) for i in items], collision, float(cull))
            total += len(items)
            size, planned = [2.0 * v / 100.0 for v in bounds[1]], town.ASSETS[key][1]
            if group not in ("trees", "shrubs", "grass") and not key == "tip" and max(abs(a - b) for a, b in zip(size, planned)) > 0.3 * max(planned):
                unreal.log_warning("ST size of %s is %.1f x %.1f x %.1f m, the layout expects %.1f x %.1f x %.1f" % ((key,) + tuple(size) + tuple(planned)))
    return total


def build_water(place):
    import water_material
    mesh, material = load(WATER_MESH), water_material.get("river") or next((m for m in map(load, WATER_MATERIALS) if m), None)
    if mesh is None:
        return
    box = mesh.get_bounds()
    sx, sy = WATER_TILE / (2 * box.box_extent.x), WATER_TILE / (2 * box.box_extent.y)
    c, s = math.cos(math.radians(town.YAW)), math.sin(math.radians(town.YAW))
    tiles = []
    for r, d in place.water:
        x, y = town.to_world(r, d)
        ox, oy = box.origin.x * sx, box.origin.y * sy
        tiles.append(unreal.Transform(unreal.Vector(x - (ox * c - oy * s), y - (ox * s + oy * c), town.WATER * 100.0 - box.origin.z),
                                      unreal.Rotator(0, 0, town.YAW), unreal.Vector(sx, sy, 1.0)))
    actor = spawn(unreal.load_class(None, "/Script/DA.DAInstancedScatter"), 0, 0, 0, "water")
    actor.add_instances(mesh, [material] if material else [], tiles, False, 0.0)


def water_boxes(place):
    """The water tiles merged into few big rectangles: (middle r, middle d, size r, size d) in metres."""
    size, left, boxes = WATER_TILE / 100.0, {(math.floor(r / 15.0), math.floor(d / 15.0)) for r, d in place.water}, []
    while left:
        a, b = min(left, key=lambda t: (t[1], t[0]))
        wide = tall = 1
        while (a + wide, b) in left:
            wide += 1
        while all((a + i, b + tall) in left for i in range(wide)):
            tall += 1
        left -= {(a + i, b + j) for i in range(wide) for j in range(tall)}
        boxes.append(((a + wide / 2.0) * size, (b + tall / 2.0) * size, wide * size, tall * size))
    return boxes


def build_swimming(place):
    """Water that players swim in, in the river, moat and lake, and that townsfolk do not path through (they use the bridges)."""
    top, bottom = town.WATER - 0.05, town.BED - 3.0
    boxes = water_boxes(place)
    for r, d, wide, tall in boxes:
        x, y = town.to_world(r, d)
        for cls, label in ((unreal.PhysicsVolume, "swim"), (unreal.NavModifierVolume, "nowalk")):
            volume = spawn(cls, x, y, (top + bottom) * 50.0, label, town.YAW)
            volume.set_actor_scale3d(unreal.Vector(tall / 2.0, wide / 2.0, (top - bottom) / 2.0))     # the default brush is 2 m a side; its x is d
            if label == "swim":
                volume.set_editor_property("water_volume", True)
                volume.set_editor_property("priority", 10)
                volume.set_editor_property("fluid_friction", 0.6)
                volume.set_editor_property("terminal_velocity", 400.0)
            else:
                volume.set_editor_property("area_class", unreal.NavArea_Null)
    unreal.log_warning("ST %d swimming volumes over %d water tiles" % (len(boxes), len(place.water)))


def build_lights(place):
    for r, d, z, kind in place.lights:
        x, y = town.to_world(r, d)
        look = town.BUILDINGS["lights"][kind]
        lamp = spawn(unreal.PointLight, x, y, z * 100.0, "light_" + kind)
        lamp.set_editor_property("tags", ["DA.Lantern"])            # the mood director lights these from dusk to dawn
        c = lamp.point_light_component
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        for name, value in (("intensity", 0.0), ("attenuation_radius", float(look["radius"])), ("light_color", FIRE), ("cast_shadows", False),
                            ("max_draw_distance", float(look["draw_distance"])), ("max_distance_fade_range", 0.2 * look["draw_distance"])):
            c.set_editor_property(name, value)


def build_effect(paths, spots, label, scale=1.0):
    """Puts the first effect of `paths` that is on this machine at every spot, not drawn from far away. Returns the actors."""
    path = next((p for p in paths if unreal.EditorAssetLibrary.does_asset_exist(p)), None)
    if path is None:
        unreal.log_warning("ST no %s effect: none of %s is here" % (label, ", ".join(paths)))
        return []
    asset, made = unreal.load_asset(path), []
    unreal.log_warning("ST %s uses %s (%d)" % (label, path, len(spots)))
    for r, d, z in spots:
        x, y = town.to_world(r, d)
        actor = eas.spawn_actor_from_object(asset, unreal.Vector(x, y, z * 100.0), unreal.Rotator(0, 0, 0))
        if actor:
            actor.set_actor_label("ST_" + label)
            actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
            for c in actor.get_components_by_class(unreal.PrimitiveComponent):
                c.set_editor_property("ld_max_draw_distance", float(town.BUILDINGS["effect_draw_distance"]))
            made.append(actor)
    return made


def build_effects(place):
    for kind, look in town.BUILDINGS["lights"].items():
        if look.get("flame"):
            build_effect(look["flame"], [(r, d, z) for r, d, z, k in place.flames if k == kind], "flame_" + kind, look.get("flame_scale", 1.0))
    build_effect(town.BUILDINGS["chimney_smoke"], place.smoke, "smoke")


def build_bell(place):
    """The bell in its frame: hung by its top, pointed at the square, with its incense. When it rings and what the town then does are the
    Tolls on the actor; a rebuild puts them back to the defaults in DATownBell.cpp."""
    plan, spot = town.BUILDINGS["bell"], place.bell
    x, y = town.to_world(spot.r, spot.d)
    bell = spawn(unreal.load_class(None, "/Script/DALivelihoods.DATownBell"), x, y, spot.z * 100.0, "bell", town.YAW + spot.yaw)
    bell.set_editor_property("gather_point", unreal.Vector(0.0, 0.0, 100.0 * (place.g.height(spot.r, spot.d) - spot.z)))
    bell.set_editor_property("gather_inner_radius", 100.0 * plan["gather_from"])
    bell.set_editor_property("gather_outer_radius", 100.0 * plan["gather_to"])
    mesh = load(plan["mesh"])
    if mesh:
        box, part = mesh.get_bounds(), bell.get_editor_property("bell_mesh")
        o, half, flip = box.origin, box.box_extent, -1.0 if plan["upside_down"] else 1.0
        scale = 100.0 * plan["mesh_height"] / max(1.0, 2.0 * half.z)
        part.set_static_mesh(mesh)
        # Rolled over, y and z change sign, so what was the bottom is the top it hangs by.
        part.set_editor_property("relative_rotation", unreal.Rotator(0.0 if flip > 0 else 180.0, 0.0, 0.0))
        part.set_editor_property("relative_scale3d", unreal.Vector(scale, scale, scale))
        part.set_editor_property("relative_location", unreal.Vector(-o.x * scale, -flip * o.y * scale, -(flip * o.z + half.z) * scale))
    smoke = build_effect(plan["incense"], place.incense, "incense", plan["incense_scale"])
    for actor in smoke:                                             # the bell lights it
        for c in actor.get_components_by_class(unreal.FXSystemComponent):
            c.set_editor_property("auto_activate", False)
    bell.set_editor_property("incense_effects", smoke)


def build_plots(place):
    """A target point in the middle of every staked plot, tagged so later building work can find it: what it is for, its id and its size in cm."""
    for plot, spot in zip(town.PLOTS, place.plots):
        x, y = town.to_world(spot.r, spot.d)
        marker = spawn(unreal.TargetPoint, x, y, spot.z * 100.0, "plot_" + plot["id"], town.YAW + spot.yaw)
        marker.set_editor_property("tags", ["DA.Plot", "DA.Plot." + plot["for"], "Id=" + plot["id"], "Size=%dx%d" % tuple(round(100 * v) for v in plot["size"])])


def build_starts(place):
    for a in eas.get_all_level_actors():
        if a.get_class().get_name() == "PlayerStart":
            eas.destroy_actor(a)
    for r, d in place.starts:
        x, y = town.to_world(r, d)
        spawn(unreal.PlayerStart, x, y, place.g.height(r, d) * 100.0 + 110.0, "start", town.YAW)


def build_nav():
    """Walkable area for the townsfolk; the mesh itself is made at run time around players."""
    mid = (sum(p[0] for p in town.WALL) / len(town.WALL), sum(p[1] for p in town.WALL) / len(town.WALL))
    x, y = town.to_world(*mid)
    volume = spawn(unreal.NavMeshBoundsVolume, x, y, town.PLAIN * 100.0, "nav")
    volume.set_actor_scale3d(unreal.Vector(200.0, 200.0, 30.0))     # the default brush is 200 cm a side: 400 m square


def ground_matches(ground):
    """The landscape in the map must be the stamped one, or everything would float. Traces down at a few spots."""
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    worst = 0.0
    for r, d in (town.SQUARE, town.CROSS, (0.0, -10.0), town.LAKE[0], (0.0, 700.0)):
        x, y = town.to_world(r, d)
        hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 60000.0), unreal.Vector(x, y, -20000.0), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,
                                                     True, [], unreal.DrawDebugTrace.NONE, True)
        if hit is None:
            unreal.log_warning("ST could not check the ground at (%.0f, %.0f)" % (x, y))
            continue
        worst = max(worst, abs(hit.to_tuple()[4].z / 100.0 - ground.height(r, d)))
    unreal.log_warning("ST ground differs from the file by up to %.2f m" % worst)
    return worst < 1.0


def main():
    if not world_level.open_level(MAP):
        unreal.log_error("ST could not open " + MAP)
        return
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith("ST_"):
            eas.destroy_actor(a)
    ground = town.Ground(town.load_raw(ROOT + "/Saved/Terrain/sundered_reach.r16"))
    if not ground_matches(ground):
        unreal.log_error("ST the landscape is not the stamped one: run stamp_start_town.py, then import_terrain.py. NOT saved")
        return
    place = town.Town(ground)
    total = build_meshes(place)
    build_water(place)
    build_swimming(place)
    build_lights(place)
    build_effects(place)
    build_bell(place)
    build_plots(place)
    build_starts(place)
    build_nav()
    unreal.log_warning("ST placed %d of %d meshes, %d houses, %d plots, %d water tiles, %d lights, %d player starts; %d assets missing"
                        % (total, len(place.items), len(place.homes), len(place.plots), len(place.water), len(place.lights), len(place.starts), len(missing)))
    unreal.log_warning("ST save=%s" % world_level.save())


main()
if not KEEP_OPEN:
    unreal.SystemLibrary.quit_editor()
