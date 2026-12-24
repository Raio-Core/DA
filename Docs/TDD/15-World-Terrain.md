# World terrain of Lvl_SunderedReach

The ground is data. `scripts/editor/shape_world.py` works it out and the editor scripts put it in the map, so no copy of the `.umap` has to be merged by hand.

## What changed

- The basin west of the steppe was 48% of the map, below sea level, with no water drawn. It is now the country in `Docs/Lore/Maps`: heartland, Great Marsh, Rootwood, Coinsworn Downs, Ashen Waste, Red Waste, a west and south coast.
- Four rivers, four lakes and two sets of salt pans are cut into the ground. **Their water is not drawn yet**: beds are dry until a water piece reads `sundered_reach_water.json`.
- 31 new settlements (74 in all) give all ten powers a home, with 41 new roads that bend round hills and cross rivers at five fords.
- The straight steps the noise generator left where it repeats are closed.
- `shape_world.py` leaves the ground inside `start_town_exclusions.json` bit for bit as before; `stamp_start_town.py` then shapes the starting town there.

## Files in `Data/World`

| File | Holds |
| --- | --- |
| `sundered_reach_height.bin` | the finished heightmap, zlib-packed |
| `sundered_reach_sites.json` | settlements and roads; ours carry `"origin": "shape_world"`, curved roads carry `points` |
| `site_names.json` | settlement names |
| `sundered_reach_water.json` | sea, lakes (`shore`), rivers (`points`: x, y, surface z, half width), pans, fords |
| `sundered_reach_lands.json` | thirteen named lands with biome and climate, for planting, weather and mood |
| `sundered_reach_resources.json` | salt, ore, stone and clay deposits |

Everything is in world centimetres; sea level is z = 0.

## Changing it

Edit the tables in `shape_world.py` (`RIVERS`, `LAKES`, `NEW`, `ROADS`, `LANDS`, `RES`, `PANS`), then run it with `--build` (needs numpy and scipy, about half a minute). The same seed gives the same map.

## Putting it in the map

Editor closed, in this order. Copy each editor script to a path without spaces first.

1. `python scripts/editor/shape_world.py` unpacks the heightmap.
2. `UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/import_terrain.py"` (real editor, not `-nullrhi`). It saves only if the landscape matches the file.
3. The same way: `place_settlements.py`, `dress_world.py`, `place_wildlife.py`, `move_player_start.py`.

Full order for the Sundered Reach with everything on it. Plain Python: `shape_world.py`, `deepen_water.py`, `stamp_start_town.py`.
Then in the editor: `import_terrain.py` on its own, then `place_settlements.py`, `dress_world.py`, `place_wildlife.py`, `place_rich_nodes.py`,
`build_start_town.py`, `place_water.py`, `beautify_world.py`, `place_docks.py`, `dress_placeholders.py` (scan, then apply), `grow_grass.py`.

With the starting town, follow the steps in `16-Starting-Town.md` instead: it adds a stamp before step 2 and a build at the end.

`dress_world.py` now follows curved roads and keeps plants, houses and walls out of water.

The same scripts work once the map streams in chunks; then rebuild the distant scenery afterwards, see `17-World-Streaming.md`.

## The sea and its sand

`scripts/editor/sea_sand.py` paints pale sand on the sea bed and beaches (mask `T_SR_SeaMask`) and remakes the water. Run it after
`place_water.py` whenever the terrain changes. The sea's colour comes from clear water over a pale bed, so without the sand it looks
dull. Water colours are in `KINDS` in `water_material.py`. Underwater, `UDAUnderwaterSubsystem` tells sea from fresh water by the
height of the surface.
