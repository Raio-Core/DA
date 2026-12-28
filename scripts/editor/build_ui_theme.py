"""Generates high-craft procedural Dark-Iron & Tarnished-Gold UI textures under /Game/DarkAge/UI/Textures
and populates /Game/DarkAge/UI/DA_UITheme with ornate 9-slice frames, beveled slots, metallic bar troughs,
enamel fills, tick overlays, hex action frames, and circular orb/minimap bezels.

All generated textures belong to DarkAge (safe to commit to the public repository). At runtime, UDAUIHud and
UDAUIMinimap automatically layer in /Game/_rainstoryRPGUI's sculpted 512px iron rings, hexes, and animated
liquid orb/cooldown shaders whenever the local Fab pack is installed.

Run with Editor CLOSED:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/Work Station/Projects/UE/DA/scripts/editor/build_ui_theme.py" -unattended -nullrhi -nosound
"""
import math
import os
import struct
import tempfile
import zlib

import unreal

TEX_DIR = "/Game/DarkAge/UI/Textures"
THEME_DIR, THEME_NAME = "/Game/DarkAge/UI", "DA_UITheme"


def clamp8(v):
    return max(0, min(255, int(round(v * 255.0))))


def write_png(path, width, height, pixel_fn):
    rows = bytearray()
    for y in range(height):
        rows.append(0)
        for x in range(width):
            r, g, b, a = pixel_fn(x, y, width, height)
            rows.extend((clamp8(r), clamp8(g), clamp8(b), clamp8(a)))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b""))


def hash_noise(x, y):
    n = (x * 374761393 + y * 668265263) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((n ^ (n >> 16)) & 0xFF) / 255.0


def px_solid(x, y, w, h):
    return (1.0, 1.0, 1.0, 1.0)


def px_border_square(x, y, w, h):
    d = min(x, y, w - 1 - x, h - 1 - y)
    if d < 2:
        return (1.0, 1.0, 1.0, 1.0)
    if d == 3:
        return (1.0, 1.0, 1.0, 0.45)
    return (1.0, 1.0, 1.0, 0.0)


def px_window_frame(x, y, w, h):
    """128x128 ornate 9-slice dark-iron & aged-umber frame with double gold rules and corner rivets."""
    dx = min(x, w - 1 - x)
    dy = min(y, h - 1 - y)
    d = min(dx, dy)
    grain = (hash_noise(x, y) - 0.5) * 0.018

    # Outer 1px dark iron shadow
    if d == 0:
        return (0.02, 0.015, 0.012, 0.98)
    # Outer forged iron bevel (1..2)
    if d in (1, 2):
        top_lit = 0.06 if (y < 6 or x < 6) else -0.02
        v = 0.22 + top_lit + grain
        return (v * 1.05, v * 0.92, v * 0.76, 0.99)
    # Recessed iron channel (3..5)
    if 3 <= d <= 5:
        return (0.055 + grain, 0.042 + grain, 0.032 + grain, 0.98)
    # Primary tarnished-gold hairline (6) + corner bracket thickening
    is_corner_bracket = (dx <= 18 and dy == 7) or (dy <= 18 and dx == 7)
    if d == 6 or is_corner_bracket:
        return (0.78 + grain, 0.61 + grain, 0.27 + grain, 1.0)
    # Corner rivet stud at (11, 11)
    rcx, rcy = 11.0, 11.0
    rdist = math.hypot(dx - rcx, dy - rcy)
    if rdist <= 2.4:
        shine = max(0.0, 1.0 - rdist / 2.4) * 0.25
        return (0.82 + shine, 0.66 + shine, 0.32 + shine, 1.0)
    # Inner secondary subtle bronze rule at d == 10
    if d == 10:
        return (0.38, 0.28, 0.14, 0.97)
    # Interior warm umber-slate with subtle vertical gradient and vignette
    vy = 1.0 - (y / max(1.0, h - 1.0)) * 0.18
    edge_darken = min(1.0, (d - 10) / 14.0) * 0.015
    r = (0.062 + edge_darken + grain) * vy
    g = (0.046 + edge_darken * 0.8 + grain) * vy
    b = (0.035 + edge_darken * 0.6 + grain) * vy
    return (r, g, b, 0.965)


