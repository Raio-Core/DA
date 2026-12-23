"""Builds the first grey-box level, /Game/DarkAge/Maps/Lvl_Hollow, from the prototype kit.

Run headless with the editor CLOSED:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/path/to/DA/scripts/editor/build_hollow_level.py" -unattended -nullrhi
Layout (cm, +X is forward from the player start): a 120 m square floor, a ring wall, cover blocks, two enemy spawn
regions, a raised boss platform at the far end, a nav mesh over everything and a gate back to the Sundered Reach.
"""
import unreal

MAP = "/Game/DarkAge/Maps/Lvl_Hollow"
BACK = "/Game/DarkAge/Maps/Lvl_SunderedReach"
CUBE = unreal.load_asset("/Game/LevelPrototyping/Meshes/SM_Cube")
CYL = unreal.load_asset("/Game/LevelPrototyping/Meshes/SM_Cylinder")
GRID = unreal.load_asset("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray")

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

# Rebuild in place when the level already exists (delete_asset + new_level fails in UE 5.9 commandlets).
if unreal.EditorAssetLibrary.does_asset_exist(MAP):
    els.load_level(MAP)
    for _a in eas.get_all_level_actors():
        if _a.get_class().get_name() not in ("WorldSettings", "DefaultPhysicsVolume"):
            eas.destroy_actor(_a)
else:
    els.new_level(MAP)
