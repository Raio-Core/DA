# DarkAge: to-do list from now until release

Last updated: 2026-12-21 (automated via `python ToDo/todo.py`).
Written from the project notes, the game design document and the architecture plan. Order matters: each stage ends with a gate that should pass before the next stage starts in earnest, the same way the GDD roadmap works.

Checkbox legend (managed manually or with `python ToDo/todo.py`):
- `- [ ]` **Pending** (`pending`) — not started yet
- `- [~]` **In Progress** (`in_progress`) — active branch / open PR / currently running
- `- [-]` **Blocked / Needs Fix** (`blocked`) — build or test failure reported, or waiting on a decision
- `- [x]` **Complete** (`done`) — merged to `master` or verified complete

Status words: **UNBUILT** = written in cloud, not yet compiled on PC. **PR #n** = pull request on `github.com/Raio-Core/DA`.

---

## Stage 0. Clear the backlog (what is already written but not in master)

### 0.1 Merge the core feature stacks into master
- [x] NPC bodies stack, in order: #26 bodies on → #27 walking errands → #28 talk window + nameplates → #29 pack looks → #30 CC bodies → #31 wildlife → #32 smooth motion → #38 glance & greet → #46 work animations → #55 work shifts → #59 NPC shopkeepers
- [x] Admin suite stack, in order: #45 core → #49 world → #51 spawn → #52 F10 panel → #53 overlays → #54 inspect → #56 build tools → #57 bans → #61 playtest bug fixes
- [x] #47 corner minimap + #48 live ground view, hide dead markers, calm-animal colour
- [x] Core gameplay, farming & social stack: #36 seasonal PvP rules → #37 classless skills → #40 NPC farms & livestock → #41 in-game chat → #42 NPC market trading for needs → #43 first playable loop → #44 parties & grouping → #64 build warnings → #65 party chat (`/p`)
- [ ] Merge `playtest/npc-on-world` or fold its map changes into master
- [ ] Merge the world map and gate branches if not already in master: `feature/sundered-reach` (8 km map, 43 sites, 52 roads), `feature/level-gate` (Lvl_Hollow arena)
- [x] Run the full test suite on master after merge groups (Dec 20: **405 / 405 `DA.` tests pass** on `master` `5e85148`)

### 0.1b Dec 20 cloud PR batch (verified locally on UE 5.9)
- [~] **PR #66** (`chore/actions-checkout-v7`): CI move `actions/checkout` to v7 — **UE 5.9 PASS (405/405)**
- [~] **PR #67** (`feature/village-health-tells`): Village health tells (smoke, bell, crosses, crows) — **UE 5.9 FAIL** (`C4459` `Region` unity-build shadow in `DAVillageHealth.cpp`)
- [~] **PR #68** (`feature/witness-law`): Witness-driven infamy and town law — **UE 5.9 PASS (406/406)**
- [~] **PR #69** (`feature/gear-provenance`): Maker's marks and history on crafted gear — **UE 5.9 PASS (405/405)**
- [~] **PR #70** (`feature/forensic-inspection`): Forensic inspection of remains and death sites — **UE 5.9 PASS (405/405)**
- [~] **PR #71** (`feature/trade-hearsay-survey-maps`): Trade hearsay and survey maps — **UE 5.9 FAIL** (UHT `Unrecognized units 'h'` in `DATradeHearsay.h`)
- [~] **PR #72** (`feature/escort-quests`): Escort quests groundwork + F10 admin hint size — **UE 5.9 PASS (405/405)**
- [~] **PR #73** (`feature/weather-gameplay`): Weather and seasons affect survival, spoilage and senses — **UE 5.9 FAIL** (`C4459` `Region` unity-build shadow in `DAWeatherEffects.cpp`)
- [~] **PR #74** (`feature/public-works`): Repairable public works (bridges, fords, mills, wells, salt trenches) — **UE 5.9 PASS (405/405)**
- [~] **PR #75** (`feature/power-rating-combat-skill`): Rate players by combat skill as well as gear — **UE 5.9 PASS (415/415)**
- [~] **PR #76** (`feature/admin-extras-port`): Admin extras ported from #50 (views, rule commands, prefabs) — **UE 5.9 PASS (412/412)**
- [~] **PR #77** (`ci/precompile-check`): Fast CI pre-build check for MSVC-only compile errors — **UE 5.9 PASS (405/405; drop tracked `.pyc`)**
- [-] **PR #78** (`test/world-year-survival`): One-year world survival test — **Build PASS; 407/410 tests (3 `DA.Simulation.WorldYear` assertions failed: NPC starvation by day 8.1 & tool-making stops after Spring)**
- [~] **PR #79**: docs(playtest): 2026-12-20 dedicated server + 2-client playtest notes
- [~] **PR #80**: chore(content): move player, input, and touch assets into Content/DarkAge
- [~] **PR #85**: feat(editor): dress settlements with optional DarkMedieval props
- [~] **PR #93**: polish(movement): crouch/air tuning, vault montage hooks, and sprint FOV
- [~] **PR #94**: polish(level): Lvl_Hollow full game loop, lighting, and medieval props
- [~] **PR #95**: polish(combat): hit reaction, posture break, death montages, and audio hooks
- [~] **PR #96**: polish(quests,ai): richer NPC dialogue and enemy telegraph/death audio hooks
- [~] **PR #100**: NPC food economy, first fixes (stacked on #78, unbuilt)

