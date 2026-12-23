# Minimap

A minimap in a corner of the HUD (top right by default). It shows your arrow and view cone, roads, settlements and
their extent, hunting grounds and danger areas, markets, gates, job boards, war banners, gathering spots, people and
creatures. Code: `Source/DAUI` (`UDAUIMinimap`, `DAUIMinimapLogic`, `UDAUIMinimapSettings`). Client-only, read-only.

## Player controls

| Key | Does |
|---|---|
| N | Show / hide the minimap |
| Shift + N | Edit its layout (the mouse cursor appears) |
| = / - (or numpad + / -) | Zoom in / out |

In layout mode: drag the map to move it, drag the gold square in its inner corner to resize it (or Ctrl + mouse
wheel), mouse wheel to zoom, R to turn the map with the camera (off = north stays up), Backspace to reset to the
project defaults, and Shift + N, Enter or Esc to finish. A legend of the marker colours shows while editing.

The map hangs from the nearest screen corner when you let go, so it stays in place at any resolution. Layout, zoom,
visibility and rotation are saved per player in `Saved/Config/<platform>/GameUserSettings.ini`, section
`[/Script/DAUI.DAUIMinimapPrefs]`.

## Designer options

**Project Settings > Game > DarkAge UI - Minimap** (saved to `Config/DefaultGame.ini`):

- **Layout**: default corner, offset and size, min / max size, keep square, whether players may move / resize /
  zoom, square or circle, turn with the player by default, hide while the I/B/M/J window is open.
- **Zoom**: the zoom steps (metres from centre to edge) and the default.
- **Look**: background brush or colour, frame brush or border, grid spacing, player icon, colour and size, view
  cone, N/E/S/W letters, coordinates line, label font size, colour and prefixes to strip, and an optional
  background material (see below).
- **Markers**: one row per kind of thing. Each row names an actor class (any module, by path; a missing class is
  skipped), an optional actor tag, colour, size, optional UI-kit icon, whether it moves, pin-to-edge, max distance,
  the zoom it hides at, a radius ring read from a float property (`Radius` on settlements and spawn regions), a label
  read from a name/string/text/asset-id property (`Region`, `RegionName`), and a per-kind cap. Add a row to show
  something new; no code change.
- **Roads**: road layout files per level (Sundered Reach uses `Data/World/sundered_reach_sites.json`; a road may list
  its own `"points": [[x, y], ...]` for curves), plus any actor tagged `MinimapRoad` (drawn along its spline, or along
  its longest side). Colour, world width and min / max line thickness. The road file's sites are marked too until a
  settlement actor stands within 60 m of them.
- **Performance**: how often fixed things are re-scanned (default 3 s). People and creatures are re-read every frame.
- **Keys**: toggle, zoom in, zoom out.

**UI kit art**: `DA_UITheme` has `Minimap Background` and `Minimap Frame`; `scripts/editor/build_ui_theme.py` now
fills them from our own shapes in `Content/DarkAge/UI/Textures` (umber square, gold outline). The settings' own brushes win
over the theme when set.

**Map picture**: uses the same picture and world bounds as the M screen (Project Settings > Game > DarkAge UI >
Map Texture / World Min / World Max). With a square, north-up map it is drawn directly. For a round or turning map,
make a UI-domain material with scalar parameters `CenterU`, `CenterV`, `SpanU`, `SpanV`, `Angle` (degrees) and a
texture parameter `MapTexture`, sample `MapTexture` at `(UV - 0.5)` rotated by `Angle`, times `(SpanU, SpanV)`, plus
`(CenterU, CenterV)`, mask to a circle if wanted, and set it as **Background Material**.

## Live ground view

With no map picture and no Background Material (or **Use Map Picture** off), a square minimap shows a live top-down
camera view of the ground under the markers: terrain, roads, buildings and trees, with no art. It is a client-only,
non-replicated `ADAUIMinimapCapture` that renders a few times a second and stops shortly after the minimap is hidden.
Settings, under **Ground View**: on/off, texture size (512), seconds between pictures (0.1), camera height above the
player (500 m, must clear the tallest ground nearby), and lit (off = plain surface colours, readable at night).
Trees and roofs hide what is under them, and a round minimap needs the Background Material instead.

## Dead and calm markers

A marker row's **Dead Flag** names a bool property or a no-argument bool function that is true once the actor has
died; dead ones get no dot (People use `bDead`, Creatures and enemies use `IsDead`). **Colour Calm Animals** on the
enemy row reads the enemy definition's Animal settings by name (no module link) and draws skittish and defensive
animals in **Calm Animal Color**; wolves and monsters keep the row's colour. Both show in the layout-mode legend.
These are new defaults: if the Markers list was already saved to `Config/DefaultGame.ini`, set the two fields there.

## Tests

`DA.UI.Minimap.*` (8 tests): world-to-minimap maths with and without turning, inside / pin-to-edge for square and
circle, road clipping, zoom steps, corner snapping and on-screen clamping, size limits, labels.
