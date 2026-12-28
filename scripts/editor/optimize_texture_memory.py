"""Non-destructive project-wide 3D texture VRAM optimizer for DarkAge.

Scans all 3D world, building, foliage, prop, character, animal, weapon, and VFX folders under /Game
(skipping UI/icon assets) and applies smart channel-aware max_texture_size caps without altering source .ubulk data:
  - Packed Mask / Roughness / AO / Metallic / Specular maps (_ORM, _RMA, _ARM, TC_MASKS, etc.):
      * Small clutter & ground-cover foliage -> 512
      * Architecture, terrain, cliffs, characters, weapons -> 1024
  - Small clutter props & ground-cover foliage diffuse/normal (berries, ferns, flowers, bottles, candles, dishes):
      * Diffuse & Normal -> 1024
  - Large 3D architecture, cliffs, Megascans_4K, ROG_Modular_Assets, characters, animals, enemies, weapons:
      * 4096 / 8192 Diffuse & Normal -> 2048
  - Clears rogue NeverStream=True / TMGS_NO_MIPMAPS flags on power-of-two 3D textures (>= 512px) so they stream mips.

Logs every change with old_max and estimated VRAM savings to Saved/TexturesOptimization/textures-vram-pass.csv.
Set DA_TEXTURE_DRY=1 for dry-run or DA_TEXTURE_REVERT=1 with DA_TEXTURE_MANIFEST=<csv> to restore old_max.

Run with Editor CLOSED:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/Work Station/Projects/UE/DA/scripts/editor/optimize_texture_memory.py" -unattended -nullrhi -nosound
"""
import csv
import gc
import os
import stat

import unreal

UI_SKIP_PREFIXES = (
    "/Game/DarkAge/UI",
    "/Game/_rainstoryRPGUI",
    "/Game/CraftResourcesIcons",
    "/Game/EssentialsIconPack",
    "/Game/HandPainted_Armor_Icons",
    "/Game/InventoryKit/Widgets",
)

SMALL_PROP_KEYWORDS = (
    "/pn_fern/",
    "/pn_grasslibrary/",
    "/pn_groundfoliage/",
    "/pn_meadowflowers/",
    "/pn_wildberries/",
    "/pn_coniferbushes",
    "/grasslandscape/",
    "/medieval_kitchen_accesories",
    "/ancienttreasures/",
    "/sa_pickupset",
    "/bottle/",
    "/candle/",
    "/books/",
    "/apple",
    "/bread",
)

MASK_SUFFIXES = (
    "_orm",
    "_ordp",
    "_rma",
    "_arm",
    "_mrao",
    "_mrs",
    "_roughness",
    "_metallic",
    "_specular",
    "_ao",
    "_occlusion",
    "_mask",
    "_masks",
    "_opacity",
    "_packed",
    "_s",
    "_r",
    "_m",
)

UI_GROUPS = {
    unreal.TextureGroup.TEXTUREGROUP_UI,
    unreal.TextureGroup.TEXTUREGROUP_PIXELS2D,
    unreal.TextureGroup.TEXTUREGROUP_COLOR_LOOKUP_TABLE,
    unreal.TextureGroup.TEXTUREGROUP_IES_LIGHT_PROFILE,
}

SPECULAR_GROUPS = {
    unreal.TextureGroup.TEXTUREGROUP_WORLD_SPECULAR,
    unreal.TextureGroup.TEXTUREGROUP_CHARACTER_SPECULAR,
    unreal.TextureGroup.TEXTUREGROUP_WEAPON_SPECULAR,
}

SKIP_COMPRESSIONS = {
    unreal.TextureCompressionSettings.TC_EDITOR_ICON,
    unreal.TextureCompressionSettings.TC_HDR,
    unreal.TextureCompressionSettings.TC_HDR_COMPRESSED,
    unreal.TextureCompressionSettings.TC_SINGLE_FLOAT,
    unreal.TextureCompressionSettings.TC_HALF_FLOAT,
    unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,
}
if hasattr(unreal.TextureCompressionSettings, "TC_USERINTERFACE2D"):
    SKIP_COMPRESSIONS.add(unreal.TextureCompressionSettings.TC_USERINTERFACE2D)

MASK_COMPRESSIONS = {
    unreal.TextureCompressionSettings.TC_MASKS,
    unreal.TextureCompressionSettings.TC_GRAYSCALE,
    unreal.TextureCompressionSettings.TC_ALPHA,
}

