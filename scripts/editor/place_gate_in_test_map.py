"""Places a DALevelGate in the test map, in front of the player start, pointing at Lvl_Hollow. Editor must be CLOSED."""
import unreal

TEST = "/Game/ThirdPerson/Lvl_ThirdPerson"
HOLLOW = "/Game/DarkAge/Maps/Lvl_Hollow"
els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

# Report on the new level first, so there is proof it exists.
els.load_level(HOLLOW)
counts = {}
for a in eas.get_all_level_actors():
    counts[a.get_class().get_name()] = counts.get(a.get_class().get_name(), 0) + 1
unreal.log_warning("HOLLOW actors=%d %s" % (sum(counts.values()), sorted(counts.items())))

els.load_level(TEST)
actors = eas.get_all_level_actors()
starts = [a for a in actors if isinstance(a, unreal.PlayerStart)]
unreal.log_warning("TESTMAP actors=%d playerstarts=%s existing_gates=%d" % (
    len(actors), [str(s.get_actor_location()) for s in starts], len([a for a in actors if isinstance(a, unreal.DALevelGate)])))
if not [a for a in actors if isinstance(a, unreal.DALevelGate)] and starts:
    s = starts[0]
    fwd = s.get_actor_forward_vector()
    loc = s.get_actor_location() + fwd * 800.0 + unreal.Vector(0, 0, 200)
    gate = eas.spawn_actor_from_class(unreal.DALevelGate, loc, s.get_actor_rotation())
    gate.set_actor_label("Gate_ToHollow")
    gate.set_editor_property("destination_level", unreal.load_asset(HOLLOW))
    unreal.log_warning("GATE placed at %s" % loc)
    unreal.log_warning("SAVE result=%s" % els.save_current_level())
