"""Our own darker, greener copies of the oak pack's leaf materials, which shine nearly white in low sun.
dress_world.py uses looks() for new oaks. Run this file in the editor (from a path without spaces) to repaint the ones already placed."""
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.SystemLibrary.get_project_directory(), "scripts", "editor"))
import world_level

MAT_PATH = "/Game/DarkAge/World"
OAKS = ["/Game/Medieval_Environment/Real_Landscape/Default/Meshes/Trees/SM_White_Oak_0%d" % n for n in (1, 2)]
GREEN = unreal.LinearColor(0.40, 0.52, 0.27, 1.0)
VALUES = {"Base_Color_Middle_Value": 1.35, "Specular_Multiply": 0.6}


def looks():
    """Mesh path -> its materials in slot order. Trunk and bark stay the pack's own."""
    lib, assets, found = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary, {}
    for path in OAKS:
        mesh, slots = unreal.load_asset(path), []
        for slot in mesh.get_editor_property("static_materials") if mesh else ():
            source = slot.material_interface
            if source is None:
                slots = []
                break
            name = source.get_path_name().split(".")[0]
            if name.endswith(("_Branches_01", "_Billboard")):
                ours = "MI_SR_" + name.split("/")[-1][3:]
                full = MAT_PATH + "/" + ours
                inst = unreal.load_asset(full) if assets.does_asset_exist(full) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
                    ours, MAT_PATH, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
                lib.set_material_instance_parent(inst, source)
                lib.set_material_instance_vector_parameter_value(inst, "Base_Color_Tint", GREEN)
                for key, value in VALUES.items():
                    lib.set_material_instance_scalar_parameter_value(inst, key, value)
                lib.update_material_instance(inst)
                assets.save_asset(full, False)
                name = full
            slots.append(name)
        if slots:
            found[path] = slots
    unreal.log_warning("OL oak looks: %d meshes" % len(found))
    return found


def repaint():
    """Puts the looks on every oak in the open level. Returns how many trees changed; the caller saves."""
    found, trees = looks(), 0
    for actor in world_level.scatters():
        for part in actor.get_components_by_class(unreal.InstancedStaticMeshComponent):
            mesh = part.get_editor_property("static_mesh")
            slots = [unreal.load_asset(s) for s in found.get(mesh.get_path_name().split(".")[0] if mesh else "", ())]
            if not slots or all(part.get_material(i) == s for i, s in enumerate(slots)):
                continue
            actor.modify()
            part.modify()
            for i, s in enumerate(slots):
                part.set_material(i, s)
            trees += part.get_instance_count()
    unreal.log_warning("OL repainted %d oaks" % trees)
    return trees


if __name__ == "__main__":
    if world_level.open_level() and repaint():
        unreal.log_warning("OL saved %s" % world_level.save())
    unreal.SystemLibrary.quit_editor()
