"""Optimizes and re-authors local BasicRPGUIStarterKit (/Game/_rainstoryRPGUI) assets for DarkAge:
1. Fixes misconfigured TEXTUREGROUP_WORLD / PIXELS2D / WEAPON UI textures to TEXTUREGROUP_UI with never_stream=True
   so HUD rings, frames, orbs, and hexes never mip-blur under tight streaming budgets.
2. Caps the fifteen 2048x2048 / 1024x1024 noise textures to max_texture_size=512 (saving ~60 MB VRAM).
3. Authors grounded DarkAge Material Instances (MI_DA_VitalityOrb, MI_DA_ResolveOrb) from M_UI_V3_Orb_01
   replacing the neon starter demo colors with viscous arterial crimson and twilight ward-indigo.

Run with Editor CLOSED:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/Work Station/Projects/UE/DA/scripts/editor/optimize_rpg_ui_kit.py" -unattended -AllowCommandletRendering -nosound
"""
import unreal

KIT_ROOT = "/Game/_rainstoryRPGUI"
ORB_PARENT = "/Game/_rainstoryRPGUI/UI/V2/Materials/M_UI_V3_Orb_01"
MAT_DEST = "/Game/_rainstoryRPGUI/UI/V2/Materials"


def optimize_kit_textures():
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    reg.scan_paths_synchronous([KIT_ROOT], True)
    assets = reg.get_assets_by_path(KIT_ROOT, recursive=True)
    if not assets:
        unreal.log_warning("RPG_UI_KIT: /Game/_rainstoryRPGUI not installed on this machine; skipping kit pass.")
        return False

    updated = 0
    for data in assets:
        if str(data.asset_class_path.asset_name) != "Texture2D":
            continue
        pkg = str(data.package_name)
        tex = unreal.load_asset(pkg)
        if not tex:
            continue

        is_noise = "/Noise/" in pkg or "T_Noise" in pkg
        dirty = False

        if tex.get_editor_property("lod_group") != unreal.TextureGroup.TEXTUREGROUP_UI:
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
            dirty = True

        if is_noise:
            if int(tex.get_editor_property("max_texture_size")) != 512:
                tex.set_editor_property("max_texture_size", 512)
                dirty = True
        else:
            if not bool(tex.get_editor_property("never_stream")):
                tex.set_editor_property("never_stream", True)
                dirty = True
            if tex.get_editor_property("mip_gen_settings") != unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS:
                tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
                dirty = True

        if dirty:
            if unreal.EditorAssetLibrary.save_asset(pkg, only_if_is_dirty=False):
                updated += 1

    unreal.log_warning(f"RPG_UI_KIT: optimized {updated} textures under {KIT_ROOT}")
    return True


def make_orb_preset(name, color_rgba, intensity, speed1, speed2, speed3, sphere_tex, noise1_tex, noise2_tex):
    full = f"{MAT_DEST}/{name}"
    parent = unreal.load_asset(ORB_PARENT)
    if not parent:
        unreal.log_warning(f"RPG_UI_KIT: missing parent {ORB_PARENT}")
        return
    mic = unreal.load_asset(full) if unreal.EditorAssetLibrary.does_asset_exist(full) else None
    if mic is None:
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        mic = tools.create_asset(name, MAT_DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mic.set_editor_property("parent", parent)

    mel = unreal.MaterialEditingLibrary
    mel.set_material_instance_vector_parameter_value(mic, "OrbColor", unreal.LinearColor(*color_rgba))
    mel.set_material_instance_scalar_parameter_value(mic, "Color Intensity", intensity)
    mel.set_material_instance_scalar_parameter_value(mic, "Percentage", 1.0)
    mel.set_material_instance_scalar_parameter_value(mic, "Noise01 SpeedX", speed1[0])
    mel.set_material_instance_scalar_parameter_value(mic, "Noise01 SpeedY", speed1[1])
    mel.set_material_instance_scalar_parameter_value(mic, "Noise02 SpeedX", speed2[0])
    mel.set_material_instance_scalar_parameter_value(mic, "Noise02 SpeedY", speed2[1])
    mel.set_material_instance_scalar_parameter_value(mic, "Noise03 SpeedX", speed3[0])
    mel.set_material_instance_scalar_parameter_value(mic, "Noise03 SpeedY", speed3[1])
    mel.set_material_instance_scalar_parameter_value(mic, "NoiseLerp", 0.14)
    mel.set_material_instance_scalar_parameter_value(mic, "MIPBIas", 1.5)

    tex_map = {
        "OrbTexture": sphere_tex,
        "LiquidNoise01": noise1_tex,
        "LiquidNoise02": noise2_tex,
        "MaskTexture": "/Game/_rainstoryRPGUI/UI/V2/Textures/T_Mask_01",
        "EmptyBackground": "/Game/_rainstoryRPGUI/UI/V2/Textures/T_Sphere_Background_02",
    }
    for param, tpath in tex_map.items():
        tex_obj = unreal.load_asset(tpath)
        if tex_obj:
            mel.set_material_instance_texture_parameter_value(mic, param, tex_obj)

    mel.update_material_instance(mic)
    ok = unreal.EditorAssetLibrary.save_asset(full, only_if_is_dirty=False)
    unreal.log_warning(f"RPG_UI_KIT: saved {full} -> {ok}")


if optimize_kit_textures():
    make_orb_preset(
        "MI_DA_VitalityOrb",
        color_rgba=(0.54, 0.042, 0.036, 1.0),
        intensity=1.35,
        speed1=(0.007, 0.026),
        speed2=(-0.013, 0.011),
        speed3=(-0.020, 0.016),
        sphere_tex="/Game/_rainstoryRPGUI/UI/V2/Textures/T_Sphere_02",
        noise1_tex="/Game/_rainstoryRPGUI/UI/V1/Textures/Noise/T_Noise_2",
        noise2_tex="/Game/_rainstoryRPGUI/UI/V1/Textures/Noise/T_Noise_1",
    )
    make_orb_preset(
        "MI_DA_ResolveOrb",
        color_rgba=(0.15, 0.28, 0.72, 1.0),
        intensity=1.25,
        speed1=(0.006, 0.022),
        speed2=(0.011, -0.010),
        speed3=(-0.018, 0.014),
        sphere_tex="/Game/_rainstoryRPGUI/UI/V2/Textures/T_Sphere_04",
        noise1_tex="/Game/_rainstoryRPGUI/UI/V2/Textures/Noise/T_Noise_07",
        noise2_tex="/Game/_rainstoryRPGUI/UI/V2/Textures/Noise/T_Noise_05",
    )
