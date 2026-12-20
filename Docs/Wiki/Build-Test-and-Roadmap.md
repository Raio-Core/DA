# Build, Testing & Release Roadmap

## Local Build & Test (Unreal Engine 5.9 · Win64)
1. Open `DA.uproject` or generate Visual Studio / Rider project files.
2. Build `DAEditor` (`Development Editor | Win64`).
3. Run the automated verification suite via `scripts/build-and-test.ps1` or Unreal's Automation Test runner filtering for `DA.`:
   - Current baseline on `master`: **405 / 405 `DA.` tests passing**.

## Release Roadmap Summary (see `ToDo/DarkAge-Release-ToDo.md`)
- **Stage 0 (Backlog & Polish):**
  - Core NPC, Admin (#45–#61), Minimap (#47–#48), Gameplay/Social, and Enemy/Boss (#58) stacks **merged**.
  - Active PR batch (#66–#78) verified on UE 5.9: fixing `C4459` / UHT issues in #67, #71, #73 and tuning the 4-season settlement survival loop uncovered by #78.
- **Stage 1 (Combat Prototype — Gate 1):**
  - C++ designer-tunable combat (sword & shield, spear, bow, 2H axe), parry/dodge/posture break, downed state, AI telegraphs, and 10-minute `Lvl_Hollow` fight loop.
- **Stage 2 (Gather, Craft, Trade Loop — Gate 2):**
  - Character creation (5 homelands), gear tiers I–III, crafting UI & maker's marks (#69), and full trade economy.
