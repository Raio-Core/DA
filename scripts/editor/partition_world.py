"""The editor halves of scripts/partition-world.ps1, which runs this file twice around Unreal's own map converter.
The environment variable DA_PARTITION_STEP says which:
  split     before converting: cuts each scenery actor into chunks and keeps the ground always loaded
  settings  after converting:  writes Project Settings > DarkAge World Streaming into the level and checks it
Both are safe to repeat. DA_PARTITION_ALLOW_MISSING=1 lets "split" drop scenery whose meshes are not on this machine.
A step that worked writes Saved/WorldPartition/<step>.ok; an Unreal exit code alone does not tell.
"""
import os, sys
import unreal

ROOT = "D:/Work Station/Projects/UE/DA"
sys.path.insert(0, ROOT + "/scripts/editor")

LAYER_FOLDER = "/Game/DarkAge/Maps/HLOD"


def split():
    if world_level.is_partitioned():
        unreal.log_warning("World: already converted, nothing to split")
        return
    missing = {a.get_actor_label(): world_level.streaming.count_missing_meshes(a) for a in world_level.scatters()}
    missing = {label: count for label, count in missing.items() if count}
    if missing:
        text = ", ".join("%s (%d)" % item for item in sorted(missing.items()))
        if os.environ.get("DA_PARTITION_ALLOW_MISSING") != "1":
            raise RuntimeError("meshes are missing on this machine, so their scenery would be lost: " + text)
        unreal.log_warning("World: dropping scenery without a mesh: " + text)
    made = world_level.split_scenery()
    whole = [a.get_actor_label() for a in world_level.scatters() if "_cell_" not in a.get_actor_label()]
    # The converter cuts the ground into tiles. They must not stream: players would fall where a tile has not arrived.
    for actor in world_level.actors():
        if actor.get_class().get_name() == "Landscape":
            actor.set_editor_property("are_new_landscape_actors_spatially_loaded", False)
    if not world_level.save():
        raise RuntimeError("the level was not saved")
    unreal.log_warning("World: %d chunks made; left whole: %s" % (made, ", ".join(whole) or "none"))


def remove_engine_layers():
    """The converter copies the engine's example distant layers next to the map. Nothing uses them any more."""
    folder, name = world_level.MAP.rsplit("/", 1)
    for path in unreal.EditorAssetLibrary.list_assets(folder, recursive=False):
        if path.rsplit("/", 1)[1].startswith(name + "_") and isinstance(unreal.load_asset(path), unreal.HLODLayer):
            unreal.log_warning("World: removing unused %s: %s" % (path, unreal.EditorAssetLibrary.delete_asset(path)))


def settings():
    if not world_level.is_partitioned():
        raise RuntimeError("the level is not converted yet")
    if not world_level.streaming.apply_grid(world_level.world(), LAYER_FOLDER):
        raise RuntimeError("the chunk settings could not be written")
    changed = sum(world_level.streaming.apply_streaming_rule(a) for a in world_level.actors())
    if not world_level.save():
        raise RuntimeError("the level was not saved")
    remove_engine_layers()
    problems = world_level.streaming.find_problems(world_level.world())
    if problems:
        raise RuntimeError("; ".join(str(p) for p in problems))
    unreal.log_warning("World: settings written, %d actors changed, no problems found" % changed)


def main():
    step = os.environ.get("DA_PARTITION_STEP", "")
    steps = {"split": split, "settings": settings}
    if step not in steps:
        raise RuntimeError("DA_PARTITION_STEP must be split or settings; use scripts/partition-world.ps1")
    if not world_level.open_level():
        raise RuntimeError("could not open " + world_level.MAP)
    steps[step]()
    folder = ROOT + "/Saved/WorldPartition"
    os.makedirs(folder, exist_ok=True)
    with open("%s/%s.ok" % (folder, step), "w") as f:
        f.write("ok\n")


try:
    import world_level      # in here, so that a project that is not built yet still closes the editor
    main()
except Exception as error:
    unreal.log_error("World: FAILED: %s" % error)
unreal.SystemLibrary.quit_editor()
