# Build, Testing & Release Roadmap

## Local Build & Test (Unreal Engine 5.9 · Win64 & macOS)
1. Open `DA.uproject` or generate Visual Studio / Xcode / Rider project files.
2. Build & run the full `DA.` automation suite:
   - **Windows PC**: `.\scripts\build-and-test.ps1`
   - **macOS**: `./scripts/build-and-test.sh` (set `UE_ENGINE_DIR` if UE 5.9 is not in `/Users/Shared/Epic Games/UE_5.9`)
   - Current baseline on `master`: **426 / 426 `DA.` tests passing**.

## 24/7 Hosting & Cross-Machine Debugging (PC & Mac)
1. **Start the 24/7 Dedicated Server** (auto-restart watchdog, logs in `Saved/Logs/Server_*.log`, UDP port `7777`):
   - **Windows PC**: `.\scripts\host-server.ps1 -Map Lvl_SunderedReach -Port 7777`
   - **macOS**: `./scripts/host-server.sh Lvl_SunderedReach 7777`
   - Headless login check: `.\scripts\smoke-server.ps1`. Standalone `DAServer.exe` (source-built engine): see `Docs/Dedicated-Server.md`.
   - Use `-Map Lvl_Hollow` / `Lvl_Hollow` for the combat arena.
2. **Join & Debug from PC or Mac**:
   - **Windows Client**: `.\scripts\join-client.ps1 -Server <HOST_IP> -Port 7777`
   - **macOS Client**: `./scripts/join-client.sh <HOST_IP> 7777`
   - Open UDP port `7777` on the host firewall for LAN cross-play (`PC <-> Mac`).
   - Debug console commands on server/client: `da.Debug.LogMovement 1`, `da time`, `da skip`, `F10` Admin Panel.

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
