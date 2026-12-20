"""Creates /Game/DarkAge/UI/DA_UITheme: dark umber panels with gold edges, from the tintable white shapes of the
Adventurer's Inventory Kit (copy it to Content/InventoryKit first). Editor CLOSED:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/path/to/DA/scripts/editor/build_ui_theme.py" -unattended -nullrhi
To restyle later, edit the TINT table below, or replace the textures; nothing else in the UI code changes.
"""
import unreal

TEX = "/Game/InventoryKit/Widgets/Common/Textures/"
PATH, NAME = "/Game/DarkAge/UI", "DA_UITheme"
SQUARE, BORDER = TEX + "T_UI_Square", TEX + "T_SelectionBorder"

# name -> (texture, RGBA tint, draw as box?, 9-slice margin)
BRUSHES = {
    "window_frame":   (SQUARE, (0.075, 0.055, 0.042, 0.97), False, 0.0),
    "slot_normal":    (SQUARE, (0.135, 0.100, 0.075, 0.95), False, 0.0),
    "slot_hovered":   (SQUARE, (0.230, 0.165, 0.100, 0.98), False, 0.0),
    "slot_pressed":   (SQUARE, (0.085, 0.060, 0.045, 1.00), False, 0.0),
    "slot_selected":  (BORDER, (0.90, 0.68, 0.28, 1.00), True, 0.18),   # gold notched edge
    "bar_background": (SQUARE, (0.035, 0.026, 0.020, 0.90), False, 0.0),
    "health_fill":    (SQUARE, (0.62, 0.10, 0.09, 1.0), False, 0.0),
    "stamina_fill":   (SQUARE, (0.78, 0.66, 0.16, 1.0), False, 0.0),
    "shield_fill":    (SQUARE, (0.25, 0.45, 0.70, 1.0), False, 0.0),
    "mana_fill":      (SQUARE, (0.45, 0.28, 0.70, 1.0), False, 0.0),
    "minimap_background": (SQUARE, (0.090, 0.072, 0.052, 0.85), False, 0.0),
    "minimap_frame":  (BORDER, (0.90, 0.68, 0.28, 1.00), True, 0.18),   # gold notched edge, like the selected slot
}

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

full = PATH + "/" + NAME
theme = unreal.load_asset(full) if unreal.EditorAssetLibrary.does_asset_exist(full) else None
if theme is None:
    theme = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.DAUITheme, unreal.DataAssetFactory())
for prop, (tex, rgba, box, margin) in BRUSHES.items():
    theme.set_editor_property(prop, brush(tex, rgba, box, margin))
unreal.log_warning("THEME save=%s" % unreal.EditorAssetLibrary.save_asset(full))