### 0.1c Local engine, PIE playtest & editor asset tasks
- [x] Verify all 13 open Claude draft PRs (#66–#78) on UE 5.9 and post exact compiler/test results to GitHub
- [x] Playtest `origin/master` (Dedicated Server + 2 Clients PIE: first playable loop, `/p` party chat, parties, minimap, NPC shops, glance/greet, F10 admin panel) and open draft PR `antigravity/playtest-notes` (`Docs/Playtest/2026-12-20.md`)
- [x] Move player, input and touch `.uasset` files inside Unreal Editor under `Content/DarkAge/<Feature>/`, fix up redirectors, verify 405 `DA.` tests, and open draft PR `antigravity/content-layout` (replaces old PR #8)
- [ ] Wire placeholder assets from local packs once matching PRs merge to `master`: village health tells (#67), public works placements in `Lvl_SunderedReach` (#74), and weather FX/audio hooks (#73)
- [~] **PR #81** (`antigravity/playtest-fixes`): Populate all crafting stations, gather nodes, merchants, settlements & 8km map bounds — **UE 5.9 PASS (428/428)**

### 0.2 Finish the paused branches (one at a time, your approved order)
- [ ] **Combat in C++**: fix the combat pack error, keep its art, replace its logic with our designer-tunable C++ (light/heavy attacks, block, parry, dodge with i-frames, posture, stamina)
- [x] **Enemies and bosses** (#58 `feature/lore-enemies-on-wildlife` merged): 9 Rootrot enemies, outlaws/deserters for all 10 powers, 4 bosses, trophies, spawn region dropdown presets
- [~] **Shopkeepers + escort quests**: NPC shopkeepers merged (#59); escort quests groundwork open in **PR #72** (finish runtime & turn escorts on)
- [x] **Screens** (`feature/ui-polish`): rebase onto #28, add quest log (L), job board, hire panel (H), settings panel to the UI root; hotkeys from prefs; Esc opens Settings; HUD prompt pill, toasts, quest tracker; tests; PR
- [ ] **Rumours and news** (`feature/rumours-and-news`): news subsystem, player news component, notice board actor, Rumour topic in dialogue, settings, save section, tests, PR

### 0.3 Known bugs and gaps from playtests
- [ ] One shared clock: sky day (2 real h) and NPC/world day (6 real h) must match; `da time` / `da skip` must move NPC shifts too (decision card was out to you)
- [ ] Sundered Reach has no weather regions; place them and wire a sky actor to the weather
- [x] Old saves lack crafters' starter materials (fixed in #62 v2 migration)
- [ ] CC NPC bodies use the pack's colour-coded demo material: make a real skin material
- [x] Market NPCs don't face each other; add head-turn and greetings (added in #38; re-verify in PIE)
- [x] NPC jitter at distance, identical walks, stiff animals (addressed in #32 & #64; re-verify in PIE)
- [~] Admin: inspect double names, overlapping overlay labels and ban disconnect reason fixed (#61); F10 hint text size fixed in open **PR #72**
- [ ] Mannequin faces / faceless heads on fallback bodies
- [ ] Raise the 50-body proxy cap once performance is measured
- [ ] Missing meshes: horse, hare, bear (check the African Animals pack)
- [x] Dialogue, quests and war banners must show region and faction NAMES, not ids (fixed in #60 `FDAWorldNames`)
- [ ] Wire rumours and quest premises to the imported world data (Rumours.json, QuestPremises.json)
- [ ] Decide wars for the five new powers (+FactionWars in DefaultGame.ini); confirm the proposed war fronts
- [ ] Nav mesh across the Sundered Reach (enemies and NPC errands need it; dynamic Recast enabled in `DefaultEngine.ini`, verify bounds/volumes)
- [ ] Tune NPC food/farm/tool economy loop so 43 settlements survive a full 4-season year without starving (uncovered by **PR #78**)

### 0.4 Housekeeping
- [ ] Never push the local branch `local-master-backup` / commit `01ceec5` (about 3,600 asset-pack files; repo is public)
- [ ] Decide: paid GitHub LFS vs. packs living only on your drive (free LFS is 1 GB)
- [ ] Decide whether the repo stays public (assets and licences say probably not)
- [ ] Replace the old "DA Framework" docs in `README.md`, `Docs/GDD`, `Docs/TDD/00-05` with current DarkAge docs
- [ ] Self-hosted CI runner for UE builds (fast pre-build check in **PR #77**; UE runner not set up yet)
- [ ] Verify licences for every pack actually used; keep each pack's licence file with it

**Gate 0:** master builds clean, all tests pass, you can walk the Sundered Reach and see NPCs living their day, talk to them, take a quest, fight an enemy.

---

## Stage 1. Combat prototype (GDD Phase 1)

- [ ] Weapons for the MVP: sword and shield, spear, bow, two-handed axe
- [ ] Light, medium, heavy armour with real stat differences
- [ ] Parry, dodge, posture break, downed state (20 s, revive or execute), respawn at shrine
- [ ] Hit reactions, death animations, blood/impact effects, weapon trails, combat sounds
- [~] Enemy AI telegraphs tuned to the dodge window; group behaviour (flank, retreat) — `FDAGroupTacticsAndBossLogic` in **PR #97** (429/429 PASS); wire into `ADAEnemyCharacter` AI ticks after merge
- [ ] Ranged combat: projectiles (old DarkAge projectile code, with the aim bug fixed)
- [ ] Healing: bandages and remedies over time, out of combat
- [ ] Combat tuning all in data assets / project settings (your "designer options" rule)
- [ ] Lock-on / soft target, camera polish for first and third person
- [ ] Player animation set (locomotion, combat) on the chosen body

**Gate 1:** a 10-minute fight loop in Lvl_Hollow that you'd happily replay; dedicated server + 2 clients feel the same as offline.

---

## Stage 2. Gather, craft, trade loop (GDD Phase 2)

### Characters and progression
- [ ] Character creation screen: origin (5 homelands), face/body sliders, hair, scars
- [~] Skills system: classless use-based skills (#37 merged with 14 presets; expand/tune MVP skills, cap vs. uncapped rust/atrophy curves, and skill-aware power rating in **PR #75**)
- [ ] Gear tiers I to III (keep base vitals flat; asymptotic combat curves + risk-indexed upkeep for higher tiers)
- [ ] Character sheet showing skills and progress

### Gathering
- [~] Mining, logging, skinning, herbalism with node actors, tools, animations, respawn (core `ADAGatherNode` & butchery merged; add animations, meshes, tool wear)
- [ ] Gather nodes placed across the map (designer placement tool)

### Crafting
- [~] Stations: smelter/forge, tannery, loom, sawmill/carpenter bench (`ADACraftingStation` merged in #43; place & dress in towns)
- [ ] Recipes for smithing, armoring, bowyery, tailoring, carpentry (596 items imported; make recipes and icons for the MVP subset, every recipe assigned a station and training skill)
- [ ] Crafting UI, quality outcomes, durability and repair
- [~] Maker's marks & gear provenance on crafted weapons/armour (**PR #69** in progress)
- [ ] Item icons from the RPG icon packs; 3D meshes for every craftable MVP item

### Inventory and economy
- [x] Inventory, equipment, bags, weight; Tether slots (3)
- [~] Loot drops, corpse looting by zone rules, and forensic inspection of remains/death sites (drops merged; forensics in **PR #70**)
- [~] Town market with buy and sell orders, taxes, repairs (order books & UI merged; connect full MVP item catalog & repairs)
- [ ] Turn on NPC market trading (`bNpcTradingEnabled`) once NPC saves & 1-year survival tuning (**PR #78**) are proven
- [~] Dated regional trade hearsay & craftable/tradeable physical survey maps (**PR #71** needs UHT units fix)
- [ ] Economy dashboard: faucets, sinks, wages, coin supply logged hourly
- [~] Headless seeded 1-year ecological & economy simulation runner (**PR #78** built; fix food/tool starvation collapse)
- [ ] Bank / storage in town

### World content & systemic bridges for the slice
- [ ] Pick the MVP region (~4 km²): Heartvale edge (safe), one borderland, one wilds area
- [ ] Zone volumes with rules: heartland durability only, borderland drop carried goods, wilds full loot minus Tether
- [ ] Real art in the slice: terrain materials, foliage, medieval kit buildings replacing grey boxes (Dark Medieval Environment Megapack mood)
- [ ] Hub town with market, stations, notice board, shrine, tavern
- [~] Diegetic village health tells (hearth smoke, muffled death bells, fouled-well crosses/salt rings, dynamic crow density — **PR #67** needs C4459 fix + asset wiring)
- [~] Gameplay-active weather & seasons (cold/wet stamina chill, temperature-scaled spoilage, rain/fog combat & stealth modifiers — **PR #73** needs C4459 fix + FX/audio wiring)
- [~] Repairable communal public works (broken bridges, fords, silted mills, fouled wells, roadside salt trenches — **PR #74** passed tests; place in slice)
- [ ] Onboarding: origin prologue (~30 min), tutorials for market/crafting/contracts, first-risk guided trip
- [x] Notice-board contracts / job board work orders from NPC needs (merged in #23/#43; expand premises)
- [~] One barrow delve (instanced, 3 to 5 players) with a boss — boss phase & 1–5 player scaling in **PR #97** (429/429 PASS); wire delve instance map & boss BP
- [ ] One Rootrot incursion world event (with real parish win/loss consequences)
- [~] Rootrot spread simulation along boundary lines, verges, drains, well-rings; salt stops it; partial burns sucker — `UDAWorldCrisisSubsystem` & node-graph spread in **PR #98** (430/430 PASS); wire visual vines/salt actors after merge
- [ ] Music and ambient sound per zone, day/night, weather audio
- [~] D&D d20 world skill checks: lockpicking barrow/smuggler chests, dialogue haggling/persuasion, herbalism/medicine & tavern dice for coin — rules in **PR #83** (431/431 PASS); `ADABarrowChest` in **PR #84** (430/430 PASS); `ADATavernDiceTable` in **PR #88** (430/430 PASS)
- [~] Buried Parish Bells & dowsing-rod treasure hunts across Sundered Reach — `ADABuriedBell` in **PR #84** (430/430 PASS); `FDADowsingLogic` in **PR #88** (430/430 PASS); place in `Lvl_SunderedReach`
- [~] Causal ecological ripples: over-hunting shifts wolf raids, burned Rootrot ash boosts rare herbs, fouled wells drive NPC migration — `UDACausalEcologySubsystem` & tests in **PR #86** (431/431 PASS); wire to gather/encounter/NPC subsystems after merge

**Gate 2:** a new player can gather, craft and equip a Tier II weapon within 90 minutes, and it's fun.

---

## Stage 3. Online slice (GDD Phase 3)

### Engine and server
- [ ] UE source build (needed for a dedicated server target; launcher build can't compile DAServer)
- [ ] DAServer target compiles and runs headless
- [ ] Iris replication / replication graph evaluation, relevancy distances, GAS minimal replication
- [ ] Server authority audit for movement, combat, inventory, trade; validate every client RPC
- [ ] Performance budgets: 60 fps with 100 players visible, 30 Hz server tick, under 30 KB/s per player

### Backend
- [ ] Accounts and login (EOS) and a login service
- [ ] PostgreSQL persistence: characters, items, NPC records, guilds, territory; writes within 5 s
- [ ] Nakama (self-hosted) + Go services as in the architecture plan
- [ ] Character select screen, multiple characters
- [ ] Save/version migration strategy (so wipes aren't needed after alpha)

### Social
- [~] Guilds: ranks, permissions, bank with ledger, up to 200 members (core & treasury safety merged; reconcile 100 vs 200 cap & add guild UI)
- [x] Text chat: nearby, region, guild, party (`/p`), whisper, ignore, rate limits & admin mute (merged in #41 & #65)
- [x] Party/group system: invites, friendly-fire rules, shared kill credit, exclusive loot window, HUD party frame (merged in #44)
- [ ] Friends list, block, report

### Testing infrastructure
- [ ] Headless bot clients (Gauntlet) for load tests
- [ ] 24-hour soak test with 100 players (real or bot), no item loss
- [ ] Crash reporting and server logs
- [ ] Rent the first playtest server (Hetzner US, within $150/month)

**Gate 3:** 100 concurrent players on one server at 30 Hz for 24 hours, no item loss.

---

## Stage 4. Territory MVP (GDD Phase 4)

- [ ] One claimable keep: raise banner, palisade → timber keep upgrade, weekly upkeep
- [~] Siege: declaration with 24 to 48 h notice, defender's weekly window, objective capture (`FDATerritoryMap` & volumes merged; add ram + banner capture visuals & UI)
- [ ] Siege ram crafting and use
- [~] PvP rules: infamy bounties, Tether, seasonal PvP rules (#36) & skill-aware power rating (**PR #75**); witness-driven local law & faction redemption (weregild / Ashen Bell penance) in **PR #68**; add warhorn, morale, last stand
- [ ] Newcomer protection
- [ ] Faction standing and region influence visible to the player
- [~] Hire NPCs as guards for the keep (`DAHireSubsystem` merged; add bodied guard patrols at keeps)
- [ ] Closed playtests with outside players; measure "return for a 3rd session" (target 60%)
- [~] Information asymmetry: faction tabards/disguises, forged writs, planted tavern rumours & smuggling past gate tolls — `UDAInformationAsymmetrySubsystem` & tests in **PR #87** (431/431 PASS); wire to gate/merchant/tabard UI after merge

**Gate 4 (MVP done):** 25 v 25 siege playable end to end; MVP success criteria in the GDD all pass.

---

## Stage 5. Alpha → early access → launch (GDD Phase 5)

### Content scale-up
- [ ] More regions of the Sundered Reach (World Partition, region servers with border crossings)
- [~] Remaining skills toward ~40, mastery perks at 50/75/100 (or uncapped logarithmic mastery + muscle-memory rust above comfort floor), tiers IV and V — uncapped logarithmic mastery & rust rules in **PR #99** (430/430 PASS)
- [~] Mentorship / apprenticeship sparring & player-authored skill treatises/manuals — `UDAMentorshipSubsystem` & tests in **PR #89** (430/430 PASS); wire to `UDASkillComponent` & item crafting after merge
- [ ] Mounted combat, mounts and breeding, horse meshes
- [~] Multiple markets, caravans and carts that can be ambushed, minting, work orders between players — `UDACaravanSubsystem` & escrow/ambush tests in **PR #91** (430/430 PASS); wire cart actors & UI after merge
- [~] Player towns, housing plots, furniture, decoration — `UDAHousingAndAllianceSubsystem` plot/furniture/upkeep rules in **PR #99** (430/430 PASS)
- [~] Heraldry editor, guild alliances (3 guilds / 300 cap), guild progression — heraldry & 3-guild/300-cap alliance rules in **PR #99** (430/430 PASS)
- [ ] Rootrot citadels (10 to 20 players), more barrow delves, solo trials
- [ ] Full faction quest lines for all 10 powers
- [~] Warlord rises world event, seasonal droughts/hard-winter crises & events — `UDAWorldCrisisSubsystem` crisis triggers & resolution in **PR #98** (430/430 PASS)
- [ ] The Chronicle (world history record) visible to players
- [~] Courier mail, letters and books as items, in-game calendar — `UDACourierMailSubsystem` & sealed-letter/courier tests in **PR #90** (430/430 PASS); wire UI & calendar after merge
- [ ] Hollow Art magic: rules, cost, who learns it, how it's hunted
- [ ] Arenas (1v1, 3v3, 5v5, normalised stats)
- [~] Capture and ransom, champion duels, marked lords, contested relic sites — `UDADuelAndRelicSubsystem` & tests in **PR #92** (431/431 PASS); wire downed-capture & relic beacons after merge
- [ ] NPC population controller (births, deaths, migration), families and heirs, NPC tiers at scale (Dormant / Statistical / Simulated / Acted)

### Tech for launch
- [ ] Region servers and travel between them
- [ ] Market, guild, chat and telemetry services
- [ ] Client anti-cheat
- [ ] Opt-in proximity voice chat with block and report
- [ ] Patching / launcher pipeline, Steam depots
- [ ] Moderation moved from JSON to the backend database; GM tools for live ops
- [ ] Backups and disaster recovery for the database
- [ ] Monitoring, alerts, on-call plan for yourself
- [ ] Load test at launch scale (300 to 500 per region server)
- [ ] Controller support decision (plan now or PC only)
- [ ] Shipping build audit: dev cheats compiled out, no debug keys, no test maps

### Polish
- [ ] Full UI art pass with the purchased UI kits (theme asset, icons, fonts)
- [ ] Settings: graphics, audio, key rebinding, accessibility (subtitles, colourblind options)
- [ ] Performance pass on low/mid/high PCs
- [ ] Sound and music pass, VO if any
- [ ] Localisation decision (English only at NA launch?)
- [ ] Bug bash and stability pass

### Business and legal
- [ ] Final game title (DarkAge is a working title), trademark search
- [ ] Company / legal entity, bank account, taxes
- [ ] Steam page, capsule art, trailer, screenshots
- [ ] Pricing: $29.99 base, $12.99/month Patron (to test); Steam recurring billing; free trial length
- [ ] Decide on the tradeable Patron Writ
- [ ] Cosmetic shop and optional seasonal chronicle pass (cosmetics only, never power)
- [ ] Terms of service, privacy policy, EULA, code of conduct, refund policy
- [ ] Age rating (ESRB / IARC)
- [ ] Prizes stay in-game only (sweepstakes law); legal review if that changes
- [ ] Licence check of every third-party asset and plugin in the shipping build
- [ ] Hosting budget step-up: $300/month for closed alpha, growth only with revenue

### Community and launch
- [ ] Discord, website, devlog
- [ ] Closed alpha → closed beta → early access (4 of 9 pillars must pass their gates)
- [ ] Feedback and bug report pipeline
- [ ] Launch-day plan: server capacity, queue, status page, rollback plan
- [ ] Post-launch content calendar (the 20-year era plan in the GDD)
- [~] Living Chronicle: record real player feats (bosses, keeps, masterworks, bounties) and feed them into NPC dialogue & bard tales — core & dialogue in **PR #82** (431/431 PASS)

**Release gate:** every launch pillar you choose to ship passes its quality gate (plan: 4 minimum at early access, all 9 later).

---

## Decisions still open (yours to make)

- [ ] One shared clock for sky and NPCs (recommended)
- [ ] LFS paid storage vs. packs on your drive only
- [ ] Wars for the five new powers; confirm existing war fronts
- [ ] Core progression choice: hard skill-point cap (600/1,000) vs. uncapped logarithmic mastery with muscle-memory rust above a comfort floor (~40)
- [ ] Confirm core design choices marked "proposed": gear roles, zone risk tiers, regional markets, sieges
- [ ] Guild size: 100 (code) vs. 200 (GDD)
- [ ] Hollow Art rules
- [ ] Controller support
- [ ] Europe region timing
- [ ] Final title, price and trial length
- [ ] Which pillars ship at early access

---

## Reference & Automation
- **Manage & auto-sync this ToDo:**
  - Dashboard summary: `python ToDo/todo.py summary`
  - List / filter items: `python ToDo/todo.py list --status in_progress` (or `--section "Stage 0"`, `--search "weather"`)
  - Mark item status: `python ToDo/todo.py done <id_or_text>` | `start <id_or_text>` | `pending <id_or_text>` | `block <id_or_text>`
  - Add / edit / remove: `python ToDo/todo.py add "<section>" "<text>" [--status ...]` | `edit <id_or_text> "<new text>"` | `remove <id>`
  - Auto-sync with GitHub PRs & UE verification comments: `python ToDo/todo.py sync`
- GDD: https://claude.ai/artifact/BGtEEfwWfpqitSMuc9bYVN
- Architecture plan: https://claude.ai/artifact/L3DjeEsTR76Nchae7vFG3W
- NPC simulation design: https://claude.ai/artifact/A6u19VeMDmfXN6rp6v4iUM
- Repo technical docs: `Docs/TDD/`
