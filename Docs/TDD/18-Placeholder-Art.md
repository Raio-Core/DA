# Placeholder art: real meshes for every engine shape

Several actors and editor scripts still draw engine shapes (cubes, cones, cylinders, spheres) so that a fresh clone is
playable without the purchased packs. This page covers how those shapes become pack meshes, or simple meshes we build
ourselves, on a machine that has the packs, without committing any pack content.

## What draws a shape today

| Where | Shape | How it is swapped |
| --- | --- | --- |
| `ADACraftingStation` (forge, workbench, tannery, hearth, alchemy) | cube | in play, by station tag |
| `ADABarrowChest`, `ADABuriedBell` | cube, sphere | in play |
| `ADABankVault`, `ADALoreMarker`, `ADARespawnShrine` | cube | in play |
| `ADAGatherNode` (tree, rock, iron vein, herb patch, salt deposit) | cone, or the shape the placing script set | in play, by `Kind` |
| `ADAMerchant`, `ADAJobBoard`, `ADATavernDiceTable` | cylinder, cube, cylinder | in play (job board falls back to a made notice board) |
| `ADAMarketStall` (PR 160), `ADADungeonGate` and `ADADungeonExit` (PRs 150, 155, 167) | cube | in play, once those PRs merge |
| Discovery markers (`UDAExplorationSettings::Looks`, `BuiltLook`) | cone, cube, cylinder | written to DarkAge Exploration settings |
| Start town palisade tips (`ST_wall_tips`) and field furrows (`ST_fields`) | cone, sphere | in the level, with made meshes |
| Other plain mesh actors in the open level using `/Engine/BasicShapes` or `/Game/LevelPrototyping/Meshes` | any | in the level, matched by their label |
| Settlement houses and walls (`SR_`) | prototype cube | already swapped by `dress_world.py` stage `houses` |

Left as they are on purpose: the admin spawn shapes (debug), the building preview ghost (PRs 141, 149), and building
pieces (Project Settings > Game > DarkAge Building > Kit already takes meshes; collision stays the boxes). The dungeon's
loose and solid dressing boxes in `DADungeon.cpp` still use the cube; that file is in four open PRs, so it is left for later.

## How the in-play swap works

`UDAPlaceholderArtSubsystem` (DAGameplay) runs at begin play in game and play-in-editor, on clients and listen servers.
For each actor whose static mesh component still shows an engine or prototype shape, it picks the most specific row of
Project Settings > Game > **DarkAge Placeholder Art** (`UDAPlaceholderArtSettings::Swaps`): a row with a property match
(`StationTag` contains `Station.Forge`, `Kind` reads `IronVein`) beats one without, a child class beats its parent.

The shape is hidden, not removed, and keeps its collision, so the E prompt's visibility sweep, the server and saving all
see exactly what they saw before. The pack mesh is a transient child component with no collision, stood on the shape's
floor and sized by the row's `Fit` (None keeps the pack size, Footprint and Height scale evenly, Stretch fills the box).
A dedicated server skips it. A machine without the pack, or a row whose class is not built yet, keeps the shape.
Actors that a Blueprint already gives a real mesh are never touched. Spawned and replicated actors are dressed one frame
after they appear, once their first property values have arrived.

## Hand picks and parts

Word matching finds a mesh with the right name, not one that looks right, and no pack here has a forge, an anvil or a
market stall. So a slot in `Data/Art/placeholder_slots.json` may carry a `pick`, which wins over the search:

```json
"pick": {"mesh": "/Game/.../SM_FirePit_01", "offset": [-55, 0, 0], "yaw": 0, "scale": 1.0,
         "parts": [{"mesh": "/Game/DarkAge/Art/Meshes/SM_DA_Anvil", "at": [70, 55, 52], "yaw": 70}]}
```

`parts` are further meshes placed round the first, in centimetres from the middle of the actor's floor, +X towards the
player (`FDAPlaceholderPart`; `FDAPlaceholderArtRules::ComputePartTransform`). A part whose pack is missing is left out.
`match_property` rows such as `Station.Alchemy` beat `AnyStation`.

What the packs lack is made by us: `make_own_materials.py` makes the cloth, hide, paper, iron, ore and salt materials
(no pack textures, so they are committed), and the script builds the anvil, awning, hide frame and notice board.

