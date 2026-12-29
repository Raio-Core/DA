# Version History

This page records how `master` got to where it is: every pull request merged into it, grouped by day (UTC), plus the milestones before pull requests were used. For the detailed list of features see the [Changelog](https://github.com/Raio-Core/DA/blob/master/CHANGELOG.md). For work not yet merged see [Roadmap](Roadmap).

Snapshot: 2026-12-29. `master` is at [`ceb524d`](https://github.com/Raio-Core/DA/commit/ceb524d) (merge of #227, 2026-12-28 05:48 UTC). Since the last snapshot (2026-12-23, `0362bf4`), #201 refreshed the documents, #221 brought in every open pull request at once (86 pull requests landed on 2026-12-24 in all), and five more have merged since. The last stated test run, on #225's build, passed 895 of 895 `DA.` tests. No pull requests were open when #221 merged; the open ones now are listed on [GitHub](https://github.com/Raio-Core/DA/pulls).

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
| 2026-12-23 | Exploration discoveries, enemy bodies, living chronicle, barrow chests and bells, tavern dice and dowsing, Hollow loop polish, editor scripts run on master, horse coats. |
| 2026-12-24 | Documents refreshed (#201). #221 brings every open pull request onto `master` in one built merge: justice (witness law, crime kinds, jail and prison, pickpocketing, escapes, prison sites, arrest), village tells, public works and sabotage, forensics and Tracking, trade hearsay and survey maps, escort quests, player and NPC building, guild keeps, market stalls, maker's marks and quality, crafting screen, uncapped mastery, blocking, dodge roll, hit feedback, damage types, death replay, dungeons (barrow dead, hideouts, warrens, lockout), weather effects, fishing, living sky, World Partition, performance pass, server budgets and NPC step slicing, placeholder and living art, world refresh. 893 of 893 tests pass. |
| 2026-12-27 | Heir rule aligned across the death design documents (#222). |
| 2026-12-28 | New HUD and window chrome (#224); VRAM and streaming budgets for 8 GB cards (#225 to #227). 895 of 895 tests pass. |

## Every merged pull request

### 2026-12-28 (4 merged)

| PR | Title |
|---|---|
| [#227](https://github.com/Raio-Core/DA/pull/227) | fix(config): keep only ECVF_Scalability CVars in DefaultScalability.ini |
| [#226](https://github.com/Raio-Core/DA/pull/226) | perf(vram): DeviceProfile TextureGroup caps, scatter streaming distance, and VSM/Nanite limits |
| [#225](https://github.com/Raio-Core/DA/pull/225) | Optimize 8 GB GPU VRAM budgets, VSM page caps, mesh streaming, and 3D pack texture caps |
| [#224](https://github.com/Raio-Core/DA/pull/224) | Upgrade starter RPG UI kit into professional DarkAge HUD & window chrome |

### 2026-12-27 (1 merged)

| PR | Title |
|---|---|
| [#222](https://github.com/Raio-Core/DA/pull/222) | Heir keeps study branches less the top rank: align TDD 20, 21 and 23 (docs only) |

### 2026-12-24 (47 merged, 39 more on master through #221)

[#221](https://github.com/Raio-Core/DA/pull/221) combined every open pull request (#67 to #220) into one branch, built it on Windows (893 of 893 `DA.` tests passed) and merged it at 21:01 UTC as commit [`73c8a00`](https://github.com/Raio-Core/DA/commit/73c8a00). GitHub marked each pull request that targeted `master` as merged at the same moment. Stacked pull requests, which targeted another feature branch, were closed a few minutes later because their commits were already on `master`; they are listed in the second table.

| PR | Title |
|---|---|
| [#221](https://github.com/Raio-Core/DA/pull/221) | Merge all open pull requests (#67 to #220) into master |
| [#217](https://github.com/Raio-Core/DA/pull/217) | Refresh the Sundered Reach: water, shores, forests, ruins, farms and cities |
| [#213](https://github.com/Raio-Core/DA/pull/213) | NPC iron seams and woodlots so smiths forge tools without players |
| [#209](https://github.com/Raio-Core/DA/pull/209) | Server budgets, DAServer stat scopes and a DA.Perf stress test (unbuilt) |
| [#207](https://github.com/Raio-Core/DA/pull/207) | Guilds keep their coin: no disband while the treasury holds any (unbuilt) |
| [#206](https://github.com/Raio-Core/DA/pull/206) | Server edge cases: hiring range, market seams, farm saves, level gates, lock-on (unbuilt) |
| [#205](https://github.com/Raio-Core/DA/pull/205) | Admin tools: no empty-name matches, clear overlays on demotion (unbuilt) |
| [#203](https://github.com/Raio-Core/DA/pull/203) | UI polish: cursor stays for open windows, real region names, party chat commands (unbuilt) |
| [#202](https://github.com/Raio-Core/DA/pull/202) | Enemies turn on archers and reset when hit while leashing (unbuilt) |
| [#201](https://github.com/Raio-Core/DA/pull/201) | Rewrite the wiki, README and changelog from master; fix the wiki publishing workflow |
| [#200](https://github.com/Raio-Core/DA/pull/200) | Save chat ignore lists and make admin mutes stop chat (unbuilt) |
| [#199](https://github.com/Raio-Core/DA/pull/199) | Death as currency: Shade, Scars, novice shield and the loop of loops (docs only, unbuilt) |
| [#195](https://github.com/Raio-Core/DA/pull/195) | Long-tail progression and persistence: study, heirs and what the world keeps (docs only, unbuilt) |
| [#194](https://github.com/Raio-Core/DA/pull/194) | Screenshot tour: pictures of every town, station and node |
| [#193](https://github.com/Raio-Core/DA/pull/193) | Forever-game design: loops, permadeath, scaling and eras (docs only, unbuilt) |
| [#192](https://github.com/Raio-Core/DA/pull/192) | Player authority: economy, governance and lasting decisions, design only (unbuilt) |
| [#190](https://github.com/Raio-Core/DA/pull/190) | Anti-cheat design and server stubs (unbuilt) |
| [#186](https://github.com/Raio-Core/DA/pull/186) | Placeholder art: pack meshes for every engine shape, with a picker script (unbuilt) |
| [#185](https://github.com/Raio-Core/DA/pull/185) | Graphics presets, first-start detection and upscaling (unbuilt) |
| [#184](https://github.com/Raio-Core/DA/pull/184) | First-time hints and loop guidance from townspeople (unbuilt) |
| [#182](https://github.com/Raio-Core/DA/pull/182) | Music states: dungeon, aggro combat, 2 s cross-fades, music set asset (unbuilt) |
| [#177](https://github.com/Raio-Core/DA/pull/177) | Add combat and movement sounds (unbuilt) |
| [#171](https://github.com/Raio-Core/DA/pull/171) | Stream the Sundered Reach in chunks with World Partition |
| [#167](https://github.com/Raio-Core/DA/pull/167) | Add bandit hideout and Rootrot warren dungeons |
| [#166](https://github.com/Raio-Core/DA/pull/166) | Starting town: houses, closed palisade, gates, lights and plots (unbuilt) |
| [#165](https://github.com/Raio-Core/DA/pull/165) | NPC daily routines on a sun-hour grid |
| [#164](https://github.com/Raio-Core/DA/pull/164) | Performance pass: sleeping enemies, sun shadows, scenery, minimap, upscaling |
| [#161](https://github.com/Raio-Core/DA/pull/161) | Load the host's save after the world begins play |
| [#160](https://github.com/Raio-Core/DA/pull/160) | Add player market stalls in towns |
| [#159](https://github.com/Raio-Core/DA/pull/159) | Dodge roll with cooldown, armour scales and designer settings |
| [#155](https://github.com/Raio-Core/DA/pull/155) | Barrow boss lockout |
| [#154](https://github.com/Raio-Core/DA/pull/154) | Replace purchased UI textures with our own (unbuilt) |
| [#153](https://github.com/Raio-Core/DA/pull/153) | Add the PC's setup scripts and checks |
| [#151](https://github.com/Raio-Core/DA/pull/151) | Ignore every purchased pack that lives only on the PC |
| [#150](https://github.com/Raio-Core/DA/pull/150) | Barrow dungeon enemies and the Barrow-Wight, with the barrow gate |
| [#149](https://github.com/Raio-Core/DA/pull/149) | NPCs build their own houses piece by piece |
| [#148](https://github.com/Raio-Core/DA/pull/148) | Make the Sundered Reach the default map |
| [#147](https://github.com/Raio-Core/DA/pull/147) | Blocking drains stamina, wears shields and can break the guard |
| [#141](https://github.com/Raio-Core/DA/pull/141) | Player building: stake a plot and build piece by piece |
| [#123](https://github.com/Raio-Core/DA/pull/123) | Uncapped skill mastery |
| [#117](https://github.com/Raio-Core/DA/pull/117) | Guilds hold up to 200 members (unbuilt) |
| [#74](https://github.com/Raio-Core/DA/pull/74) | Repairable public works (bridges, fords, mills, wells, salt trenches) |
| [#72](https://github.com/Raio-Core/DA/pull/72) | WIP: escort quests groundwork + F10 admin hint size |
| [#71](https://github.com/Raio-Core/DA/pull/71) | Trade hearsay and survey maps (unbuilt) |
| [#70](https://github.com/Raio-Core/DA/pull/70) | Forensic inspection of remains and death sites (unbuilt) |
| [#68](https://github.com/Raio-Core/DA/pull/68) | Witness-driven infamy, town law and faction redemption |
| [#67](https://github.com/Raio-Core/DA/pull/67) | Village health tells: smoke, mill, bell, crosses and crows from the simulation (unbuilt) |

Closed, with their commits on `master` through #221:

| PR | Title | Stacked on |
|---|---|---|
| [#220](https://github.com/Raio-Core/DA/pull/220) | Living square: real stations, people, grass, jetties and swimming | `world/refresh-settlements` |
| [#219](https://github.com/Raio-Core/DA/pull/219) | Add fishing: cast, wait for the bite, strike | `feature/weather-gameplay` |
| [#218](https://github.com/Raio-Core/DA/pull/218) | Add a living sky: clouds, rain, snow, stars, moon and shooting stars | `feature/sun-mood-over-weather` |
| [#216](https://github.com/Raio-Core/DA/pull/216) | Public works: sabotage outside sieges as designer options (unbuilt) | `feature/public-works` |
| [#215](https://github.com/Raio-Core/DA/pull/215) | Justice: designer options for prison sites, prisoners' gear and arrest | `feature/justice-prison-life` |
| [#214](https://github.com/Raio-Core/DA/pull/214) | Tracking skill: reading death sites from many factors, all designer options (unbuilt, on #70) | `feature/forensic-inspection` |
| [#212](https://github.com/Raio-Core/DA/pull/212) | Justice: life inside as skill contests (escapes, gambling, labour) | `feature/justice-world-reactions` |
| [#211](https://github.com/Raio-Core/DA/pull/211) | Justice: crimes in play and the world reacting by crime type | `feature/justice-jail-prison` |
| [#210](https://github.com/Raio-Core/DA/pull/210) | Spread NPC steps over frames and adapt player state update rate (unbuilt) | `feature/server-budgets-profiling` |
| [#208](https://github.com/Raio-Core/DA/pull/208) | Justice: crime kinds, jail or prison, prison activities | `feature/witness-law` |
| [#204](https://github.com/Raio-Core/DA/pull/204) | 10-second death replay: arrows and damage sums for the last fight (unbuilt) | `feature/combat-hit-feedback` |
| [#198](https://github.com/Raio-Core/DA/pull/198) | Spent-state art: stumps, rubble, open chests and dug holes | `feature/living-stations` |
| [#197](https://github.com/Raio-Core/DA/pull/197) | Living stations: firelight, flames, smoke and sound | `feature/placeholder-art` |
| [#196](https://github.com/Raio-Core/DA/pull/196) | Save town bank items and coin (unbuilt) | `feature/makers-marks` |
| [#191](https://github.com/Raio-Core/DA/pull/191) | Permadeath and deathwards: lore, design and data stubs (unbuilt) | `feature/quality-table` |
| [#189](https://github.com/Raio-Core/DA/pull/189) | Soul of the maker: design and item data for playstyle-infused gear (unbuilt) | `feature/quality-table` |
| [#188](https://github.com/Raio-Core/DA/pull/188) | Quality table asset, and traders strip the maker's mark (unbuilt) | `feature/quality-effects` |
| [#187](https://github.com/Raio-Core/DA/pull/187) | Tune renown and morality from a data asset (unbuilt) | `feature/morality-renown` |
| [#183](https://github.com/Raio-Core/DA/pull/183) | Tune hit stop, damage numbers and camera shake from a data asset (unbuilt) | `feature/combat-hit-feedback` |
| [#181](https://github.com/Raio-Core/DA/pull/181) | Morality and renown: witnesses, merchants, guards, titles, amnesty (unbuilt) | `feature/witness-law` |
| [#180](https://github.com/Raio-Core/DA/pull/180) | Guild Keeps, daily sieges and region taxes (unbuilt) | `feature/player-building` |
| [#179](https://github.com/Raio-Core/DA/pull/179) | Make craft quality affect stats and price (unbuilt) | `feature/makers-marks` |
| [#178](https://github.com/Raio-Core/DA/pull/178) | Damage types and resistances (unbuilt) | `feature/combat-hit-feedback` |
| [#176](https://github.com/Raio-Core/DA/pull/176) | Add the Ashen Bell to the starting town (unbuilt) | `feature/starting-town-houses` |
| [#175](https://github.com/Raio-Core/DA/pull/175) | Combat hit feedback: effects, camera shake, hit stop and damage numbers | `feature/block-and-shield` |
| [#174](https://github.com/Raio-Core/DA/pull/174) | Weather signs on the HUD | `feature/weather-gameplay` |
| [#173](https://github.com/Raio-Core/DA/pull/173) | Maker's marks: crafted gear keeps its maker, quality and history | `feature/save-worn-gear` |
| [#172](https://github.com/Raio-Core/DA/pull/172) | Escort quests: set off by talking, arrival payout and HUD arrow | `feature/escort-quests` |
| [#170](https://github.com/Raio-Core/DA/pull/170) | Spawn enemy regions when a player comes near | `feature/performance-pass` |
| [#169](https://github.com/Raio-Core/DA/pull/169) | Weather owns the sun and fog, moods are laid on top | `feature/performance-pass` |
| [#168](https://github.com/Raio-Core/DA/pull/168) | Town animals sleep when no player is near | `feature/performance-pass` |
| [#163](https://github.com/Raio-Core/DA/pull/163) | Keep wear on gear sold at market stalls | `feature/player-marketplace` |
| [#162](https://github.com/Raio-Core/DA/pull/162) | Turn the character to face the dodge roll | `feature/dodge-roll` |
| [#158](https://github.com/Raio-Core/DA/pull/158) | Save worn gear across logout and restart, with a switch per slot | `feature/shield-durability-repair` |
| [#157](https://github.com/Raio-Core/DA/pull/157) | Shield durability bar, item wear and repair at forges | `feature/block-and-shield` |
| [#156](https://github.com/Raio-Core/DA/pull/156) | Crafting screen at workstations, with designer rules and quality rolls | `feature/high-tier-livelihoods` |
| [#135](https://github.com/Raio-Core/DA/pull/135) | Make salves and food usable | `feature/high-tier-livelihoods` |
| [#124](https://github.com/Raio-Core/DA/pull/124) | Harder trees, ore, herbs and recipes so every skill can pass 100 | `feature/uncapped-skill-mastery` |
| [#73](https://github.com/Raio-Core/DA/pull/73) | Weather affects players: cold, rain, snow and hot food, by biome | `feature/usable-consumables` |

### Closed without merging since 2026-12-23 (15)

These were closed on 2026-12-23 and are **not on `master`**, except #69, whose commits reached `master` anyway through later branches. Their branches are kept. #152 was replaced by #153.

| PR | Title |
|---|---|
| [#152](https://github.com/Raio-Core/DA/pull/152) | Add the PC's setup scripts, checks and to-do list (unbuilt) |
| [#99](https://github.com/Raio-Core/DA/pull/99) | feat(gameplay): uncapped mastery, housing plots, and guild alliances |
| [#98](https://github.com/Raio-Core/DA/pull/98) | feat(sim): Rootrot node-graph spread and world crises |
| [#97](https://github.com/Raio-Core/DA/pull/97) | feat(ai): enemy group tactics and delve boss phase scaling |
| [#95](https://github.com/Raio-Core/DA/pull/95) | polish(combat): hit reaction, posture break, death montages, and audio hooks |
| [#92](https://github.com/Raio-Core/DA/pull/92) | feat(world): champion duels, capture/ransom, and contested relic sites |
| [#91](https://github.com/Raio-Core/DA/pull/91) | feat(economy): trade caravans and player work orders |
| [#90](https://github.com/Raio-Core/DA/pull/90) | feat(world): courier mail, sealed letters, and books |
| [#89](https://github.com/Raio-Core/DA/pull/89) | feat(skills): mentorship sparring and skill treatises |
| [#87](https://github.com/Raio-Core/DA/pull/87) | feat(gameplay): Information Asymmetry subsystem |
| [#86](https://github.com/Raio-Core/DA/pull/86) | feat(sim): Causal Ecological Ripples subsystem |
| [#85](https://github.com/Raio-Core/DA/pull/85) | feat(editor): dress settlements with optional DarkMedieval props |
| [#80](https://github.com/Raio-Core/DA/pull/80) | chore(content): move player, input, and touch assets into Content/DarkAge |
| [#79](https://github.com/Raio-Core/DA/pull/79) | docs(playtest): 2026-12-20 dedicated server + 2-client playtest notes |
| [#69](https://github.com/Raio-Core/DA/pull/69) | WIP: Maker's marks and history on crafted gear (unbuilt) |

### 2026-12-23 (21 merged)

| PR | Title |
|---|---|
| [#146](https://github.com/Raio-Core/DA/pull/146) | Add horse coat materials from build_horse_coats.py |
| [#145](https://github.com/Raio-Core/DA/pull/145) | Rebuild Lvl_Hollow and place barrow chests & bells in Lvl_SunderedReach |
| [#144](https://github.com/Raio-Core/DA/pull/144) | Fix hold hen-pen survival in 1-year world test (2 farmers per hold) |
| [#143](https://github.com/Raio-Core/DA/pull/143) | Barrow gates: a party's way into its own dungeon and back. Merged into `feature/barrow-dungeon-kit` after that branch had reached `master`, so it only reached `master` on 2026-12-24 with [#150](https://github.com/Raio-Core/DA/pull/150) through #221. |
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

- [Roadmap](Roadmap)
- [Architecture and Modules](Architecture-and-Modules)
- [Home](Home)
