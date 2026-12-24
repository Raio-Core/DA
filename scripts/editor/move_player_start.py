"""Puts the Sundered Reach PlayerStart at the edge of a settlement, facing it. Editor closed; copy to a path without spaces:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/move_player_start.py"
Change SITE to start somewhere else. Once build_start_town.py has run, new players start on its overlook and this script does nothing."""
import json, sys
import unreal

ROOT = "D:/Work Station/Projects/UE/DA"
sys.path.insert(0, ROOT + "/scripts/editor")
import world_level
SITE, BACK_CM = "town_04", 1300
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not world_level.open_level():
    raise RuntimeError("could not open the level")
s = next(s for s in json.load(open(ROOT + "/Data/World/sundered_reach_sites.json"))["sites"] if s["id"] == SITE)
for a in eas.get_all_level_actors():
    if a.get_class().get_name() == "PlayerStart" and not a.get_actor_label().startswith("ST_"):
        x = s["x"] - BACK_CM
        a.set_actor_location_and_rotation(unreal.Vector(x, s["y"] - BACK_CM, s["z"] + 600), unreal.Rotator(0, 0, 0), False, False)
        unreal.log_warning("SR start moved to %d %d" % (x, s["y"]))
unreal.log_warning("SR save=%s" % world_level.save())
unreal.SystemLibrary.quit_editor()
