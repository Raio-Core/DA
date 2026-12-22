# DarkAge (DA) — Official Wiki

Welcome to the **DarkAge (DA)** wiki!
**DarkAge** is an open-world medieval survival and action RPG built in **Unreal Engine 5.9 (C++20)** by **Shane Bennett** ([RaioCore Studio](https://raiocore.raioix.com) · [raioix.com](https://raioix.com)).

> **Note:** `DA` stands for **DarkAge** (not Dynamic Action). The repository uses a 10-module C++ architecture designed for server-authoritative multiplayer survival, deep NPC settlement simulation, and data-driven designer tuning.

## Quick Links
- **[Architecture & 11 C++ Modules](Architecture-and-Modules.md)** — Module dependency graph and subsystem breakdown (`DA`, `DACharacters`, `DAGameplay`, `DASimulation`, `DAEncounters`, `DAQuests`, `DABuilding`, `DALivelihoods`, `DAAdmin`, `DAAdminUI`, `DAUI`).
- **[Gameplay & Simulation Systems](Gameplay-and-Simulation-Systems.md)** — GAS combat, classless use-based skills, living NPC work shifts & market trading, wildlife & Rootrot enemies, and the Sundered Reach 8 km world.
- **[Admin Suite & Debugging](Admin-Suite-and-Debugging.md)** — F10 Admin Panel, live world/spawn/inspect/overlay/build tools, ban & disconnect controls.
- **[Build, Testing & Release Roadmap](Build-Test-and-Roadmap.md)** — Building on Unreal Engine 5.9, running the **405+ `DA.` automation tests**, and Stage 0–2 release gates.

## Current Milestone Snapshot (December 2026)
- **Engine:** Unreal Engine 5.9 · C++20 · Win64
- **Automation Suite:** `405 / 405` `DA.` tests passing on `master` (`5e85148`+)
- **Recently Merged Stacks:**
  - **NPC Simulation & Economy:** NPC bodies, walking errands, talk window & nameplates, pack looks, wildlife, smooth motion, glance & greet, work animations, work shifts, shopkeepers, farms & livestock, and NPC market trading.
  - **Admin Suite (#45–#61):** Core admin commands, world controls, spawning, F10 panel, overlays, forensic inspection, build tools, bans, and playtest bug fixes.
  - **Core Loop & Social:** Corner minimap + live ground view, seasonal PvP rules, classless skills (14 presets), in-game chat, `/p` party chat, parties & grouping, and first playable loop.
