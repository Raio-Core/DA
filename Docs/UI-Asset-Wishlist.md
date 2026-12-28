# UI assets wanted from the purchased kits

The screens are built to be skinned, not hard-wired to a pack. Everything below is optional: any entry left empty
falls back to the plain built-in look. Migrate the textures into `Content/ThirdParty/UI/<PackName>/`, keep each
pack's licence file beside them, then create one data asset and fill it in:

1. Content Browser, `Content/DarkAge/UI/`: add a **Data Asset** of class `DAUITheme`, named `DA_UITheme`.
   (Project Settings > Game > DarkAge UI > Theme already points at `/Game/DarkAge/UI/DA_UITheme`.)
2. Fill the fields below. For frames and slots set **Draw As = Box** and the **Margin** to the kit's 9-slice borders.
3. For the map, set **Map Texture** and the **World Min / World Max** (cm) in Project Settings > Game > DarkAge UI.

## What to pick

| Theme field | What to look for in the kits | Notes |
|---|---|---|
| Window Frame | A dark panel or parchment frame with an ornate border | Stretches to about 900x560, so it must 9-slice |
| Slot Normal / Hovered / Pressed / Selected | Inventory cell, same cell lit, pressed, and with a gold or red highlight | Also used for tabs, list rows and buttons. Roughly 64x64, 9-slice |
| Body Font | A readable serif or sans (not a pure display face) | Font asset; size is set per use. Needs the digits and `$ - / ( )` |
| Bold Font | Heavier cut of the same family | Tab labels |
| Bar Background | Empty bar trough | 9-slice or stretch |
| Health / Stamina / Shield / Mana Fill | Red, yellow-green, blue, purple bar fills | Keep them distinct for colour-blind players, not just by hue |

## Separate from the theme

- **Item icons**: crafting materials, foods and salves come from `ItemIcons.json` (see `Docs/TDD/06-Items-and-Inventory.md`). For anything else, set `Icon` on each item definition (`scripts/assign_item_icons.py` does it by name once textures are in). 64x64 or 128x128 square.
- **Map picture**: a top-down image of the first level, ideally square.
- Anything for the dodge indicator, compass or interaction prompt can wait; they are plain text for now.

`DA_UITheme` ships self-contained procedural ornate 9-slice dark-iron & tarnished-gold textures in
`Content/DarkAge/UI/Textures` (built by `scripts/editor/build_ui_theme.py`), so clean checkouts have zero missing
pack references. When `BasicRPGUIStarterKit` (`Content/_rainstoryRPGUI`, optimized by
`scripts/editor/optimize_rpg_ui_kit.py`) is installed on the workstation, `UDAUIHud` and `UDAUIMinimap`
automatically upgrade to its sculpted 512px iron rings (`T_Frame_04`), forged hex tactical slots (`T_Hex`,
`T_Hex_Glass`), radial cooldown sweeps (`M_UI_Cooldown`), and DarkAge-tuned liquid vitality orb shader
(`MI_DA_VitalityOrb` / `M_UI_V3_Orb_01`). This repository is public, so raw textures from purchased packs stay
gitignored.

Licence reminder: unchanged packs stay in `Content/ThirdParty`; anything reworked goes in `Content/DarkAge`, with the licence file carried along.
