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

[Wiki](https://github.com/Raio-Core/DA/wiki) · [All documents](https://github.com/Raio-Core/DA/wiki/All-Documents) · [Screenshots](https://raiocore.raioix.com/docs/gallery.html) · [Roadmap](https://github.com/Raio-Core/DA/wiki/Roadmap) · [Version history](https://github.com/Raio-Core/DA/wiki/Version-History) · [Changelog](https://github.com/Raio-Core/DA/wiki/Project-Changelog) · [Build guide](https://github.com/Raio-Core/DA/wiki/Guide-Compiling-on-Windows)

</div>

---

| [![Lower Brant seen from the overlook](https://raiocore.raioix.com/images/darkage/thumb/01_the_overlook.jpg)](https://raiocore.raioix.com/images/darkage/full/01_the_overlook.jpg) | [![White sand and clear water on the Widow Coast](https://raiocore.raioix.com/images/darkage/thumb/33_widow_sea.jpg)](https://raiocore.raioix.com/images/darkage/full/33_widow_sea.jpg) | [![The city of Kingshearth](https://raiocore.raioix.com/images/darkage/thumb/41_hearthcrown_city.jpg)](https://raiocore.raioix.com/images/darkage/full/41_hearthcrown_city.jpg) |
|---|---|---|
| The overlook, where every new player starts | The Widow Coast | Kingshearth, seat of the Hearthcrown |
| [![The Milky Way over the Sundered Reach](https://raiocore.raioix.com/images/darkage/thumb/57_stars_and_milky_way.jpg)](https://raiocore.raioix.com/images/darkage/full/57_stars_and_milky_way.jpg) | [![The market square of Lower Brant](https://raiocore.raioix.com/images/darkage/thumb/61_market_square.jpg)](https://raiocore.raioix.com/images/darkage/full/61_market_square.jpg) | [![The River Brant through oak woods](https://raiocore.raioix.com/images/darkage/thumb/31_river_brant.jpg)](https://raiocore.raioix.com/images/darkage/full/31_river_brant.jpg) |
| Stars that turn with the hour and season | Lower Brant market square | The River Brant |

*Screenshots from the development build.*

## About

DarkAge is designed and led by Shane Bennett ([RaioCore Studio](https://raiocore.raioix.com)), using AI coding tools to build at this scale. It is a server-authoritative multiplayer game: the dedicated server owns every item, coin, hit and death, and clients only send requests.

- **No classes.** Twenty-two skills grow by use, with no cap. Gear decides your role; skill decides how well you use it.
- **Action combat with stamina.** Light and heavy attacks, blocking with a guard arc, timed parries with a riposte, posture breaks, a dodge window, downed players who can be helped up or finished off.
- **Risk you choose.** Safe, partial-loot and full-loot zones. Three Tether slots never drop. Killing people earns infamy and bounties. A seasonal rule changes PvP for everyone.
- **A law that remembers.** Witnesses, crime kinds, jail and prison served online, pickpocketing, escapes and the underworld, renown and titles with each power.
- **A world that runs without you.** Hundreds of simulated townspeople with needs, jobs, shops, farms, families, memories and rumours, who die for good. The simulation runs at four world hours to one real hour.
- **Player economy and society.** Regional markets, player market stalls, NPC shops paid purse to purse, town banks, crafted gear with maker's marks and quality, player building, parties, chat channels, guilds with keeps, territory and sieges.
- **The Sundered Reach.** 75 settlements and 94 roads across ten powers, with barrow dungeons, wildlife, Rootrot enemies, bosses and 53 places to discover.

The full design is in [Vision and Design Pillars](https://github.com/Raio-Core/DA/wiki/Vision-and-Design-Pillars).

## Status

| | On `master` (2026-12-29) |
|---|---|
| Game modules | 13 C++ modules |
| Automation tests | Last reported run: 895 of 895 `DA.` tests passed (2026-12-28, on [#225](https://github.com/Raio-Core/DA/pull/225)'s build) |
| World | Time, sun, moon, seasons, living sky and weather that affects players, water and swimming, wildlife and horses, enemies and bosses, barrow dungeons, hideouts and warrens, exploration | [World Map and Terrain](https://github.com/Raio-Core/DA/wiki/World-Map-and-Terrain) |
| Admin tools | F10 panel and the `da` commands |
| Open work | [Roadmap](https://github.com/Raio-Core/DA/wiki/Roadmap) |

The game is in active development and is not yet released. On 2026-12-24 [#221](https://github.com/Raio-Core/DA/pull/221) brought every open pull request onto `master` in one merge that was built on Windows and passed all 893 tests at the time. It has not yet been tried as a packaged dedicated server with several players. The [roadmap](https://github.com/Raio-Core/DA/wiki/Roadmap) lists known bugs, editor steps still to do on the PC, and open work.

## Systems

| Area | What is on `master` | Wiki page |
|---|---|---|
| Combat | GAS abilities, one server hit path, blocking with stamina and shield wear, parry and riposte, posture, damage types and resistances, hit feedback, downed, revive, execute, death replay, respawn shrines, arrows, lock-on | [Combat](https://github.com/Raio-Core/DA/wiki/Combat) |
| Movement | Stamina, sprint and jump costs, dodge roll with i-frames and armour scaling | [Stamina, Sprint and Dodge](https://github.com/Raio-Core/DA/wiki/Stamina-Sprint-and-Dodge) |
| Skills | 22 use-based skills with no cap (gains shrink past 100), power rating | [Skills and Progression](https://github.com/Raio-Core/DA/wiki/Skills-and-Progression) |
| Items | Shared item and recipe data, actor-free inventory, equipment and three Tether slots, item wear and repair, usable food and salves, saved worn gear | [Items, Recipes and Inventory](https://github.com/Raio-Core/DA/wiki/Items-Recipes-and-Inventory) |
| Crafting | Gathering nodes, fishing, crafting stations and screen, d20 quality that changes stats and price, maker's marks | [Gathering, Crafting and Quality](https://github.com/Raio-Core/DA/wiki/Gathering-Crafting-and-Quality) |
| Economy | Coin wallet, regional markets, player market stalls, NPC shops and haggling, town banks (saved), trade hearsay and survey maps | [Regional Markets and Coin](https://github.com/Raio-Core/DA/wiki/Regional-Markets-and-Coin) |
| PvP and law | Zone risk tiers, death loot, infamy, bounties, seasonal rules, witness law, crime kinds, jail and prison, pickpocketing, escapes, arrest, renown, forensics and tracking | [Justice, Jail and Prison](https://github.com/Raio-Core/DA/wiki/Justice-Jail-and-Prison) |
| Society | Parties and party commands, chat channels, guilds of up to 200, keeps, territory, daily sieges and region taxes, the living chronicle | [Guild Territory and Sieges](https://github.com/Raio-Core/DA/wiki/Guild-Territory-and-Sieges) |
| Living world | NPC simulation with daily routines, memory and rumour, farms, food sharing, iron seams and woodlots, NPCs building houses, town ledger and growth, village health tells, public works and sabotage, jobs | [NPC Simulation](https://github.com/Raio-Core/DA/wiki/NPC-Simulation) |
| World | Time, sun, moon, seasons, living sky and weather that affects players, water and swimming, wildlife and horses, enemies and bosses, barrow dungeons, hideouts and warrens, exploration | [World Map and Terrain](https://github.com/Raio-Core/DA/wiki/World-Map-and-Terrain) |
| Quests | Quests from NPC needs, paid from the asking NPC's purse, hunts near the town, escorts, first-hour guide and hints | [Quests](https://github.com/Raio-Core/DA/wiki/Quests) |
| Building | One record for every structure, player building piece by piece with upkeep, NPCs building their own houses, towns that grow and shrink | [Building](https://github.com/Raio-Core/DA/wiki/Building) |
| UI and audio | HUD with vitality orb and action dock, character, crafting, market, stalls, bounties, map, journal, chat, minimap, graphics presets, accessibility, ambience, music states, combat sounds | [UI, HUD and Minimap](https://github.com/Raio-Core/DA/wiki/UI-HUD-and-Minimap) |
| Saving | Atomic server checkpoints with world and player sections | [Server Persistence](https://github.com/Raio-Core/DA/wiki/Server-Persistence) |
| Admin | F10 panel, spawn, world, inspect, overlays, bans and mutes | [Admin Suite and Debugging](https://github.com/Raio-Core/DA/wiki/Admin-Suite-and-Debugging) |
| Performance | Server budgets, `stat DAServer`, NPC steps spread over frames, sleeping far actors, enemies spawned on approach, VRAM limits for 8 GB cards | [Server Performance and Budgets](https://github.com/Raio-Core/DA/wiki/Server-Performance-and-Budgets) |
| Art | Placeholder swaps to pack meshes, living stations, spent-state art, screenshot tour | [Placeholder and Living Art](https://github.com/Raio-Core/DA/wiki/Placeholder-and-Living-Art) |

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
| `DAGameplay` | Runtime | GAS, combat, items, inventory, equipment, skills, wallet, markets, bank, zone risk, infamy and justice, forensics, seasons, guilds, parties, chat, treasure sites, placeholder art, performance, anti-cheat stubs, persistence |
| `DASimulation` | Runtime | NPC records and needs, the 4:1 world clock, weather, memory and rumour, naming, NPC bodies, chronicle |
| `DAEncounters` | Runtime | Enemies, bosses, spawn regions, wildlife, barrow dungeons, hideouts and warrens |
| `DAQuests` | Runtime | Quest generation, board, dialogue, turn-in |
| `DABuilding` | Runtime | Structure records, plots, pieces and their drawing |
| `DALivelihoods` | Runtime | Shops, market stalls, farms, town ledger and growth, village health, public works, hearsay and survey maps, renown, weather effects, guide, jobs, hirelings, faction battles |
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
