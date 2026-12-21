# Build, Testing & Release Roadmap

## Local Build & Test (Unreal Engine 5.9 · Win64)
1. Open `DA.uproject` or generate Visual Studio / Rider project files.
2. Build `DAEditor` (`Development Editor | Win64`).
3. Run the automated verification suite via `scripts/build-and-test.ps1` or Unreal's Automation Test runner filtering for `DA.`:
   - Current baseline on `master`: **425 / 425 `DA.` tests passing**.

## Release Roadmap Summary (see `ToDo/DarkAge-Release-ToDo.md`)
- **Stage 0 (Backlog & Polish):**
  - Core NPC, Admin (#45–#61), Minimap (#47–#48), Gameplay/Social, and Enemy/Boss (#58) stacks **merged**.
  - Cloud PR fixes (#67, #71, #73) merged to `master`.
- **Stage 1 (Combat Prototype — Complete in C++):**
  - Designer-tunable `UDACombatTuningDataAsset` (`ParryWindowSeconds`, `PostureDamage`, `HeavyAttack*`, `DownedDurationSeconds`, `Bandage*`).
  - Block + timed Parry (`UDAGA_Block`), Heavy Attacks (`UDAGA_HeavyAttack`), Posture Regen & Posture-Break Stun, 20s Downed/Revive/Execute (`ADACharacterBase`), Nearest-Shrine Respawn (`ADARespawnShrine`), Ballistic Projectiles with aim convergence (`ADAProjectile`), Soft-Target Lock-On (`UDALockOnComponent`), Armour Mobility rules, Out-of-Combat Bandage Heal (`UDAGA_Heal`), and Full-Featured Combat HUD + Quest Log + Settings UI (`DAUI`).
- **Stage 2 (Gather, Craft, Trade Loop — In Progress):**
  - **2.0 World & Content**: `UDAWorldPopulatorSubsystem` (auto-populates all 43 `sundered_reach_sites.json` settlements/outlaw camps/boss lairs + `Lvl_Hollow`), expanded weapons/shields/poultices/Tier II gear (`DAItemPresets`), and `QuestPremises.json` + `Rumours.json` wired into `DAQuests`.
  - **2.1 Town Bank Storage**: `UDABankComponent` & `ADABankVault` (40-slot vault + coin reserve) spawned in every settlement.
