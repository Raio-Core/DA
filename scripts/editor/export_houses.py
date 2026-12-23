"""Reads the house maps of the Medieval Houses kit into Saved/Export/houses_raw.json for dress_world.py. Editor closed:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/path/to/DA/scripts/editor/export_houses.py" -unattended -nullrhi"""
import unreal, json
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
out = {}
for n in ("01", "02", "03", "04"):
    les.load_level("/Game/Medieval_Environment/Medieval_Houses_Vol2/Maps/MH_02_House_" + n)
    parts, other = [], {}
    for a in eas.get_all_level_actors():
        cls = a.get_class().get_name()
        comps = a.get_components_by_class(unreal.StaticMeshComponent)
        if cls != "StaticMeshActor":
            other[cls] = other.get(cls, 0) + 1
        for c in comps:
            m = c.get_editor_property("static_mesh")
            if not m:
                continue
            t = c.get_world_transform()
            l, r, s = t.translation, t.rotation.rotator(), t.scale3d
            parts.append({"mesh": m.get_path_name(), "mats": [x.get_path_name() if x else None for x in c.get_materials()],
                          "t": [l.x, l.y, l.z, r.roll, r.pitch, r.yaw, s.x, s.y, s.z], "cls": cls})
    xs = [p["t"][0] for p in parts]; ys = [p["t"][1] for p in parts]; zs = [p["t"][2] for p in parts]
    unreal.log_warning("PRB house%s parts=%d meshes=%d other=%s x=%.0f..%.0f y=%.0f..%.0f z=%.0f..%.0f" % (
        n, len(parts), len(set(p["mesh"] for p in parts)), other, min(xs), max(xs), min(ys), max(ys), min(zs), max(zs)))
    out[n] = parts
json.dump(out, open("D:/Work Station/Projects/UE/DA/Saved/Export/houses_raw.json", "w"))
