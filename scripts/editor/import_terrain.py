"""Puts the heightmap from shape_world.py onto the landscape that is already in /Game/DarkAge/Maps/Lvl_SunderedReach.
The landscape, its material and every other actor stay; things standing on the old ground are moved by re-running
place_settlements.py, dress_world.py, place_wildlife.py and move_player_start.py afterwards.

First:  python scripts/editor/shape_world.py            (unpacks Saved/Terrain/sundered_reach.r16)
Needs a REAL editor session, editor otherwise closed (the merged heights are baked on the GPU over many ticks, which a
commandlet or -nullrhi never does). Copy this script to a path WITHOUT spaces, then:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/import_terrain.py"
It saves only if the landscape's heights match the file, then quits. Look for "SR terrain" in the log.
"""
import array
import os
import sys
import unreal

ROOT = "D:/Work Station/Projects/UE/DA"
sys.path.insert(0, ROOT + "/scripts/editor")
import world_level
MAP = "/Game/DarkAge/Maps/Lvl_SunderedReach"
R16 = ROOT + "/Saved/Terrain/sundered_reach.r16"
N = 1009
TICKS = 240             # frames to wait for the bake
ALLOWED = 2             # stored units (1/64 m) the baked heights may differ by

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem)


def main():
    if not os.path.exists(R16) or os.path.getsize(R16) != N * N * 2:
        unreal.log_error("SR terrain: run shape_world.py first, %s is missing or the wrong size" % R16)
        return False
    if not world_level.open_level(MAP):
        unreal.log_error("SR terrain: could not open %s" % MAP)
        return False
    found = [a for a in eas.get_all_level_actors() if a.get_class().get_name() == "Landscape"]
    if len(found) != 1:
        unreal.log_error("SR terrain: expected one landscape, found %d" % len(found))
        return False
    landscape = found[0]
    wanted = array.array("H")
    with open(R16, "rb") as f:
        wanted.fromfile(f, N * N)
    les.import_heightmap_from_file(landscape, "Layer", R16)
    state = {"ticks": 0}

    def finish(delta):
        state["ticks"] += 1
        if state["ticks"] < TICKS:
            return
        unreal.unregister_slate_post_tick_callback(handle)
        # UE5.9 get_heightmap_data returns world-space heights in cm: (u16 - 32768) * 100 / 64
        merged = [int(round(v * 64.0 / 100.0)) + 32768 for v in les.get_heightmap_data(landscape, "")]
        if len(merged) != N * N:
            unreal.log_error("SR terrain: read back %d heights, expected %d. NOT saved" % (len(merged), N * N))
        else:
            wrong = sum(1 for a, b in zip(merged, wanted) if abs(a - b) > ALLOWED)
            unreal.log_warning("SR terrain: heights %d..%d (file %d..%d), %d of %d differ" % (min(merged), max(merged), min(wanted), max(wanted), wrong, N * N))
            if wrong > N * N // 1000:
                unreal.log_error("SR terrain: the landscape does not match the file. NOT saved")
            else:
                unreal.log_warning("SR terrain: save=%s" % world_level.save())
                unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
        unreal.SystemLibrary.quit_editor()

    handle = unreal.register_slate_post_tick_callback(finish)
    return True


if not main():
    unreal.SystemLibrary.quit_editor()