The bank vault, the milestone and the respawn shrine drew nothing at all. The E prompt looks for something solid, so vaults
and milestones could not be used in any town; both now have a cube underneath.

## The town square

`UDAWorldPopulatorSubsystem` stands nine things in a ring of 7 m round the shrine, facing it, each on the ground traced
below it. Market stalls start at 0.8 of the settlement's `MarketAreaRadius`; the populator widens that to 16.5 m, so the
stalls make their own ring outside.

## People

The clothing pack's bodies come in flat demo colours. `FDAPeopleLooks::DressBody` gives every player and townsperson a
skin tone, cropped hair, brows and eyes chosen from their seed (Project Settings > Game > **DarkAge People**). The
women's body keeps its eyes in the head's own material slot, so the skin material paints them there.

## Materials that turn grey in the real game

Scenery is drawn as instances. A pack material without "Used with Instanced Static Meshes" shows as plain grey in the
game, while the editor mends it on screen and hides the fault. `mark_pack_materials.py` marks them in the packs' own files
on this PC. Those files are never committed, so run it again after adding or reinstalling a pack, and before packaging.

## Running it (on the PC with the packs)

Run `make_own_materials.py` first. Run this script again after `build_start_town.py`, which puts the plain stake tips and
furrows back.

1. Build and run the tests (block below), then open the editor with `Lvl_SunderedReach`.
2. Output Log, Python:
   `py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_placeholders.py" scan`
   It ranks every static mesh under `/Game` (the Ultimate Inventory System lands in `/Game/ResourcePack`, which is
   preferred along with DarkMedieval and the medieval kits) against the words and sizes in `Data/Art/placeholder_slots.json`,
   and writes `Saved/DarkAgeArt/placeholder_art_review.md` and `.json`. It changes nothing.
3. Read the `.md`. To pick another mesh, paste its path into `chosen` in the `.json` (or `""` to leave a slot alone).
   `fit`, `yaw` and `scale` are there too. A slot whose class is marked "not built yet" is skipped until its PR merges.
4. `py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_placeholders.py" apply`
   Builds any made meshes it needs in `Content/DarkAge/Art/Meshes` (`SM_DA_StakeTip`, `SM_DA_Furrow`,
   `SM_DA_NoticeBoard`, each given a wood or soil material from your packs), writes the actor swaps and discovery
   markers to `Config/DefaultGame.ini`, swaps the level groups (Ctrl+Z undoes it) and saves.
5. Play in editor and walk past a forge, a tree, a chest and the palisade. Tweak a row in Project Settings and play again.

Words, sizes and level rules live in `Data/Art/placeholder_slots.json`, so better matches need no code. Where no pack has
a fitting mesh and no made mesh exists, the review says so; model one in Modeling Mode, save it under
`Content/DarkAge/Art/Meshes`, and put its path in `chosen`.

### What to commit afterwards

- `Config/DefaultGame.ini` (the swap rows and discovery markers). Many open PRs touch this file, so commit it after they merge.
- `Content/DarkAge/Art/Meshes/SM_DA_*.uasset` only if a level or swap row uses them (a few KB each; LFS free tier is 1 GB).
- The level only if you swapped level groups. Never anything under the pack folders.

When packaging, the pack meshes named only in `DefaultGame.ini` are not found by the cooker on their own: add their
folders to Project Settings > Packaging > Additional Asset Directories to Cook.

## Build and test

```powershell
cd "D:\Work Station\Projects\UE\DA"
& "D:\Game Engines\UE_5.9\Engine\Build\BatchFiles\Build.bat" DAEditor Win64 Development "-Project=D:\Work Station\Projects\UE\DA\DA.uproject" -WaitMutex -NoHotReload
& "D:\Game Engines\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Work Station\Projects\UE\DA\DA.uproject" -ExecCmds="Automation RunTests DA.;Quit" -unattended -nopause -nosplash -NullRHI -nosound -stdout -TestExit="Automation Test Queue Empty"
```

The new tests are under `DA.Gameplay.Art` (paths, which row wins, the fit sums). The script's own sums can be checked
without Unreal: `python scripts/editor/dress_placeholders.py selftest`.
