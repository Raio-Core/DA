# Merge guide for the open PRs (Dec 23, 2026)

For Kilo, the local agent that builds, tests and merges DarkAge PRs on the PC.

Written from GitHub at about 22:30 UTC on Dec 23. Every conflict below was found by test-merging each pair of open branches with `git merge-tree`. Nothing here was compiled. Build results come from the PR comments.

## What changed today

- Closed without merging: the 13 old Antigravity PRs (79, 80, 85, 86, 87, 89, 90, 91, 92, 95, 97, 98, 99) and PR 69. 173 carries every commit of 69. The branches are still there, and the PRs can be reopened.
- Master hasn't moved since PR 146 (commit `0362bf4`). Nothing is merged yet.

## How to work through it

1. Take the batches in order. Inside a batch, take the PRs in the order listed.
2. For a stacked PR, merge the base first. Then switch the next PR's base to `master` before merging it, or merge the top of the stack, which brings the PRs below it along.
3. When a merge conflicts, look the file up in that batch's table. Almost every conflict is two branches adding things in the same spot (an `#include`, an enum value, a settings property, a doc line or a changelog line). **Unless the table says otherwise, keep both sides**, in either order.
4. `CHANGELOG.md` clashes in 135 pairs. Keep every line from both sides, newest at the top.
5. Build and run the tests at the end of each batch (the checkpoint below). Fix anything broken before starting the next batch.

### Checkpoint after each batch (PowerShell)

```powershell
cd "D:\Work Station\Projects\UE\DA"
git checkout master
git pull
& "<UE 5.9>\Engine\Build\BatchFiles\Build.bat" DAEditor Win64 Development -Project="$PWD\DA.uproject" -WaitMutex
& "<UE 5.9>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\DA.uproject" -ExecCmds="Automation RunTests DA.;Quit" -unattended -nopause -NullRHI -log
```

Replace `<UE 5.9>` with the engine folder used for the earlier builds. Keep the dot in `DA.`: plain `DA` also runs the engine's own tests and crashes. Shadowing warnings (C4456 to C4459) count as errors, including clashes between test files in unity builds.

## Status of every open PR

**Rechecked today and passing at the current commit (15):** 123, 124, 135, 156, 147, 157, 158, 173, 150, 155, 167, 164, 168, 169, 170.

**Passed at the current commit earlier today or yesterday, not rechecked (21):** 148, 151, 153, 161, 117, 154, 165, 166, 171, 159, 162, 160, 163, 175, 73, 174, 141, 149, 68, 72, 172.

**Never built (28):** 176 (failed on a missing include, fix pushed since), 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191, 194, 196, 197, 198, 200, 202, 203, 204, 205, 206, 207. 178 and 180 got new commits today.

**Docs only, no build needed (5):** 192, 193, 195, 199, 201.

**Paused, leave open and don't merge (3):** 67 village tells, 70 inspect remains, 74 public works. 67 and 70 build, but their features aren't finished.

## Batch 1: built, standalone, few clashes

Order: 151, 153, 148, 161, 117, 154, 166, 171, 165, 159, 162, 164, then 168, 169 and 170 (all three sit on 164).

| Files | PRs | How to settle |
|---|---|---|
| `scripts/editor/build_start_town.py` (end of the script) | 171 vs 166 | Keep 166's longer log line (houses and plots). For the save line, keep 171's `world_level.save()` if the map has been converted to World Partition, otherwise 166's `els.save_current_level()`. |
| `Source/DA/DA.Build.cs` | 171 vs 169 | Keep 169's added lines. 171 has nothing there. |
| `scripts/editor/place_settlements.py` | 171 vs 149 (batch 3) | Keep both. |
| `Docs/TDD/11-World-Time-and-Weather.md` | 169 vs 73 (batch 2) | Keep both. |
| `CHANGELOG.md` | 148 vs 154, and others | Keep both. |

Checkpoint.

## Batch 2: skills, crafting, gear and combat feel

Merge 173 first. It already contains 123, 124, 156, 147, 157 and 158, with their clashes settled (the crafting window in `DAUILoopWindow.cpp`, `DAUILoopSubsystem` and `14-Skills.md`). Merging it closes all six. Then: 175 (on 147), 135 (on 124), 73 (on 135), 174 (on 73).