def make_slot_fn(bg_rgb, rim_rgb, inner_glow_rgb, glow_strength, double_gold=False, depressed=False):
    def fn(x, y, w, h):
        dx = min(x, w - 1 - x)
        dy = min(y, h - 1 - y)
        d = min(dx, dy)
        grain = (hash_noise(x, y) - 0.5) * 0.016
        if d == 0:
            return (0.02, 0.015, 0.01, 0.96)
        if d == 1:
            bevel = -0.05 if (depressed and (y < 3 or x < 3)) else (0.07 if (not depressed and (y < 3 or x < 3)) else 0.0)
            return (rim_rgb[0] + bevel, rim_rgb[1] + bevel, rim_rgb[2] + bevel, 0.99)
        if double_gold and (d == 3 or ((dx <= 10 and dy == 2) or (dy <= 10 and dx == 2))):
            return (0.92, 0.72, 0.30, 1.0)
        # Subtle inner shadow / glow near edges
        t = max(0.0, 1.0 - (d - 2) / 10.0) * glow_strength
        vgrad = (0.92 + 0.14 * (y / max(1.0, h - 1.0))) if depressed else (1.06 - 0.12 * (y / max(1.0, h - 1.0)))
        r = bg_rgb[0] * vgrad * (1.0 - t) + inner_glow_rgb[0] * t + grain
        g = bg_rgb[1] * vgrad * (1.0 - t) + inner_glow_rgb[1] * t + grain
        b = bg_rgb[2] * vgrad * (1.0 - t) + inner_glow_rgb[2] * t + grain
        return (r, g, b, 0.96)
    return fn


def px_bar_trough(x, y, w, h):
    dx = min(x, w - 1 - x)
    dy = min(y, h - 1 - y)
    d = min(dx, dy)
    if d == 0:
        return (0.015, 0.012, 0.010, 0.95)
    if d == 1:
        # Bottom edge catches metallic rim light; top edge is shadowed
        lit = 0.28 if y >= h - 2 else 0.14
        return (lit * 1.1, lit * 0.92, lit * 0.68, 0.98)
    # Recessed dark concave trough
    yn = y / max(1.0, h - 1.0)
    shade = 0.025 + 0.035 * math.sin(yn * math.pi)
    return (shade * 1.1, shade * 0.95, shade * 0.82, 0.94)


def px_bar_fill(x, y, w, h):
    """White-grayscale cylindrical enamel bar fill so tint_color gives rich specular depth."""
    yn = y / max(1.0, h - 1.0)
    # Gloss highlight band at yn ~ 0.28, rich body below, dark rim at top/bottom
    if y == 0 or y == h - 1:
        v = 0.52
    else:
        highlight = 0.34 * math.exp(-((yn - 0.26) ** 2) / 0.032)
        body = 0.72 + 0.14 * (1.0 - abs(yn - 0.45))
        v = min(1.0, body + highlight)
    # Bright meniscus at right tip is handled by progress clipping, keep slight vertical grain
    grain = (hash_noise(x, y) - 0.5) * 0.02
    v = max(0.0, min(1.0, v + grain))
    return (v, v, v, 1.0)


def px_bar_ticks(x, y, w, h):
    """Subtle 25%, 50%, 75% vertical metallic tick notches overlay."""
    for frac in (0.25, 0.50, 0.75):
        tx = int(round(frac * (w - 1)))
        if abs(x - tx) == 0:
            yn = y / max(1.0, h - 1.0)
            fade = 1.0 - 0.35 * math.sin(yn * math.pi)
            return (0.02, 0.015, 0.01, 0.55 * fade)
        if x == tx + 1:
            return (1.0, 0.92, 0.72, 0.16)
    return (0.0, 0.0, 0.0, 0.0)


