# DarkAge Wiki

**DarkAge (DA)** is an original medieval online role-playing game built in Unreal Engine 5.9 and C++20. Players have no classes: skills grow with use and gear decides your role. Combat is action-based with stamina. The world runs without players: hundreds of simulated townspeople work, trade, farm, remember what you did and die for good. The server decides everything that matters; clients only ask.

The system pages below are written from the code on `master`. The design, technical and lore documents are here too, listed in [All Documents](All-Documents). Everything is published from [`Docs/`](https://github.com/Raio-Core/DA/tree/master/Docs) on each merge, so changes go through pull requests like code.

## At a glance (master, 2026-12-23)

| | |
|---|---|
| Engine | Unreal Engine 5.9, C++20, Gameplay Ability System, StateTree |
| Game modules | 13 C++ modules under `Source/` ([Architecture and Modules](Architecture-and-Modules)) |
| Automation tests | 571 `DA.` tests; all passed in the last local run on 2026-12-23 (run with the filter `DA.`, with the dot) |
| World | The Sundered Reach: 75 settlements and 94 roads in the site data, plus the `Lvl_Hollow` test arena |
| Skills | 17 use-based skill presets, no classes or character level |
| Admin tools | 81 `da` admin commands and the F10 admin panel |
| Saving | 17 world sections and 7 player sections in the server save |
| Development build | Every open pull request combined: [893 of 893 tests passed](https://raiocore.raioix.com/docs/automated-tests.html) on 2026-12-24 |
| Open work | [Roadmap and Open Pull Requests](Roadmap-and-Open-Pull-Requests) |

## Start here

- [Vision and Design Pillars](Vision-and-Design-Pillars): what DarkAge is trying to be, and which older documents are out of date.
- [First Playable Loop](First-Playable-Loop): what a player can do end to end on `master` today.
- [Architecture and Modules](Architecture-and-Modules): the 13 modules, their dependencies and settings.
- [Build and Test Guide](Build-and-Test-Guide): building on Windows and running the tests.
- [Contributing and Project Rules](Contributing-and-Project-Rules): how changes are made.

## Game systems

**Character and combat**
- [Combat](Combat): GAS, the server hit path, blocking, parry, posture, downed, revive, execute, respawn
- [Stamina, Sprint and Dodge](Stamina-Sprint-and-Dodge)
- [Skills and Progression](Skills-and-Progression): use-based skills, caps, power rating
- [Dice and Checks](Dice-and-Checks): d20 rolls, world checks, tavern dice
- [Character Creation](Character-Creation)

**Items and economy**
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Equipment and Tether Slots](Equipment-and-Tether-Slots)
- [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)
- [Town Bank](Town-Bank)
- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [NPC Shops and Haggling](NPC-Shops-and-Haggling)

**Risk, law and society**
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Infamy and Bounties](Infamy-and-Bounties)
- [Seasonal PvP Rules](Seasonal-PvP-Rules)
- [Guild Territory and Sieges](Guild-Territory-and-Sieges)
- [Parties and Chat](Parties-and-Chat)
- [Living Chronicle](Living-Chronicle)

**The living world**
- [NPC Simulation](NPC-Simulation)
- [NPC Memory, Rumour and Family](NPC-Memory-Rumour-and-Family)
- [NPC Bodies and Animation](NPC-Bodies-and-Animation)
- [Farms and Food](Farms-and-Food)
- [Living Towns](Living-Towns)
- [Livelihoods and Jobs](Livelihoods-and-Jobs)
- [One-Year World Test](One-Year-World-Test)

**World and content**
- [World and Lore](World-and-Lore)
- [World Map and Terrain](World-Map-and-Terrain)
- [World Time and Weather](World-Time-and-Weather)
- [Wildlife and Animals](Wildlife-and-Animals)
- [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)
- [Barrow Dungeons and Treasure](Barrow-Dungeons-and-Treasure)
- [Exploration and Discoveries](Exploration-and-Discoveries)
- [Quests](Quests)
- [Building](Building)
- [First-Hour Guide](First-Hour-Guide)

## Engine, server and tools

- [Networking and Server Authority](Networking-and-Server-Authority)
- [Server Persistence](Server-Persistence)
- [UI, HUD and Minimap](UI-HUD-and-Minimap)
- [Audio](Audio)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- [Dedicated Server and Hosting](Dedicated-Server-and-Hosting)
- [Editor Scripts and Tools](Editor-Scripts-and-Tools)
- [CI and Automation](CI-and-Automation)

## Project

- [Roadmap and Open Pull Requests](Roadmap-and-Open-Pull-Requests)
- [Version History](Version-History)
- [Changelog](Project-Changelog)
- [All documents: guides, game design, technical design, decisions and lore](All-Documents)
- [Screenshots and illustrated guides](https://raiocore.raioix.com/docs/index.html) on the RaioCore site

## A note on status

Many changelog entries say "(unbuilt)". That means the change was written before a local Unreal compile. The owner builds `master` on Windows and runs the `DA.` tests after merges. Pages describe what the code does; where a feature is written but not yet connected to the game, its page says so under "Known gaps".
