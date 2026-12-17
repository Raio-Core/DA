"""Stage 1 of the world: terrain. Creates /Game/DarkAge/Maps/Lvl_SunderedReach (World Partition) with a 8 km x 8 km landscape
from Saved/Terrain/sundered_reach.r16 (make it first: python scripts/editor/gen_heightmap.py). Editor must be CLOSED.
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/path/to/DA/scripts/editor/build_sundered_reach.py" -unattended -nullrhi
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
    ok = els.new_level(MAP, True)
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
    eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(x, y, z + 200.0)).set_actor_label("PlayerStart")
    eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 50000)).set_actor_label("Sun")
    eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 50000)).set_actor_label("SkyLight")
    eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label("SkyAtmosphere")
    eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0)).set_actor_label("Fog")
    unreal.log_warning("SR start at %.0f %.0f %.0f (stored %d)" % (x, y, z, stored))
    unreal.log_warning("SR save=%s" % els.save_current_level())