| Files | PRs | How to settle |
|---|---|---|
| `Items/DAItemDefinition.h`, `Items/DAInventoryComponent.h`, `06-Items-and-Inventory.md` | 135 vs 173 (and 157, 158, 163, 179, 188, 189, 191, 196) | **Real change.** 135 replaces master's consumables: `DAConsumableTypes.h` becomes `DAConsumable.h`, and `bIsConsumable` is gone (`Consumable.Kind == None` now means "can't be used"). Keep 135's consumable block and its include. Keep everything else the other side adds, such as `RepairMaterials`, `DAItemTypes.h`, `MakeMakersMark` and `UseFromSlot`. Remove the old `#include "Items/DAConsumableTypes.h"` and the old `bIsConsumable` and `Consumable` fields wherever they come back. |
| `Combat/DACombatSettings.h`, `15-Combat.md` | 175 vs 157/158/173, and later combat PRs | Keep both: two includes (`DACombatHudSettings.h`, `DACombatFeedback.h`) and both property groups (`Repair`, `Hud`, `Feedback`). |
| `DAUIHudLogic.cpp` | 159/162 (batch 1) vs 157/158/173 | Keep 157's two shield functions (`IsShieldLow`, `ShowShieldDurability`), and use 159's newer `ResolveDodgeState(bool, bool, float CooldownRemaining)`. |
| `DAUISettings.h`, `DAUISettingsPanel.h`, `DAUIUserPrefs.h` | 174 vs 156/173/175, and later | Keep both includes and both sets of settings. |
| `DAEnemyCharacter.cpp` | 73 vs 150/155/167 (batch 3) | See batch 3. |

Checkpoint.

## Batch 3: dungeons, stalls, building, quests

Order: 150, 155, 167 (stack), 160, 163, 141, 149, 68, 72, 172.

| Files | PRs | How to settle |
|---|---|---|
| `Items/DAItemPresets.h` (header comment) | 150/155/167 vs 124/173/135/73 | Keep both lists. The boss trophy line should read with both sets: the skills stack's tiers and the barrow's `Item_BarrowAlloy`, `Item_GhoulTalon` and `Item_WightCrown`. |
| `Interaction/DAServerInteraction.h` (result enum) | 150/155/167 vs 124 and later | Keep both values: `NotSkilled` and `Refused`. |
| `DACraftingStation.cpp` (recipe skill table) | 167 vs 173 (and 179, 188, 189, 191, 196) | Keep the skills stack's levels (`Recipe_HealingPoultice` at 4) and add 167's `Recipe_RetanLeathers` line. |
| `Skills/DASkillPresets.cpp` | 167 vs 124 and later | Keep both. |
| `DAEnemyCharacter.cpp` (target pick) | 167 vs 73 | Combine both: keep 167's `IsWithinReach(*Provoker)` check and 73's weather `Notice` multiplier on the aggro radius. |
| `Items/DAInventory.cpp`, `DAInventory.h` | 163 vs 173 (and 179, 188, 189, 191, 196) | **Real change.** Both rewrote the spend loop: 173 spends unmarked copies first, then marked ones from crude to masterwork, and 163 matches copies by wear. The merged loop needs both: match by wear when one is given, and order by 173's `SpendRank`. |
| `DALivelihoods/Private/Stalls/DAStallMarket.cpp` line 165 | 163 after 135 | No conflict, but it won't compile once 135 is in: `Item.bIsConsumable` must become the `Consumable.Kind` check from 135. |
| `DAUISubsystem.cpp`, `DAUISubsystem.h` | 141/149 vs 160/163/175, and 180, 184, 204 | Keep both includes and both screens. |
| `DASimulationNpc.cpp` | 72/172 vs 165 (batch 1) | Combine: `FDANpcBodyErrands::Choose(Record.Action, Record.Activity, Now < MarketUntil)` from 165, and `if (Wanted != Errand \|\| bResumeErrand)` from 72. |
| `DAUIHud.h`, `Docs/UI-Screens.md` | 172 vs 174 | Keep both. |

