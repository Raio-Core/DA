# Starting town: Lower Brant

New players start on an overlook and see Raioix's reference picture: a palisaded village on a river island, a stone watchtower, gates and timber bridges, a winding road, fields and forested mountains at dawn. The layout is measured off that picture (a pixel in it is a spot on the ground) and is 1.6 times its size, so 100 new players fit.

## Files

| File | Does |
| --- | --- |
| `Data/World/start_town_buildings.json` | what designers edit: house designs, where houses stand, building plots, watchtower, lights, flames and smoke |
| `scripts/editor/start_town_layout.py` | the rest of the layout: terrain shape, roads, river, palisade, gates, plants, player starts. Plain Python |
| `scripts/editor/stamp_start_town.py` | writes the valley into `sundered_reach.r16`, and the town into the site plan and names. Plain Python |
| `scripts/editor/build_start_town.py` | places it all in the map as `ST_` actors. Editor |
| `scripts/editor/check_start_town.py` | checks the layout without the editor (about 45 seconds) |

`place_settlements.py` gives the town its people (site `town_06`) but no grey houses. `dress_world.py` paints its roads and fields and plants nothing inside its area.

## Putting it in the map

Editor closed. Run plain Python steps from the project folder. Copy the editor scripts to a folder without spaces first, shown as `C:/sr/`.

1. The town uses only art the PC checkout already has: the modular house kit (`Medieval_Environment/Medieval_Houses_Vol2`), `DarkMedieval`, `Dungeon_Modular_V1`, `Windmills`, `Megascans`, `MedievalVillage` and `Real_Landscape`; flames and smoke come from `MixedVFX` and `Realistic_Starter_VFX_Pack_Vol2`. None of it may be committed. A checkout without a pack shows holes instead of its meshes; the log says `ST missing`.
2. `python scripts/editor/shape_world.py`
3. `python scripts/editor/stamp_start_town.py`
4. `python scripts/editor/check_start_town.py` must end with `0 checks failed`.
5. Each of these in a real editor (not `-nullrhi`), one at a time, in this order:

```
UnrealEditor.exe DA.uproject -ExecCmds="py C:/sr/import_terrain.py"
UnrealEditor.exe DA.uproject -ExecCmds="py C:/sr/place_settlements.py"
UnrealEditor.exe DA.uproject -ExecCmds="py C:/sr/dress_world.py"
UnrealEditor.exe DA.uproject -ExecCmds="py C:/sr/place_wildlife.py"
UnrealEditor.exe DA.uproject -ExecCmds="py C:/sr/build_start_town.py"
```

If the map already has the town's terrain and roads (it does since PR 140), only the last command is needed, after steps 2 to 4 (they write files the build compares the ground with).

The log of the last one should show `ST placed` with the same number twice, `0 assets missing` and `ST save=True`. Leave out `move_player_start.py`.

## What to tune in the editor

- **Torches.** Which way the wall torches (`torch`) and street lamps (`lamp`) face is a guess. If they face the wall, change the yaw in `Town._house`, `Town._gate` or `Town._lamp`.
- **Stretching.** Kit panels are stretched to fit. If a texture looks pulled (chimneys, gate piers), change the sizes there.
- **Flames and smoke.** Size and effect are in the data file; it takes the first effect in each list that is on the machine.
- **Water.** `WATER_MATERIALS` in `build_start_town.py` picks the river material.

## The buildings file

`Data/World/start_town_buildings.json`. Places are `[r, d]`: metres to the right of the overlook and away from it. After an edit run `check_start_town.py`, then `build_start_town.py`.

- **designs**: `cells` is length and depth in 3 m kit cells, `storeys` lists the wall of each floor (`stone` or `wood`), `door` is the front cell with the door, `windows` are `[side, floor, cell]` with side 0 front, 1 and 3 the gable ends, 2 back. `pitch` is roof height over run, `overhang` the eaves, `jetty` how far upper floors lean out, `chimney` on or off.
- **houses**: a design, a place, `turn` in degrees away from facing the square, `smoke` for a smoking chimney. The first eight are the picture's.
- **plots**: staked ground, `for` `npc` (11 x 10 m, the size growing towns use) inside the walls or `player` (32 x 32 m homesteads) up the valley, where the homestead rules allow them. Each gets an `ST_plot_` target point tagged `DA.Plot`, `DA.Plot.npc` or `DA.Plot.player`, `Id=` and `Size=` in cm. They are markers only: no game code reads them yet, and NPC building (PR 149) keeps the starting town on its list of towns that never build.
- **tower**, **lights**, **braziers**, **chimney_smoke**: sizes, light radius and draw distance, flames.

Houses stand on the highest ground under them, on a stone base that reaches below the lowest. Doorways are open (the kit has no door leaves) and upper floors have no stairs.

## Changing it

`SCALE` resizes the whole town. Fields, fences, roads and trees are tables in `start_town_layout.py`. After a change to the terrain, the river or the roads, repeat steps 3 to 5. After a change to meshes only, run `build_start_town.py` alone.

The river's surface is 1.5 m above sea level and it drains through a lake into the River Longwater. The Longwater's own water is not drawn yet, so for now the water stops in an open edge at the lake's southern outlet.