def px_header_banner(x, y, w, h):
    """Smooth horizontal vignette plaque with top and bottom tarnished-gold hairlines."""
    xn = abs((x / max(1.0, w - 1.0)) * 2.0 - 1.0)
    hfade = max(0.0, 1.0 - (xn ** 2.2))
    if y == 0 or y == h - 1:
        return (0.82, 0.64, 0.28, 0.68 * hfade)
    if y == 1 or y == h - 2:
        return (0.02, 0.015, 0.01, 0.85 * hfade)
    return (0.048, 0.034, 0.024, 0.88 * hfade)


def hex_sdf(nx, ny):
    """Signed distance to flat-topped regular hexagon in normalized [-1, 1] coords (<0 inside)."""
    ax, ay = abs(nx), abs(ny)
    return max(ay * 0.8660254 + ax * 0.5, ax) - 0.88


def px_hex_frame(x, y, w, h):
    nx = (x / max(1.0, w - 1.0)) * 2.0 - 1.0
    ny = ((y / max(1.0, h - 1.0)) * 2.0 - 1.0) * (h / float(w)) * 1.12
    sd = hex_sdf(nx, ny)
    if sd > 0.02:
        return (0.0, 0.0, 0.0, 0.0)
    aa = max(0.0, min(1.0, (0.02 - sd) / 0.03))
    grain = (hash_noise(x, y) - 0.5) * 0.025
    # Outer iron bevel ring (-0.11 <= sd <= 0.02)
    if sd >= -0.12:
        lit = 0.10 * (-ny - 0.3 * nx)
        if -0.075 <= sd <= -0.045:
            # Tarnished bronze-gold inlay groove
            return (0.70 + lit + grain, 0.55 + lit + grain, 0.26 + lit * 0.5 + grain, aa)
        base = 0.24 + lit + grain
        return (base * 1.04, base * 0.96, base * 0.86, aa)
    # Dark runic slate interior
    rad = math.hypot(nx, ny)
    ring_etch = 0.025 if (abs(rad - 0.48) < 0.018 or abs(rad - 0.66) < 0.015) else 0.0
    v = 0.075 - 0.025 * rad + ring_etch + grain
    return (v * 1.08, v * 0.94, v * 0.80, 0.95 * aa)


def px_hex_glass(x, y, w, h):
    nx = (x / max(1.0, w - 1.0)) * 2.0 - 1.0
    ny = ((y / max(1.0, h - 1.0)) * 2.0 - 1.0) * (h / float(w)) * 1.12
    sd = hex_sdf(nx, ny)
    if sd > -0.11:
        return (0.0, 0.0, 0.0, 0.0)
    sheen = max(0.0, -ny * 0.7 - nx * 0.3) ** 1.8
    return (1.0, 0.96, 0.88, min(0.45, sheen * 0.42))


def px_circle_ring(x, y, w, h):
    nx = (x / max(1.0, w - 1.0)) * 2.0 - 1.0
    ny = (y / max(1.0, h - 1.0)) * 2.0 - 1.0
    r = math.hypot(nx, ny)
    if r > 0.99 or r < 0.80:
        return (0.0, 0.0, 0.0, 0.0)
    aa_out = max(0.0, min(1.0, (0.99 - r) / 0.02))
    aa_in = max(0.0, min(1.0, (r - 0.80) / 0.02))
    aa = min(aa_out, aa_in)
    grain = (hash_noise(x, y) - 0.5) * 0.03
    lit = 0.09 * (-ny - 0.35 * nx)
    if abs(r - 0.90) < 0.018:
        return (0.76 + lit + grain, 0.60 + lit + grain, 0.28 + grain, aa)
    base = 0.22 + lit + grain
    return (base * 1.05, base * 0.96, base * 0.84, aa)


def px_orb_back(x, y, w, h):
    nx = (x / max(1.0, w - 1.0)) * 2.0 - 1.0
    ny = (y / max(1.0, h - 1.0)) * 2.0 - 1.0
    r = math.hypot(nx, ny)
    if r > 0.90:
        return (0.0, 0.0, 0.0, 0.0)
    aa = max(0.0, min(1.0, (0.90 - r) / 0.03))
    v = 0.035 + 0.045 * (1.0 - r)
    return (v * 1.1, v * 0.85, v * 0.78, 0.96 * aa)


