# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- Starting town: the palisaded river-island village from the reference picture, built into Lvl_SunderedReach by `stamp_start_town.py` and `build_start_town.py`, with 120 player starts on the overlook. Notes in `Docs/TDD/16-Starting-Town.md`
- World terrain: the empty basin that was 48% of the Sundered Reach becomes the country on the lore map, with rivers, lakes, coasts, 31 new settlements, 41 new roads and homes for all ten powers. `shape_world.py` makes it as data, `import_terrain.py` puts it on the existing landscape, and `dress_world.py` follows curved roads and keeps out of water. The water itself is not drawn yet. Notes in `Docs/TDD/15-World-Terrain.md`
- Buildings drawn piece by piece: structures with pieces are sent to clients as a packed list (`FDAPartList`, four bytes a piece) and drawn as instanced meshes from the medieval house kit, or as plain boxes on machines without it; collision is the same boxes everywhere (`FDAPartShape`). Pieces go up with progress, abandoned buildings lose roof pieces and ruins keep part of the ground floor. Building cells are now 3 m, the kit's real size, instead of 4 m. `DA.Building.TestCastle` builds a 3,000-piece castle, `DA.Building.Measure` logs its cost on server or client, `DA.Building.ClearDebug` removes it. Tests under `DA.Building.Pieces`; notes in `Docs/TDD/15-Building.md`
- Helping downed players up: press E beside a downed player and stay with them for 4 seconds. The bleedout waits meanwhile; being hit, doing anything else or walking off breaks it off. The server times and checks all of it, `ADACharacterBase::GetDownedState` gives the HUD the seconds left and the progress, and downed players can no longer use things in the world. Tests under `DA.Gameplay.Combat.Revive`
- Finishing off downed players: a player's heavy melee attack kills a downed player at once. Light attacks, arrows and enemies can't, party members and zones with player damage switched off are safe from it, and `bHeavyAttackExecutes` in DarkAge Combat turns it off. Enemies now leave downed players alone. Tests under `DA.Gameplay.Combat.Execute`
- Building record, new module `DABuilding`: one server-side record for every structure, whether an NPC household, town, guild or player owns it (`UDAStructureSubsystem`, `FDAStructureLedger`). Staked, building, standing, derelict and ruined states, progress or material deliveries, damage and repair, protected structures, plots that cannot overlap each other or registered roads and fields, and limits. Pieces with a support rule (`FDAStructureParts`) are stored but not drawn yet. Plain timber-framed houses rise, get boarded up and fall in, built the same on server and clients from a small replicated struct. Saved as the `DAStructures` world section. Settings under Project Settings > DarkAge Building, `DA.Building.ShowStates` shows one of each state. Tests under `DA.Building`; notes in `Docs/TDD/15-Building.md`
- One server hit path for swings, arrows and enemy attacks (`FDACombatHits::ServerApply`): enemy attacks can now be blocked at a cost and parried, enemies have posture (`MaxPosture`) and stagger when it breaks, the guard covers a 120 degree arc in front, a broken posture opens a critical window, and arrows train the bow skill. Stunned or downed characters can't act, swinging or dodging drops the guard, and tapping block no longer parries every time. All combat numbers are in Project Settings > DarkAge Combat. Tests under `DA.Gameplay.Combat.Hit`; notes in `Docs/TDD/15-Combat.md`
- Town ledger (unbuilt): `UDATownSubsystem` counts every settlement's people, trades, food, starving, goods, fields and deaths once a world day at noon, keeps 7-day averages and a mood, and saves them as the `DATowns` world section. Towns are founded once: one whose people all died no longer refills at the next restart (`bRefillEmptyTowns` or `da refound` bring it back). Each `ADASettlement` carries a land survey from `survey_land.py`. Admin views `da towns` and `da town <region>`. Tests under `DA.Livelihoods.Towns`; notes in `Docs/TDD/15-Living-Towns.md`
- Winter food: crop yields x4, winter cabbages, food listings capped at `MaxFoodListed` (presets 3) so the rest stays shareable, NPCs buy the cheapest meal on offer, and presets price farm food with `PriceHints`. The year test's placed world now has nobody starving at any season's end, and its survival checks fail the test again (tools made stays a warning, as ore comes from players)
- Hunt quests ask for what lives near the town: targets come from nearby enemy spawn regions (named after the town's region, or within 400 m of its homes, nearest first, at most four kinds, never bosses or shy animals), falling back to the configured hostiles (`DAQuestHostiles`, Quests|Hunt settings). Kills of outlaws and deserters now earn standing with the power they came from, and Rootrot kills with the Order of the Ashen Bell, the Rootwise and the Wellkeepers, bosses five times over (`FDAKillStandingRules`, saved in the faction ledger). Tests under `DA.Quests.Hostiles` and `DA.Livelihoods.KillStanding`; notes in `Docs/TDD/14-Lore-Enemies.md`
- Food sharing and settlement farms: neighbours feed hungry NPCs with no food from their spare stock (`FDANpcSharing`, `bNpcFoodSharing`, no coin moves); each `ADASettlement` registers its own village fields and hen runs at begin play (`bPlanFarm`); founding now includes farmers. Year test, placed world: 1.53, 1.23 and 1.16 meals per NPC per day from spring to autumn (was 0.17 then 0.00); winter still runs out
- NPC food economy, first fixes: NPCs buy whatever food their market has, not only roast meat; preset archetypes trade for their needs; farmers and labourers farm all day instead of working shift blocks. The year test's farm scenario goes from 0.83 to 1.50 meals per NPC per day in spring; winter still starves (see `Docs/TDD/07-NPC-Simulation.md`)
- One-year world test (`DA.Simulation.WorldYear`, test code only): all 43 Sundered Reach settlements founded as `place_settlements.py` founds them, stepped headless for a 96-day year with the NPC simulation, farms and NPC market trading, reporting each season who is alive, starving, eating, making tools and storing grain. Coin and item conservation fail the test; the survival checks are report-only (warnings with numbers) until the food economy is fixed, because on master every NPC is at zero food by day 5. Notes in `Docs/TDD/07-NPC-Simulation.md`
- Combat skill in the power rating: death-event power is now gear score plus combat skill with diminishing returns (`FDAPowerRatingRules` on `FDAInfamyRules::PowerRating`), so a veteran in cheap gear no longer escapes the infamy gap. Player weapon targets are rated by their best combat level plus gear instead of health (`bRatePlayerTargetsBySkill`, `PlayerChallengePerGearPoint`), so PvP keeps teaching past level 50 while farming newcomers teaches nothing. Tests under `DA.Gameplay.Infamy.Power.Skill` and `DA.Gameplay.Skills.PvP`
- Party chat: `UDAPartySubsystem` sets `UDAChatSubsystem`'s party resolver at begin play (and clears it on shutdown), so `/p` reaches the speaker's party and is refused outside one. `UDAPartySubsystem::GetPartyIdValue` for the resolver. Test `DA.Gameplay.Party.Chat.Routing`
- Lore enemies in `DAEncounters` (unbuilt): nine Rootrot enemies (beasts, root-touched, roots), an outlaw and a deserter for each of the ten powers, four bosses (the Knot at the Graft-Stone, the Seal-Eater, the Pyre-Warden, the One the Hills Gave Back) with phases and one trophy each, Rootrot and trophy items, a salt-tanning recipe, `OriginFaction` and `bRootrotTouched` on enemy definitions and kill events, Rootrot, outlaw camp and boss lair choices in the spawn region `StarterTable` dropdown so they can be placed without a spawn table asset. Tests under `DA.Encounters.Lore`; notes in `Docs/TDD/14-Lore-Enemies.md`
- World names (unbuilt): `FDAWorldNames` reads faction and region names from `Content/DarkAge/Data/World.json`, so dialogue, quest text and war banners say "the Great Marsh" and "the Hearthcrown" instead of `Region_GreatMarsh` and `EmberCrown`. IDs the file does not know are shown readably ("Region_OldMill" reads "Old Mill"). Tests under `DA.Simulation.WorldNames`
- Infamy saving and bounty coin safety: infamy records, the bounty board (player escrow is real coin), anti-abuse history and owed bounty payments are saved as the `DAInfamy` world section in the same checkpoint as the wallets, with times rebased onto the new server clock; every bounty coin movement now goes through plain-data `FDABountyPayouts`; a player whose save isn't loaded or isn't written can't post or receive bounty coin (it stays owed). Tests under `DA.Gameplay.Infamy.Payouts` and `DA.Gameplay.Persistence.Infamy`; notes in `Docs/TDD/09-Infamy-and-Bounties.md`
- World clock, sun, moon, seasons and weather in `DASimulation` (unbuilt): `ADAWorldEnvironment` replicates one world time read from the simulation clock (so the runtime 4:1 ratio is followed), `FDAWorldTime` computes sun and moon position, phase and season, and `FDAWeatherTimeline` rolls seeded, replayable weather per region (clear, overcast, rain, storm, fog, snow) with smooth transitions. The sun and moon turn on a separate, faster sky clock (default two real hours a day, tunable) while date, seasons, moon phase and weather stay on world time, and the clock is saved in the world checkpoint. Sky and cloud setups read `GetSkyState` and `GetWeather`; no sky asset is wired in. Tests under `DA.Simulation.World`; notes in `Docs/TDD/11-World-Time-and-Weather.md`
- NPC shops (unbuilt): carpenters, smiths, tanners and cooks keep shops; talking to one opens a Trade section in the talk window to buy their surplus and sell them their inputs at prices that follow their own stock and the regional market, paid purse to purse with nothing minted. `FDAShopLogic`, `UDAShopSubsystem`, `UDAShopComponent`, shop policy on NPC archetypes, shop settings, and tests under `DA.Livelihoods.Shop` and `DA.UI.Shop`; notes in `Docs/TDD/12-Livelihoods.md`
- Seasonal PvP rules in `DAGameplay` (unbuilt): a UTC season calendar as data (`UDASeasonCalendar`, `UDASeasonDefinition`: name, start, end, rule), one active `UDAPvPSeasonRule` that now also carries borderland death-loot and player-versus-player damage modifiers, `UDASeasonSubsystem` that switches the rule on the server (infamy through `SetSeasonRule`, loot through a new drop-rules hook on `UDAZoneRiskSubsystem`, damage in `UDAExecCalc_Damage`) and replicates it read-only to clients through `ADASeasonState`, six example rules (Blood Moon, Truce, Wardens' Watch, Plunder, Iron Skin, Hunting Season), `DA.Season.*` console commands, and tests under `DA.Gameplay.Season`; notes in `Docs/TDD/14-Seasonal-PvP-Rules.md`
- NPC identity: generated given and family names per faction (five built-in profiles), family names inherited through parent and sibling links, `FactionId` and `RoleTitle` on `UDANpcArchetype`, and `GetNpcTitle` for "Edda Wainwright, Wyrdkin tanner". Tests under `DA.Simulation.Naming`
- `DAEncounters` module (unbuilt): data-driven `UDAEnemyDefinition` (stats, telegraphed attacks, loot, aggro and leash), server-authoritative `ADAEnemyCharacter` with its own ability system and a pure `FDAEnemyBrain`, `ADAEnemySpawnRegion` filling a region from a `UDASpawnTable`, `ADABossCharacter` with phases, five code presets (wolf, bandit, skeleton, brute, Hollow Warlord), and tests under `DA.Encounters`. `DAQuests` (unbuilt): quests generated from NPC hunger, safety and grievances/rumours, server-side board, accept, kill credit and all-or-nothing turn-in paid through the wallet, rewards paid out of the asking NPC's own purse (`IDAQuestNpcPurse`, adapter pending NPC market trading), templated dialogue built from NPC needs and memories (never LLM-generated), `DA.Quests` tests; see `Source/DAQuests/HANDOFF.md`
- Classless, use-based skills in `DAGameplay` (unbuilt): no classes or character level; landing hits trains the weapon's skill, gathering trains Woodcutting, Mining or Herbalism, crafting trains Smithing, Leatherworking, Woodworking or Cooking. Gear sets the role and skill scales it (weapon damage and stamina cost, gather yield, craft time). A total skill-point cap with Raise, Lock and Lower per skill, a challenge rule (trivial targets teach nothing), repeat, fatigue and spacing limits, all tunable in Project Settings > DarkAge Skills. `UDASkillDefinition` data assets (`DASkill`) with 14 code presets, `UDASkillComponent` on `ADAPlayerState` (server-only gains, owner-only replication), saved as player section `DASkills`, plain `FDASkillSet` data an NPC can hold, and tests under `DA.Gameplay.Skills`; notes in `Docs/TDD/14-Skills.md`
- UI: Map screen on M (picture, you and your facing, market regions, risk zones), market moved to B, compass on the HUD, and a data-driven `DAUITheme` so the purchased UI kits can skin the screens (assets and settings in `Docs/UI-Asset-Wishlist.md`)
- `DAUI` module (client-only, unbuilt): in-game window with Character (bags, gear, three Tether slots), Market (browse, order form, own orders, collect) and Bounties (board, post form) screens, opened with I, M and J, plus a combat HUD (health, shield, stamina, mana, dodge window) and an E interaction prompt for actors implementing `IDAInteractable`. Screens build their layout in C++ and only call the existing `Request*` functions; tests under `DA.UI`
- NPC bodies glance at and greet players (unbuilt): client-side head and eye look-at in `UDALocomotionAnimInstance` (eased, clamped, neck/head/eye bones for mannequin, Character Creator and MetaHuman rigs), `FDANpcGlance` picking who to look at, and server-chosen greetings (`FDANpcGreetingRules`: mood, needs, grief, memories of the player, infamy tier) sent as a two-byte unreliable multicast and shown under the nameplate, with a gesture clip hook and `OnGreeted`. Tuning under DarkAge Simulation > NPC Bodies > Glance and Greetings. Tests under `DA.Gameplay.Animation.LookAt`, `DA.Simulation.NpcBody.Glance` and `DA.Simulation.NpcBody.Greeting`
- Item and recipe foundation in `DAGameplay`: `UDAItemDefinition` and `UDARecipeDefinition` primary data assets, registered with the Asset Manager
- `FDAInventory`, an actor-free inventory struct shared by players and the server NPC simulation, with all-or-nothing add, remove, move/split/merge/swap, exchange and craft
- NPC farms and animal pens in `DALivelihoods/Farming` (unbuilt): village fields and household plots with seasonal crops (wheat, turnips, cabbages) that NPCs sow, tend and harvest; chicken, pig and goat pens that NPCs feed from their own stock, collect eggs and milk from, and slaughter when food runs short; household sites pass to the family on death. Harvests land in NPC inventories as shared items (new grain, turnip, cabbage, egg, goat milk and bread items, a Bake Bread recipe, a Farmer archetype role, farm food on every archetype's menu). Placeable `ADAFarmPlotMarker` / `ADAAnimalPenMarker`, `UDAFarmSettings`, saved as the `DAFarms` world section. Tests under `DA.Simulation.Farming`; setup in `Docs/TDD/14-Farming.md`
- `UDAInventoryComponent` on `ADAPlayerState`: server-only changes, owner-only fast-array replication, validated client request RPCs and timed crafting
- `UDAItemCatalogSubsystem` for ID lookups, and automation tests under `DA.Gameplay.Inventory`
- In-game chat (unbuilt): nearby (distance), region (the market region you stand in), guild, party (hook for the party system) and whisper channels plus server-only system lines, all routed on the server from its own state (`FDAChatRouter`, `UDAChatSubsystem`, `UDAChatComponent` on `ADAPlayerState`). Lines are cleaned (control and invisible characters removed) and refused past 200 characters; per-player rate limit (burst of 5, then one every 2 s), repeat blocking, moderator mutes and silent, one-way ignore lists. `DAUI` chat box (`UDAUIChatBox`, `UDAUIChatSubsystem`): Enter or / to type, channel tabs, scrollback, `/s /rg /g /p /w /r /ignore /unignore /help`, and a hook for other slash commands. Tests under `DA.Gameplay.Chat`
- Equipment with three Tether slots: actor-free `FDAEquipment` rules, `UDAEquipmentComponent` on `ADAPlayerState` (server-only changes, gear stats as Infinite gameplay effects, owner-only contents plus visible-gear IDs for others), tunable `UDAEquipmentLayoutAsset`, and tests under `DA.Gameplay.Equipment`. Tether gear grants stats only when it stands in for an empty regular slot; lowering a max vital clamps the current value (tests under `DA.Gameplay.Vitals`)
- `DASimulation` module: actor-free NPC records (needs, shared-item inventory, permanent death, family and memory placeholders), `UDANpcArchetype` data assets, and a server-only `UDANpcSimulationSubsystem` that steps the living world at a 4:1 sim-time ratio in fixed steps
- NPCs trade for their needs on their home region's market (unbuilt): with `TradePolicy.bTradeForNeeds` an NPC buys the food it eats and the inputs its work recipes use, and sells whatever else it holds (craft surplus, harvests, loot), never under its input cost plus margin. Prices follow a smoothed regional memory of recent trades inside a band around each item's base price. Caps per NPC (`MaxCoinsPerVisit`) and per region per sim day for all NPCs (`NpcMarketLimits` in Project Settings) stop flooding and draining. Fixes an NPC cancelling and re-placing a good buy order every other visit, and an NPC waiting on a resting bid when an ask inside its ceiling was there to take. Tests under `DA.Simulation.Trade.Needs`
- NPCs eat, rest and craft from the shared recipes through `FDAInventory`; `DA.Sim.*` debug console commands; automation tests under `DA.Simulation`; docs in `Docs/TDD/07-NPC-Simulation.md`
- Regional markets in `DAGameplay`: coin purses (`FDACoinPurse`, `UDAWalletComponent`), per-region order books (`FDARegionalMarket`) with escrow, price/time matching, partial fills, cancels and claims, a `DAMarketRegion` data asset for per-region fees and tax, `UDAMarketSubsystem` on the server, `UDAMarketComponent` for player requests, `ADAMarketRegionVolume`, and automation tests under `DA.Gameplay.Market`
- First playable loop (unbuilt): crafting stations (`ADACraftingStation`, `Station.*` recipe tags, checked on the server at the start and end of a craft), a merchant with a finite saved purse and shelves (`ADAMerchant`, `FDAMerchantLogic`, `UDAShopperComponent`, `IDAMerchantTrader`; buys below what it sells for, price-checked requests), a once-only starter kit that wears the axe, searchable remains (`ADALootContainer` is now interactable), and a loop window plus feed in `DAUI` for crafting, trading and looting. Tests under `DA.Gameplay.Loop` and `DA.UI.Loop`; setup guide in `Docs/TDD/14-First-Playable-Loop.md`
- Zone risk tiers and death loot: `ADAZoneRiskVolume` and `UDAZoneRiskProfile` data assets, `UDAZoneRiskSubsystem` tier lookup and server-only death drops (Safe nothing, Partial a seeded share, Full everything but Tether), server-owned `ADALootContainer` with validated loot RPCs, a player death event for infamy, and tests under `DA.Gameplay.ZoneRisk`
- Infamy and bounties: server-only infamy for killing meaningfully weaker players (scaled by power gap, zone tier and a seasonal PvP rule data asset), online-time decay, a self-defence rule (no infamy for killing someone who started the fight), automatic bounties at tier thresholds, player-funded bounties with escrow, claim rules against self, funder, alt/guildmate, repeat-kill and cooldown abuse, coins through an `IDABountyCoinBank` interface, a replicated nameplate tier on `ADAPlayerState`, a gear-score power rating, and tests under `DA.Gameplay.Infamy`
- Parties (unbuilt): server-only groups with invites (timed, flood-capped), accept, decline, leave, kick, leader transfer, disband, a tunable size cap, offline clean-up and leader handover (`FDAPartyRoster`, `UDAPartyRulesAsset`), `UDAPartySubsystem`, `UDAPartyComponent` on `ADAPlayerState`. Partymates do no damage to each other unless the rules allow friendly fire everywhere or in chosen zone tiers; they earn no infamy and claim no bounties on each other, including for 10 minutes after leaving (anti leave-kill-regroup); nearby partymates share creature kill credit; a player killer's party shares the exclusive loot window. Infamy now takes extra named association sources beside the guild one. Party chat hook (`GetChatRecipients`, `MakeChannelName`, `OnPartyEventNative`), a C++ party frame on the HUD restylable through a Blueprint subclass, `DA.Party.Dump` and `DA.Party.Invite` dev commands, and tests under `DA.Gameplay.Party`. Parties are not saved
- `DASimulation` module: actor-free NPC records (needs, shared-item inventory, permanent death, family links and memories), `UDANpcArchetype` data assets, and a server-only `UDANpcSimulationSubsystem` that steps the living world at a 4:1 sim-time ratio in fixed steps
- NPCs eat, rest and craft from the shared recipes through `FDAInventory`; `DA.Sim.*` debug console commands; automation tests under `DA.Simulation`; docs in `Docs/TDD/07-NPC-Simulation.md`
- Old NPC saves get starting materials (unbuilt): the NPC save section is now version 2; loading a version 1 save gives every living NPC whatever of its archetype's starting items it lacks, once. Test `DA.Simulation.Persistence.OldSavesGetStartingItems`
- NPC memories: bounded per-NPC memory of who did what to whom, where and when, with source, hops, confidence and salience; half-life fading and least-salient eviction (`FDANpcMemoryBank`)
- NPC family links (parents, spouse, former spouses, children, siblings) made both ways through checked link functions; kept after death, with grief memories for living relatives
- Rumour between NPCs in the same region (`FDANpcSocialSystem`): seeded, deterministic retelling that loses confidence and detail each hop and can escalate the story but never changes the culprit; per-tick conversation budget; dead NPCs neither tell nor hear
- `GetBeliefsAbout(Region, Player)` query for later infamy and bounty rules, `KillNpcBy` and `ReportIncident` on the simulation subsystem, `DA.Sim.Memories`, `DA.Sim.Beliefs` and `DA.Sim.Gossip` console commands, and memory, family and rumour tests under `DA.Simulation`
- Server persistence in `DAGameplay`: player bags and coin, and every region's market (orders, escrow, claims) saved in atomic, versioned checkpoints with migrations, crash recovery and a conservation check on load (`UDAPersistenceSubsystem`, `FDAPersistenceCore`, `FDAFileSaveStore`), and automation tests under `DA.Gameplay.Persistence`
- Guild territory and sieges: server-only guilds with ranks, invites, join cooldown and a treasury (`FDAGuildRoster`), coins through an `IDAGuildCoinBank` interface, territory claims and daily upkeep tied to zone tiers, weekly UTC siege windows, siege declaration with notice and escrow, objective capture with hold-all-to-win (`FDATerritoryMap`), `UDAGuildSubsystem`, `UDAGuildComponent` on `ADAPlayerState`, placed `ADATerritoryVolume` and `ADASiegeObjective` actors, sanctioned-war kills that give no infamy, and tests under `DA.Gameplay.Guild` and `DA.Gameplay.Territory`
- Comprehensive README.md with architecture diagrams, setup guides, and contributing guidelines
- CONTRIBUTING.md with detailed development workflow and coding standards
- GitHub Actions CI/CD pipeline (`.github/workflows/ci.yml`)
- MIT License
- Code quality checks (clang-format, include-what-you-use)
- Automated documentation generation with Doxygen
- README auto-update workflow for contributor stats
- Stamina for action combat: regen rate and delay attributes, server-side regen with a post-spend delay, and a shared stamina cost effect (`UDAGE_StaminaCost`) driven by each ability's `StaminaCost`
- `UDAGA_Dodge`: predicted root motion dash with a `State.Invulnerable` i-frame window; light melee now costs stamina. Tests under `DA.Gameplay.Stamina`

### Changed
- Fixed Enhanced Input subsystem usage in `DAPlayerCharacter.cpp`
- Corrected movement axis mapping (X=strafe, Y=forward/back)
- Added `Super::SetupPlayerInputComponent()` call
- Added `EnhancedInputSubsystems.h` include

### Fixed
- Build warnings: `NewCentre` in `UDAAmbientWildlifeSubsystem::Scatter` now starts at the fly-off point, so it is always set (C4701), and `DASmoothBodies` uses `OverrideMinLOD` instead of the deprecated `SetMinLOD` (C4996). Behaviour is unchanged
- `DA.Encounters.Lore.IdsUniqueAndBuild` crashed the editor (`ObjectItem->GetRefCount() == 0` assert): `DAEnemyPresets::Create` made a preset with the same name and outer as one the `FindPreset` cache still held. Enemy presets and code spawn tables now go in a fresh transient package when their name is taken, so IDs stay the same and nothing held is replaced
- Compilation error: `AddMappingContext` not a member of `UEnhancedInputComponent`
- Guild coin: a player whose own save isn't loaded or kept (load failed, a second login with the same ID, a session-only ID) can no longer deposit to or withdraw from a guild treasury, which could duplicate or lose coin on restart (`EDAGuildResult::SaveNotReady`, `UDAPersistenceSubsystem::IsPlayerSaved`). The coin move is now `DAGuildTreasury` (actor-free, checks before any coin moves, undoes a failed step), with tests under `DA.Gameplay.Guild.TreasuryTransfer` and `DA.Gameplay.Persistence.Guilds.TreasuryAfterTransfers`
- Compilation error: `DefaultMappingContexts` undeclared identifier
- Movement direction inversion (D key moved forward, A key moved backward)

## [0.1.0] - 2026-10-10

### Added
- Initial project structure with DA and DACharacters modules
- DACharacterBase base class with jump functionality
- DAPlayerCharacter with dual camera system (First/Third person)
- Enhanced Input integration with mapping contexts
- Four gameplay variants scaffolded:
  - Third Person
  - Combat
  - Platforming
  - Side Scrolling
- Input actions: Move, Look, Jump, ToggleCameraPerspective
- Default Input Mapping Context (IMC_Default)
- Project configuration files (DefaultEngine.ini, DefaultGame.ini, etc.)
- Basic level prototyping assets
- Character mannequin assets (Manny/Quinn)
- .gitignore for Unreal Engine projects

### Technical Details
- Unreal Engine 5.8
- C++20 standard
- Visual Studio 2022 17.8+ toolchain
- Windows 10 SDK 10.0.22621
- Enhanced Input plugin
- StateTree & GameplayStateTree plugins
- Modular plugin architecture

---

## Release Template

### [X.Y.Z] - YYYY-MM-DD

#### Added
- Feature descriptions

#### Changed
- Changes to existing functionality

#### Deprecated
- Soon-to-be removed features

#### Removed
- Removed features

#### Fixed
- Bug fixes

#### Security
- Vulnerability fixes