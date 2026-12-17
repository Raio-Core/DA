"""Move pack assets that DarkAge content actually uses into /Game/ThirdParty/<Pack>/.

Workflow
  1. Migrate a Fab pack into DA (editor: right-click the pack in its own project > Migrate,
     or Fab "Add to Project"). It lands in /Game/<PackFolder>/, which git ignores.
  2. Use what you need from it in DarkAge maps and Blueprints (anything under /Game/DarkAge).
  3. Run this script. Every pack asset reachable from /Game/DarkAge (and the external actors of
     DarkAge maps) moves to /Game/ThirdParty/<PackFolder>/<same sub-path>, references are
     re-pointed and the redirectors removed. Unused pack assets stay behind, still ignored.
  4. Commit one pack per commit:  git add Content/ThirdParty/<PackFolder> && git commit
  5. Delete the leftover /Game/<PackFolder>/ when you no longer need it (the full pack stays in
     ..\\PreMade).

Run headless:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/path/to/DA/scripts/editor/consolidate_thirdparty.py" -unattended -nullrhi
  (use forward slashes in -script: the editor mangles backslash paths such as \\UE)
Set DRY_RUN = True to only report what would move.
"""
import unreal

DRY_RUN = False

# Top-level /Game folders that are game content, not packs.
NOT_PACKS = {
    "DarkAge", "ThirdParty", "__ExternalActors__", "__ExternalObjects__", "Developers", "Collections",
    # template content still in use
    "Characters", "Input", "LevelPrototyping", "ThirdPerson",
    "Variant_Combat", "Variant_Platforming", "Variant_SideScrolling", "_RC",
}
ROOTS = ["/Game/DarkAge", "/Game/__ExternalActors__/DarkAge", "/Game/__ExternalObjects__/DarkAge"]

reg = unreal.AssetRegistryHelpers.get_asset_registry()
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
deps_opts = unreal.AssetRegistryDependencyOptions(
    include_soft_package_references=True, include_hard_package_references=True,
    include_searchable_names=False, include_soft_management_references=False,
    include_hard_management_references=False)


def top_folder(pkg):
    parts = pkg.split("/")
    return parts[2] if len(parts) > 2 and parts[1] == "Game" else None


def used_pack_packages():
    seen, stack, found = set(), [], {}
    for root in ROOTS:
        for ad in reg.get_assets_by_path(root, recursive=True):
            stack.append(str(ad.package_name))
    while stack:
        pkg = stack.pop()
        if pkg in seen:
            continue
        seen.add(pkg)
        for dep in reg.get_dependencies(pkg, deps_opts) or []:
            dep = str(dep)
            top = top_folder(dep)
            if top is None:
                continue  # engine or plugin content
            if top not in NOT_PACKS:
                found.setdefault(top, set()).add(dep)
            stack.append(dep)  # follow dependencies through packs too
    return found


def fix_redirectors(folders):
    for folder in folders:
        for ad in reg.get_assets_by_path(folder, recursive=True):
            if str(ad.asset_class_path.asset_name) != "ObjectRedirector":
                continue
            pkg = str(ad.package_name)
            for ref in reg.get_referencers(pkg, deps_opts) or []:
                ref = str(ref)
                asset = eal.load_asset(ref) if ref.startswith("/Game/") else None
                if asset:
                    asset.modify()
                    eal.save_loaded_asset(asset, only_if_is_dirty=False)
            eal.delete_asset(pkg)


used = used_pack_packages()
if not used:
    unreal.log("DATHIRDPARTY nothing to move: DarkAge content uses no pack assets outside ThirdParty")
for pack, pkgs in sorted(used.items()):
    unreal.log(f"DATHIRDPARTY {pack}: {len(pkgs)} package(s) used")
    if DRY_RUN:
        for p in sorted(pkgs):
            unreal.log(f"DATHIRDPARTY   {p}")
        continue
    renames = []
    for pkg in sorted(pkgs):
        asset = eal.load_asset(pkg)
        if not asset:
            unreal.log_warning(f"DATHIRDPARTY could not load {pkg}")
            continue
        rel = pkg[len(f"/Game/{pack}"):]  # "/Sub/Path/AssetName"
        sub, name = rel.rsplit("/", 1)
        renames.append(unreal.AssetRenameData(asset, f"/Game/ThirdParty/{pack}{sub}", name))
    ok = tools.rename_assets(renames)
    unreal.log(f"DATHIRDPARTY {pack}: moved {len(renames)} ok={ok}")
if used and not DRY_RUN:
    fix_redirectors([f"/Game/{p}" for p in used])
    unreal.log("DATHIRDPARTY done. Commit each Content/ThirdParty/<Pack> folder separately.")