def px_orb_glass(x, y, w, h):
    nx = (x / max(1.0, w - 1.0)) * 2.0 - 1.0
    ny = (y / max(1.0, h - 1.0)) * 2.0 - 1.0
    r = math.hypot(nx, ny)
    if r > 0.86:
        return (0.0, 0.0, 0.0, 0.0)
    aa = max(0.0, min(1.0, (0.86 - r) / 0.03))
    spec = math.exp(-(((nx + 0.24) ** 2) / 0.09 + ((ny + 0.36) ** 2) / 0.05)) * 0.62
    rim = max(0.0, (r - 0.62) / 0.24) ** 2 * 0.18
    return (1.0, 0.97, 0.92, min(0.75, (spec + rim) * aa))


SHAPES = {
    "T_UI_SolidSquare":  (32, 32, px_solid),
    "T_UI_BorderSquare": (32, 32, px_border_square),
    "T_UI_WindowFrame":  (128, 128, px_window_frame),
    "T_UI_SlotNormal":   (64, 64, make_slot_fn((0.095, 0.070, 0.052), (0.32, 0.24, 0.15), (0.03, 0.02, 0.015), 0.35)),
    "T_UI_SlotHovered":  (64, 64, make_slot_fn((0.155, 0.112, 0.074), (0.76, 0.58, 0.25), (0.42, 0.28, 0.10), 0.32)),
    "T_UI_SlotPressed":  (64, 64, make_slot_fn((0.062, 0.045, 0.034), (0.45, 0.34, 0.18), (0.015, 0.01, 0.008), 0.50, depressed=True)),
    "T_UI_SlotSelected": (64, 64, make_slot_fn((0.185, 0.130, 0.072), (0.92, 0.72, 0.30), (0.65, 0.44, 0.14), 0.38, double_gold=True)),
    "T_UI_BarTrough":    (64, 24, px_bar_trough),
    "T_UI_BarFill":      (64, 24, px_bar_fill),
    "T_UI_BarTicks":     (128, 24, px_bar_ticks),
    "T_UI_HeaderBanner": (128, 32, px_header_banner),
    "T_UI_HexFrame":     (128, 112, px_hex_frame),
    "T_UI_HexGlass":     (128, 112, px_hex_glass),
    "T_UI_CircleRing":   (256, 256, px_circle_ring),
    "T_UI_OrbBack":      (128, 128, px_orb_back),
    "T_UI_OrbGlass":     (128, 128, px_orb_glass),
}


def import_shape(name, w, h, fn):
    asset_path = f"{TEX_DIR}/{name}"
    with tempfile.TemporaryDirectory() as temp:
        source = os.path.join(temp, name + ".png")
        write_png(source, w, h, fn)
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", source)
        task.set_editor_property("destination_path", TEX_DIR)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", False)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    texture = unreal.load_asset(asset_path)
    if texture is None:
        raise RuntimeError("Could not import " + asset_path)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property("never_stream", True)
    texture.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    saved = unreal.EditorAssetLibrary.save_asset(asset_path, only_if_is_dirty=False)
    unreal.log_warning(f"SHAPE {asset_path} ({w}x{h}) save={saved}")


def make_brush(tex_name, rgba=(1.0, 1.0, 1.0, 1.0), box=False, margin=0.0):
    b = unreal.SlateBrush()
    b.set_editor_property("resource_object", unreal.load_asset(f"{TEX_DIR}/{tex_name}"))
    b.set_editor_property("tint_color", unreal.SlateColor(unreal.LinearColor(*rgba)))
    if box:
        b.set_editor_property("draw_as", unreal.SlateBrushDrawType.BOX)
        if isinstance(margin, tuple):
            mx, my = margin
            b.set_editor_property("margin", unreal.Margin(mx, my, mx, my))
        else:
            b.set_editor_property("margin", unreal.Margin(margin, margin, margin, margin))
    else:
        b.set_editor_property("draw_as", unreal.SlateBrushDrawType.IMAGE)
    return b


