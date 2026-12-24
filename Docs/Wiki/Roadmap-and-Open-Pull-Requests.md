# Roadmap and Open Pull Requests

This page lists the work that is written but not yet on `master`, and where the project is heading. The tables by area are a snapshot taken on 2026-12-23 at 21:00 UTC, when `master` was at commit [`0362bf4`](https://github.com/Raio-Core/DA/commit/0362bf4) and 77 pull requests were open. Newer ones are listed in [Added since](#added-since-2026-12-23). GitHub's own [pull request list](https://github.com/Raio-Core/DA/pulls) is always the live view.

## How to read the tables

- **Draft** means the branch is still being worked on or has not been compiled in Unreal yet. Titles that say "(unbuilt)" were written without a local compile; they need a Windows build and the `DA.` tests before merging (see [Build and Test Guide](Build-and-Test-Guide)).
- **Ready for review** means the author marked it ready. It still needs a local build and test run before it is merged.
- **Merges after** shows stacked branches. A stacked pull request targets another feature branch instead of `master`, so its diff only shows its own change. Merge the chain from the left. When the bottom pull request merges into `master`, GitHub retargets the next one; if it does not, change its base to `master` by hand before merging.
- Many of these branches touch the same files (`DAPlayerState`, `CHANGELOG.md`, settings headers). Expect small merge conflicts; keep both sides unless the pull request says otherwise.

## Why "last commit" on GitHub can look old

The repository page shows the last commit on the default branch, `master`. Work happens on feature branches and only reaches `master` when a pull request is merged. So the repository can show "last commit 20 hours ago" while branches are being pushed every few minutes. The [branches page](https://github.com/Raio-Core/DA/branches) and the [pull request list](https://github.com/Raio-Core/DA/pulls) show the newest work. See [Version History](Version-History) for what each merge brought.

## Added since 2026-12-23

On 2026-12-24 every open pull request was combined and built on Windows, and all 893 automated tests passed. That combined build is not on `master`.

| PR | What it does | State | Branch | Merges after |
|---|---|---|---|---|
| [#71](https://github.com/Raio-Core/DA/pull/71) | Trade hearsay and survey maps (unbuilt) | Draft | `feature/trade-hearsay-survey-maps` | master directly |
| [#207](https://github.com/Raio-Core/DA/pull/207) | Guilds keep their coin: no disband while the treasury holds any (unbuilt) | Draft | `fix/guild-disband-keeps-treasury` | master directly |
| [#208](https://github.com/Raio-Core/DA/pull/208) | Justice: crime kinds, jail or prison, prison activities | Draft | `feature/justice-jail-prison` | `feature/witness-law` |
| [#209](https://github.com/Raio-Core/DA/pull/209) | Server budgets, DAServer stat scopes and a DA.Perf stress test (unbuilt) | Draft | `feature/server-budgets-profiling` | master directly |
| [#210](https://github.com/Raio-Core/DA/pull/210) | Spread NPC steps over frames and adapt player state update rate (unbuilt) | Draft | `feature/sim-slicing-netrate` | `feature/server-budgets-profiling` |
| [#211](https://github.com/Raio-Core/DA/pull/211) | Justice: crimes in play and the world reacting by crime type | Draft | `feature/justice-world-reactions` | `feature/justice-jail-prison` |
| [#212](https://github.com/Raio-Core/DA/pull/212) | Justice: life inside as skill contests (escapes, gambling, labour) | Draft | `feature/justice-prison-life` | `feature/justice-world-reactions` |
| [#213](https://github.com/Raio-Core/DA/pull/213) | NPC iron seams and woodlots so smiths forge tools without players | Draft | `feature/npc-ore-and-timber` | master directly |
| [#214](https://github.com/Raio-Core/DA/pull/214) | Tracking skill: reading death sites from many factors, all designer options (unbuilt, on #70) | Draft | `feature/tracking-skill` | `feature/forensic-inspection` |
| [#215](https://github.com/Raio-Core/DA/pull/215) | Justice: designer options for prison sites, prisoners' gear and arrest | Draft | `feature/justice-designer-options` | `feature/justice-prison-life` |
| [#216](https://github.com/Raio-Core/DA/pull/216) | Public works: sabotage outside sieges as designer options (unbuilt) | Draft | `feature/public-works-sabotage` | `feature/public-works` |
| [#217](https://github.com/Raio-Core/DA/pull/217) | Refresh the Sundered Reach: water, shores, forests, ruins, farms and cities | Draft | `world/refresh-settlements` | master directly |
| [#218](https://github.com/Raio-Core/DA/pull/218) | Add a living sky: clouds, rain, snow, stars, moon and shooting stars | Draft | `feature/living-sky` | `feature/sun-mood-over-weather` |
| [#219](https://github.com/Raio-Core/DA/pull/219) | Add fishing: cast, wait for the bite, strike | Draft | `feature/fishing` | `feature/weather-gameplay` |
| [#220](https://github.com/Raio-Core/DA/pull/220) | Living square: real stations, people, grass, jetties and swimming | Draft | `world/living-square` | `world/refresh-settlements` |

## Open pull requests by area

### Combat and movement

| PR | What it does | State | Branch | Merges after |
|---|---|---|---|---|
| [#95](https://github.com/Raio-Core/DA/pull/95) | polish(combat): hit reaction, posture break, death montages, and audio hooks | Draft | `antigravity/combat-feel-polish` | master directly |
| [#97](https://github.com/Raio-Core/DA/pull/97) | feat(ai): enemy group tactics and delve boss phase scaling | Draft | `antigravity/combat-ai-and-boss-phases` | master directly |
| [#147](https://github.com/Raio-Core/DA/pull/147) | Blocking drains stamina, wears shields and can break the guard | Ready for review | `feature/block-and-shield` | master directly |
| [#157](https://github.com/Raio-Core/DA/pull/157) | Shield durability bar, item wear and repair at forges | Draft | `feature/shield-durability-repair` | #147 |
| [#159](https://github.com/Raio-Core/DA/pull/159) | Dodge roll with cooldown, armour scales and designer settings | Ready for review | `feature/dodge-roll` | master directly |
| [#162](https://github.com/Raio-Core/DA/pull/162) | Turn the character to face the dodge roll | Ready for review | `feature/dodge-facing` | #159 |
| [#175](https://github.com/Raio-Core/DA/pull/175) | Combat hit feedback: effects, camera shake, hit stop and damage numbers | Ready for review | `feature/combat-hit-feedback` | #147 |
| [#177](https://github.com/Raio-Core/DA/pull/177) | Add combat and movement sounds (unbuilt) | Draft | `feature/combat-movement-audio` | master directly |
| [#178](https://github.com/Raio-Core/DA/pull/178) | Damage types and resistances (unbuilt) | Draft | `feature/damage-types` | #147 then #175 |
| [#183](https://github.com/Raio-Core/DA/pull/183) | Tune hit stop, damage numbers and camera shake from a data asset (unbuilt) | Draft | `feature/combat-feedback-tuning` | #147 then #175 |

### Items, crafting, gear and economy

| PR | What it does | State | Branch | Merges after |
|---|---|---|---|---|
| [#69](https://github.com/Raio-Core/DA/pull/69) | WIP: Maker's marks and history on crafted gear (unbuilt) | Draft | `feature/gear-provenance` | master directly |
| [#91](https://github.com/Raio-Core/DA/pull/91) | feat(economy): trade caravans and player work orders | Draft | `antigravity/caravans-and-work-orders` | master directly |
| [#123](https://github.com/Raio-Core/DA/pull/123) | Uncapped skill mastery | Ready for review | `feature/uncapped-skill-mastery` | master directly |
| [#124](https://github.com/Raio-Core/DA/pull/124) | Harder trees, ore, herbs and recipes so every skill can pass 100 | Ready for review | `feature/high-tier-livelihoods` | #123 |
| [#135](https://github.com/Raio-Core/DA/pull/135) | Make salves and food usable | Ready for review | `feature/usable-consumables` | #123 then #124 |
| [#156](https://github.com/Raio-Core/DA/pull/156) | Crafting screen at workstations, with designer rules and quality rolls | Ready for review | `feature/crafting-screen` | #123 then #124 |
| [#158](https://github.com/Raio-Core/DA/pull/158) | Save worn gear across logout and restart, with a switch per slot | Ready for review | `feature/save-worn-gear` | #147 then #157 |
| [#160](https://github.com/Raio-Core/DA/pull/160) | Add player market stalls in towns | Draft | `feature/player-marketplace` | master directly |
| [#163](https://github.com/Raio-Core/DA/pull/163) | Keep wear on gear sold at market stalls | Ready for review | `feature/stall-item-wear` | #160 |
| [#173](https://github.com/Raio-Core/DA/pull/173) | Maker's marks: crafted gear keeps its maker, quality and history | Ready for review | `feature/makers-marks` | #147 then #157 then #158 |
| [#179](https://github.com/Raio-Core/DA/pull/179) | Make craft quality affect stats and price (unbuilt) | Draft | `feature/quality-effects` | #147 then #157 then #158 then #173 |
| [#188](https://github.com/Raio-Core/DA/pull/188) | Quality table asset, and traders strip the maker's mark (unbuilt) | Draft | `feature/quality-table` | #147 then #157 then #158 then #173 then #179 |
| [#189](https://github.com/Raio-Core/DA/pull/189) | Soul of the maker: design and item data for playstyle-infused gear (unbuilt) | Draft | `feature/soul-of-the-maker` | #147 then #157 then #158 then #173 then #179 then #188 |
| [#196](https://github.com/Raio-Core/DA/pull/196) | Save town bank items and coin (unbuilt) | Draft | `feature/save-town-bank` | #147 then #157 then #158 then #173 |

### World, towns, art and performance

| PR | What it does | State | Branch | Merges after |
|---|---|---|---|---|
| [#67](https://github.com/Raio-Core/DA/pull/67) | WIP: Village health tells (smoke, bell, crosses, crows) (unbuilt) | Draft | `feature/village-health-tells` | master directly |
| [#74](https://github.com/Raio-Core/DA/pull/74) | WIP: Repairable public works (bridges, fords, mills, wells, salt trenches) | Draft | `feature/public-works` | master directly |
| [#85](https://github.com/Raio-Core/DA/pull/85) | feat(editor): dress settlements with optional DarkMedieval props | Draft | `antigravity/sundered-reach-kits` | master directly |
| [#148](https://github.com/Raio-Core/DA/pull/148) | Make the Sundered Reach the default map | Ready for review | `fix/default-map-sundered-reach` | master directly |
| [#164](https://github.com/Raio-Core/DA/pull/164) | Performance pass: sleeping enemies, sun shadows, scenery, minimap, upscaling | Ready for review | `feature/performance-pass` | master directly |
| [#166](https://github.com/Raio-Core/DA/pull/166) | Starting town: houses, closed palisade, gates, lights and plots (unbuilt) | Draft | `feature/starting-town-houses` | master directly |
| [#168](https://github.com/Raio-Core/DA/pull/168) | Town animals sleep when no player is near | Ready for review | `feature/standing-animal-sleep` | #164 |
| [#169](https://github.com/Raio-Core/DA/pull/169) | Weather owns the sun and fog, moods are laid on top | Ready for review | `feature/sun-mood-over-weather` | #164 |
| [#170](https://github.com/Raio-Core/DA/pull/170) | Spawn enemy regions when a player comes near | Draft | `feature/enemy-spawn-on-approach` | #164 |
| [#171](https://github.com/Raio-Core/DA/pull/171) | Stream the Sundered Reach in chunks with World Partition | Draft | `feature/world-partition` | master directly |
| [#176](https://github.com/Raio-Core/DA/pull/176) | Add the Ashen Bell to the starting town (unbuilt) | Draft | `feature/starting-town-ashen-bell` | #166 |
| [#186](https://github.com/Raio-Core/DA/pull/186) | Placeholder art: pack meshes for every engine shape, with a picker script (unbuilt) | Draft | `feature/placeholder-art` | master directly |
| [#194](https://github.com/Raio-Core/DA/pull/194) | Screenshot tour: pictures of every town, station and node | Draft | `feature/screenshot-tour` | master directly |
| [#197](https://github.com/Raio-Core/DA/pull/197) | Living stations: firelight, flames, smoke and sound | Draft | `feature/living-stations` | #186 |
| [#198](https://github.com/Raio-Core/DA/pull/198) | Spent-state art: stumps, rubble, open chests and dug holes | Draft | `feature/spent-art` | #186 then #197 |

### Dungeons and enemies

| PR | What it does | State | Branch | Merges after |
|---|---|---|---|---|
| [#150](https://github.com/Raio-Core/DA/pull/150) | Barrow dungeon enemies and the Barrow-Wight, with the barrow gate | Ready for review | `feature/barrow-enemies` | master directly |
| [#155](https://github.com/Raio-Core/DA/pull/155) | Barrow boss lockout | Ready for review | `feature/barrow-lockout` | master directly |
| [#167](https://github.com/Raio-Core/DA/pull/167) | Add bandit hideout and Rootrot warren dungeons | Ready for review | `feature/hideout-and-warren` | master directly |

### NPCs and simulation

| PR | What it does | State | Branch | Merges after |
|---|---|---|---|---|
| [#86](https://github.com/Raio-Core/DA/pull/86) | feat(sim): Causal Ecological Ripples subsystem | Draft | `antigravity/causal-ecology` | master directly |
| [#98](https://github.com/Raio-Core/DA/pull/98) | feat(sim): Rootrot node-graph spread and world crises | Draft | `antigravity/rootrot-and-parish-crisis` | master directly |
| [#149](https://github.com/Raio-Core/DA/pull/149) | NPCs build their own houses piece by piece | Draft | `feature/npc-building` | master directly |
| [#165](https://github.com/Raio-Core/DA/pull/165) | NPC daily routines on a sun-hour grid | Ready for review | `feature/npc-daily-routines` | master directly |

### Law, PvP, guilds and social

| PR | What it does | State | Branch | Merges after |
|---|---|---|---|---|
| [#68](https://github.com/Raio-Core/DA/pull/68) | WIP: Witness-driven infamy and town law (unbuilt) | Draft | `feature/witness-law` | master directly |
| [#70](https://github.com/Raio-Core/DA/pull/70) | WIP: forensic inspection of remains and death sites (unbuilt) | Draft | `feature/forensic-inspection` | master directly |
| [#87](https://github.com/Raio-Core/DA/pull/87) | feat(gameplay): Information Asymmetry subsystem | Draft | `antigravity/information-asymmetry` | master directly |
| [#92](https://github.com/Raio-Core/DA/pull/92) | feat(world): champion duels, capture/ransom, and contested relic sites | Draft | `antigravity/duels-ransom-and-relics` | master directly |
| [#99](https://github.com/Raio-Core/DA/pull/99) | feat(gameplay): uncapped mastery, housing plots, and guild alliances | Draft | `antigravity/housing-heraldry-and-mastery` | master directly |
| [#117](https://github.com/Raio-Core/DA/pull/117) | Guilds hold up to 200 members (unbuilt) | Draft | `feature/guild-cap-200` | master directly |
| [#141](https://github.com/Raio-Core/DA/pull/141) | Player building: stake a plot and build piece by piece | Draft | `feature/player-building` | master directly |
| [#180](https://github.com/Raio-Core/DA/pull/180) | Guild Keeps, daily sieges and region taxes (unbuilt) | Draft | `feature/guild-keeps` | #141 |
| [#181](https://github.com/Raio-Core/DA/pull/181) | Morality and renown: witnesses, merchants, guards, titles, amnesty (unbuilt) | Draft | `feature/morality-renown` | #68 |
| [#187](https://github.com/Raio-Core/DA/pull/187) | Tune renown and morality from a data asset (unbuilt) | Draft | `feature/renown-tuning-asset` | #68 then #181 |

### Quests, onboarding and skills learning

| PR | What it does | State | Branch | Merges after |
|---|---|---|---|---|
| [#72](https://github.com/Raio-Core/DA/pull/72) | WIP: escort quests groundwork + F10 admin hint size | Draft | `feature/escort-quests` | master directly |
| [#89](https://github.com/Raio-Core/DA/pull/89) | feat(skills): mentorship sparring and skill treatises | Draft | `antigravity/mentorship-and-treatises` | master directly |
| [#90](https://github.com/Raio-Core/DA/pull/90) | feat(world): courier mail, sealed letters, and books | Draft | `antigravity/courier-mail-and-books` | master directly |
| [#172](https://github.com/Raio-Core/DA/pull/172) | Escort quests: set off by talking, arrival payout and HUD arrow | Draft | `feature/escort-runtime` | #72 |
| [#184](https://github.com/Raio-Core/DA/pull/184) | First-time hints and loop guidance from townspeople (unbuilt) | Draft | `feature/first-hour-hints` | master directly |

### Weather, audio, graphics and UI

| PR | What it does | State | Branch | Merges after |
|---|---|---|---|---|
| [#73](https://github.com/Raio-Core/DA/pull/73) | Weather affects players: cold, rain, snow and hot food, by biome | Ready for review | `feature/weather-gameplay` | #123 then #124 then #135 |
| [#154](https://github.com/Raio-Core/DA/pull/154) | Replace purchased UI textures with our own (unbuilt) | Draft | `fix/own-ui-textures` | master directly |
| [#174](https://github.com/Raio-Core/DA/pull/174) | Weather signs on the HUD | Draft | `feature/weather-hud` | #123 then #124 then #135 then #73 |
| [#182](https://github.com/Raio-Core/DA/pull/182) | Music states: dungeon, aggro combat, 2 s cross-fades, music set asset (unbuilt) | Draft | `feature/music-states` | master directly |
| [#185](https://github.com/Raio-Core/DA/pull/185) | Graphics presets, first-start detection and upscaling (unbuilt) | Draft | `feature/graphics-presets` | master directly |

### Fixes, tooling and housekeeping

| PR | What it does | State | Branch | Merges after |
|---|---|---|---|---|
| [#79](https://github.com/Raio-Core/DA/pull/79) | docs(playtest): 2026-12-20 dedicated server + 2-client playtest notes | Draft | `antigravity/playtest-notes` | master directly |
| [#80](https://github.com/Raio-Core/DA/pull/80) | chore(content): move player, input, and touch assets into Content/DarkAge | Draft | `antigravity/content-layout` | master directly |
| [#151](https://github.com/Raio-Core/DA/pull/151) | Ignore every purchased pack that lives only on the PC | Ready for review | `chore/ignore-local-packs` | master directly |
| [#153](https://github.com/Raio-Core/DA/pull/153) | Add the PC's setup scripts and checks | Ready for review | `chore/project-scripts` | master directly |
| [#161](https://github.com/Raio-Core/DA/pull/161) | Load the host's save after the world begins play | Ready for review | `fix/host-save-hookup` | master directly |
| [#190](https://github.com/Raio-Core/DA/pull/190) | Anti-cheat design and server stubs (unbuilt) | Draft | `feature/anti-cheat-foundation` | master directly |

### Design documents (no code)

| PR | What it does | State | Branch | Merges after |
|---|---|---|---|---|
| [#191](https://github.com/Raio-Core/DA/pull/191) | Permadeath and deathwards: lore, design and data stubs (unbuilt) | Draft | `feature/permadeath-wards` | #147 then #157 then #158 then #173 then #179 then #188 |
| [#192](https://github.com/Raio-Core/DA/pull/192) | Player authority: economy, governance and lasting decisions, design only (unbuilt) | Draft | `docs/player-authority` | master directly |
| [#193](https://github.com/Raio-Core/DA/pull/193) | Forever-game design: loops, permadeath, scaling and eras (docs only, unbuilt) | Draft | `feature/forever-game-design` | master directly |
| [#195](https://github.com/Raio-Core/DA/pull/195) | Long-tail progression and persistence: study, heirs and what the world keeps (docs only, unbuilt) | Draft | `docs/long-tail-progression` | master directly |
| [#199](https://github.com/Raio-Core/DA/pull/199) | Death as currency: Shade, Scars, novice shield and the loop of loops (docs only, unbuilt) | Draft | `docs/death-as-currency` | master directly |

### Opened after this snapshot

| PR | What it does | State | Branch | Merges after |
|---|---|---|---|---|
| [#200](https://github.com/Raio-Core/DA/pull/200) | Save chat ignore lists and make admin mutes stop chat (unbuilt) | Draft | `fix/chat-saves-ignores-and-mutes` | master directly |
| [#202](https://github.com/Raio-Core/DA/pull/202) | Enemies turn on archers and reset when hit while leashing (unbuilt) | Draft | `fix/enemy-aggro-and-leash` | master directly |
| [#203](https://github.com/Raio-Core/DA/pull/203) | UI polish: cursor stays for open windows, real region names, party chat commands (unbuilt) | Draft | `fix/ui-cursor-and-names` | master directly |
| [#204](https://github.com/Raio-Core/DA/pull/204) | 10-second death replay: arrows and damage sums for the last fight (unbuilt) | Draft | `feature/death-replay` | #147 then #175 |
| [#205](https://github.com/Raio-Core/DA/pull/205) | Admin tools: no empty-name matches, clear overlays on demotion (unbuilt) | Draft | `fix/admin-tool-safety` | master directly |
| [#206](https://github.com/Raio-Core/DA/pull/206) | Server edge cases: hiring range, market seams, farm saves, level gates, lock-on (unbuilt) | Draft | `fix/server-edge-cases` | master directly |

## Gaps on master that open work covers

These are known gaps in `master` (found while writing this wiki) and the open pull requests that address them.

| Gap on master | Open work |
|---|---|
| Worn gear (including Tether slots) is not saved across a server restart | [#158](https://github.com/Raio-Core/DA/pull/158) save worn gear |
| Town bank vault contents are not saved | [#196](https://github.com/Raio-Core/DA/pull/196) save town bank |
| A listen-server host loads before some save sections register | [#161](https://github.com/Raio-Core/DA/pull/161) host save hookup |
| Nothing wears gear down; repair works anywhere | [#157](https://github.com/Raio-Core/DA/pull/157) shield durability, wear and forge repair |
| Craft quality, maker's marks and quality prices are written but not called | [#173](https://github.com/Raio-Core/DA/pull/173), [#179](https://github.com/Raio-Core/DA/pull/179), [#188](https://github.com/Raio-Core/DA/pull/188) |
| No crafting screen; salves and food can't be used | [#156](https://github.com/Raio-Core/DA/pull/156), [#135](https://github.com/Raio-Core/DA/pull/135) |
| Skills stop at level 100 | [#123](https://github.com/Raio-Core/DA/pull/123), [#124](https://github.com/Raio-Core/DA/pull/124) |
| No damage numbers, hit stop or camera shake | [#175](https://github.com/Raio-Core/DA/pull/175), [#183](https://github.com/Raio-Core/DA/pull/183) |
| Only four damage types and no resistances | [#178](https://github.com/Raio-Core/DA/pull/178) |
| The game and dedicated server still start on the template map | [#148](https://github.com/Raio-Core/DA/pull/148) |
| Sky weather driver and mood director both set the sun and fog | [#169](https://github.com/Raio-Core/DA/pull/169) |
| Escort quests are not on master | [#72](https://github.com/Raio-Core/DA/pull/72), [#172](https://github.com/Raio-Core/DA/pull/172) |
| Players can't build | [#141](https://github.com/Raio-Core/DA/pull/141), then [#180](https://github.com/Raio-Core/DA/pull/180) guild keeps |
| `da mute` is saved by the admin suite but chat never checks it; chat ignore lists are not saved | [#200](https://github.com/Raio-Core/DA/pull/200) |
| No in-game way to send a party invite | [#203](https://github.com/Raio-Core/DA/pull/203) adds `/invite`, `/accept`, `/decline` and `/leaveparty` |
| Infamy comes from any kill, not from witnesses | [#68](https://github.com/Raio-Core/DA/pull/68), then [#181](https://github.com/Raio-Core/DA/pull/181), [#187](https://github.com/Raio-Core/DA/pull/187) |

Gaps with no open work yet (each is described on its system page):

- Preset bosses spawn as plain enemies without phases, and the site file has no `ruin` sites, so the four lore bosses never spawn in the Sundered Reach ([Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)).
- No market region assets or volumes exist in content, so regional markets can't open, and NPC trading is off by default ([Regional Markets and Coin](Regional-Markets-and-Coin)).
- No territory or siege objective actors are placed, so sieges can't happen on the current map ([Guild Territory and Sieges](Guild-Territory-and-Sieges)).
- No death summary screen reads `FDADeathSummary`, and respawn always picks the nearest shrine ([Combat](Combat)).
- The bandage ability doesn't use up a bandage item ([Combat](Combat)).
- The one-year world test results in the docs come from the 43-site world; the site file now has 75 sites and needs a fresh run ([One-Year World Test](One-Year-World-Test)).

## Direction

The owner's design for DarkAge is described in [Vision and Design Pillars](Vision-and-Design-Pillars). The open design-only pull requests ([#191](https://github.com/Raio-Core/DA/pull/191), [#192](https://github.com/Raio-Core/DA/pull/192), [#193](https://github.com/Raio-Core/DA/pull/193), [#195](https://github.com/Raio-Core/DA/pull/195), [#199](https://github.com/Raio-Core/DA/pull/199)) explore long-term progression, permadeath and player authority; none of that is decided until it merges.

Broad order of work, as the open branches show it:

1. **Make the playable loop solid:** default map, saving worn gear and the bank, the crafting screen, usable consumables, durability and repair.
2. **Combat feel:** blocking and shields, dodge roll, hit feedback, damage types, audio.
3. **Content and performance:** dungeons (barrow, hideout, warren), starting town buildings, World Partition streaming, sleeping actors, placeholder and "living" art.
4. **Player society:** witness law, morality and renown, player building, guild keeps and daily sieges, player market stalls.
5. **Long-tail systems:** uncapped mastery, high-tier livelihoods, maker's marks and quality, escort quests, public works.

## Related pages

- [Version History](Version-History)
- [Contributing and Project Rules](Contributing-and-Project-Rules)
- [Build and Test Guide](Build-and-Test-Guide)
- [Home](Home)
