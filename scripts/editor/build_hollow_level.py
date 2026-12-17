"""Builds the first grey-box level, /Game/DarkAge/Maps/Lvl_Hollow, from the prototype kit.

Run headless with the editor CLOSED:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/path/to/DA/scripts/editor/build_hollow_level.py" -unattended -nullrhi
Layout (cm, +X is forward from the player start): a 120 m square floor, a ring wall, cover blocks, two enemy spawn
regions, a raised boss platform at the far end, a nav mesh over everything and a gate back to the test map.
"""
import unreal

MAP = "/Game/DarkAge/Maps/Lvl_Hollow"
BACK = "/Game/ThirdPerson/Lvl_ThirdPerson"
CUBE = unreal.load_asset("/Game/LevelPrototyping/Meshes/SM_Cube")
CYL = unreal.load_asset("/Game/LevelPrototyping/Meshes/SM_Cylinder")
GRID = unreal.load_asset("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray")

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

if unreal.EditorAssetLibrary.does_asset_exist(MAP):
    unreal.log_warning("Lvl_Hollow already exists; leaving it alone.")
else:
    els.new_level(MAP)

    def spawn(cls, loc=(0, 0, 0), scale=(1, 1, 1), label=None):
        actor = eas.spawn_actor_from_class(cls, unreal.Vector(*loc))
        actor.set_actor_scale3d(unreal.Vector(*scale))
        if label:
            actor.set_actor_label(label)
        return actor

    def block(mesh, loc, scale, label):
        actor = spawn(unreal.StaticMeshActor, loc, scale, label)
        comp = actor.static_mesh_component
        comp.set_static_mesh(mesh)
        if GRID:
            comp.set_material(0, GRID)
        return actor

    # Floor: 120 m x 120 m, top at Z=0.
    block(CUBE, (0, 0, -50), (1200, 1200, 1), "Floor")
    # Ring wall, 8 m tall.
    block(CUBE, (6000, 0, 400), (1, 1200, 8), "Wall_East")
    block(CUBE, (-6000, 0, 400), (1, 1200, 8), "Wall_West")
    block(CUBE, (0, 6000, 400), (1200, 1, 8), "Wall_North")
    block(CUBE, (0, -6000, 400), (1200, 1, 8), "Wall_South")
    # Cover blocks and ruins.
    for i, (x, y) in enumerate([(-1500, 1200), (-800, -1500), (600, 900), (1400, -700), (2400, 1600), (2600, -1800), (3600, 300)]):
        block(CUBE, (x, y, 150), (3 + (i % 3), 1.5, 3), "Cover_%d" % i)
    # Raised boss platform at the far end.
    block(CYL, (4800, 0, 25), (30, 30, 0.5), "BossPlatform")

    spawn(unreal.PlayerStart, (-4800, 0, 120), label="PlayerStart")
    spawn(unreal.DirectionalLight, (0, 0, 2000), label="Sun")
    spawn(unreal.SkyLight, (0, 0, 1500), label="SkyLight")
    spawn(unreal.SkyAtmosphere, (0, 0, 0), label="SkyAtmosphere")
    spawn(unreal.ExponentialHeightFog, (0, 0, 0), label="Fog")

    # Nav mesh over the whole floor (volume brush is 200 cm, so scale = size / 200).
    spawn(unreal.NavMeshBoundsVolume, (0, 0, 200), (60, 60, 4), "NavMeshBounds")

    # Enemies come from the starter spawn table: wolves, bandits, skeletons, a brute.
    for name, loc in [("SpawnRegion_West", (1500, -2500, 0)), ("SpawnRegion_East", (2500, 2500, 0))]:
        region = spawn(unreal.DAEnemySpawnRegion, loc, label=name)
        region.set_editor_property("region_name", "Region_Hollow")
        region.set_editor_property("radius", 1800.0)

    # Way back to the test map, right beside the player start.
    gate = spawn(unreal.DALevelGate, (-5400, 0, 300), label="Gate_ToTestMap")
    try:
        gate.set_editor_property("destination_level", unreal.load_asset(BACK))
    except Exception as exc:
        unreal.log_warning("Set the gate destination by hand: %s" % exc)

    els.save_current_level()
    unreal.log("Lvl_Hollow built and saved.")
