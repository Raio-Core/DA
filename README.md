# DarkAge (DA)

<div align="center">

**An original medieval online RPG in Unreal Engine 5.9: classless skills, action combat with stamina, risk-graded PvP and a living world of simulated townspeople.**

[![Unreal Engine 5.9](https://img.shields.io/badge/Unreal_Engine-5.9-0E1128?style=for-the-badge&logo=unrealengine&logoColor=white)](https://www.unrealengine.com/)
[![C++20](https://img.shields.io/badge/C++-20-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](https://github.com/Raio-Core/DA/wiki/ADR-001-CPP20)
[![Platform Win64](https://img.shields.io/badge/Platform-Win64-0078D6?style=for-the-badge&logo=windows&logoColor=white)](https://github.com/Raio-Core/DA/wiki/Guide-Compiling-on-Windows)
[![License MIT](https://img.shields.io/badge/License-MIT-2ea44f?style=for-the-badge)](LICENSE)

[![DA CI](https://img.shields.io/github/actions/workflow/status/Raio-Core/DA/ci.yml?branch=master&label=CI&logo=githubactions&logoColor=white)](https://github.com/Raio-Core/DA/actions/workflows/ci.yml)
[![Pre-build check](https://img.shields.io/github/actions/workflow/status/Raio-Core/DA/precompile-check.yml?branch=master&label=pre-build%20check)](https://github.com/Raio-Core/DA/actions/workflows/precompile-check.yml)
[![Last merge into master](https://img.shields.io/github/last-commit/Raio-Core/DA/master?label=last%20merge%20into%20master)](https://github.com/Raio-Core/DA/commits/master)
[![Open pull requests](https://img.shields.io/github/issues-pr/Raio-Core/DA?label=open%20pull%20requests)](https://github.com/Raio-Core/DA/pulls)

[Wiki](https://github.com/Raio-Core/DA/wiki) · [All documents](https://github.com/Raio-Core/DA/wiki/All-Documents) · [Screenshots](https://raiocore.raioix.com/docs/gallery.html) · [Roadmap and open work](https://github.com/Raio-Core/DA/wiki/Roadmap-and-Open-Pull-Requests) · [Version history](https://github.com/Raio-Core/DA/wiki/Version-History) · [Changelog](https://github.com/Raio-Core/DA/wiki/Project-Changelog) · [Build guide](https://github.com/Raio-Core/DA/wiki/Guide-Compiling-on-Windows)

</div>

---

| [![Lower Brant seen from the overlook](https://raiocore.raioix.com/images/darkage/thumb/01_the_overlook.jpg)](https://raiocore.raioix.com/images/darkage/full/01_the_overlook.jpg) | [![White sand and clear water on the Widow Coast](https://raiocore.raioix.com/images/darkage/thumb/33_widow_sea.jpg)](https://raiocore.raioix.com/images/darkage/full/33_widow_sea.jpg) | [![The city of Kingshearth](https://raiocore.raioix.com/images/darkage/thumb/41_hearthcrown_city.jpg)](https://raiocore.raioix.com/images/darkage/full/41_hearthcrown_city.jpg) |
|---|---|---|
| The overlook, where every new player starts | The Widow Coast | Kingshearth, seat of the Hearthcrown |
| [![The Milky Way over the Sundered Reach](https://raiocore.raioix.com/images/darkage/thumb/57_stars_and_milky_way.jpg)](https://raiocore.raioix.com/images/darkage/full/57_stars_and_milky_way.jpg) | [![The market square of Lower Brant](https://raiocore.raioix.com/images/darkage/thumb/61_market_square.jpg)](https://raiocore.raioix.com/images/darkage/full/61_market_square.jpg) | [![The River Brant through oak woods](https://raiocore.raioix.com/images/darkage/thumb/31_river_brant.jpg)](https://raiocore.raioix.com/images/darkage/full/31_river_brant.jpg) |
| Stars that turn with the hour and season | Lower Brant market square | The River Brant |

*Screenshots from the development build. The map refresh, living sky and fishing shown here are in review as [pull requests 217 to 220](https://github.com/Raio-Core/DA/pulls) and not on `master` yet.*

## About

DarkAge is designed and led by Shane Bennett ([RaioCore Studio](https://raiocore.raioix.com)), using AI coding tools to build at this scale. It is a server-authoritative multiplayer game: the dedicated server owns every item, coin, hit and death, and clients only send requests.

- **No classes.** Seventeen skills grow by use. Gear decides your role; skill decides how well you use it.
- **Action combat with stamina.** Light and heavy attacks, blocking with a guard arc, timed parries with a riposte, posture breaks, a dodge window, downed players who can be helped up or finished off.
- **Risk you choose.** Safe, partial-loot and full-loot zones. Three Tether slots never drop. Killing people earns infamy and bounties. A seasonal rule changes PvP for everyone.
- **A world that runs without you.** Hundreds of simulated townspeople with needs, jobs, shops, farms, families, memories and rumours, who die for good. The simulation runs at four world hours to one real hour.
- **Player economy and society.** Regional markets, NPC shops paid purse to purse, town banks, parties, chat channels, guilds with territory and sieges.
- **The Sundered Reach.** 75 settlements and 94 roads across ten powers, with barrow dungeons, wildlife, Rootrot enemies, bosses and 53 places to discover.

The full design is in [Vision and Design Pillars](https://github.com/Raio-Core/DA/wiki/Vision-and-Design-Pillars).

## Status

| | On `master` (2026-12-23) |
|---|---|
| Game modules | 13 C++ modules |
| Automation tests | 571 under `DA.`; all passed in the last local run (2026-12-23, recorded on [#146](https://github.com/Raio-Core/DA/pull/146)) |
| World | Sundered Reach map data (75 settlements) and the `Lvl_Hollow` test arena |
| Admin tools | F10 panel and 81 `da` commands |
| Development build | Every open pull request combined: [893 of 893 tests passed](https://raiocore.raioix.com/docs/automated-tests.html) on 2026-12-24 |
| Open work | [Pull requests](https://github.com/Raio-Core/DA/pulls), listed by area in the [roadmap](https://github.com/Raio-Core/DA/wiki/Roadmap-and-Open-Pull-Requests) |

The game is in active development and is not yet released. Many [changelog](https://github.com/Raio-Core/DA/wiki/Project-Changelog) entries are marked "(unbuilt)", which means they were written before a local Unreal compile; the owner builds `master` on Windows and runs the tests after merges.

New work reaches `master` only when a pull request is merged, so the newest changes are on the [branches](https://github.com/Raio-Core/DA/branches).

## Systems

| Area | What is on `master` | Wiki page |
|---|---|---|
| Combat | GAS abilities, one server hit path, block, parry and riposte, posture, downed, revive, execute, respawn shrines, arrows, lock-on | [Combat](https://github.com/Raio-Core/DA/wiki/Combat) |
| Movement | Stamina, sprint and jump costs, dodge window | [Stamina, Sprint and Dodge](https://github.com/Raio-Core/DA/wiki/Stamina-Sprint-and-Dodge) |
| Skills | 17 use-based skills, skill cap with raise, lock and lower, power rating | [Skills and Progression](https://github.com/Raio-Core/DA/wiki/Skills-and-Progression) |
| Items | Shared item and recipe data, actor-free inventory, equipment and three Tether slots | [Items, Recipes and Inventory](https://github.com/Raio-Core/DA/wiki/Items-Recipes-and-Inventory) |
| Crafting | Gathering nodes, crafting stations, recipes tied to a station and a skill | [Gathering, Crafting and Quality](https://github.com/Raio-Core/DA/wiki/Gathering-Crafting-and-Quality) |
| Economy | Coin wallet, regional markets, NPC shops and haggling, town banks | [Regional Markets and Coin](https://github.com/Raio-Core/DA/wiki/Regional-Markets-and-Coin) |
| PvP and law | Zone risk tiers, death loot, infamy, bounties, seasonal rules | [Infamy and Bounties](https://github.com/Raio-Core/DA/wiki/Infamy-and-Bounties) |
| Society | Parties, chat channels, guilds, territory and sieges, the living chronicle | [Guild Territory and Sieges](https://github.com/Raio-Core/DA/wiki/Guild-Territory-and-Sieges) |
| Living world | NPC simulation, memory and rumour, farms and food sharing, town ledger and growth, jobs | [NPC Simulation](https://github.com/Raio-Core/DA/wiki/NPC-Simulation) |
| World | Time, sun, moon, seasons and weather, wildlife and horses, enemies and bosses, barrow dungeons, exploration | [World Map and Terrain](https://github.com/Raio-Core/DA/wiki/World-Map-and-Terrain) |
| Quests | Quests from NPC needs, paid from the asking NPC's purse | [Quests](https://github.com/Raio-Core/DA/wiki/Quests) |
| Building | One record for every structure, piece-by-piece drawing, towns that grow and shrink | [Building](https://github.com/Raio-Core/DA/wiki/Building) |
| UI and audio | Character, market, bounties, map, journal, chat, minimap, ambience and music | [UI, HUD and Minimap](https://github.com/Raio-Core/DA/wiki/UI-HUD-and-Minimap) |
| Saving | Atomic server checkpoints with world and player sections | [Server Persistence](https://github.com/Raio-Core/DA/wiki/Server-Persistence) |
| Admin | F10 panel, spawn, world, inspect, overlays, bans | [Admin Suite and Debugging](https://github.com/Raio-Core/DA/wiki/Admin-Suite-and-Debugging) |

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

Main public dependencies only; the full graph, with private dependencies, is in [Architecture and Modules](https://github.com/Raio-Core/DA/wiki/Architecture-and-Modules).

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

Then build the editor target and run the tests. The complete steps, including the PowerShell commands, are in [Compiling on Windows](https://github.com/Raio-Core/DA/wiki/Guide-Compiling-on-Windows) and the [Build and Test Guide](https://github.com/Raio-Core/DA/wiki/Build-and-Test-Guide). Two things to know:

- Run the automation tests with the filter `DA.` (with the dot). Plain `DA` also matches engine tests.
- Purchased asset packs are not in git. The game falls back to placeholder shapes where a pack is missing.

To host a dedicated server or join one, see [Dedicated Server](https://github.com/Raio-Core/DA/wiki/Guide-Dedicated-Server) and [Dedicated Server and Hosting](https://github.com/Raio-Core/DA/wiki/Dedicated-Server-and-Hosting).

## Documentation

Everything is in the **[wiki](https://github.com/Raio-Core/DA/wiki)**. Its pages are built from this repository, so they change through pull requests like code.

| Read this | For |
|---|---|
| [Wiki home](https://github.com/Raio-Core/DA/wiki) | One page per system, written from the code |
| [All documents](https://github.com/Raio-Core/DA/wiki/All-Documents) | The full index of design, technical and lore documents |
| [Vision and Design Pillars](https://github.com/Raio-Core/DA/wiki/Vision-and-Design-Pillars) | What the game is trying to be |
| [Technical design](https://github.com/Raio-Core/DA/wiki/All-Documents#technical-design-tdd) | How each system was planned |
| [Architecture decisions](https://github.com/Raio-Core/DA/wiki/ADR-Index) | The main technical choices and why |
| [Lore of the Sundered Reach](https://github.com/Raio-Core/DA/wiki/Lore-of-the-Sundered-Reach) | The peoples, places and history |
| [Changelog](https://github.com/Raio-Core/DA/wiki/Project-Changelog) | Every feature change |
| [Illustrated guide](https://raiocore.raioix.com/docs/index.html) | Pictures, news and player-facing guides on the RaioCore site |

## Contributing

Every change goes on its own branch and reaches `master` through a pull request. Gameplay rules live in server-side C++; Blueprints are for tuning only. Clients never create or move items. See [CONTRIBUTING.md](CONTRIBUTING.md) and [Contributing and Project Rules](https://github.com/Raio-Core/DA/wiki/Contributing-and-Project-Rules). To report a security problem, see [SECURITY.md](SECURITY.md).

## License

MIT. See [LICENSE](LICENSE).
