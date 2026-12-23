# Architecture & Modules

DarkAge (`DA`) is organized into **11 focused C++ modules** under `Source/` to keep gameplay logic, AI simulation, UI, and admin tooling cleanly separated.

| Module | Layer | Responsibility |
| :--- | :--- | :--- |
| `DA` | Core Runtime | GameMode, PlayerController, project settings, core types, Enhanced Input & StateTree integration |
| `DACharacters` | Character Runtime | `ADAPlayerCharacter`, movement, stamina/sprint/jump, equipment tethering, base character & GAS hooks |
| `DAGameplay` | Gameplay & Economy | Combat, items & inventory, `DAWalletBountyBank` economy/bounties, crafting stations, gathering nodes |
| `DASimulation` | World & NPC Sim | NPC daily schedules, work shifts, errands, memory/rumours, market economy, world time & weather |
| `DAEncounters` | Encounters & AI | 9 Rootrot enemies, outlaws/deserters across 10 powers, 4 bosses, wildlife AI, spawners |
| `DAQuests` | Quests & Bounties | Quest system, bounty coin adapters, escort quest groundwork, quest premises |
| `DABuilding` | Structures | One record of every building (NPC, town, guild or player): rules, pieces and support, saving, looks |
| `DALivelihoods` | Trades & Shops | NPC shopkeepers, farms & livestock, player/NPC livelihoods |
| `DAAdmin` | Admin Backend | Server-authoritative admin commands, world manipulation, spawn, inspection, bans |
| `DAAdminUI` | Admin Frontend | F10 Admin Panel, debug overlays, inspect HUD, build/spawn controls |
| `DAUI` | Game HUD | Corner minimap + live ground view, chat (`/p` party chat), talk windows, nameplates, combat life bars |

## Design Principles
1. **Designer-Tunable Data:** Combat tuning, skill presets, economy curves, and world rules live in Data Assets and Project Settings rather than hardcoded constants.
2. **Server-Authoritative Multiplayer:** Core inventory, wallet/bounties, admin actions, and GAS attributes are structured for Dedicated Server + multi-client PIE parity.
3. **Automated Verification:** Every module ships with Unreal Automation Tests under the `DA.` prefix (`405/405` passing on `master`).
