# World streaming of Lvl_SunderedReach

The map is one 8 km level that is fully loaded all the time. `scripts/partition-world.ps1` converts it to World Partition: scenery loads in chunks around the player, and far scenery is drawn with simple stand-ins (HLODs).

**State:** written against the UE 5.9 source, not yet compiled, run or measured in the engine.

## What streams

| | Loading |
| --- | --- |
| Scenery (`ADAInstancedScatter`: houses, walls, trees, rocks, grass, props) | in 512 m chunks, within 1 km of a player |
| Buildings and nature beyond that | stand-ins out to 3 km |
| Ground, water, people, spawn regions, lights, chests, player starts, nav bounds | always loaded |

The ground stays loaded because an earlier try let players fall through ground that had not arrived. Lights stay loaded because `ADAMoodDirector` collects lanterns once, at begin play.

A dedicated server or a host loads every chunk (the engine's default for servers), so collision and paths are the same for everyone. **A player who hosts therefore saves no memory.** Joined clients and single-player do.

## Why 512 m

Each scenery group used to be one actor covering the whole map, which World Partition cannot stream. The scripts now cut it up. Counted from the planned layout (878,982 instances, a 1 km loading range), not measured in game:

| Chunk | Loaded on average | Worst spot | Starting town | Scenery actors, about |
| --- | --- | --- | --- | --- |
| 256 m | 6.8% | 18.5% | 9.4% | 3,843 |
| **512 m** | **8.6%** | **20.0%** | **10.7%** | **1,130** |
| 1024 m | 12.5% | 27.5% | 13.7% | 362 |
| 2048 m | 21.1% | 41.1% | 26.5% | 111 |

## Converting the map

Bake and commit the starting town first (`16-Starting-Town.md`): the baked map names meshes that are not on the PC, and scenery without its mesh cannot be cut up. The script refuses in that case.

1. Build the project, close the editor, commit the map.
2. `powershell -ExecutionPolicy Bypass -File scripts/partition-world.ps1`
3. Play it (list below), then commit `Content/DarkAge/Maps`, `Content/__ExternalActors__/DarkAge/Maps/Lvl_SunderedReach` and `Content/__ExternalObjects__/DarkAge/Maps/Lvl_SunderedReach` together.

It runs four parts and stops at the first failure: `Split`, `Convert`, `Settings`, `Distant`. `-StartAt Settings` repeats from there. How long `Distant` takes is not known yet; approximated buildings are the slow kind. To go back, restore the map from git and delete the two `__External…__` folders of this map.

## Tuning

Project Settings > Game > **DarkAge World Streaming**. The game uses what is saved in the map, so after a change:

| Changed | Do |
| --- | --- |
| Loading range, distant range or distant chunk size, which groups are in a layer | `partition-world.ps1 -StartAt Settings` |
| How a layer is made (instanced, merged, simplified, approximated) | edit `/Game/DarkAge/Maps/HLOD/HLOD_<Name>`, then `-StartAt Distant` |
| Chunk size, always loaded groups | run `dress_world.py` and `build_start_town.py` again, then `-StartAt Settings` |

A scenery group is the last part of an actor's label: `houses` covers `SR_dress_houses` and `ST_houses`.

## Working on the converted map

The map scripts work before and after. They open and save through `world_level.py`, which loads every actor first (a script can only remove what is loaded) and cuts new scenery into chunks. After a script has changed scenery, run `-StartAt Distant`. A new script must use `world_level.open_level()` and `world_level.save()` too.

Every actor is its own file in Git LFS. Placing all scenery again rewrites about 1,100 of them, so do it when the layout changed, not out of habit.

## Check in the game

- Spawn on the overlook: ground under you at once, town complete.
- Ride 2 km out: no holes or doubled houses where stand-ins swap. `wp.Runtime.ToggleDrawRuntimeHash2D` shows the chunks.
- Hitches when houses arrive in single-player: they rebuild the nav mesh around them.
- Every ground tile has the painted material after `dress_world.py`.
- `stat memory`, `stat unit` before and after, for the first real numbers.
