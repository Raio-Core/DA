# Placeholder and Living Art

A fresh clone of DarkAge has to play without the purchased art packs, so many things are drawn as engine shapes: cubes, cones, cylinders and spheres. On a machine that has the packs, a set of editor scripts and runtime subsystems swaps those shapes for real meshes, makes stations glow and sound, shows what is left after a tree is felled or a chest emptied, and photographs the whole map for checking. None of it changes gameplay: every swap is looks only, keeps the original collision, and is skipped on dedicated servers. Pack content is never committed.

Design notes: [TDD 18: Placeholder Art](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/18-Placeholder-Art.md), [TDD 23: Screenshot Tour](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/23-Screenshot-Tour.md), [TDD 24: Living Stations](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/24-Living-Stations.md), [TDD 25: Spent-State Art](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/25-Spent-State-Art.md).

---

## What a player sees

1. **Real things instead of grey shapes.** Forges with anvils, workbenches, tanneries, hearths, alchemy benches, market stalls, the bank, a notice board, milestones and shrines, put together from several meshes each. In a town the square stands in a ring 7 m round the shrine, with market stalls in a wider ring outside.
2. **People with faces.** Players and townsfolk get a skin tone, cropped hair, brows and eyes from their seed (`FDAPeopleLooks`, Project Settings > Game > DarkAge People). A player without a character is a stranger in plain clothes instead of the engine's mannequin.
3. **Living stations.** Forges and hearths glow with a soft, seeded flicker out of the box. With the packs, flames, embers, chimney smoke, a crackle loop, an anvil ringing now and then, a bubbling pot, a saw at the workbench and flies over the tannery.
4. **Spent things.** A stump where a tree stood, rubble where a rock or vein was worked out, stubble where herbs were picked, a barrow chest standing open, a dug hole where a bell was. They swap back when the node regrows or the chest refills.

---

## How it works

### Placeholder art

- `UDAPlaceholderArtSubsystem` runs at begin play (and one frame after an actor spawns, so replicated values have arrived). For each actor still showing an engine or prototype shape, it picks the most specific row of Project Settings > Game > DarkAge Placeholder Art (`UDAPlaceholderArtSettings`): a row with a property match (`StationTag` contains `Station.Forge`, `Kind` reads `IronVein`) beats one without, and a child class beats its parent.
- The shape is hidden, not removed, and keeps its collision. The pack mesh is a transient child with no collision, sized by the row's fit (None, Footprint, Height, Stretch). A row may add more meshes around the first (`FDAPlaceholderPart`).
- Covered: crafting stations, gather nodes, barrow chests and buried bells, bank vaults, lore markers, shrines, merchants, job boards, dice tables, market stalls, dungeon gates and exits, discovery markers, and the start town's palisade tips and field furrows.

### Living stations

`UDAStationLifeSubsystem` with rows in Project Settings > Game > DarkAge Living Stations (`UDAStationLifeSettings`), matched like placeholder rows. Each row has a light, effects, looping or occasional sounds and a glow on the station's own material. Forge and hearth lights ship as defaults. Lights near the camera update 20 times a second with a seeded flicker so no two forges pulse together.

### Spent-state art

`UDASpentArtSubsystem` with rows in Project Settings > Game > DarkAge Spent Art (`UDASpentArtSettings`). It reads state that is already replicated (a node's charges, a chest's open or empty state) every 0.2 s, so nothing new goes over the network. A Blueprint that already swaps its own look is left alone.

### Screenshot tour

`scripts/editor/screenshot_tour.py` flies the editor camera to every town, crafting station, gather node, chest, bell, merchant, job board, dice table, shrine, vault, discovery marker, war banner and dungeon, saves a picture of each and writes a contact sheet (`index.html`), a manifest and a summary under `Saved/DarkAgeArt/Tour/`. `compare` puts two tours side by side. Modes: `plan`, `shoot`, `stop`, `compare`, `selftest`. It never changes the level. Simulate (Alt+S) gives the most complete tour, because the world populator's actors exist then.

---

## Editor scripts

| Script | What it does |
|---|---|
| `dress_placeholders.py` | `scan` ranks every static mesh for each slot and writes a review under `Saved/DarkAgeArt/`; `apply` writes the swap rows to `Config/DefaultGame.ini`, builds the few made meshes and swaps level groups; `make`, `selftest` |
| `dress_stations.py` | `scan`, `apply`, `reset`, `selftest` for living stations |
| `dress_spent.py` | `make` builds the six spent meshes (`SM_DA_Stump`, `_Rubble`, `_SpentVein`, `_Stubble`, `_ChestOpen`, `_DugHole`); `scan`, `apply`, `reset`, `selftest` |
| `make_own_materials.py` | Makes cloth, hide, paper, iron, ore and salt materials without pack textures |
| `mark_pack_materials.py` | Marks pack materials for instanced meshes (otherwise scenery shows grey in the game) and links pack skeletons to the player's. Run again after adding or reinstalling a pack, and before packaging |
| `screenshot_tour.py` | The tour above |

Words, sizes and fits live in `Data/Art/placeholder_slots.json`, `Data/Art/station_life.json`, `Data/Art/spent_art.json` and `Data/Art/screenshot_tour.json`, so better matches need no code. Commit only `Content/DarkAge/Art/Meshes/SM_DA_*` meshes that are used, and `Config/DefaultGame.ini`; never anything under the pack folders. When packaging, add the pack folders named only in `DefaultGame.ini` to the folders to cook.

---

## Tests

`DA.Gameplay.Art` (`Fit`, `Specificity`, `Paths`), `DA.Gameplay.Art.StationLife` and `DA.Gameplay.Art.Spent`. Each script's `selftest` runs without Unreal.

---

## Known gaps and open work

- Placeholder art and living stations are already applied: their rows are in `Config/DefaultGame.ini` and the made station meshes are committed. Spent-state art is not: `dress_spent.py make` hasn't been run, so the six spent meshes (`SM_DA_Stump` and the rest) are not in the repository yet and nothing swaps. Run `make`, then `scan` and `apply`, and commit the meshes.
- Re-run `dress_placeholders.py scan` and `apply` after adding packs, to pick better matches.
- Run `mark_pack_materials.py` on each PC with the packs.
- No owned pack has a forge, an anvil or a market stall, so those are put together from parts and made meshes.
- No swim animation is owned; swimmers use a lying pose.

---

## Related pages

- [Editor Scripts and Tools](Editor-Scripts-and-Tools)
- [World Map and Terrain](World-Map-and-Terrain)
- [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)
- [Barrow Dungeons and Treasure](Barrow-Dungeons-and-Treasure)
- [Character Creation](Character-Creation)
