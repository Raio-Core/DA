"""Assign Icon textures to DAItem definitions by matching names. Run inside the Unreal editor.

The item screens draw UDAItemDefinition::Icon. Icon packs live outside the repo (Fab packs); migrate the textures
you want into the project first (Content/ThirdParty/<Pack>), then run this to fill in the Icon field.

From the editor's Output Log (Cmd: Python) or Tools > Execute Python Script:

    py scripts/assign_item_icons.py --textures /Game/ThirdParty/RPGIcons            (dry run: prints what it would do)
    py scripts/assign_item_icons.py --textures /Game/ThirdParty/RPGIcons --apply    (sets Icon and saves)

Matching: the item ID is its asset name, e.g. Item_IronIngot. Tokens are split on underscores and camel case
("iron", "ingot") after dropping the "Item" prefix. A texture matches when its lowercased name contains all tokens.
Items that already have an Icon are skipped. Items with no match, or more than one, are listed and left alone.
"""
import re
import sys

import unreal

ITEMS_ROOT = "/Game/DarkAge"


def tokens(item_name):
    name = re.sub(r"^Item_?", "", item_name)
    parts = re.findall(r"[A-Z]?[a-z0-9]+|[A-Z]+(?![a-z])", name.replace("_", " "))
    return [p.lower() for p in parts if p]


def main(argv):
    apply = "--apply" in argv
    if "--textures" not in argv or argv.index("--textures") + 1 >= len(argv):
        unreal.log_error("Pass --textures /Game/Path/To/IconPack")
        return
    texture_root = argv[argv.index("--textures") + 1]

    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    textures = [
        a for a in registry.get_assets_by_path(texture_root, recursive=True)
        if str(a.asset_class_path.asset_name) == "Texture2D"
    ]
    items = [
        a for a in registry.get_assets_by_path(ITEMS_ROOT, recursive=True)
        if str(a.asset_class_path.asset_name) == "DAItemDefinition"
    ]
    unreal.log("%d textures, %d items" % (len(textures), len(items)))

    changed = 0
    for item_data in items:
        item = item_data.get_asset()
        if item is None:
            continue
        current = item.get_editor_property("icon")
        if current is not None and str(current) not in ("", "None"):
            continue  # already has an icon
        want = tokens(str(item_data.asset_name))
        if not want:
            continue
        matches = [t for t in textures if all(w in str(t.asset_name).lower() for w in want)]
        if len(matches) != 1:
            unreal.log_warning("%s: %s" % (item_data.asset_name, "no texture" if not matches else "%d candidates, skipped" % len(matches)))
            continue
        unreal.log("%s -> %s%s" % (item_data.asset_name, matches[0].asset_name, "" if apply else "  (dry run)"))
        if apply:
            item.set_editor_property("icon", matches[0].get_asset())
            unreal.EditorAssetLibrary.save_loaded_asset(item)
        changed += 1
    unreal.log("%s %d items" % ("Updated" if apply else "Would update", changed))


main(sys.argv)