LOG_DIR = unreal.Paths.project_saved_dir() + "TexturesOptimization"
CONTENT_DIR = unreal.Paths.project_content_dir()
DRY_RUN = os.environ.get("DA_TEXTURE_DRY") == "1"
REVERT = os.environ.get("DA_TEXTURE_REVERT") == "1"
BATCH = int(os.environ.get("DA_TEXTURE_BATCH", "0") or "0")
MANIFEST = os.environ.get("DA_TEXTURE_MANIFEST", "")
FIELDS = [
    "package",
    "width",
    "height",
    "group",
    "role",
    "old_max",
    "new_max",
    "unpinned_stream",
    "est_saved_mb",
    "action",
    "detail",
]


def is_pow2(n):
    return n > 0 and (n & (n - 1)) == 0


def estimate_mip_mb(w, h, bpp=1.0):
    """Approximate BC1/BC5/BC7 mipchain footprint in MB (~1.33x base level at ~0.75-1.0 bytes/px average)."""
    return (w * h * bpp * 1.333) / (1024.0 * 1024.0)


def bytes_per_pixel(comp):
    if comp in (
        unreal.TextureCompressionSettings.TC_NORMALMAP,
        unreal.TextureCompressionSettings.TC_BC7,
    ):
        return 1.0
    return 0.65


def classify_role(pkg_lower, name_lower, asset):
    comp = asset.get_editor_property("compression_settings")
    grp = asset.get_editor_property("lod_group")
    is_small = any(k in pkg_lower for k in SMALL_PROP_KEYWORDS)
    is_mask = (
        comp in MASK_COMPRESSIONS
        or grp in SPECULAR_GROUPS
        or any(name_lower.endswith(suf) for suf in MASK_SUFFIXES)
    )
    if is_mask and is_small:
        return "small_mask", 512
    if is_mask:
        return "mask_orm", 1024
    if is_small:
        return "small_prop", 1024
    return "world_3d", 2048


def ensure_writable(package_path):
    rel = package_path.replace("/Game/", "", 1)
    base = os.path.join(CONTENT_DIR, rel)
    for ext in (".uasset", ".uexp"):
        fpath = base + ext
        if os.path.isfile(fpath):
            try:
                mode = os.stat(fpath).st_mode
                if not (mode & stat.S_IWRITE):
                    os.chmod(fpath, mode | stat.S_IWRITE)
            except OSError:
                pass


def process_texture(package_path, revert_max=None):
    if any(package_path == p or package_path.startswith(p + "/") for p in UI_SKIP_PREFIXES):
        return None

    asset = unreal.EditorAssetLibrary.load_asset(package_path)
    if not asset or not isinstance(asset, unreal.Texture2D):
        return None
    if isinstance(
        asset,
        (
            unreal.TextureRenderTarget2D,
            unreal.TextureCube,
            unreal.Texture2DArray,
            unreal.VolumeTexture,
        ),
    ):
        return None

    try:
        grp = asset.get_editor_property("lod_group")
        comp = asset.get_editor_property("compression_settings")
        if grp in UI_GROUPS or comp in SKIP_COMPRESSIONS:
            return None

        w = int(asset.blueprint_get_size_x())
        h = int(asset.blueprint_get_size_y())
        long_side = max(w, h)
        if long_side < 512:
            return None

        old_max = int(asset.get_editor_property("max_texture_size"))
        effective_old = old_max if (0 < old_max < long_side) else long_side

        pkg_lower = package_path.lower()
        name_lower = package_path.rsplit("/", 1)[-1].lower()
        role, cap = classify_role(pkg_lower, name_lower, asset)

        if REVERT and revert_max is not None:
            new_max = int(revert_max)
            need_cap_change = old_max != new_max
        else:
            if effective_old > cap:
                new_max = cap
                need_cap_change = old_max != new_max
            else:
                new_max = old_max
                need_cap_change = False

        # Fix rogue NeverStream / NoMipmaps on power-of-two 3D textures so they enter the mip streamer
        pow2 = is_pow2(w) and is_pow2(h)
        was_never_stream = bool(asset.get_editor_property("never_stream"))
        mip_gen = asset.get_editor_property("mip_gen_settings")
        need_stream_fix = (not REVERT) and pow2 and (
            was_never_stream or mip_gen == unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS
        )

        if not need_cap_change and not need_stream_fix:
            return None

        bpp = bytes_per_pixel(comp)
        scale_old = effective_old / float(long_side)
        eff_new = new_max if (0 < new_max < long_side) else long_side
        scale_new = eff_new / float(long_side)
        old_mb = estimate_mip_mb(w * scale_old, h * scale_old, bpp)
        new_mb = estimate_mip_mb(w * scale_new, h * scale_new, bpp)
        saved_mb = max(0.0, old_mb - new_mb)

        if DRY_RUN:
            return {
                "package": package_path,
                "width": w,
                "height": h,
                "group": str(grp),
                "role": role,
                "old_max": old_max,
                "new_max": new_max,
                "unpinned_stream": int(need_stream_fix),
                "est_saved_mb": round(saved_mb, 3),
                "action": "dry-run",
                "detail": "",
            }

        ensure_writable(package_path)
        if need_cap_change:
            asset.set_editor_property("max_texture_size", new_max)
        if need_stream_fix:
            asset.set_editor_property("never_stream", False)
            if mip_gen == unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS:
                asset.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)

        ok = unreal.EditorAssetLibrary.save_asset(package_path, only_if_is_dirty=False)
        return {
            "package": package_path,
            "width": w,
            "height": h,
            "group": str(grp),
            "role": role,
            "old_max": old_max,
            "new_max": new_max,
            "unpinned_stream": int(need_stream_fix),
            "est_saved_mb": round(saved_mb, 3) if ok else 0.0,
            "action": "update" if ok else "failed",
            "detail": "" if ok else "save returned false",
        }
    except Exception as exc:
        return {
            "package": package_path,
            "width": 0,
            "height": 0,
            "group": "",
            "role": "error",
            "old_max": 0,
            "new_max": 0,
            "unpinned_stream": 0,
            "est_saved_mb": 0.0,
            "action": "failed",
            "detail": str(exc),
        }
    finally:
        del asset


