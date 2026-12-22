# Barrow Dungeons

Status: unbuilt. The kit, a placeable dungeon and a small generator. No enemies, chests, boss or way in from the world yet.

## What it is

| Part | Where | Notes |
| :--- | :--- | :--- |
| Layout | `FDADungeonLayout` | Rooms, doors and markers on a grid. A cell is 4 m, a storey 4 m. |
| Kit | `FDADungeonKit` | Checks a layout and turns it into mesh placements. Pure data. |
| Generator | `FDADungeonPlanner` | Same seed and rules, same barrow. |
| In the world | `ADADungeon` | Placed in a level or spawned by the server. Only the layout and dressing are sent. |
| Meshes, torch light | `UDADungeonSettings` | Project Settings > Game > DarkAge Dungeons. |

## The pack

Modular Dungeon Collection, at its own scale and with its own materials. It is purchased, so it is not in git: copy its
`Content/Dungeon_Modular_V1` folder to `Content/Dungeon_Modular_V1` on each machine, with the editor closed.

Without it, every piece is grey boxes of the same size and the dungeon can still be walked. Server and clients must either all
have the pack or all lack it, because both build the collision.

The meshes are only named in settings, so a packaged build leaves them out until `/Game/Dungeon_Modular_V1/Meshes` is added
under Project Settings > Packaging > Additional Asset Directories to Cook.

Sizes and pivots were read from the pack's files, and the way pieces face from its example map. They are written at the top of
`DADungeonKit.h`. To use another pack, its pieces must match them.

## Placing one by hand

Drop a `DADungeon` in the level. Each one has its own `Auto Layout` switch in the details panel:

| Auto Layout | What it does |
| :--- | :--- |
| On (default) | Lays itself out from `Seed` and `Rules`. `Try Another Seed` rolls a new one. |
| Off | Built by hand from the rooms, doors and markers in `Layout`. One room is enough. |

Switching it off keeps the last automatic layout, so you can start from a generated barrow and edit it. Switching it back on
overwrites the hand-made layout.

Also per dungeon, for both kinds of layout:

- `Rules` (automatic only): number of rooms, side rooms and stairs, room sizes, corridor length, share of crypts, open entrance.
- `Dressing`: torches and their brightness, braziers, vaults, pillars, burial niches, coffins, and the chance of bones and rubble.
- `Mesh Overrides`: other meshes for this dungeon only. They must fit the sizes in `DADungeonKit.h`.

For a reusable kind of dungeon, make a Blueprint of `DADungeon` and set its defaults. Blueprints can also call `Regenerate` and
`Set Layout` on the server.

| Room | Notes |
| :--- | :--- |
| Chamber | Plain walls. Pillars from 4 by 4 cells. |
| Crypt | Burial niches in every wall with solid rock behind it. |
| Corridor | One cell wide, vaulted, along `Turn`. |
| Stairs | Two cells long, one storey down along `Turn`. `Cell` is the top end. Doors only at the two ends. |

Rooms never sit above each other, even on different storeys. A door with no room behind it leads out of the dungeon. A layout
that breaks a rule is not built, and the log says which rule.

## For later pieces

`GetMarkerLocations` gives floor positions for `Entrance`, `Enemies`, `Treasure` and `Boss`. The kit puts nothing there, so
spawn regions, chests, the boss and the instance gate can each use them. Generated barrows have no way out until a gate is placed;
`bOpenEntrance` leaves a doorway in the first room for a barrow mouth.

A level with a dungeon needs a nav mesh volume around it for enemies.

## Checking it

`Automation RunTests DA.Encounters.Dungeon`. In a running game on the server, `DA.Dungeon.Show` builds a barrow 500 m above the first
player and puts them in it; `DA.Dungeon.Show 7` uses seed 7. Look at: walls facing in, no gaps beside corridor vaults, stairs
walkable both ways, bones and coffins resting in the niches, torch brightness.
