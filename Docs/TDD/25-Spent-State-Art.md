# Spent-state art: stumps, worked-out veins, open chests

When a player fells a tree, works out a vein or empties a chest, the world should show it: a stump stays where the
tree stood, rubble where the rock was, stubble where herbs were picked, the chest stands open, the bell's hole is left
dug. Until now the prompt said "Tree (spent)" while the full tree kept standing. This page covers how spent looks are
shown, swapped back when the node regrows or the chest refills, and how they are picked, without touching gameplay code.

## What is watched

| Actor | State it reads | Spent when | Ships with |
| --- | --- | --- | --- |
| `ADAGatherNode`, Kind Tree | `ReplicatedCharges` | 0 or less | `SM_DA_Stump` (real size) |
| `ADAGatherNode`, Kind Rock | `ReplicatedCharges` | 0 or less | `SM_DA_Rubble`, fitted to the rock's footprint at 85% |
| `ADAGatherNode`, Kind IronVein | `ReplicatedCharges` | 0 or less | `SM_DA_SpentVein` (rubble on a rock bed), footprint at 85% |
| `ADAGatherNode`, Kind SaltDeposit | `ReplicatedCharges` | 0 or less | `SM_DA_Rubble`, footprint at 80% |
| `ADAGatherNode`, Kind HerbPatch | `ReplicatedCharges` | 0 or less | `SM_DA_Stubble`, footprint |
| `ADABarrowChest` | `State` | `Open` or `Empty` | `SM_DA_ChestOpen` (real size, lid thrown back) |
| `ADABuriedBell` | `State` | `Open` or `Empty` | `SM_DA_DugHole`, footprint |

Both properties are already replicated for exactly this (the gameplay comments say clients use them "to swap to a
stump or spent look"), so nothing new is sent over the network. The rows ship in code
(`UDASpentArtSettings::MakeDefaultRows`) pointing at six simple meshes that `dress_spent.py make` builds in
`Content/DarkAge/Art/Meshes`; until they exist, a row does nothing and the live look stays.

## How it works in play

`UDASpentArtSubsystem` (DAGameplay) starts at begin play in game and play-in-editor, on clients and listen servers. A
dedicated server skips it. One frame after each actor appears it picks the most specific row of Project Settings >
Game > **DarkAge Spent Art** (same matching as placeholder art: `Kind` reads `Tree` beats no match, a child class beats
its parent) and, if one fits, watches it. A Blueprint of the actor that implements the row's `BlueprintEvent`
(`OnChargesChanged`, `OnTreasureStateChanged`) already swaps its own look and is left alone.

Every `CheckSeconds` (0.2 s by default) it reads each watched actor's state property by name (private properties are
fine) and, when the answer changes:

- **becomes spent:** hides every drawn static mesh of the actor (the pack mesh placeholder art drew, or a Blueprint's
  mesh), never removing it and never touching collision, and shows the spent mesh: a transient child of the actor's
  shape, no collision, placed with the same `Fit`, `Scale`, `Rotation`, `Offset` and floor rule as placeholder art;
- **comes back:** hides the spent mesh and shows exactly the meshes it hid.

If the change was seen while watching (not the state found when the player arrived) and the camera is within
`MomentDistance`, it also plays the row's one-shot effect (falling leaves, rock dust) and sound (a tree crashing, a
lid creaking). A node that was already spent when a player walks up just shows its stump, quietly.

The placeholder swap runs first for each watched actor, so the engine shape can never reappear when a node regrows.

## Running the script (on the PC with the packs)

1. Build and run the tests (block below), then open the editor.
2. Output Log, Python. The quickest way, no packs needed:
   `py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_spent.py" make`
   builds the six made meshes. The shipped rows use them straight away.
3. To use pack meshes where they fit:
   `py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_spent.py" scan`
   ranks every static mesh, effect and sound under `/Game` and writes `Saved/DarkAgeArt/spent_art_review.md` and
   `.json`. A slot falls back to its made mesh when no pack mesh scores high enough (a closed chest never stands in
   for an open one). Edit `chosen`, `effect`, `sound`, `fit`, `scale` or `yaw` in the `.json` if you like, then
   `py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_spent.py" apply`
   which builds any made meshes the review still uses and writes the rows to `Config/DefaultGame.ini`.
4. Play in editor: fell a tree, mine a rock, pick a lock. `reset` puts the shipped rows back.

Words, sizes and fits live in `Data/Art/spent_art.json`, so better matches need no code.

### What to commit afterwards

- `Content/DarkAge/Art/Meshes/SM_DA_Stump`, `_Rubble`, `_SpentVein`, `_Stubble`, `_ChestOpen`, `_DugHole` `.uasset`
  files, if rows use them (a few KB each; Git LFS free tier is 1 GB). They are our own meshes, not pack content.
- `Config/DefaultGame.ini` only if you ran `apply` (many open PRs touch it, so commit it after they merge).
- Never anything under the pack folders. When packaging, add the pack folders the rows name to Project Settings >
  Packaging > Additional Asset Directories to Cook.

## Tuning without the script

Project Settings > Game > DarkAge Spent Art:

| Field | Meaning |
| --- | --- |
| `bEnabled` | off turns spent looks off |
| `CheckSeconds` | how often states are read; a change shows within this long |
| `MomentDistance` | the one-shot effect and sound play only this close to the camera |
| `Rows[].ActorClass`, `MatchProperty`, `MatchValue` | which actors |
| `Rows[].StateProperty`, `Test`, `SpentValue` | what counts as spent (`AtMostZero`, or `TextMatches` with words split by `\|`) |
| `Rows[].BlueprintEvent` | Blueprints that implement it are left alone |
| `Rows[].Mesh`, `Materials`, `Fit`, `Scale`, `Rotation`, `Offset`, `bStandOnFloor` | the spent look and where it goes |
| `Rows[].bKeepLiveLook` | show the spent mesh as well as the live look instead of in its place |
| `Rows[].SpentEffect`, `SpentSound`, `SoundVolume`, `SoundFalloff` | the moment it happens |

## Build and test

```powershell
cd "D:\Work Station\Projects\UE\DA"
& "D:\Game Engines\UE_5.9\Engine\Build\BatchFiles\Build.bat" DAEditor Win64 Development "-Project=D:\Work Station\Projects\UE\DA\DA.uproject" -WaitMutex -NoHotReload
& "D:\Game Engines\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Work Station\Projects\UE\DA\DA.uproject" -ExecCmds="Automation RunTests DA.;Quit" -unattended -nopause -nosplash -NullRHI -nosound -stdout -TestExit="Automation Test Queue Empty"
```

New tests are under `DA.Gameplay.Art.Spent` (when a state is spent, placement fields, and that every shipped row still
names a real class, state property, match property and Blueprint event, so renaming `ReplicatedCharges` or `State`
fails a test instead of silently breaking the look). The made meshes can be checked without Unreal:
`python scripts/editor/dress_spent.py selftest` writes `.obj` previews to `Saved/DarkAgeArt/obj`.