def main():
    os.makedirs(LOG_DIR, exist_ok=True)
    suffix = "revert" if REVERT else ("dry" if DRY_RUN else "vram-pass")
    log_path = f"{LOG_DIR}/textures-{suffix}.csv"

    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    class_path = unreal.TopLevelAssetPath("/Script/Engine", "Texture2D")

    if REVERT and MANIFEST and os.path.isfile(MANIFEST):
        with open(MANIFEST, newline="", encoding="utf-8-sig") as f:
            targets = [(r["package"], int(r["old_max"])) for r in csv.DictReader(f) if r.get("action") == "update"]
    else:
        all_data = registry.get_assets_by_class(class_path, True)
        pkgs = sorted({str(d.package_name) for d in all_data if str(d.package_name).startswith("/Game/")})
        targets = [(p, None) for p in pkgs]

    unreal.log_warning(f"VRAM_OPT: scanning {len(targets)} /Game Texture2D assets (dry={DRY_RUN}, revert={REVERT})...")

    updates = failed = unpinned = 0
    total_saved_mb = 0.0
    role_counts = {}

    with open(log_path, "w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=FIELDS)
        writer.writeheader()

        for idx, (pkg, rev_max) in enumerate(targets, start=1):
            row = process_texture(pkg, rev_max)
            if row:
                writer.writerow(row)
                if row["action"] in ("update", "dry-run"):
                    updates += 1
                    unpinned += int(row["unpinned_stream"])
                    total_saved_mb += float(row["est_saved_mb"])
                    role_counts[row["role"]] = role_counts.get(row["role"], 0) + 1
                elif row["action"] == "failed":
                    failed += 1
                if updates % 25 == 0:
                    handle.flush()

            if idx % 60 == 0:
                gc.collect()
                unreal.SystemLibrary.collect_garbage()

            if idx % 300 == 0:
                unreal.log_warning(
                    f"VRAM_OPT PROGRESS {idx}/{len(targets)} | changed={updates} unpinned={unpinned} "
                    f"failed={failed} est_saved={total_saved_mb:.1f} MB"
                )

            if BATCH and updates >= BATCH:
                unreal.log_warning(f"VRAM_OPT BATCH_LIMIT {updates} reached at {idx}/{len(targets)}")
                break

    unreal.log_warning(
        f"VRAM_OPT DONE: scanned={len(targets)} changed={updates} unpinned_never_stream={unpinned} "
        f"failed={failed} est_max_mip_saved={total_saved_mb:.1f} MB roles={role_counts} log={log_path}"
    )


main()