for sname, (sw, sh, sfn) in SHAPES.items():
    import_shape(sname, sw, sh, sfn)

BRUSHES = {
    "window_frame":         ("T_UI_WindowFrame",  (1.0, 1.0, 1.0, 1.0), True, 0.14),
    "slot_normal":          ("T_UI_SlotNormal",   (1.0, 1.0, 1.0, 1.0), True, 0.15),
    "slot_hovered":         ("T_UI_SlotHovered",  (1.0, 1.0, 1.0, 1.0), True, 0.15),
    "slot_pressed":         ("T_UI_SlotPressed",  (1.0, 1.0, 1.0, 1.0), True, 0.15),
    "slot_selected":        ("T_UI_SlotSelected", (1.0, 1.0, 1.0, 1.0), True, 0.15),
    "bar_background":       ("T_UI_BarTrough",    (1.0, 1.0, 1.0, 1.0), True, (0.08, 0.20)),
    "health_fill":          ("T_UI_BarFill",      (0.76, 0.12, 0.10, 1.0), False, 0.0),
    "stamina_fill":         ("T_UI_BarFill",      (0.86, 0.68, 0.18, 1.0), False, 0.0),
    "posture_fill":         ("T_UI_BarFill",      (0.88, 0.48, 0.15, 1.0), False, 0.0),
    "shield_fill":          ("T_UI_BarFill",      (0.30, 0.58, 0.88, 1.0), False, 0.0),
    "mana_fill":            ("T_UI_BarFill",      (0.38, 0.32, 0.84, 1.0), False, 0.0),
    "bar_tick_overlay":     ("T_UI_BarTicks",     (1.0, 1.0, 1.0, 0.85), False, 0.0),
    "header_banner":        ("T_UI_HeaderBanner", (1.0, 1.0, 1.0, 1.0), True, (0.20, 0.15)),
    "orb_backplate":        ("T_UI_OrbBack",      (1.0, 1.0, 1.0, 1.0), False, 0.0),
    "orb_glass":            ("T_UI_OrbGlass",     (1.0, 1.0, 1.0, 1.0), False, 0.0),
    "orb_frame":            ("T_UI_CircleRing",   (1.0, 1.0, 1.0, 1.0), False, 0.0),
    "hex_slot_frame":       ("T_UI_HexFrame",     (1.0, 1.0, 1.0, 1.0), False, 0.0),
    "hex_slot_glass":       ("T_UI_HexGlass",     (1.0, 1.0, 1.0, 1.0), False, 0.0),
    "minimap_background":   ("T_UI_SlotNormal",   (0.85, 0.82, 0.78, 0.90), True, 0.15),
    "minimap_frame":        ("T_UI_WindowFrame",  (1.0, 1.0, 1.0, 1.0), True, 0.14),
    "minimap_circle_frame": ("T_UI_CircleRing",   (1.0, 1.0, 1.0, 1.0), False, 0.0),
}

full_theme = f"{THEME_DIR}/{THEME_NAME}"
theme = unreal.load_asset(full_theme) if unreal.EditorAssetLibrary.does_asset_exist(full_theme) else None
if theme is None:
    theme = unreal.AssetToolsHelpers.get_asset_tools().create_asset(THEME_NAME, THEME_DIR, unreal.DAUITheme, unreal.DataAssetFactory())

for prop, (tex_name, rgba, box, margin) in BRUSHES.items():
    if hasattr(theme, prop) or True:
        try:
            theme.set_editor_property(prop, make_brush(tex_name, rgba, box, margin))
        except Exception as exc:
            unreal.log_warning(f"THEME property {prop} skipped: {exc}")

unreal.log_warning("THEME save=%s" % unreal.EditorAssetLibrary.save_asset(full_theme, only_if_is_dirty=False))
