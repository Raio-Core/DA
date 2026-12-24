"""Stage 1 of the world: terrain. Creates /Game/DarkAge/Maps/Lvl_SunderedReach (one persistent level) with an 8 km x 8 km
landscape from Saved/Terrain/sundered_reach.r16 (make it first: python scripts/editor/gen_heightmap.py).

Needs a REAL editor session with the editor otherwise closed: the merged heightmap (what collision and rendering read) is
baked on the GPU over many ticks, which a commandlet or -nullrhi never does (the player would fall through flat collision).
Copy this script to a path WITHOUT spaces, point R16 at the file, then:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/build_sundered_reach.py"
It saves the level and quits by itself after about 240 ticks.
"""
import array
import os
import unreal

MAP = "/Game/DarkAge/Maps/Lvl_SunderedReach"
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
R16 = os.path.join(ROOT, "Saved", "Terrain", "sundered_reach.r16").replace("\\", "/")
N = 1009                      # 16 components x 63 quads + 1
SCALE_XY = 800.0              # cm per quad -> 8.06 km square
SCALE_Z = 200.0               # +-512 m around the plain

els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem)

if unreal.EditorAssetLibrary.does_asset_exist(MAP):
    unreal.log_warning("SR Lvl_SunderedReach already exists; leaving it alone.")
elif not os.path.exists(R16):
    unreal.log_error("SR heightmap missing: %s" % R16)
else:
    # Made without World Partition: in an earlier try the ground had not streamed in when the player spawned, and the pawn fell
    # through. scripts/partition-world.ps1 converts the finished map and keeps the ground always loaded.
    ok = els.new_level(MAP, False)
    unreal.log_warning("SR new_level=%s" % ok)
    half = (N - 1) * SCALE_XY / 2.0
    landscape = les.create_landscape(unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0), unreal.Vector(SCALE_XY, SCALE_XY, SCALE_Z),
                                     unreal.IntPoint(16, 16), 1, 63)
    landscape.set_actor_label("Landscape_SunderedReach")
    layer_names = landscape.get_editor_property("landscape_layers") if False else None
    les.import_heightmap_from_file(landscape, "Layer", R16)
    unreal.log_warning("SR landscape imported")

    # Player start on dry ground near the middle: read the stored height at that spot from the file.
    data = array.array("H")
    with open(R16, "rb") as f:
        data.fromfile(f, N * N)
    iu, iv = int(0.50 * (N - 1)), int(0.40 * (N - 1))
    stored = data[iv * N + iu]
    z = (stored - 32768) * SCALE_Z / 128.0
    x = -half + iu * SCALE_XY
    y = -half + iv * SCALE_XY
    eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(x, y, z + 300.0)).set_actor_label("PlayerStart")
    eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 50000)).set_actor_label("Sun")
    eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 50000)).set_actor_label("SkyLight")
    eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label("SkyAtmosphere")
    eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0)).set_actor_label("Fog")
    unreal.log_warning("SR start at %.0f %.0f %.0f (stored %d)" % (x, y, z, stored))
    # The merged heightmap (what collision and rendering read) is baked on the GPU over the next frames, and only in a
    # real editor session (not a commandlet). So wait for ticks, check the merged heights, save, then quit.
    state = {"ticks": 0}

    def finish(delta):
        state["ticks"] += 1
        if state["ticks"] in (1, 10, 60, 200):
            unreal.log_warning("SR tick %d" % state["ticks"])
        if state["ticks"] < 240:
            return
        unreal.unregister_slate_post_tick_callback(handle)
        merged = les.get_heightmap_data(landscape, "")
        unreal.log_warning("SR merged heights min=%.0f max=%.0f" % (min(merged), max(merged)))
        unreal.log_warning("SR save=%s" % els.save_current_level())
        unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
        unreal.SystemLibrary.quit_editor()

    handle = unreal.register_slate_post_tick_callback(finish)
