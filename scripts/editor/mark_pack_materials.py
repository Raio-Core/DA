"""Marks the pack materials that DarkAge's scenery uses as "Used with Instanced Static Meshes".

Trees, carts, windmills and braziers are placed as instances. A material without that mark is drawn as Unreal's plain grey one
in the real game (the log says "missing usage flag InstancedStaticMeshes"), while the editor quietly mends it on screen and so
hides the fault. The mark is saved in the pack's own files on THIS machine, which are never committed: run it again after adding
or reinstalling a pack, and before packaging.

It also links the clothing pack's skeletons to the player's (same files, same rule), and mends scenery whose pack mesh has no material at all and so shows Unreal's grey checkers (BARE); that is saved in the level. With the editor closed and this file copied to a path WITHOUT spaces:
  UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/mark_pack_materials.py"
"""
import sys
import unreal

sys.path.insert(0, "D:/Work Station/Projects/UE/DA/scripts/editor")
import world_level

lib, assets = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
PLAYER_SKELETON = "/Game/Characters/Mannequins/Meshes/SK_Mannequin"
BODIES = "/Game/ROG_Modular_Assets/Common/Characters/"
BODY_SKELETONS = ("CC_mlindborg/CC_Female/SKEL_CC_Female", "CC_mlindborg/CC_Male/SKEL_CC_Male",
                  "ROG_CC_CodeSpartan/ROG_Female/SKEL_ROG_Female", "ROG_CC_CodeSpartan/ROG_Male/SKEL_ROG_Male")
# Pack meshes that came without their material: what to draw instead, a mesh of the same size or one of our materials.
BARE = {"/Game/DarkMedieval/Meshes/SM_DM_Barrel_01": ("mesh", "/Game/DarkMedieval/Meshes/SM_Wood_Barrel_01"),
        "/Game/DarkMedieval/Meshes/SM_DM_Sack01": ("material", "/Game/DarkAge/Art/Materials/MI_DA_Cloth")}


def mark():
    """Marks and saves every unmarked base material on the open level's instances. Returns their names."""
    bases, done = set(), []
    for actor in world_level.scatters():
        for part in actor.get_components_by_class(unreal.InstancedStaticMeshComponent):
            for i in range(part.get_num_materials()):
                worn = part.get_material(i)
                base = worn.get_base_material() if worn else None
                if base and base.get_path_name().startswith("/Game/"):
                    bases.add(base)
    for base in sorted(bases, key=lambda b: b.get_path_name()):
        if base.get_editor_property("used_with_instanced_static_meshes"):
            continue
        lib.set_material_usage(base, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
        lib.recompile_material(base)
        saved = assets.save_asset(base.get_path_name().split(".")[0], only_if_is_dirty=False)
        done.append(base.get_name())
        unreal.log_warning("MP marked %s saved=%s now=%s" % (base.get_path_name(), saved, base.get_editor_property("used_with_instanced_static_meshes")))
    unreal.log_warning("MP %d of %d scenery materials needed the mark" % (len(done), len(bases)))
    return done


def link_skeletons():
    """Lets the player's own animations play on the clothing pack's bodies. Without it a player stays the engine's mannequin."""
    own = unreal.load_asset(PLAYER_SKELETON)
    done = 0
    for name in BODY_SKELETONS:
        body = unreal.load_asset(BODIES + name)
        if not own or not body:
            unreal.log_warning("MP no skeleton %s" % name)
            continue
        linked = list(body.get_editor_property("compatible_skeletons"))
        if any(l and l.get_path_name() == own.get_path_name() for l in linked):
            continue
        body.set_editor_property("compatible_skeletons", linked + [own])
        saved = assets.save_asset(BODIES + name, only_if_is_dirty=False)
        unreal.log_warning("MP linked %s saved=%s" % (name, saved))
        done += 1
    return done


def mend():
    """Gives the open level's bare pack meshes something to wear. Returns how many pieces were mended; the caller saves."""
    pieces = 0
    for actor in world_level.scatters():
        for part in actor.get_components_by_class(unreal.InstancedStaticMeshComponent):
            mesh = part.get_editor_property("static_mesh")
            kind, path = BARE.get(mesh.get_path_name().split(".")[0] if mesh else "", (None, None))
            asset = unreal.load_asset(path) if path else None
            if not asset or (kind == "material" and part.get_material(0) == asset):
                continue
            actor.modify()
            part.modify()
            if kind == "mesh":
                part.set_static_mesh(asset)
            else:
                part.set_material(0, asset)
            pieces += part.get_instance_count()
    unreal.log_warning("MP mended %d pieces that had no material" % pieces)
    return pieces


if __name__ == "__main__":
    if world_level.open_level():
        mark()
        link_skeletons()
        if mend():
            world_level.save()
    unreal.SystemLibrary.quit_editor()
