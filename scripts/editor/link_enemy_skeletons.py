"""One-time setup for the enemy bodies in Content/DarkAge/Data/CreatureLooks.json, once the packs are in Content:
  - lists the clip packs' skeletons as Compatible Skeletons on every body's skeleton, so the clips play on them
    (all of them use the UE4 mannequin's bone names; UE matches bones by name)
  - ticks Force Root Lock on the attack and death clips, so a body doesn't slide out of its capsule while one plays
Only changes and saves pack assets on this machine (they are git-ignored). Safe to re-run; prints what is missing.
Editor must be CLOSED. Copy this script to a path WITHOUT spaces, then:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript -script="C:/path/without/spaces/link_enemy_skeletons.py"
"""
import json, os
import unreal

LOOKS = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "DarkAge/Data/CreatureLooks.json")

with open(LOOKS, encoding="utf-8") as f:
    creatures = json.load(f)["Creatures"]

links = {}        # body skeleton path -> set of clip skeleton paths
lock_clips = set()
missing = set()
seen = {}


def load(path):
    if path not in seen:
        seen[path] = unreal.load_asset(path)
        if not seen[path]:
            missing.add(path)
    return seen[path]


for creature in creatures:
    for look in creature["Looks"]:
        for prop in look.get("Props", []):
            load(prop["Mesh"])
        for piece in look.get("Outfit", []):
            load(piece)
        if not look.get("Mesh"):
            continue
        mesh = load(look["Mesh"])
        attacks = list(look.get("AttackAnims", {}).values())
        clips = look.get("IdleAnims", []) + attacks + [look.get("WalkAnim"), look.get("RunAnim"), look.get("DeathAnim")]
        for path in filter(None, clips):
            clip = load(path)
            if not (mesh and clip):
                continue
            body_skeleton = mesh.get_editor_property("skeleton")
            clip_skeleton = clip.get_editor_property("skeleton")
            if body_skeleton != clip_skeleton:
                links.setdefault(body_skeleton.get_path_name(), set()).add(clip_skeleton.get_path_name())
                if path in attacks or path == look.get("DeathAnim"):
                    lock_clips.add(path)

for body_path, wanted in sorted(links.items()):
    skeleton = load(body_path)
    try:
        have = [s for s in skeleton.get_editor_property("compatible_skeletons") if s]
        add = [load(p) for p in sorted(wanted) if load(p) not in have]
        if add:
            skeleton.modify()
            skeleton.set_editor_property("compatible_skeletons", have + add)
            unreal.EditorAssetLibrary.save_loaded_asset(skeleton)
        now = {s.get_path_name() for s in skeleton.get_editor_property("compatible_skeletons") if s}
        unreal.log("LINK %s %s (+%d)" % ("OK" if wanted <= now else "FAILED", body_path, len(add)))
    except Exception as error:  # The property may not be open to Python in this engine version.
        unreal.log_error("LINK FAILED %s: %s. By hand: open the skeleton, Window > Retarget Sources (or Asset Details) > "
                         "Compatible Skeletons, add: %s" % (body_path, error, ", ".join(sorted(wanted))))

for path in sorted(lock_clips):
    clip = load(path)
    if not clip.get_editor_property("force_root_lock"):
        clip.modify()
        clip.set_editor_property("force_root_lock", True)
        unreal.EditorAssetLibrary.save_loaded_asset(clip)

for path in sorted(missing):
    unreal.log_warning("MISSING %s" % path)
unreal.log("link_enemy_skeletons: %d body skeletons, %d clips root-locked, %d assets missing" % (len(links), len(lock_clips), len(missing)))
