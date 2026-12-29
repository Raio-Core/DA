"""Opens and saves /Game/DarkAge/Maps/Lvl_SunderedReach for the other editor scripts, whether or not it streams in chunks.

A streaming (World Partition) level opens with most of its scenery unloaded, and a script can only remove what is loaded:
without open_level() below, re-running a script would leave its old scenery behind and put a second copy on top.
Not run by itself. See Docs/TDD/17-World-Streaming.md.
"""
import unreal

MAP = "/Game/DarkAge/Maps/Lvl_SunderedReach"
# Labels of actors that the editor scripts own. Anything else was placed by a person, who decides how it loads.
SCRIPT_PREFIXES = ("SR_", "ST_", "WL_", "TR_", "RN_", "WM_", "WT_", "BW_", "FI_")

streaming = unreal.DAWorldStreamingLibrary


def world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()


def actors():
    return unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()


def scatters():
    return [a for a in actors() if isinstance(a, unreal.DAInstancedScatter)]


def is_partitioned():
    return streaming.is_partitioned(world())


def open_level(path=MAP):
    """Opens the level with every actor loaded. False if that failed; do not change or save the level then."""
    if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(path):
        return False
    if not is_partitioned():
        return True
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    if descs is None:
        unreal.log_error("World: could not list the level's actors")
        return False
    # Distant scenery is generated from the rest, so nobody edits it.
    wanted = [d for d in descs if not (d.native_class and "HLOD" in d.native_class.get_name())]
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in wanted])
    loaded = {str(a.get_actor_label()) for a in actors()}
    absent = sorted({str(d.label) for d in wanted if str(d.label).startswith(SCRIPT_PREFIXES)} - loaded)
    if absent:
        unreal.log_error("World: %d actors did not load, for example %s" % (len(absent), ", ".join(absent[:5])))
        return False
    unreal.log_warning("World: loaded all %d actors of the streaming level" % len(wanted))
    return True


def split_scenery():
    """Cuts whole scenery actors into chunks. Returns how many chunk actors were made."""
    return sum(streaming.split_scenery(a) for a in scatters())


def save():
    """Saves the open level, first cutting up new scenery if the level streams."""
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not is_partitioned():
        return levels.save_current_level()
    chunks = split_scenery()
    changed = sum(streaming.apply_streaming_rule(a) for a in actors() if a.get_actor_label().startswith(SCRIPT_PREFIXES))
    # Every actor has its own file here, so saving the level alone would lose them.
    saved = levels.save_current_level()
    saved = unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True) and saved
    unreal.log_warning("World: %d new chunks, %d actors set up for streaming" % (chunks, changed))
    if chunks:
        unreal.log_warning("World: distant scenery is out of date; run scripts/partition-world.ps1 -StartAt Distant")
    return saved
