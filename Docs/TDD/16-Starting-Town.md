# Starting town: Lower Brant (not yet run in Unreal)

New players start on an overlook and see Raioix's reference picture: a palisaded village on a river island, a stone watchtower, gates and timber bridges, a winding road, fields and forested mountains at dawn. The layout is measured off that picture (a pixel in it is a spot on the ground) and is 1.6 times its size, so 100 new players fit.

## Files

| File | Does |
| --- | --- |
| `scripts/editor/start_town_layout.py` | the whole layout: terrain shape, roads, river, every mesh, player starts. Plain Python |
| `scripts/editor/stamp_start_town.py` | writes the valley into `sundered_reach.r16`, and the town into the site plan and names. Plain Python |
| `scripts/editor/build_start_town.py` | places it all in the map as `ST_` actors. Editor |
| `scripts/editor/check_start_town.py` | checks the layout without the editor (about 45 seconds) |

`place_settlements.py` gives the town its people (site `town_06`) but no grey houses. `dress_world.py` paints its roads and fields and plants nothing inside its area.

## Putting it in the map

Editor closed. Run plain Python steps from the project folder. Copy the editor scripts to a folder without spaces first, shown as `C:/sr/`.

1. Copy the art the town needs. Only new files are copied, and none of them may be committed:

```
set PM=D:\Work Station\Projects\UE\PreMade
set M=Medieval_Environment/Asset/Meshes
python scripts/tools/migrate_assets.py "%PM%\Medieval Castle (Castle, Medieval Village, Town, Medieval Castle, Medieval Town)-31235bb2\Content" Content %M%/sm_village_tower_A %M%/sm_house_A %M%/sm_house_B %M%/sm_house_C %M%/sm_wood_market_A %M%/sm_wood_market_B %M%/sm_hay_A %M%/sm_hen_house_A
set K=Medieval_Environment/Medieval_Houses_Vol2/Meshes
python scripts/tools/migrate_assets.py "%PM%\Medieval Houses Modular Vol 2-a84ffa65\Content" Content %K%/Merged/SM_MH_02_House_02 %K%/Merged/SM_MH_02_House_03 %K%/SM_MH_02_Wood_Pillar_01 %K%/SM_MH_02_Wood_Pillar_03 %K%/SM_MH_02_Wood_Beam_01 %K%/SM_MH_02_Stone_Foundation_01 %K%/SM_MH_02_Slate_Roof_Top_01 %K%/SM_MH_02_Wood_Bridge_Floor_01 %K%/SM_MH_02_Wood_GuardRail_01
python scripts/tools/migrate_assets.py "%PM%\Medieval Village Megascans Sample-2e11a225\Content" Content Megascans/3D_Assets/StoneWall/SM_StoneWall
python scripts/tools/migrate_assets.py "%PM%\Medieval Village-f89fe420\Content" Content MedievalVillage/Meshes/Props/SM_Torch_01
```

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

The log of the last one should show `ST placed ... 0 assets missing` and `ST save=True`. Leave out `move_player_start.py`.

## What to tune in the editor

- **House doors.** The castle houses' door side is a guess. If doors face away from the square, change the last number of `house_a`, `house_b`, `house_c` or `tower` in `ASSETS` (degrees) and run `build_start_town.py` again.
- **Gate roofs.** The ridge should run along the wall. If it runs across, add 90 to the `roof` yaw in `Town._gate`.
- **Chimney smoke.** The first particle system in the project with "chimney" or "smoke" in its name is used. The log says which.
- **Water.** `WATER_MATERIALS` in `build_start_town.py` picks the river material.

## Changing it

`SCALE` resizes the whole town. Houses, fields, fences, roads and trees are tables in `start_town_layout.py`. After a change to the terrain, the river or the roads, repeat steps 3 to 5. After a change to meshes only, run `build_start_town.py` alone.

The river's surface is 1.5 m above sea level and it drains through a lake into the River Longwater. The Longwater's own water is not drawn yet, so for now the water stops in an open edge at the lake's southern outlet.