if True:

    def spawn(cls, loc=(0, 0, 0), scale=(1, 1, 1), label=None):
        actor = eas.spawn_actor_from_class(cls, unreal.Vector(*loc))
        actor.set_actor_scale3d(unreal.Vector(*scale))
        if label:
            actor.set_actor_label(label)
        return actor

    def _mesh_actor(mesh, loc, scale, label):
        actor = spawn(unreal.StaticMeshActor, loc, scale, label)
        comp = actor.static_mesh_component
        comp.set_static_mesh(mesh)
        if GRID:
            comp.set_material(0, GRID)
        return actor

    def box(center, size, label):
        """SM_Cube has its pivot at a corner (0..100 cm on every axis), so place by CENTRE and SIZE in cm."""
        cx, cy, cz = center
        sx, sy, sz = size
        return _mesh_actor(CUBE, (cx - sx / 2.0, cy - sy / 2.0, cz - sz / 2.0), (sx / 100.0, sy / 100.0, sz / 100.0), label)

    def cylinder(base_center, diameter, height, label):
        """SM_Cylinder is centred in X/Y with its pivot at the bottom, 100 x 100 x 100 cm."""
        bx, by, bz = base_center
        return _mesh_actor(CYL, (bx, by, bz), (diameter / 100.0, diameter / 100.0, height / 100.0), label)

    # Ground: 120 m square, top at Z = 0.
    box((0, 0, -50), (12000, 12000, 100), "Floor")
    # Ring wall, 8 m tall, 1 m thick.
    box((6000, 0, 400), (100, 12000, 800), "Wall_East")
    box((-6000, 0, 400), (100, 12000, 800), "Wall_West")
    box((0, 6000, 400), (12000, 100, 800), "Wall_North")
    box((0, -6000, 400), (12000, 100, 800), "Wall_South")

    # A small village near the start: 6 houses (walls as boxes), a well and a road of flat slabs.
    houses = [(-3600, 1400), (-3600, -1400), (-2600, 2300), (-2600, -2300), (-1400, 1500), (-1400, -1500)]
    for i, (x, y) in enumerate(houses):
        box((x, y, 150), (600, 500, 300), "House_%d" % i)
        box((x, y, 330), (700, 600, 60), "HouseRoof_%d" % i)
    cylinder((-2500, 0, 0), 200, 120, "Well")
    box((-1800, 0, 2), (3600, 400, 4), "Road_Village")
    box((1200, 0, 2), (6000, 400, 4), "Road_ToBoss")

    # Ruined keep: four corner towers and broken wall sections.
    for i, (x, y) in enumerate([(1500, 3200), (3500, 3200), (1500, 5000), (3500, 5000)]):
        cylinder((x, y, 0), 350, 900, "KeepTower_%d" % i)
    box((2500, 3200, 250), (1400, 100, 500), "KeepWall_S")
    box((2500, 5000, 250), (1400, 100, 500), "KeepWall_N")
    box((1500, 4100, 250), (100, 1000, 500), "KeepWall_W")

    # Cover scattered across the open ground.
    for i, (x, y) in enumerate([(-800, 1200), (600, -1500), (1400, 900), (2000, -700), (2900, -1800), (3300, 300)]):
        box((x, y, 150), (300 + 100 * (i % 3), 150, 300), "Cover_%d" % i)

    # Boss arena: raised circular platform with a ring of pillars, at the far end.
    cylinder((4800, 0, 0), 3000, 60, "BossPlatform")
    for i in range(8):
        import math
        a = i * math.pi / 4.0
        cylinder((4800 + 1800 * math.cos(a), 1800 * math.sin(a), 0), 220, 700, "BossPillar_%d" % i)

    spawn(unreal.PlayerStart, (-4800, 0, 120), label="PlayerStart")

    sun = spawn(unreal.DirectionalLight, (0, 0, 2000), label="Sun")
    sun.set_actor_rotation(unreal.Rotator(-28.0, 35.0, 0.0), False)
    if hasattr(sun, "light_component") and sun.light_component:
        sun.light_component.set_intensity(6.5)

    spawn(unreal.SkyLight, (0, 0, 1500), label="SkyLight")
    spawn(unreal.SkyAtmosphere, (0, 0, 0), label="SkyAtmosphere")
    fog = spawn(unreal.ExponentialHeightFog, (0, 0, 0), label="Fog")
    if hasattr(fog, "component") and fog.component:
        fog.component.set_fog_density(0.015)

    # Full village game loop: settlement NPCs, merchant, crafting stations and gather nodes.
    settlement = spawn(unreal.DASettlement, (-2500, 0, 0), label="Settlement_Hollow")
    settlement.set_editor_property("region", "Region_Hollow")
    settlement.set_editor_property("faction_id", "Faction_EmberCrown")
    settlement.set_editor_property("radius", 2600.0)
    roles = []
    # The roles of DANpcArchetypePresets; any other name founds nobody.
    for role_name, count in (("Farmer", 3), ("Labourer", 2), ("Soldier", 2), ("Carpenter", 1), ("Smith", 1), ("Tanner", 1), ("Cook", 1)):
        r = unreal.DASettlementRole()
        r.set_editor_property("role", role_name)
        r.set_editor_property("count", count)
        roles.append(r)
    settlement.set_editor_property("roles", roles)

    spawn(unreal.DAMerchant, (-2100, 350, 0), label="Merchant_Hollow")

    # The station kinds of DACraftingTags, set by tag.
    for kind, sx, sy in (("Forge", -2900, 500), ("Tannery", -2900, -500), ("Hearth", -2100, -500), ("Workbench", -2100, 650)):
        station = spawn(unreal.DACraftingStation, (sx, sy, 0), label="Station_%s" % kind)
        tag = unreal.GameplayTag()
        tag.import_text('(TagName="Station.%s")' % kind)
        station.set_editor_property("station_tag", tag)

    # Python drops the E from C++ enum names: EDAGatherNodeKind is unreal.DAGatherNodeKind.
    # A node has no mesh of its own, and the prompt needs something to hit: engine shapes, 100 cm, origin in the middle.
    shapes = {"TREE": ("Cylinder", (0.6, 0.6, 4.0)), "ROCK": ("Sphere", (1.6, 1.6, 1.2)),
              "IRON_VEIN": ("Sphere", (1.4, 1.4, 1.6)), "HERB_PATCH": ("Sphere", (0.7, 0.7, 0.4))}
    for idx, (g_kind, gx, gy) in enumerate((
        ("TREE", -1200, 2600), ("TREE", -600, 2900),
        ("ROCK", -1200, -2600), ("IRON_VEIN", -400, -2900),
        ("HERB_PATCH", -3200, 2700), ("HERB_PATCH", -3200, -2700),
    )):
        shape, g_scale = shapes[g_kind]
        node = spawn(unreal.DAGatherNode, (gx, gy, g_scale[2] * 50.0 - 10.0), g_scale, "Gather_%s_%d" % (g_kind, idx))
        node.set_editor_property("kind", getattr(unreal.DAGatherNodeKind, g_kind))
        node.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(unreal.load_asset("/Engine/BasicShapes/" + shape))

    # Optional local DarkMedieval prop dressing (no-op on clean CI clones without Fab packs).
    for prop_path, px, py, label in (
        ("/Game/DarkMedieval/Meshes/SM_Old_Well_01", -2500, 0, "Prop_Well"),
        ("/Game/DarkMedieval/Meshes/SM_HorseCart01", -1750, 260, "Prop_Cart"),
        ("/Game/DarkMedieval/Meshes/SM_DM_StreetLamp_01", -2300, 220, "Prop_Lamp_0"),
        ("/Game/DarkMedieval/Meshes/SM_DM_StreetLamp_01", -2300, -220, "Prop_Lamp_1"),
        ("/Game/DarkMedieval/Meshes/SM_DM_Barrel_01", -2020, 420, "Prop_Barrel"),
        ("/Game/DarkMedieval/Meshes/SM_Crate_01", -2060, 460, "Prop_Crate"),
    ):
        if unreal.EditorAssetLibrary.does_asset_exist(prop_path):
            mesh = unreal.load_asset(prop_path)
            if mesh:
                _mesh_actor(mesh, (px, py, 0), (1, 1, 1), label)

    # Nav mesh over the whole ground (volume brush is 200 cm, so scale = size / 200).
    spawn(unreal.NavMeshBoundsVolume, (0, 0, 200), (60, 60, 4), "NavMeshBounds")

    # Enemies come from the starter spawn table: wolves, bandits, skeletons, a brute.
    for name, loc in [("SpawnRegion_West", (1500, -2500, 0)), ("SpawnRegion_East", (2500, 1800, 0))]:
        region = spawn(unreal.DAEnemySpawnRegion, loc, label=name)
        region.set_editor_property("region_name", "Region_Hollow")
        region.set_editor_property("radius", 1800.0)

    # Way back to the Sundered Reach, beside the player start.
    gate = spawn(unreal.DALevelGate, (-5400, 0, 300), label="Gate_ToSunderedReach")
    gate.set_editor_property("destination_level", unreal.load_asset(BACK))

    unreal.log_warning("HOLLOW save=%s" % els.save_current_level())