Checkpoint.

## Batch 4: never built, so build each before merging

Build each PR on its own first. Merge the ones that pass, in this order:

1. **Clash-free, merge any time:** 186, then 197 (on 186), then 198 (on 197); 194, 200, 202, 203, 205, 206, 207. None of these clash with any other open PR, not even in `CHANGELOG.md`.
2. **Starting town:** 176 (on 166).
3. **Combat:** 177, then 178 (on 175), 183 (on 175), 204 (on 175), 182.
4. **Craft quality and marks:** 179 (on 173), 188 (on 179), then 189 and 191 (both on 188); 196 (on 173).
5. **Law and renown:** 181 (on 68), 187 (on 181).
6. **Guilds:** 180 (on 141; it also contains 160 and 117).
7. **UI and graphics:** 184, 185.
8. **Anti-cheat stubs:** 190 (clashes only with 162, see below).

| Files | PRs | How to settle |
|---|---|---|
| `DAProjectile.cpp`, `DAGA_MeleeAttack.cpp`, `DACombatHit.cpp`, `DAEnemyCharacter.cpp`, `DACharacterBase.cpp` | 177 vs 175/178/183/204 | **Decision.** 177 adds combat sounds through `DACombatCues`. 175 sends hit effects through `DACombatFeedback`, which also plays sounds. Keep both includes and both calls, then listen for doubled hit sounds in play. If they double up, mute one of them. |
| `DAEnemyCharacter.cpp` (think loop) | 182 vs 164/168/169/170 | Keep both. Put 182's `ON_SCOPE_EXIT { bEngaged = ... }` before 164's `if (bAsleep)` early return, so it still runs. |
| `Config/DefaultGame.ini` | 182 vs 175/178/183/204 | Keep both sections. |
| `Effects/DAExecCalc_Damage.cpp` | 179/188/189/191 vs 178 | **Real change.** Use 178's `FDADamageRules::HitMultiplier(...)` in place of the old `ArmourMultiplier`, then keep 179's armour quality step (`Damage /= Gear->GetArmourResistance()`, skipped for Arcane). |
| `DACombatHit.cpp`, `DAGameplayEffectContext.h`, `DACombatHit.h` | 204 vs 183 | Combine: pass 183's `Dealt.CriticalMultiplier` into `ServerSendHit`, and keep 204's `Dealt.Maths` breakdown and `UDACombatRecorderSubsystem::ServerReportHit` call. Set both `OutDealt.Maths` and `OutDealt.CriticalMultiplier`. |
| `Market/DAMarketTypes.cpp`, `.h` | 179/188/189/191 vs 163 | **Real change.** `FDAMarketClaims::AddItem` grew two ways: 179 adds `Marks`, 163 adds `Wear`. Give it both, for example `AddItem(FName ItemId, int64 Count, int32 Wear, TConstArrayView<FDAItemProvenance> Marks)`, and update the callers on both sides. |
| `Shops/DAShopLogic.cpp`, `.h`, `DAShopSubsystem.cpp` | 181/187 vs 179/188/189/191 | Keep both helpers (`Share` and `CollectCopies`). |
| `DAQuestSubsystem.h` | 181/187 vs 172 | Keep both: the quest-completed delegate and `FDAActiveEscort`. |
| `DACharacterMovementComponent.h` | 190 vs 162 | Keep both. |
| `DAUIHud.h`, `DAUIHud.cpp` | 184 vs 157/158/163/173/179/188/189/191/196 | Keep both. |
| `DAUIUserPrefs.h`, `.cpp` | 185 vs 174/175/178/183/204; 184 vs 141/149/180 | Keep both sets of prefs. |

Checkpoint after every few merges in this batch, since none of these were built together.

## Last: docs

Merge 192, 193, 195 and 199 any time (changelog clashes only). Merge **201 last**: it rewrites the README, the wiki and the changelog from master, so regenerate or update its changelog after everything else is in. It also clashes with 172 in `Docs/Wiki/Architecture-and-Modules.md` and `Docs/Wiki/Gameplay-and-Simulation-Systems.md`: keep both.

## Leave alone

67, 70 and 74 are paused WIP. Don't merge them.
