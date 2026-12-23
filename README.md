# DarkAge (DA)

<div align="center">

**An original medieval online RPG in Unreal Engine 5.9: classless skills, action combat with stamina, risk-graded PvP and a living world of simulated townspeople.**

[![Unreal Engine 5.9](https://img.shields.io/badge/Unreal_Engine-5.9-0E1128?style=for-the-badge&logo=unrealengine&logoColor=white)](https://www.unrealengine.com/)
[![C++20](https://img.shields.io/badge/C++-20-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](Docs/ADR/001-CPP20.md)
[![Platform Win64](https://img.shields.io/badge/Platform-Win64-0078D6?style=for-the-badge&logo=windows&logoColor=white)](Docs/Compiling-on-Windows.md)
[![License MIT](https://img.shields.io/badge/License-MIT-2ea44f?style=for-the-badge)](LICENSE)

[![DA CI](https://img.shields.io/github/actions/workflow/status/Raio-Core/DA/ci.yml?branch=master&label=CI&logo=githubactions&logoColor=white)](https://github.com/Raio-Core/DA/actions/workflows/ci.yml)
[![Pre-build check](https://img.shields.io/github/actions/workflow/status/Raio-Core/DA/precompile-check.yml?branch=master&label=pre-build%20check)](https://github.com/Raio-Core/DA/actions/workflows/precompile-check.yml)
[![Last merge into master](https://img.shields.io/github/last-commit/Raio-Core/DA/master?label=last%20merge%20into%20master)](https://github.com/Raio-Core/DA/commits/master)
[![Open pull requests](https://img.shields.io/github/issues-pr/Raio-Core/DA?label=open%20pull%20requests)](https://github.com/Raio-Core/DA/pulls)

[Wiki](https://github.com/Raio-Core/DA/wiki) · [Roadmap and open work](Docs/Wiki/Roadmap-and-Open-Pull-Requests.md) · [Version history](Docs/Wiki/Version-History.md) · [Changelog](CHANGELOG.md) · [Build guide](Docs/Compiling-on-Windows.md)

</div>

---

## About

DarkAge is built by Shane Bennett ([RaioCore Studio](https://raiocore.raioix.com)). It is a server-authoritative multiplayer game: the dedicated server owns every item, coin, hit and death, and clients only send requests.

- **No classes.** Seventeen skills grow by use. Gear decides your role; skill decides how well you use it.
- **Action combat with stamina.** Light and heavy attacks, blocking with a guard arc, timed parries with a riposte, posture breaks, a dodge window, downed players who can be helped up or finished off.
- **Risk you choose.** Safe, partial-loot and full-loot zones. Three Tether slots never drop. Killing people earns infamy and bounties. A seasonal rule changes PvP for everyone.
- **A world that runs without you.** Hundreds of simulated townspeople with needs, jobs, shops, farms, families, memories and rumours, who die for good. The simulation runs at four world hours to one real hour.
- **Player economy and society.** Regional markets, NPC shops paid purse to purse, town banks, parties, chat channels, guilds with territory and sieges.
- **The Sundered Reach.** 75 settlements and 94 roads across ten powers, with barrow dungeons, wildlife, Rootrot enemies, bosses and 53 places to discover.

The full design is in [Vision and Design Pillars](Docs/Wiki/Vision-and-Design-Pillars.md).

## Status

| | On `master` (2026-12-23) |
|---|---|
| Game modules | 13 C++ modules |
| Automation tests | 571 under `DA.`; all passed in the last local run (2026-12-23, recorded on [#146](https://github.com/Raio-Core/DA/pull/146)) |
| World | Sundered Reach map data (75 settlements) and the `Lvl_Hollow` test arena |
| Admin tools | F10 panel and 81 `da` commands |
| Open work | [77 open pull requests](https://github.com/Raio-Core/DA/pulls), listed by area in the [roadmap](Docs/Wiki/Roadmap-and-Open-Pull-Requests.md) |

The game is in active development and is not yet released. Many [changelog](CHANGELOG.md) entries are marked "(unbuilt)", which means they were written before a local Unreal compile; the owner builds `master` on Windows and runs the tests after merges.

**Why "last commit" can look old:** GitHub shows the last commit on `master`, and work reaches `master` only when a pull request is merged. Day-to-day work is pushed to feature branches, so check the [branches](https://github.com/Raio-Core/DA/branches) and [pull requests](https://github.com/Raio-Core/DA/pulls) for the newest changes.

## Systems

| Area | What is on `master` | Wiki page |
|---|---|---|
| Combat | GAS abilities, one server hit path, block, parry and riposte, posture, downed, revive, execute, respawn shrines, arrows, lock-on | [Combat](Docs/Wiki/Combat.md) |
| Movement | Stamina, sprint and jump costs, dodge window | [Stamina, Sprint and Dodge](Docs/Wiki/Stamina-Sprint-and-Dodge.md) |
| Skills | 17 use-based skills, skill cap with raise, lock and lower, power rating | [Skills and Progression](Docs/Wiki/Skills-and-Progression.md) |
| Items | Shared item and recipe data, actor-free inventory, equipment and three Tether slots | [Items, Recipes and Inventory](Docs/Wiki/Items-Recipes-and-Inventory.md) |
| Crafting | Gathering nodes, crafting stations, recipes tied to a station and a skill | [Gathering, Crafting and Quality](Docs/Wiki/Gathering-Crafting-and-Quality.md) |
| Economy | Coin wallet, regional markets, NPC shops and haggling, town banks | [Regional Markets and Coin](Docs/Wiki/Regional-Markets-and-Coin.md) |
| PvP and law | Zone risk tiers, death loot, infamy, bounties, seasonal rules | [Infamy and Bounties](Docs/Wiki/Infamy-and-Bounties.md) |
| Society | Parties, chat channels, guilds, territory and sieges, the living chronicle | [Guild Territory and Sieges](Docs/Wiki/Guild-Territory-and-Sieges.md) |
| Living world | NPC simulation, memory and rumour, farms and food sharing, town ledger and growth, jobs | [NPC Simulation](Docs/Wiki/NPC-Simulation.md) |
| World | Time, sun, moon, seasons and weather, wildlife and horses, enemies and bosses, barrow dungeons, exploration | [World Map and Terrain](Docs/Wiki/World-Map-and-Terrain.md) |
| Quests | Quests from NPC needs, paid from the asking NPC's purse | [Quests](Docs/Wiki/Quests.md) |
| Building | One record for every structure, piece-by-piece drawing, towns that grow and shrink | [Building](Docs/Wiki/Building.md) |
| UI and audio | Character, market, bounties, map, journal, chat, minimap, ambience and music | [UI, HUD and Minimap](Docs/Wiki/UI-HUD-and-Minimap.md) |
| Saving | Atomic server checkpoints with world and player sections | [Server Persistence](Docs/Wiki/Server-Persistence.md) |
| Admin | F10 panel, spawn, world, inspect, overlays, bans | [Admin Suite and Debugging](Docs/Wiki/Admin-Suite-and-Debugging.md) |

## Architecture

```mermaid
flowchart TD
    subgraph ClientOnly ["Client only"]
        DAUI
        DAAdminUI
        DAAudio
    end
    subgraph Runtime
        DA
        DACharacters
        DAGameplay
        DASimulation
        DAEncounters
        DAQuests
        DABuilding
        DALivelihoods
        DAExploration
        DAAdmin
    end

    DA --> DASimulation
    DA --> DAGameplay
    DACharacters --> DAGameplay
    DASimulation --> DAGameplay
    DAEncounters --> DAGameplay
    DAExploration --> DAGameplay
    DABuilding --> DAGameplay
    DAQuests --> DAGameplay
    DAQuests --> DASimulation
    DAQuests --> DAEncounters
    DALivelihoods --> DAQuests
    DALivelihoods --> DASimulation
    DAAdminUI --> DAAdmin
    DAAudio --> DASimulation
    DAUI --> DAGameplay
    DAUI --> DAQuests
    DAUI --> DALivelihoods
    DAUI --> DAExploration
```

Main public dependencies only; the full graph, with private dependencies, is in [Architecture and Modules](Docs/Wiki/Architecture-and-Modules.md).

| Module | Type | Responsibility |
|---|---|---|
| `DA` | Runtime | Game mode, player controller, world populator, sky and weather driver, mood director |
| `DACharacters` | Runtime | Player and base characters, movement, stamina costs, cameras, input |
| `DAGameplay` | Runtime | GAS, combat, items, inventory, equipment, skills, wallet, markets, bank, zone risk, infamy, seasons, guilds, parties, chat, treasure sites, persistence |
| `DASimulation` | Runtime | NPC records and needs, the 4:1 world clock, weather, memory and rumour, naming, NPC bodies, chronicle |
| `DAEncounters` | Runtime | Enemies, bosses, spawn regions, wildlife, barrow dungeons |
| `DAQuests` | Runtime | Quest generation, board, dialogue, turn-in |
| `DABuilding` | Runtime | Structure records, plots, pieces and their drawing |
| `DALivelihoods` | Runtime | Shops, farms, town ledger and growth, jobs, hirelings, faction battles |
| `DAExploration` | Runtime | Discoveries, riddles, lookouts |
| `DAAdmin` | Runtime | Admin commands, roles, moderation |
| `DAAdminUI` | Client | F10 admin panel and overlays |
| `DAUI` | Client | HUD, game windows, journal, minimap, chat box |
| `DAAudio` | Client | Ambience, music and sound hooks |

## Getting started

You need Unreal Engine 5.9, Visual Studio 2022 with the game development workload, and Git with LFS.

```powershell
git lfs install
git clone https://github.com/Raio-Core/DA.git
cd DA
```

Then build the editor target and run the tests. The complete steps, including the PowerShell commands, are in [Compiling on Windows](Docs/Compiling-on-Windows.md) and the [Build and Test Guide](Docs/Wiki/Build-and-Test-Guide.md). Two things to know:

- Run the automation tests with the filter `DA.` (with the dot). Plain `DA` also matches engine tests.
- Purchased asset packs are not in git. The game falls back to placeholder shapes where a pack is missing.

To host a dedicated server or join one, see [Dedicated Server](Docs/Dedicated-Server.md) and [Dedicated Server and Hosting](Docs/Wiki/Dedicated-Server-and-Hosting.md).

## Documentation

| Where | What |
|---|---|
| [Wiki](https://github.com/Raio-Core/DA/wiki) | One page per system, written from the code. The pages live in [`Docs/Wiki`](Docs/Wiki/Home.md) and are published on each merge. |
| [`Docs/TDD`](Docs/TDD) | Technical design notes for each system |
| [`Docs/GDD`](Docs/GDD) | Early game design documents (some predate the current design; see the vision page) |
| [`Docs/ADR`](Docs/ADR/Index.md) | Architecture decision records |
| [`Docs/Lore`](Docs/Lore/Lore.md) | World and lore |
| [`CHANGELOG.md`](CHANGELOG.md) | Every feature change |

## Contributing

Every change goes on its own branch and reaches `master` through a pull request. Gameplay rules live in server-side C++; Blueprints are for tuning only. Clients never create or move items. See [CONTRIBUTING.md](CONTRIBUTING.md) and [Contributing and Project Rules](Docs/Wiki/Contributing-and-Project-Rules.md). To report a security problem, see [SECURITY.md](SECURITY.md).

## License

MIT. See [LICENSE](LICENSE).
