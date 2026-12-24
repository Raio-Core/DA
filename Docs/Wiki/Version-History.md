# Version History

This page records how `master` got to where it is: every pull request merged into it, grouped by day (UTC), plus the milestones before pull requests were used. For the detailed list of features see the [Changelog](https://github.com/Raio-Core/DA/blob/master/CHANGELOG.md). For work not yet merged see [Roadmap and Open Pull Requests](Roadmap-and-Open-Pull-Requests).

Snapshot: 2026-12-23. `master` is at [`0362bf4`](https://github.com/Raio-Core/DA/commit/0362bf4) (merge of #146, 2026-12-23 02:10 UTC), with 535 commits in its history. 100 pull requests have been merged: 98 straight into `master` and 2 into other branches (noted in the table).

## How versions are tracked

- **`master` is the only long-lived branch.** Every change is made on its own branch (`feature/…`, `fix/…`, `chore/…`, `docs/…`, `antigravity/…`) and reaches `master` through a pull request. See [Contributing and Project Rules](Contributing-and-Project-Rules).
- **The "last commit" time on the repository page is the last merge into `master`.** Branch pushes do not change it. When many branches are open and nothing has been merged for a while, the repository page looks quiet even though work is being pushed. The [branches page](https://github.com/Raio-Core/DA/branches) shows the newest pushes.
- **No release tags exist yet.** The version number in the changelog's last release is `0.1.0` (2026-10-10); everything since sits under `[Unreleased]`. `scripts/publish-release.ps1` stamps launcher builds as `0.2.<short commit>`, which is not a git tag.
- **Binary assets** (`.uasset`, `.umap`) are stored with Git LFS, so their history shows pointer changes only. Purchased asset packs are never committed.
- **CI** runs on every push to `master` and on pull requests ([CI and Automation](CI-and-Automation)). It lints the project, checks that binary assets are LFS pointers and checks C++ for known Unreal compile traps without compiling. A Windows build job runs only when a self-hosted Unreal runner is switched on; otherwise the real build and the `DA.` tests run on the owner's Windows PC ([Build and Test Guide](Build-and-Test-Guide)).

## Milestones

| Date | Milestone |
|---|---|
| 2026-10-10 | Project created from the Unreal template: `DA` and `DACharacters` modules, Enhanced Input, first documentation set. Changelog release `0.1.0`. |
| 2026-12-16 | Upgrade to Unreal Engine 5.9. Server and client targets, replicated player character, `DAGameplay` with GAS and server-authoritative melee. Binary assets moved to Git LFS. Pull request [#7](https://github.com/Raio-Core/DA/pull/7). |
| 2026-12-17 | Server systems foundation: items, recipes and inventory, stamina, equipment and Tether slots, NPC simulation (`DASimulation`), regional markets, zone risk and death loot, infamy and bounties, NPC memory and rumour, server persistence, guild territory and sieges. Merged as one combined commit. Then livelihoods, world content, UI map and integration merges. |
| 2026-12-19 | NPC bodies, wildlife, world names, lore enemies, NPC work shifts and shops. |
| 2026-12-20 | Skills, seasonal PvP, chat, parties, minimap, first playable loop, farms, NPC market trading, the admin suite (#45–#61), combat system stages 1.1–1.5, town bank, world populator, day/night and weather driver, launcher and hosting scripts. Some of these were merged directly from branches without a pull request. |
| 2026-12-21 | Pre-build CI check, power rating with combat skill, one-year world test, NPC food economy fixes, town ledger, shared world clock, combat hit path, lore kills and standing, UI finish. |
| 2026-12-22 | Building records and pieces (`DABuilding`), economy dashboard, durability, bank end to end, consumables, accessibility, death summary, starting town and world map, dressed Sundered Reach, downed revive and execute, barrow dungeon kit, parry stagger, audio ambience and music, horses and animals, boss posture, town plots, character looks, dedicated server packaging, crafting icons. |
| 2026-12-23 (UTC) | Exploration discoveries, enemy bodies, living chronicle, barrow chests and bells, tavern dice and dowsing, Hollow loop polish, editor scripts run on master, horse coats. |

## Every merged pull request

### 2026-12-23 (21 merged)

| PR | Title |
|---|---|
| [#146](https://github.com/Raio-Core/DA/pull/146) | Add horse coat materials from build_horse_coats.py |
| [#145](https://github.com/Raio-Core/DA/pull/145) | Rebuild Lvl_Hollow and place barrow chests & bells in Lvl_SunderedReach |
| [#144](https://github.com/Raio-Core/DA/pull/144) | Fix hold hen-pen survival in 1-year world test (2 farmers per hold) |
| [#143](https://github.com/Raio-Core/DA/pull/143) | Barrow gates: a party's way into its own dungeon and back. Merged into `feature/barrow-dungeon-kit` after that branch had reached `master`, so it is **not on master**; the gate is carried on in [#150](https://github.com/Raio-Core/DA/pull/150). |
| [#142](https://github.com/Raio-Core/DA/pull/142) | Parry stagger and riposte |
| [#139](https://github.com/Raio-Core/DA/pull/139) | Barrow dungeon kit: chambers, crypts, corridors and stairs |
| [#137](https://github.com/Raio-Core/DA/pull/137) | Icons for crafting materials, foods, salves and recipes |
| [#136](https://github.com/Raio-Core/DA/pull/136) | Package and smoke-test the dedicated server |
| [#121](https://github.com/Raio-Core/DA/pull/121) | Character creation: homelands, looks and saving |
| [#120](https://github.com/Raio-Core/DA/pull/120) | Give the lore enemies bodies, clothes and weapons (unbuilt) |
| [#119](https://github.com/Raio-Core/DA/pull/119) | Living towns: towns raise, board up and lose buildings |
| [#118](https://github.com/Raio-Core/DA/pull/118) | Exploration: 53 places to find, riddles, collections and a journal |
| [#115](https://github.com/Raio-Core/DA/pull/115) | Keep settlement hens alive through the year |
| [#114](https://github.com/Raio-Core/DA/pull/114) | Wild horse herds and town animals |
| [#113](https://github.com/Raio-Core/DA/pull/113) | Boss posture and heavy enemy attacks (unbuilt) |
| [#112](https://github.com/Raio-Core/DA/pull/112) | Ambience and music by place, time, weather and fights |
| [#94](https://github.com/Raio-Core/DA/pull/94) | polish(level): Lvl_Hollow script with a working village (unbuilt) |
| [#88](https://github.com/Raio-Core/DA/pull/88) | feat(world): tavern dice, haggling, bandaging and dowsing by skill (unbuilt) |
| [#84](https://github.com/Raio-Core/DA/pull/84) | feat(world): barrow chests and buried bells that give goods, not coin (unbuilt) |
| [#83](https://github.com/Raio-Core/DA/pull/83) | feat(dnd): skill-based d20 checks shared by chests, haggling and healing (unbuilt) |
| [#82](https://github.com/Raio-Core/DA/pull/82) | feat(chronicle): NPCs remember and talk about what players did (unbuilt) |

### 2026-12-22 (32 merged)

| PR | Title |
|---|---|
| [#140](https://github.com/Raio-Core/DA/pull/140) | Apply PR #111 world terrain + PR #122 starting town to Lvl_SunderedReach |
| [#138](https://github.com/Raio-Core/DA/pull/138) | First-hour guide: next step on the HUD, hints from townspeople. Merged into `feature/character-looks`, which reached `master` with [#121](https://github.com/Raio-Core/DA/pull/121). |
| [#134](https://github.com/Raio-Core/DA/pull/134) | Draw buildings piece by piece and send them to every player |
| [#133](https://github.com/Raio-Core/DA/pull/133) | feat(combat): death summary (lost items, remains location) and respawn choice |
| [#132](https://github.com/Raio-Core/DA/pull/132) | feat(items): server-authoritative consumables (food buffs, potions, bandages) |
| [#131](https://github.com/Raio-Core/DA/pull/131) | fix(world): ensure DirectionalLight is Movable before rotating sun/moon |
| [#130](https://github.com/Raio-Core/DA/pull/130) | feat(items): gear durability, condition tiers, and server repair |
| [#129](https://github.com/Raio-Core/DA/pull/129) | feat(ui): accessibility settings, colour-blind zone palettes, subtitles, and text scale |
| [#128](https://github.com/Raio-Core/DA/pull/128) | feat(bank): wire bank vault interaction, replication callbacks, and end-to-end tests |
| [#127](https://github.com/Raio-Core/DA/pull/127) | feat(economy): hourly economy dashboard, coin supply ledger, and da economy command |
| [#126](https://github.com/Raio-Core/DA/pull/126) | chore(render): disable path tracing and hardware ray tracing for play |
| [#125](https://github.com/Raio-Core/DA/pull/125) | fix(world): zone risk volumes, quiet wildlife fallback, and market NPC facing |
| [#116](https://github.com/Raio-Core/DA/pull/116) | Dressed Sundered Reach becomes the main map (unbuilt) |
| [#110](https://github.com/Raio-Core/DA/pull/110) | Revive and execute downed players |
| [#109](https://github.com/Raio-Core/DA/pull/109) | Building record for player and NPC structures |
| [#108](https://github.com/Raio-Core/DA/pull/108) | feat(dice): curved 3d88 (264-scale) bell-curve skill & craft engine |
| [#107](https://github.com/Raio-Core/DA/pull/107) | feat(crafting): monster trophy catalysts and outlaw salvage |
| [#106](https://github.com/Raio-Core/DA/pull/106) | feat(world,crafting): Fable-style renown/titles and D20 craft quality |
| [#105](https://github.com/Raio-Core/DA/pull/105) | One hit path for combat: guard, parry and posture work against enemies (unbuilt) |
| [#104](https://github.com/Raio-Core/DA/pull/104) | Finish quest log, job board, hirelings and settings screens; fix screen keys; UI polish (unbuilt) |
| [#103](https://github.com/Raio-Core/DA/pull/103) | Hunt quests target nearby enemies; outlaw and Rootrot kills earn faction standing |
| [#102](https://github.com/Raio-Core/DA/pull/102) | One clock for the sky and NPCs: NPCs work in daylight |
| [#101](https://github.com/Raio-Core/DA/pull/101) | Living towns stage 1: town ledger |
| [#100](https://github.com/Raio-Core/DA/pull/100) | NPC food economy: a year with nobody starving (stacked on #78, unbuilt) |
| [#96](https://github.com/Raio-Core/DA/pull/96) | polish(quests,ai): richer NPC dialogue and enemy telegraph/death audio hooks (unbuilt) |
| [#93](https://github.com/Raio-Core/DA/pull/93) | polish(movement): crouch/air tuning, vault montage hooks, and sprint FOV (unbuilt) |
| [#81](https://github.com/Raio-Core/DA/pull/81) | fix(world): populate crafting stations, gather nodes, merchants, settlements, and 8km map bounds |
| [#78](https://github.com/Raio-Core/DA/pull/78) | One-year world survival test (survival checks report-only) |
| [#77](https://github.com/Raio-Core/DA/pull/77) | CI: fast pre-build check for MSVC-only compile errors |
| [#76](https://github.com/Raio-Core/DA/pull/76) | WIP: Admin extras ported from #50 (views, rule commands, prefabs; unbuilt) |
| [#75](https://github.com/Raio-Core/DA/pull/75) | Rate players by combat skill as well as gear |
| [#66](https://github.com/Raio-Core/DA/pull/66) | CI: move actions/checkout to v7 |

### 2026-12-20 (23 merged)

| PR | Title |
|---|---|
| [#65](https://github.com/Raio-Core/DA/pull/65) | Party chat: let /p reach the speaker's party (unbuilt) |
| [#62](https://github.com/Raio-Core/DA/pull/62) | Give crafters in old saves their starting materials (on #55, unbuilt) |
| [#61](https://github.com/Raio-Core/DA/pull/61) | Admin playtest fixes: inspect names, crowded overlay labels, ban and kick reasons (on #57, unbuilt) |
| [#57](https://github.com/Raio-Core/DA/pull/57) | Admin suite 8: saved roles, bans and mutes |
| [#56](https://github.com/Raio-Core/DA/pull/56) | Admin suite 7: bookmarks, test states, block-out props (unbuilt, on #54) |
| [#54](https://github.com/Raio-Core/DA/pull/54) | Admin suite 6: inspect and npcset (unbuilt, on #53) |
| [#53](https://github.com/Raio-Core/DA/pull/53) | Admin suite 5: debug overlays (unbuilt, on #52) |
| [#52](https://github.com/Raio-Core/DA/pull/52) | Admin suite 4: F10 admin panel (unbuilt, on #51) |
| [#51](https://github.com/Raio-Core/DA/pull/51) | Admin suite 3: spawning, NPCs, standing, quests (unbuilt, on #49) |
| [#49](https://github.com/Raio-Core/DA/pull/49) | Admin suite 2: time, weather and sim commands (unbuilt, on #45) |
| [#48](https://github.com/Raio-Core/DA/pull/48) | Minimap: live ground view, hide dead markers, calm-animal colour (stacked on #47, unbuilt) |
| [#47](https://github.com/Raio-Core/DA/pull/47) | Add a movable, resizable minimap to the HUD |
| [#45](https://github.com/Raio-Core/DA/pull/45) | Admin suite 1: server admin commands, roles, console (unbuilt) |
| [#44](https://github.com/Raio-Core/DA/pull/44) | Parties and grouping: invites, no friendly fire, shared credit, party frame (unbuilt) |
| [#43](https://github.com/Raio-Core/DA/pull/43) | First playable loop: gather, craft, sell, fight, die and lose something |
| [#42](https://github.com/Raio-Core/DA/pull/42) | NPCs trade for their needs on the regional markets |
| [#41](https://github.com/Raio-Core/DA/pull/41) | In-game chat: server-routed channels and a chat box |
| [#40](https://github.com/Raio-Core/DA/pull/40) | NPC farms and animal pens (fields, household plots, chickens, pigs, goats; unbuilt) |
| [#38](https://github.com/Raio-Core/DA/pull/38) | NPCs glance at and greet players |
| [#37](https://github.com/Raio-Core/DA/pull/37) | Add classless, use-based skill progression |
| [#36](https://github.com/Raio-Core/DA/pull/36) | Seasonal PvP rule on a UTC calendar (infamy, loot, PvP damage) |
| [#35](https://github.com/Raio-Core/DA/pull/35) | Save bounty coin and infamy across restarts; keep unsaved players out of bounty coin |
| [#33](https://github.com/Raio-Core/DA/pull/33) | Guild coin: only players whose save is kept can deposit or withdraw |

### 2026-12-19 (15 merged)

| PR | Title |
|---|---|
| [#64](https://github.com/Raio-Core/DA/pull/64) | Fix the NewCentre and SetMinLOD build warnings |
| [#63](https://github.com/Raio-Core/DA/pull/63) | Docs: step-by-step guide to compiling on Windows |
| [#60](https://github.com/Raio-Core/DA/pull/60) | Show faction and region names from World.json instead of IDs (unbuilt) |
| [#59](https://github.com/Raio-Core/DA/pull/59) | NPC shopkeepers with a trade section in the talk window (on #55, unbuilt) |
| [#58](https://github.com/Raio-Core/DA/pull/58) | Lore enemies and bosses, placeable from the spawn region dropdown (on #31, unbuilt) |
| [#55](https://github.com/Raio-Core/DA/pull/55) | NPCs work daily shifts; crafters start with materials |
| [#46](https://github.com/Raio-Core/DA/pull/46) | NPC work loops and tools at their job spot |
| [#32](https://github.com/Raio-Core/DA/pull/32) | Smooth NPC and animal motion, varied NPC gaits |
| [#31](https://github.com/Raio-Core/DA/pull/31) | Wildlife: pack animals with C++ animation, ambient crows, hunting grounds |
| [#30](https://github.com/Raio-Core/DA/pull/30) | NPC bodies: faces, C++ walk/idle animation, crowd performance options |
| [#29](https://github.com/Raio-Core/DA/pull/29) | Dress NPCs by faction and trade from purchased pack clothes |
| [#28](https://github.com/Raio-Core/DA/pull/28) | Show NPC names over their heads and open the talk window on E |
| [#27](https://github.com/Raio-Core/DA/pull/27) | Walk NPC bodies between home, work, market and strolls |
| [#26](https://github.com/Raio-Core/DA/pull/26) | Show simulated NPCs as bodies standing in the world |
| [#2](https://github.com/Raio-Core/DA/pull/2) | chore(github-actions): bump actions/setup-node from 4 to 7 |

### 2026-12-18 (2 merged)

| PR | Title |
|---|---|
| [#24](https://github.com/Raio-Core/DA/pull/24) | World content import: names, items, factions (unbuilt) |
| [#23](https://github.com/Raio-Core/DA/pull/23) | Weapons, hunting, jobs, hirelings and faction battles (unbuilt) |

### 2026-12-17 (7 merged)

| PR | Title |
|---|---|
| [#22](https://github.com/Raio-Core/DA/pull/22) | Add enemies, spawn regions and a boss (DAEncounters, unbuilt) |
| [#21](https://github.com/Raio-Core/DA/pull/21) | Add world clock, sky, seeded weather and NPC names (unbuilt) |
| [#20](https://github.com/Raio-Core/DA/pull/20) | feat(ui): map screen (M), market on B, compass, UI theme |
| [#19](https://github.com/Raio-Core/DA/pull/19) | feat(ui): inventory, equipment, market and bounty screens (DAUI module, unbuilt) |
| [#10](https://github.com/Raio-Core/DA/pull/10) | Stamina costs, regen and dodge for action combat |
| [#9](https://github.com/Raio-Core/DA/pull/9) | feat(gameplay): shared item, recipe and inventory foundation |
| [#7](https://github.com/Raio-Core/DA/pull/7) | Fix repo foundation and start multiplayer slice on UE 5.9 |

## Related pages

- [Roadmap and Open Pull Requests](Roadmap-and-Open-Pull-Requests)
- [Architecture and Modules](Architecture-and-Modules)
- [Home](Home)
