# DarkAge: to-do list from now until release

Last updated: 2026-12-22 (automated via `python ToDo/todo.py`).
Checked by hand on 22 Dec against master `068f37b` (PR #100 merged, Dec 21), every pull request up to #101, and the PC build results recorded in the Dec 21 version of this file. First written 19 Dec 2026.

Checkbox legend (managed by hand or with `python ToDo/todo.py`, which sits next to this file):
- `- [ ]` **Pending**: not started
- `- [~]` **In progress**: open branch or PR, or running now
- `- [-]` **Blocked / needs fix**: build or test failure, or waiting on a decision
- `- [x]` **Done**: merged to master or verified

Words used below:
- **UNBUILT**: written and pushed, never compiled in Unreal on the PC.
- **Draft**: open draft pull request, not ready to merge.
- **Under way**: a thread is working on it now. Don't start a second copy.

Test count at the last PC run (Dec 20): 427 of 427 `DA.` tests pass.

---

## Part 1. What landed since 19 Dec (done)

- [x] NPC bodies stack merged: #26 bodies, #27 walking errands, #28 talk window and nameplates, #29 faction/trade clothes, #30 CC bodies with faces, #31 wildlife, #32 smooth motion, #46 work animations, #55 work shifts
- [x] Admin suite merged: #45, #49, #51, #52, #53, #54, #56, #57, plus #61 playtest fixes and #76 admin extras
- [x] Minimap #47 and live ground view #48
- [x] Lore enemies and 4 bosses (#58), placeable from the spawn region dropdown; world populator places outlaw camps and bosses
- [x] NPC shopkeepers with a Trade section in the talk window (#59)
- [x] Faction and region NAMES shown instead of ids (#60)
- [x] Old saves give crafters their starting materials (#62)
- [x] Classless use-based skills with a point cap (#37)
- [x] In-game chat (#41) and party chat (#65); parties and grouping (#44)
- [x] First playable loop: crafting stations, merchant, starter kit, searchable remains, loop window (#43)
- [x] NPCs trade for their needs on regional markets (#42); NPC farms and animal pens (#40)
- [x] NPCs glance at and greet players (#38)
- [x] Infamy and bounty coin saved across restarts (#35); guild coin safety (#33)
- [x] Seasonal PvP rules on a UTC calendar (#36)
- [x] Power rating counts combat skill, not only gear (#75)
- [x] One-year world test (#78) and NPC food economy fixed: nobody starves across a year (#100)
- [x] CI pre-compile check for MSVC-only errors (#77), actions/checkout v7 (#66), build warnings fixed (#64)
- [x] Windows compiling guide (#63)
- [x] Quest panel and settings panel are on master (from the old ui-polish work)
- [x] Decided: NPC hours follow the sun (one shared clock). The fix is with the merge thread
- [x] Decided: the dressed map (branch `claude/project-thread-mupozr`) becomes the main map

---

## Part 2. Under way now (owned by other threads, listed so nobody doubles up)

- Living towns, stage 1 town ledger (#101, open, CI green, UNBUILT), then stages 2 to 8
- Free building: shared building record in a new DABuilding module (`feature/building-records`)
- Starting town built from your picture (palisaded river-island village, sized for 100 new players)
- World map work, and the dressed map becoming main (it is 13 commits ahead and 219 behind master, so it needs a careful merge)
- Things to do and discover
- Combat in C++ (`feature/combat-system-1-1` to `1-5`)
- UI polish
- Enemies and bosses follow-ups
- Paused drafts #67 to #74 being resumed (PC results in Part 3)
- Merge thread: the only place PRs are built, tested and merged on the PC

---

## Part 3. Open pull requests (cloud PR batch)

PC results are from the UE 5.9 checks recorded on Dec 20-21. Antigravity opened #79 to #99 on Dec 20-21; they compile and pass tests on the PC but nobody has reviewed them, several overlap work under way, and one mints coin. Each needs merge, hand to the owning thread, or close.

**Paused drafts (being resumed)**
- [~] **PR #67** village health tells (smoke, bell, crosses, crows). PC build FAIL: C4459 `Region` shadow in `DAVillageHealth.cpp`
- [~] **PR #68** witness-driven infamy and town law. PC PASS 406/406
- [~] **PR #69** maker's marks and history on crafted gear. PC PASS
- [~] **PR #70** forensic inspection of remains and death sites. PC PASS
- [~] **PR #71** trade hearsay and survey maps. PC build FAIL: UHT "Unrecognized units 'h'" in `DATradeHearsay.h`
- [~] **PR #72** escort quests groundwork and F10 hint size. PC PASS; escorts still off until the runtime is finished
- [~] **PR #73** weather and seasons affect survival, spoilage, senses. PC build FAIL: C4459 `Region` shadow in `DAWeatherEffects.cpp`
- [~] **PR #74** repairable public works (bridges, fords, mills, wells, salt trenches). PC PASS
- [x] **PR #101** living towns stage 1, town ledger. CI green, not built on PC

**Antigravity drafts (need review)**
- [~] **PR #79** playtest notes, docs only. Merge
- [~] **PR #80** move player and input assets into Content/DarkAge. Check against the dressed map merge first
- [x] **PR #81** playtest fixes: stations, gather nodes, merchants, settlements, 8 km map bounds. PC PASS 428/428. **Fixes the worst bugs in Part 4: merge first**
- [x] **PR #82** Living Chronicle, the GDD's "world that remembers" pillar. PC PASS 431/431
- [x] **PR #83** d20 lockpicking, haggling, field medicine, tavern dice. PC PASS 431/431
- [x] **PR #84** barrow chests and buried bells. PC PASS 430/430
- [~] **PR #85** dress settlements with Dark Medieval props. Overlaps the dressed map
- [~] **PR #86** causal ecology. PC PASS 431/431
- [~] **PR #87** information asymmetry (disguises, forged writs, planted rumours). PC PASS 431/431. Overlaps rumours/news and #71
- [x] **PR #88** tavern dice table and dowsing. PC PASS 430/430. Overlaps #83
- [~] **PR #89** mentorship sparring and skill treatises. PC PASS 430/430
- [~] **PR #90** courier mail, sealed letters, books. PC PASS 430/430
- [~] **PR #91** caravans and work orders. PC PASS 430/430, but **caravans carry a coin value, not goods, and pay 15% on arrival that nobody paid (mints coin)**. Fix before merging
- [~] **PR #92** champion duels, capture and ransom, contested relic sites. PC PASS 431/431
- [x] **PR #93** movement polish (crouch, air, vault hooks, sprint FOV). Hand to the combat thread
- [x] **PR #94** Lvl_Hollow full loop, lighting, props
- [~] **PR #95** combat feel (hit reactions, posture break, death montages, audio hooks). Hand to the combat thread
- [x] **PR #96** quest and AI polish, telegraph and death audio hooks. Hand to the enemies thread
- [~] **PR #97** enemy group tactics and boss phase scaling. PC PASS 429/429. Hand to the enemies thread
- [~] **PR #98** Rootrot node-graph spread and world crises. PC PASS 430/430
- [~] **PR #99** uncapped mastery, housing plots, guild alliances. PC PASS 430/430, but housing plots overlap free building and "uncapped mastery" goes against the GDD skill cap. Needs your call

**Old branches, unmerged**
- [ ] `feature/rumours-and-news` (WIP, no PR): news subsystem, notice board, Rumour topic in dialogue
- [ ] `feature/ui-polish` leftovers not on master: hire panel (H), job board panel, HUD prompt pill and toasts, quest tracker (quest log and settings ARE on master)
- [ ] Close as superseded: `feature/shopkeepers-escorts` (by PR 59 and PR 72), `feature/lore-enemies` (by PR 58)
- [x] **PR #102**: One clock for the sky and NPCs: NPCs work in daylight
- [x] **PR #103**: Hunt quests target nearby enemies; outlaw and Rootrot kills earn faction standing
- [x] **PR #104**: Finish quest log, job board, hirelings and settings screens; fix screen keys; UI polish (unbuilt)
- [x] **PR #105**: One hit path for combat: guard, parry and posture work against enemies (unbuilt)
- [x] **PR #106**: feat(world,crafting): Fable-style renown/titles and D20 craft quality
- [x] **PR #107**: feat(crafting): monster trophy catalysts and outlaw salvage
- [x] **PR #108**: feat(dice): curved 3d88 (264-scale) bell-curve skill & craft engine
- [x] **PR #109**: Building record for player and NPC structures
- [x] **PR #110**: Revive and execute downed players
- [~] **PR #111**: Fill in the empty half of the Sundered Reach: terrain, settlements and roads (unbuilt)
- [x] **PR #112**: Ambience and music by place, time, weather and fights (unbuilt)
- [x] **PR #113**: Boss posture and heavy enemy attacks (unbuilt)
- [x] **PR #114**: Wild horse herds and town animals (unbuilt)
- [x] **PR #115**: Keep settlement hens alive through spring (unbuilt)
- [x] **PR #116**: Dressed Sundered Reach becomes the main map (unbuilt)
- [~] **PR #117**: Guilds hold up to 200 members (unbuilt)
- [x] **PR #118**: Exploration: 53 places to find, riddles, collections and a journal (unbuilt)
- [x] **PR #119**: Living towns: towns raise, board up and lose buildings (unbuilt)
- [x] **PR #120**: Give the lore enemies bodies, clothes and weapons (unbuilt)
- [x] **PR #121**: Character creation: homelands, looks and saving (unbuilt)
- [~] **PR #122**: Starting town from the reference picture (unbuilt)
- [~] **PR #123**: Uncapped skill mastery (unbuilt)
- [~] **PR #124**: Harder trees, ore, herbs and recipes so every skill can pass 100 (unbuilt)
- [x] **PR #125**: fix(world): zone risk volumes, quiet wildlife fallback, and market NPC facing
- [x] **PR #126**: chore(render): disable path tracing and hardware ray tracing for play
- [x] **PR #127**: feat(economy): hourly economy dashboard, coin supply ledger, and da economy command
- [x] **PR #128**: feat(bank): wire bank vault interaction, replication callbacks, and end-to-end tests
- [x] **PR #129**: feat(ui): accessibility settings, colour-blind zone palettes, subtitles, and text scale
- [x] **PR #130**: feat(items): gear durability, condition tiers, and server repair
- [x] **PR #131**: fix(world): ensure DirectionalLight is Movable before rotating sun/moon
- [x] **PR #132**: feat(items): server-authoritative consumables (food buffs, potions, bandages)
- [x] **PR #133**: feat(combat): death summary (lost items, remains location) and respawn choice
- [x] **PR #134**: Draw buildings piece by piece and send them to every player (unbuilt)
- [~] **PR #135**: Make salves and food usable (unbuilt)
- [x] **PR #136**: Package and smoke-test the dedicated server (unbuilt)
- [x] **PR #137**: Icons for crafting materials, foods, salves and recipes (unbuilt)
- [x] **PR #138**: First-hour guide: next step on the HUD, hints from townspeople (unbuilt)
- [x] **PR #139**: Barrow dungeon kit: chambers, crypts, corridors and stairs (unbuilt)
- [x] **PR #140**: Apply PR #111 world terrain + PR #122 starting town to Lvl_SunderedReach
- [~] **PR #141**: Player building: stake a plot and build piece by piece (unbuilt)
- [x] **PR #142**: Parry stagger and riposte (unbuilt)
- [x] **PR #143**: Barrow gates: a party's way into its own dungeon and back (unbuilt)

---

## Part 4. Bugs on master right now

From the Dec 20 dedicated server + 2 client playtest (`Docs/Playtest/2026-12-20.md` on #79) and the Dec 19 playtests.

**Breaks the game loop on the main map**
- [x] No market regions: no `DAMarketRegion` assets and no market volumes, so the B Market screen can't trade (#81 partly)
- [x] World populator spawns 3 crafting stations with no station tag and 4 gather nodes that are all trees, so you can't smelt, tan, cook or mine (#81)
- [x] No settlements or merchants placed by the populator on the Sundered Reach in that run: 0 NPCs, no shops, no greetings (#81; check against the dressed map, which places settlements)
- [ ] No zone risk volumes anywhere, so dying never drops anything and the wilds are as safe as town
- [ ] Map screen bounds are 2 km x 2 km, the land is 8 km x 8 km (`Config/DefaultGame.ini` lines 52-53)

**Feels broken**
- [ ] Sky day and NPC day on different clocks (fix decided, with the merge thread)
- [ ] CC NPC bodies use the pack's colour-coded demo material: need a real skin material
- [ ] Sundered Reach has no weather regions; nothing in gameplay reads weather yet (#73 covers gameplay)
- [ ] Market NPCs don't face each other
- [ ] Clients stall 60+ seconds in `FlushAsyncLoading` after joining; two DX12 clients plus a server can run a 16 GB PC out of memory (path tracing shaders compiling)
- [ ] Crow mesh warning when the Animal Variety Pack isn't copied in (needs a quiet fallback)
- [ ] Python name clash on `ADAGatherNode` (`bCustomRules` vs `CustomRules`)
- [ ] Hunt quests only ask for bandits, wolves, skeletons and brutes, not the new lore enemies; kills of Rootrot or outlaw enemies don't move faction standing
- [ ] 37 of 43 settlements are Saltgrass and 6 are Barrow Clans; the other 8 powers hold no towns
- [ ] No settlement is near enough the sea to make salt (salt is what stops the Rootrot); 24 of 43 have no ore within 600 m
- [x] Banned-while-playing message (fixed in #61, check on PC)

**Housekeeping**
- [ ] Never push the local commit 01ceec5 (about 3,600 pack files, repo is public)
- [ ] Your 111 uncommitted files stashed on the PC on Dec 21: decide what to keep
- [ ] Decide: paid GitHub LFS vs. packs only on your drive; decide whether the repo stays public
- [ ] Replace the old "DA Framework" docs in Docs/GDD and Docs/ADR with pointers to the real GDD
- [ ] Clean up about 60 merged or stale branches (needs your OK, deleting branches)
- [ ] Self-hosted CI runner for full Unreal builds
- [ ] Licence check for every pack actually used

---

## Part 5. What the game is still missing, in order of how much a player would feel it

Things under way in Part 2 are left out. Each line says roughly how big it is.

1. **Make the existing loop work on the main map** (small). Market regions, zone risk volumes around wilds and enemy camps, tagged stations, mixed gather nodes, merchants, correct map bounds. Everything is coded; it just isn't placed. Without it, a new player can't trade, craft past an axe, or lose anything.
2. **Sound and music** (medium). There is no audio system: no music, no ambience, no footsteps, no weapon or UI sounds, no weather or day/night sound. Nothing makes a world feel alive faster. You own music and sound packs.
3. **Character creation and character select** (medium). Players can't choose a look, an origin or a name, and there's only one character. The CC bodies already used for NPCs (faces, sexes, clothes) can be reused.
4. **First-hour guidance** (medium). Quest tracker on the HUD, objective markers on the map and compass, short contextual tips, a guided first route out of the starting town. Without it players won't find what's there.
5. **Gear you can see** (medium). Weapons and armour showing on the player's body when equipped, and on other players. Check with the combat thread first, it may already cover weapons.
6. **Travel across 8 km** (large). Horses and riding, or at least carts, ferries and waystations, plus fast travel rules (none inside the Rootrot). No horse mesh found in your packs yet; check the African Animals and stable packs, or buy one.
7. **Dungeons** (large). One instanced barrow delve for 3 to 5 players with a boss and chest (the GDD's MVP has one). #84 has chests and bells, #97 has boss phase scaling.
8. **Guild screen and territory/siege screens** (medium). Guilds, territory claims and sieges exist in code but have no UI, and no claimable territory is placed in the map.
9. **The Rootrot you can see and fight** (large). Spread along boundary lines, verges, drains and well-rings, blight visuals on the ground, cleansing rites, salt, incursion events. #98 is a start.
10. **Loot and rewards with variety** (medium). Item quality and rarity, consumables (food buffs, potions, bandages), trophies worth showing, reasons to go back to the wilds.
11. **Death and respawn experience** (small). Downed state with revive or execute, a death screen showing what you lost and where your remains are, respawn choice (shrine, guild hall, keep).
12. **Performance and streaming** (medium). Fix the join stall, turn off path tracing for play, scalability presets, World Partition streaming distances, a frame budget check with 50 NPC bodies and wildlife on screen.
13. **Social basics** (medium). Friends list, emotes, player inspect, trade window between two players, mail (#90).
14. **Housing and decoration** (large). Part of free building's later stages; listed so it isn't forgotten.
15. **Accessibility and settings** (small). Subtitles for barks, colour-blind options for zone and enemy markers, text size, controller support decision.
16. **Online for real** (large). Source engine build, DAServer target, accounts and login, a database instead of save files, character select from the server, a rented test server. Needed before any outside playtest.
17. **Crash reporting and telemetry** (small). Know when and why the game crashes, and where players go and quit.

---

## Part 6. The road to release (stages and gates)

### Stage 0. Clear the backlog
- [ ] Build, test and merge #101, then the paused drafts #67 to #74 as each is finished
- [ ] Sort the Antigravity drafts #79 to #99 (Part 3)
- [ ] Merge the dressed map into master and make it the main map
- [ ] Fix the main-map loop bugs (Part 4, first group)

**Gate 0:** on the main map you can walk from the starting town, see NPCs living their day, talk, buy, take a quest, gather four kinds of things, craft at four stations, sell on the market, fight lore enemies, die in the wilds and lose what you carried.

### Stage 1. Combat prototype (GDD Phase 1)
- [x] Light melee, block, dodge with i-frames, stamina costs, heal ability, lock-on component, projectiles, respawn shrines (in code)
- [ ] MVP weapon set: sword and shield, spear, bow, two-handed axe (combat thread)
- [ ] Light, medium and heavy armour with real differences
- [ ] Parry, posture break, downed state (20 s, revive or execute)
- [ ] Hit reactions, death animations, impact effects, weapon trails, combat sound (#95)
- [ ] Enemy group tactics and boss phase scaling (#97)
- [ ] Camera polish for first and third person
- [ ] All combat tuning in data assets or project settings

**Gate 1:** a 10-minute fight loop you'd happily replay, and it feels the same on a dedicated server with two clients.

### Stage 2. Gather, craft, trade loop (GDD Phase 2)
- [x] Inventory, equipment, three Tether slots, crafting stations, merchant, regional markets, zone risk tiers, death loot, skills with cap (in code)
- [x] NPCs eat, farm, work shifts, trade on markets, keep shops (in code)
- [ ] Character creation and select (Part 5 item 3)
- [ ] 15 MVP skills tuned, gear tiers I to III
- [ ] Mining, logging, skinning, herbalism nodes placed with art and animations
- [ ] Recipes, icons and meshes for the MVP subset of the 596 imported items
- [ ] Quality outcomes, durability and repair
- [ ] Bank / storage in town (bank panel exists; check it works end to end)
- [ ] Economy dashboard: faucets, sinks, wages, coin supply logged hourly
- [ ] Headless seeded simulation runner (the one-year test is the start)
- [ ] Onboarding: origin prologue, first-hour guidance (Part 5 item 4)
- [ ] One barrow delve; one Rootrot incursion event
- [ ] Music and ambience (Part 5 item 2)

**Gate 2:** a new player can gather, craft and equip a Tier II weapon within 90 minutes, and enjoys it.

### Stage 3. Online slice (GDD Phase 3)
- [ ] UE source build; DAServer target compiles and runs headless
- [ ] Iris / replication graph evaluation, relevancy distances
- [ ] Server authority checked on every client request
- [ ] Accounts and login (EOS), character select from the server
- [ ] PostgreSQL persistence for characters, items, NPCs, guilds, territory, towns, buildings
- [ ] Nakama plus Go services as in the architecture plan
- [ ] Save migration plan so alpha needs no wipes
- [ ] Guild screen; friends, block, report
- [ ] Bot clients for load tests; 24-hour soak with 100 players, no item loss
- [ ] Crash reporting and server logs
- [ ] First rented test server (Hetzner US, inside $150 a month)
- [ ] Budgets: 60 fps with 100 players visible, 30 Hz server tick, under 30 KB/s per player

**Gate 3:** 100 players on one server at 30 Hz for 24 hours with no item loss.

### Stage 4. Territory MVP (GDD Phase 4)
- [x] Guild ranks, treasury, territory claims, upkeep, siege windows, objective capture (in code, no UI, nothing placed)
- [ ] One claimable keep placed in the map, with banner, palisade to timber keep upgrade
- [ ] Siege ram crafting and use; walls that break (free building stage 6)
- [ ] Warhorn, morale, last stand; champion duels and capture/ransom (#92)
- [ ] Newcomer protection
- [ ] Standing and region influence shown to the player
- [ ] NPC guards hired for the keep
- [ ] Closed playtests with outside players; target 60% come back for a third session

**Gate 4 (MVP done):** a 25 v 25 siege is playable end to end and the GDD's MVP criteria pass.

### Stage 5. Alpha to early access to launch (GDD Phase 5)

**Content**
- [ ] More regions on region servers with border crossings
- [ ] Remaining skills toward about 40, mastery perks, tiers IV and V
- [ ] Mounts, mounted combat, breeding
- [ ] Caravans that carry real goods and can be ambushed (#91 after its fix), minting, player work orders
- [ ] Player towns, housing, furniture (free building and living towns later stages)
- [ ] Heraldry editor, alliances (3 guilds / 300), guild progression
- [ ] Rootrot citadels for 10 to 20 players, more delves, solo trials
- [ ] Faction quest lines for all 10 powers; give the 8 empty powers towns
- [ ] Warlord rises and seasonal world events
- [x] The Chronicle shown to players (#82)
- [ ] Courier mail, letters and books (#90); in-game calendar
- [ ] Hollow Art magic
- [ ] Arenas (1v1, 3v3, 5v5)
- [ ] NPC births, ageing, migration (living towns stages 5 to 8)

**Tech**
- [ ] Market, guild, chat and telemetry services
- [ ] Client anti-cheat
- [ ] Opt-in proximity voice chat
- [ ] Patcher and Steam depots (branch `feature/auto-updater-launcher` exists, check it)
- [ ] Moderation moved from JSON files to the database
- [ ] Database backups and recovery; monitoring and alerts
- [ ] Load test at 300 to 500 players per region server
- [ ] Shipping build audit: dev cheats compiled out, no test maps

**Polish**
- [ ] UI art pass with the purchased UI kits
- [ ] Key rebinding, accessibility options
- [ ] Performance on low, mid and high PCs
- [ ] Sound and music pass
- [ ] Localisation decision
- [ ] Bug bash and stability pass

**Business and legal**
- [ ] Final game title and trademark search
- [ ] Company, bank account, taxes
- [ ] Steam page, capsule art, trailer, screenshots
- [ ] Pricing ($29.99 base and $12.99 a month to test), Steam recurring billing, free trial
- [ ] Patron Writ: sell it or not
- [ ] Cosmetic shop and optional season pass (cosmetics only)
- [ ] Terms of service, privacy policy, EULA, code of conduct, refunds
- [ ] Age rating (ESRB / IARC)
- [ ] Prizes stay in-game only, or get a legal review
- [ ] Licence check for every pack in the shipping build
- [ ] Hosting step-up to $300 a month for closed alpha

**Community and launch**
- [ ] Discord, website, devlog
- [ ] Closed alpha, closed beta, early access (4 of 9 pillars passing their gates)
- [ ] Feedback and bug report pipeline
- [ ] Launch-day plan: capacity, queue, status page, rollback
- [ ] Post-launch calendar from the GDD's 20-year era plan

**Release gate:** every pillar you ship passes its quality gate.

---

## Part 7. Decisions still yours

- [ ] Living towns open questions (childhood length, starvation deaths, can towns be abandoned, newcomers from off the map). Suggested answers are in the living towns doc
- [ ] Free building open questions (solo homesteads, raids on homes, copying castles). Suggested answers in the building doc
- [ ] Skill cap (GDD, in code) vs. "uncapped mastery" (#99)
- [x] Guild size: 200 (settled by user; reconcile 100 in code -> 200)
- [ ] Wars for the five new powers; confirm the war fronts
- [ ] LFS paid storage vs. packs on your drive; repo public or private
- [ ] Core design choices still marked "proposed" in the GDD (classless skills, gear roles, risk tiers, regional markets, sieges)
- [ ] Hollow Art rules
- [ ] Controller support
- [ ] Europe region timing
- [ ] Final title, price, trial length
- [ ] Which pillars ship at early access

---

## Part 8. Next pieces to start (don't overlap the work under way)

- [ ] **Sound and music**: a DAAudio layer for zone and time-of-day music, ambience that follows weather and settlement size, footsteps by surface, weapon, creature and UI sounds, using your owned packs. Picks up the audio hooks in PR 95 and PR 96 once they land
- [ ] **Character creation and select**: name, origin (5 homelands), CC body, face, hair and starting clothes, more than one character per account, saved with the player
- [ ] **First-hour guidance**: HUD quest tracker, objective markers on compass and map, contextual tips, and a guided first route out of the starting town (coordinate with the starting-town and things-to-discover threads on where it leads)
- [ ] **Review the Antigravity drafts**: go through PR 82 to PR 99 one by one, fix the coin minting in PR 91, hand PR 93, PR 95, PR 96 and PR 97 to their owning threads, and queue the rest for the merge thread
- [ ] **Dedicated server and packaging**: UE source build, DAServer target, a packaged client, fix the 60-second join stall and turn off path tracing for play. Needs turns on your PC through the merge thread

---

## Reference
- GDD: https://claude.ai/artifact/BGtEEfwWfpqitSMuc9bYVN
- Architecture plan: https://claude.ai/artifact/L3DjeEsTR76Nchae7vFG3W
- NPC simulation design: https://claude.ai/artifact/A6u19VeMDmfXN6rp6v4iUM
- Living towns design: https://claude.ai/artifact/D3jaeK1qXReEiFS5rqWeFB
- Free building design: https://claude.ai/artifact/6jKjZe7x1wPmEdE4GFpM2E
- Repo docs: `Docs/TDD/`, `CHANGELOG.md`, `Docs/Compiling-on-Windows.md`
