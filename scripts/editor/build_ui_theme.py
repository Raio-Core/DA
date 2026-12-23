"""Creates /Game/DarkAge/UI/DA_UITheme: dark umber panels with gold edges, from two tintable white shapes of our own
in /Game/DarkAge/UI/Textures (a solid square and a square outline). A missing or unreadable shape is drawn here and
imported; one that loads is kept and only saved again. No purchased pack is needed. Editor CLOSED:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/path/to/DA/scripts/editor/build_ui_theme.py" -unattended -nullrhi
To restyle later, edit the BRUSHES table below, or replace the textures; nothing else in the UI code changes.
"""
import os
import struct
import tempfile
import zlib

import unreal

TEX = "/Game/DarkAge/UI/Textures"
PATH, NAME = "/Game/DarkAge/UI", "DA_UITheme"
SQUARE, BORDER = TEX + "/T_UI_SolidSquare", TEX + "/T_UI_BorderSquare"
SHAPE_SIZE = 32     # pixels; the outline's 0.18 margin below is about 6 of them
OUTLINE = 2         # outline thickness in pixels, which is also its thickness on screen

# name -> (texture, RGBA tint, draw as box?, 9-slice margin)
BRUSHES = {
    "window_frame":   (SQUARE, (0.075, 0.055, 0.042, 0.97), False, 0.0),
    "slot_normal":    (SQUARE, (0.135, 0.100, 0.075, 0.95), False, 0.0),
    "slot_hovered":   (SQUARE, (0.230, 0.165, 0.100, 0.98), False, 0.0),
    "slot_pressed":   (SQUARE, (0.085, 0.060, 0.045, 1.00), False, 0.0),
    "slot_selected":  (BORDER, (0.90, 0.68, 0.28, 1.00), True, 0.18),   # gold edge
    "bar_background": (SQUARE, (0.035, 0.026, 0.020, 0.90), False, 0.0),
    "health_fill":    (SQUARE, (0.62, 0.10, 0.09, 1.0), False, 0.0),
    "stamina_fill":   (SQUARE, (0.78, 0.66, 0.16, 1.0), False, 0.0),
    "shield_fill":    (SQUARE, (0.25, 0.45, 0.70, 1.0), False, 0.0),
    "mana_fill":      (SQUARE, (0.45, 0.28, 0.70, 1.0), False, 0.0),
    "minimap_background": (SQUARE, (0.090, 0.072, 0.052, 0.85), False, 0.0),
    "minimap_frame":  (BORDER, (0.90, 0.68, 0.28, 1.00), True, 0.18),   # gold edge, like the selected slot
}

def write_shape(path, outline):
    """Writes a white PNG: solid when outline is 0, otherwise a square outline that is clear inside."""
    last = SHAPE_SIZE - 1
    rows = bytearray()
    for y in range(SHAPE_SIZE):
        rows.append(0)  # PNG row filter: none
        for x in range(SHAPE_SIZE):
            solid = not outline or min(x, y, last - x, last - y) < outline
            rows += b"\xff\xff\xff" + (b"\xff" if solid else b"\x00")

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    header = struct.pack(">IIBBBBB", SHAPE_SIZE, SHAPE_SIZE, 8, 6, 0, 0, 0)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(bytes(rows))) + chunk(b"IEND", b""))

def ensure_shape(path, outline):
    texture = unreal.load_asset(path)
    if texture is None:
        folder, name = path.rsplit("/", 1)
        with tempfile.TemporaryDirectory() as temp:
            source = os.path.join(temp, name + ".png")
            write_shape(source, outline)
            task = unreal.AssetImportTask()
            task.set_editor_property("filename", source)
            task.set_editor_property("destination_path", folder)
            task.set_editor_property("destination_name", name)
            task.set_editor_property("replace_existing", True)
            task.set_editor_property("automated", True)
            task.set_editor_property("save", False)
            unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        texture = unreal.load_asset(path)
        if texture is None:
            raise RuntimeError("Could not import " + path)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        texture.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
        texture.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    unreal.log_warning("SHAPE %s save=%s" % (path, unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)))

def brush(path, rgba, box, margin):
    b = unreal.SlateBrush()
    b.set_editor_property("resource_object", unreal.load_asset(path))
    b.set_editor_property("tint_color", unreal.SlateColor(unreal.LinearColor(*rgba)))
    if box:
        b.set_editor_property("draw_as", unreal.SlateBrushDrawType.BOX)
        b.set_editor_property("margin", unreal.Margin(margin, margin, margin, margin))
    else:
        b.set_editor_property("draw_as", unreal.SlateBrushDrawType.IMAGE)
    return b

ensure_shape(SQUARE, 0)
ensure_shape(BORDER, OUTLINE)

full = PATH + "/" + NAME
theme = unreal.load_asset(full) if unreal.EditorAssetLibrary.does_asset_exist(full) else None
if theme is None:
    theme = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.DAUITheme, unreal.DataAssetFactory())
for prop, (tex, rgba, box, margin) in BRUSHES.items():
    theme.set_editor_property(prop, brush(tex, rgba, box, margin))
unreal.log_warning("THEME save=%s" % unreal.EditorAssetLibrary.save_asset(full, only_if_is_dirty=False))
