# Architecture and Modules

DarkAge's C++ is split into **13 game modules** under `Source/`, plus four build targets. Each module owns one area of the game (items and combat, the NPC simulation, encounters, livelihoods, quests, building, exploration, admin, audio and UI). The build files make the dependency direction a compile error, not a code-review rule: for example, player gameplay in `DAGameplay` cannot reach into the NPC simulation. This page is the map: what each module holds, how the modules depend on each other (taken from the real `*.Build.cs` files), how they load, which targets build them, which engine plugins they use, every Project Settings section, the patterns that repeat across the codebase, and file and line counts.

> This page replaces an earlier, shorter version that listed 11 modules. `DAExploration` and `DAAudio` were missing from it. The older TDD files `Docs/TDD/00-Overview.md` to `02-Module-Design.md` describe a three-module template framework (DA, DACharacters, DAEditor) that is no longer accurate. There is no `DAEditor` module. See [Vision and Design Pillars](Vision-and-Design-Pillars#older-documents-and-what-replaced-them).

---

## At a glance

| Module | Type (`DA.uproject`) | On a dedicated server? | Purpose | Files | Lines | Test registrations |
|---|---|---|---|---|---|---|
| [`DA`](#da) | Runtime | Yes | Game mode, player controller, world populator, sky and mood actors. Also holds the UE template's variant code. | 92 (16 DarkAge, 76 template) | 7,569 (about 1,330 DarkAge, 6,240 template) | 0 |
| [`DAGameplay`](#dagameplay) | Runtime | Yes | The core: GAS, attributes, combat, items, inventory, equipment, Tether slots, coin, markets, loot, zone risk, infamy, guilds, territory, parties, chat, skills, seasons, characters, persistence, treasures | 324 | 52,868 | 284 |
| [`DACharacters`](#dacharacters) | Runtime | Yes | Player and base character pawns, predicted movement, downed and revive, level gates | 11 | 2,076 | 1 |
| [`DASimulation`](#dasimulation) | Runtime | Yes | Living NPC world (records, needs, memory, rumour, families, trading), NPC bodies, world clock, weather, chronicle, world names | 86 | 17,359 | 89 |
| [`DAEncounters`](#daencounters) | Runtime | Yes | Enemies, bosses, attack shapes and telegraphs, spawn regions, wildlife, herds, barrow dungeons | 63 | 9,637 | 36 |
| [`DAQuests`](#daquests) | Runtime | Yes | Quest boards, generator, dialogue, hunt hostiles, premises | 26 | 4,217 | 20 |
| [`DABuilding`](#dabuilding) | Runtime | Yes | One server record for every structure (NPC, town, guild or player), its pieces and how they show | 25 | 4,223 | 15 |
| [`DALivelihoods`](#dalivelihoods) | Runtime | Yes | Settlements, shops, merchants, farms, towns, hirelings, perishables, battles, gathering, first-hour guide, first loop | 106 | 15,464 | 55 |
| [`DAExploration`](#daexploration) | Runtime | Yes | Discoverable places, study, riddles, collections | 17 | 2,088 | 6 |
| [`DAAdmin`](#daadmin) | Runtime | Yes | Server-side admin and debug commands, roles, overlays, prefabs, build tools | 35 | 7,801 | 15 |
| [`DAAdminUI`](#daadminui) | ClientOnly | No | F10 admin panel, disconnect notice | 8 | 962 | 1 |
| [`DAUI`](#daui) | ClientOnly | No | HUD, minimap, map, chat box, windows (market, bank, bounty, character, hire, quests, journal, party, settings), nameplates | 107 | 17,760 | 42 |
| [`DAAudio`](#daaudio) | ClientOnly | No | Ambience, soundscapes and music for the local player | 14 | 1,804 | 7 |
| **Total** | | | | **914** | **143,828** | **571** |

How the counts were made: files are every `*.h` and `*.cpp` under `Source/<Module>/`, lines are raw line counts (comments and blank lines included), and test registrations count `IMPLEMENT_SIMPLE_AUTOMATION_TEST` macros on the master checkout these pages were written from. The README's figure of "405/405 tests passing" comes from the Dec 20 test run. More tests have been added since. Run the suite yourself for a current number (see [Build and Test Guide](Build-and-Test-Guide)).

All modules use `PCHUsage = UseExplicitOrSharedPCHs` and `LoadingPhase` `Default`.

---

## Module dependency graph

Taken directly from each `Source/<Module>/<Module>.Build.cs`. Solid arrows are `PublicDependencyModuleNames`. Dotted arrows are `PrivateDependencyModuleNames`. An arrow points from the module that depends to the module it depends on. Engine modules are left out here and listed in the next table.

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
        DAAdmin
        DALivelihoods
        DAQuests
        DAExploration
        DABuilding
        DAEncounters
        DASimulation
        DAGameplay
    end

    DA --> DASimulation
    DA --> DAGameplay
    DA -.-> DALivelihoods
    DA -.-> DAEncounters

    DACharacters --> DAGameplay

    DASimulation --> DAGameplay
    DAEncounters --> DAGameplay
    DAExploration --> DAGameplay
    DABuilding --> DAGameplay

    DAQuests --> DAGameplay
    DAQuests --> DASimulation
    DAQuests --> DAEncounters

    DALivelihoods --> DAGameplay
    DALivelihoods --> DASimulation
    DALivelihoods --> DAEncounters
    DALivelihoods --> DAQuests
    DALivelihoods -.-> DABuilding

    DAAdmin -.-> DAGameplay
    DAAdmin -.-> DASimulation
    DAAdmin -.-> DAEncounters
    DAAdmin -.-> DAQuests
    DAAdmin -.-> DALivelihoods
    DAAdmin -.-> DAExploration

    DAAdminUI --> DAAdmin
    DAAdminUI -.-> DAEncounters
    DAAdminUI -.-> DASimulation

    DAAudio --> DASimulation
    DAAudio -.-> DA
    DAAudio -.-> DAEncounters
    DAAudio -.-> DAGameplay
    DAAudio -.-> DALivelihoods

    DAUI --> DAGameplay
    DAUI --> DASimulation
    DAUI --> DAQuests
    DAUI --> DALivelihoods
    DAUI --> DAExploration
    DAUI --> DAAudio
```

What the graph shows:

- **`DAGameplay` is the root.** It depends on no other DarkAge module, and every other module depends on it. Items, coin and the persistence subsystem live here, so all modules share the same item definitions and save hooks.
- **The simulation needs items, but items never need the simulation.** `DASimulation` depends only on `DAGameplay` ([07-NPC-Simulation](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/07-NPC-Simulation.md), "Dependency direction").
- **`DALivelihoods` is the integration layer.** It is where NPCs, encounters, quests and building meet (shops, farms, towns, battles).
- **Nothing depends on `DACharacters`.** The pawns are used through Blueprints and the engine (`DefaultPawnClass`). Code in other modules reaches the player through `ADAPlayerState` and its components in `DAGameplay`.
- **`DAAdmin` uses only private dependencies** on gameplay modules, so their headers don't leak to `DAAdminUI`.
- **No runtime module depends on a client-only module.** That is what lets `DAServer` leave out `DAUI`, `DAAdminUI` and `DAAudio`.
- `DA` lists `DASimulation` as both a public and a private dependency in `DA.Build.cs`. That is harmless, but redundant.

### Engine modules per module

| Module | Public engine dependencies | Private engine dependencies |
|---|---|---|
| `DA` | Core, CoreUObject, Engine, InputCore, EnhancedInput, AIModule, StateTreeModule, GameplayStateTreeModule, UMG, Slate, GameplayAbilities | Json, JsonUtilities |
| `DAGameplay` | Core, CoreUObject, Engine, GameplayAbilities, GameplayTags, GameplayTasks, NetCore | Json, JsonUtilities, DeveloperSettings, CoreOnline |
| `DACharacters` | Core, EnhancedInput, GameplayAbilities, GameplayTags | CoreUObject, Engine, GameplayTasks, InputCore, NavigationSystem |
| `DASimulation` | Core, CoreUObject, Engine, GameplayAbilities, GameplayTags, DeveloperSettings | Json, JsonUtilities, AIModule |
| `DAEncounters` | Core, CoreUObject, Engine, GameplayAbilities, GameplayTags, GameplayTasks, NetCore, DeveloperSettings | AIModule, NavigationSystem, Json, JsonUtilities |
| `DAQuests` | Core, CoreUObject, Engine, GameplayTags, NetCore, DeveloperSettings | Json, JsonUtilities |
| `DABuilding` | Core, CoreUObject, Engine, NetCore, DeveloperSettings | none |
| `DALivelihoods` | Core, CoreUObject, Engine, GameplayAbilities, GameplayTags, NetCore, DeveloperSettings | AIModule, Json |
| `DAExploration` | Core, CoreUObject, Engine, DeveloperSettings, NetCore | GameplayAbilities, GameplayTags, Json, JsonUtilities, Landscape |
| `DAAdmin` | Core, CoreUObject, Engine, InputCore, DeveloperSettings | CoreOnline, GameplayAbilities, GameplayTags, Json, JsonUtilities |
| `DAAdminUI` | Core, CoreUObject, Engine, InputCore, Slate, SlateCore, UMG | none |
| `DAUI` | Core, CoreUObject, Engine, InputCore, Slate, SlateCore, UMG, GameplayTags, GameplayAbilities, DeveloperSettings, Json, EnhancedInput | none |
| `DAAudio` | Core, CoreUObject, Engine, DeveloperSettings | Json, JsonUtilities, GameplayAbilities, GameplayTags |

`DAGameplay`'s `DeveloperSettings` dependency is **private**. That is why its settings classes (`UDACombatSettings`, `UDAPersistenceSettings`, `UDASkillSettings`, `UDAWorldDiceSettings`) live in `Private/` folders, and other modules reach those systems through subsystems instead.

`DA.uproject` also gives the `DA` module `AdditionalDependencies` of Engine, AIModule and UMG.

### Compile-time definitions

| Define | Set in | Value |
|---|---|---|
| `DA_WITH_DEV_CHEATS` | `DAAdmin.Build.cs` (public) | `1` in every configuration except Shipping, `0` in Shipping |

---

## Build targets

| Target file | `TargetType` | Modules | Engine needed |
|---|---|---|---|
| `Source/DA.Target.cs` (`DATarget`) | Game | All 13 | Launcher or source |
| `Source/DAEditor.Target.cs` (`DAEditorTarget`) | Editor | All 13 | Launcher or source |
| `Source/DAServer.Target.cs` (`DAServerTarget`) | Server | The 10 runtime modules: DA, DACharacters, DAGameplay, DASimulation, DAEncounters, DAQuests, DABuilding, DALivelihoods, DAExploration, DAAdmin | **Source-built engine only** |
| `Source/DAClient.Target.cs` (`DAClientTarget`) | Client | All 13 | **Source-built engine only** |

All four use `DefaultBuildSettings = BuildSettingsVersion.V8` and `IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9`. In `DATarget` and `DAEditorTarget` the extra modules are added by a helper called `RegisterModulesCreatedByRider()`.

Rules from [Docs/Dedicated-Server.md](https://github.com/Raio-Core/DA/blob/master/Docs/Dedicated-Server.md):

- Every `Runtime` module in `DA.uproject` must also be listed in `DAServer.Target.cs`. `ClientOnly` modules must not be.
- The launcher engine cannot build `DAServer` or `DAClient` ("Server targets are not currently supported from this engine distribution"). For day-to-day testing, run the editor binary as a server: `UnrealEditor-Cmd.exe DA.uproject <map> -server`.
- Server and client must come from the same engine build.

### Adding a module (checklist)

1. Create `Source/<Name>/<Name>.Build.cs` with the dependencies it needs. Keep `DAGameplay` the only universal dependency.
2. Add it to `Modules` in `DA.uproject` as `Runtime` or `ClientOnly`.
3. Add it to `ExtraModuleNames` in `DA.Target.cs`, `DAEditor.Target.cs` and `DAClient.Target.cs`, and to `DAServer.Target.cs` only if it is `Runtime`.
4. Put tests under `Private/Tests/` with names starting `DA.<Area>.`.

---

## Engine plugins (`DA.uproject`)

| Plugin | Enabled | Restriction | Used by |
|---|---|---|---|
| `ModelingToolsEditorMode` | Yes | `TargetAllowList: ["Editor"]` | Editor only |
| `StateTree` | Yes | none | `DA` (template AI), StateTree modules |
| `GameplayStateTree` | Yes | none | `DA` |
| `GameplayAbilities` | Yes | none | Most modules (GAS) |

`EnhancedInput` is used as a module (`DA`, `DACharacters`, `DAUI`) but not listed under `Plugins`. It relies on the engine enabling it by default. The Advanced Combat System plugin and purchased content packs are not in git and no DarkAge C++ uses them (Dedicated-Server.md).

---

## Modules in detail

Paths are relative to `Source/`. Full links use `https://github.com/Raio-Core/DA/blob/master/Source/...`.

### DA

The project's primary module (`IMPLEMENT_PRIMARY_GAME_MODULE` lives in `DA.cpp`). It is small on the DarkAge side.

| Class | File | Role |
|---|---|---|
| `ADAGameMode` | `DA/DAGameMode.h` | Sets `PlayerStateClass = ADAPlayerState`, so the ability system, inventory and every per-player component survive respawn. `ChangeName` is filtered through `UDACharacterSubsystem::FilterPlayerName`. |
| `ADAPlayerController` | `DA/DAPlayerController.h` | Player controller (input mapping contexts). |
| `ADACharacter` | `DA/DACharacter.h` | The template's original character. `Config/DefaultEngine.ini` redirects `TP_ThirdPersonCharacter` to it. Superseded by `ADAPlayerCharacter`. |
| `UDAWorldPopulatorSubsystem` | `DA/Public/DAWorldPopulatorSubsystem.h` | Server. On `Lvl_SunderedReach` and `Lvl_Hollow`, if no shrines are placed, reads `Data/World/sundered_reach_sites.json` and spawns respawn shrines, crafting stations, gather nodes and enemy spawn regions. |
| `ADAMoodDirector` | `DA/DAMoodDirector.h` | Client-side cosmetic. Blends sun, fog, sky light and grade from day to night and into Rootrot areas. Console variable `da.Mood.Force`. Lights tagged `DA.Lantern` turn on at night. |
| `ADASkyWeatherDriver` | `DA/Public/DASkyWeatherDriver.h` | Drives the level's directional light and height fog from `UDAWorldEnvironmentSubsystem`. Always relevant. |
| `ADAInstancedScatter` | `DA/DAInstancedScatter.h` | Static dressing as hierarchical instanced meshes, filled by editor scripts (tag `DA.Scenery`). |
| `Variant_Combat/*`, `Variant_Platforming/*`, `Variant_SideScrolling/*` | `DA/Variant_*` | **UE template leftovers** (`ACombatCharacter`, `APlatformingCharacter`, `ASideScrollingCharacter`, their game modes, AI and UI). `DA.Build.cs` still adds their include paths. No DarkAge system uses them. |

### DAGameplay

The largest module and the dependency root. Folders under `Public/` and `Private/` (file counts exclude tests):

| Folder | Files | Main types |
|---|---|---|
| (root) | 13 | `ADAPlayerState`, `UDAAbilitySystemComponent`, `UDAAttributeSet`, `FDAGameplayEffectContext`, `DAGameplayTags`, `DAVitalRules` |
| `Abilities` | 10 | `UDAGameplayAbility`, `UDAGA_MeleeAttack`, `UDAGA_Block`, `UDAGA_Dodge`, `UDAGA_Heal` |
| `Animation` | 6 | `UDALocomotionAnimInstance`, `DALookAt`, `DASmoothBodies` |
| `Bank` | 2 | `UDABankComponent`, `ADABankVault` |
| `Character` | 11 | `UDACharacterComponent`, `UDACharacterBodyComponent`, `UDACharacterSubsystem`, `DACharacterCreation`, `DACharacterPersistence` |
| `Chat` | 9 | `UDAChatComponent`, `UDAChatSubsystem`, `FDAChatRouter`, chat commands |
| `Combat` | 15 | `DACombatHit` (`FDACombatHits`), `DACombatTuning`, `UDALockOnComponent`, `ADAProjectile`, `ADARespawnShrine`, `FDAReviveRules`, `FDADeathSummary`, `UDACombatSettings` |
| `Crafting` | 6 | `ADACraftingStation`, crafting tags, catalyst and salvage |
| `Dice` | 5 | `UDADiceSubsystem`, D&D-style world interactions, `UDAWorldDiceSettings` |
| `Economy` | 9 | `FDACoinPurse`, `UDAWalletComponent`, `UDAEconomySubsystem`, economy ledger, wallet-bounty bank |
| `Effects` | 6 | `UDAExecCalc_Damage`, `UDAGE_PlayerDefaultAttributes` and other effects, `UDAMMC_StaminaCost` |
| `Guilds` | 10 | `FDAGuildRoster`, `UDAGuildComponent`, `UDAGuildSubsystem`, treasury, `UDAGuildRulesAsset` |
| `Infamy` | 16 | `FDAInfamyLedger`, `UDAInfamyComponent`, `UDAInfamySubsystem`, bounty board, listings, payouts, power rating, `UDAPvPSeasonRule` |
| `Interaction` | 3 | `IDAInteractable` (client prompt), `IDAServerInteractable`, `UDAInteractionComponent` |
| `Items` | 31 | `FDAInventory`, `UDAInventoryComponent`, `UDAItemDefinition`, `UDARecipeDefinition`, `UDAItemCatalogSubsystem`, `DAItemDataImport`, `DAItemPresets`, `FDAEquipmentLayout`, `UDAEquipmentComponent`, weapon types, durability, consumables, icons |
| `Loop` | 4 | Loop events, starter kit |
| `Loot` | 10 | `ADALootContainer`, `UDALooterComponent`, `FDALootRules`, death drop, `ADABarrowChest` |
| `Market` | 14 | `FDARegionalMarket`, `UDAMarketSubsystem`, `UDAMarketComponent`, `UDAMarketRegionDefinition`, `ADAMarketRegionVolume`, market accounts |
| `Merchant` | 7 | `FDAMerchantLogic`, `UDAShopperComponent`, merchant persistence |
| `Parties` | 8 | `FDAPartyRoster`, `UDAPartyComponent`, `UDAPartySubsystem`, `UDAPartyRulesAsset` |
| `Persistence` | 20 | `FDASaveCodec`, `IDASaveStore`, `FDAFileSaveStore`, `FDAPersistenceCore`, `UDAPersistenceSubsystem`, market conservation, guild and infamy sections, `UDAPersistenceSettings` (see [Server Persistence](Server-Persistence)) |
| `Season` | 10 | `UDASeasonSubsystem`, `ADASeasonState`, `FDASeasonSchedule`, `FDASeasonPresets`, season assets |
| `Skills` | 18 | `FDASkillSet`, `FDASkillLogic`, `DASkillPresets`, `UDASkillDefinition`, `UDASkillCatalogSubsystem`, `UDASkillComponent`, `UDASkillSubsystem`, `UDASkillSettings` |
| `Stamina` | 2 | `DAStaminaRules` |
| `Territory` | 8 | `FDATerritoryMap`, `ADATerritoryVolume`, `ADASiegeObjective`, territory assets |
| `World` | 18 | `UDATreasureSubsystem`, `ADATreasureSite`, `ADABuriedBell`, `UDADowsingSubsystem`, `FDADowsingLogic`, `ADALoreMarker`, fable renown and craft quality |
| `Zones` | 6 | `EDAZoneRiskTier`, `UDAZoneRiskSubsystem`, `ADAZoneRiskVolume`, `UDAZoneRiskProfile` |

**Components on `ADAPlayerState`** (created in its constructor, `DAGameplay/Private/DAPlayerState.cpp`): `UDAAbilitySystemComponent` (plus `UDAAttributeSet`), `UDAInventoryComponent`, `UDAEquipmentComponent`, `UDAWalletComponent`, `UDABankComponent`, `UDAMarketComponent`, `UDALooterComponent`, `UDAInfamyComponent`, `UDAGuildComponent`, `UDAPartyComponent`, `UDAInteractionComponent`, `UDAShopperComponent`, `UDAChatComponent`, `UDASkillComponent`, `UDACharacterComponent`. Other modules add more at run time on the server (see [Patterns](#repeating-patterns)).

**Subsystems:** game instance: `UDAItemCatalogSubsystem`, `UDASkillCatalogSubsystem`, `UDADiceSubsystem`. World: `UDAPersistenceSubsystem`, `UDAMarketSubsystem`, `UDAInfamySubsystem`, `UDAGuildSubsystem`, `UDAPartySubsystem`, `UDAChatSubsystem`, `UDASkillSubsystem`, `UDACharacterSubsystem`, `UDAEconomySubsystem`, `UDAZoneRiskSubsystem`, `UDASeasonSubsystem`, `UDATreasureSubsystem`, `UDADowsingSubsystem`, `UDAFableRenownSubsystem`.

`Config/DefaultGame.ini` sets `AbilitySystemGlobalsClassName=/Script/DAGameplay.DAAbilitySystemGlobals`.

### DACharacters

| Class | File | Role |
|---|---|---|
| `ADACharacterBase` | `DACharacters/Public/DACharacterBase.h` | `ACharacter` with `IAbilitySystemInterface`. Calls `InitAbilityActorInfo(PlayerState, this)` so the ASC lives on the player state. Handles health and posture at zero, downed state (`DownedState`, replicated), revive and execute (`ServerRevive`, `ServerExecuteDowned`), death (`MulticastOnDeath`) and respawn. Also an `IDAServerInteractable`, so a player can help a downed player up. |
| `ADAPlayerCharacter` | `DACharacters/Public/DAPlayerCharacter.h` | Input, third and first person cameras (`ServerSetFirstPerson`, `bInFirstPerson` replicated `COND_SkipOwner`), debug engage (non-Shipping only). |
| `UDACharacterMovementComponent` | `DACharacters/Public/DACharacterMovementComponent.h` | Walking plus sprint, predicted properly. The sprint request travels in the saved move's compressed flags, so the server replays exactly what the client did. |
| `ADALevelGate` | `DACharacters/Public/DALevelGate.h` | Walk-through gate to another level. Server-only, does not replicate. |

### DASimulation

| Area | Main types | Notes |
|---|---|---|
| Core simulation | `FDANpcSimulation` (`DANpcSimulation.h`), `UDANpcSimulationSubsystem`, `FDANpcRecord` and the types in `DANpcTypes.h`, `FDASimClock`, `DASimRandom` | Plain records stepped at a fixed rate (`StepSimSeconds=60`, `TimeRatio=4`, `MaxStepsPerFrame=8` in `DefaultGame.ini`). Server only. |
| Archetypes | `UDANpcArchetype` (primary asset `DANpcArchetype`), `DANpcArchetypePresets` | Rules per kind of NPC. Presets cover all ten powers. |
| Social | `FDANpcSocialSystem` (`DANpcSocial.h`), `DANpcMemory.h`, `DAPlayerPersons.h` | Memories, beliefs, gossip with fidelity loss, a permanent player-person registry |
| Economy | `DANpcMarketEconomy.h`, `DANpcTrader.h`, `DANpcSharing.h` | NPC trading in regional markets (`bNpcTradingEnabled`, off by default) and food sharing (`bNpcFoodSharing`, on) |
| Naming | `FDANpcNaming` | Profiles from `Naming.json`, Project Settings and built-ins |
| Bodies | `ADASimulationNpc`, `UDASimulationNpcProxySubsystem`, `UDANpcAttentionComponent`, `DANpcBodyErrands`, `DANpcGlance`, `DANpcGreeting`, `DANpcLooks`, `DANpcActivities` | An actor stand-in only near players |
| World | `ADAWorldEnvironment`, `UDAWorldEnvironmentSubsystem`, `FDAWorldTime`, `DAWeather`, `DAWorldClockPersistence`, `FDAChronicleLog`, `UDAChronicleSubsystem`, `FDAWorldNames` | One world clock (sun, moon, seasons, weather). The chronicle of player feats. Display names from `World.json`. |
| Settings | `UDASimulationSettings`, `UDAWorldEnvironmentSettings` | See [Project Settings](#project-settings) |

### DAEncounters

| Area | Main types |
|---|---|
| Enemies | `ADAEnemyCharacter`, `UDAEnemyDefinition` (primary asset `DAEnemy`), `UDASpawnTable` (`DASpawnTable`), `ADAEnemySpawnRegion` (server-only placer), `FDAEnemyBrain`, `FDAAnimalBrain`, `DAEnemyPresets`, `DAEnemyLorePresets` (private), `DAEnemyCombatWeight` (private), `DAEnemyLoot`, `DAEnemyContribution`, `UDAHerdSubsystem` |
| Bosses | `ADABossCharacter`, `UDABossDefinition` (subclass of `UDAEnemyDefinition`) |
| Combat | `DAAttackShape`, `FDAAttackTelegraph`, `DAEnemyAttack` |
| Wildlife | `UDAAmbientWildlifeSubsystem`, `ADAAmbientBird`, `ADAStandingAnimal`, `UDACreatureBodyComponent`, `DACreatureLooks` (`CreatureLooks.json`), `UDAWildlifeSettings` |
| Dungeons | `ADADungeon`, `FDADungeonLayout`, `FDADungeonKit`, `FDADungeonPlanner`, `UDADungeonSettings` |

### DAQuests

`UDAQuestSubsystem` (server board and referee, reads the NPC simulation), `UDAQuestComponent` (added to the player state by the subsystem), `DAQuestGenerator`, `FDAQuestLogic` (`DAQuestRules.h`), `DADialogue`, `DAQuestHostiles`, `DAQuestPremises` (loads `QuestPremises.json` and `Rumours.json`), `DAQuestPurse`, `DAQuestPersistence`, `UDAQuestSettings`.

### DABuilding

`UDAStructureSubsystem` (server only, "nothing here can be reached from an RPC"), `FDAStructureLedger`, `DAStructureTypes`, `DAStructureParts`, `DAStructureShape`, `DAPartList`, `DAPartShape`, `ADAStructureActor` (replicates looks and part chunks, dormant until changed), `DAStructurePersistence`, `UDAStructureSettings`, and a private `DATestCastle`.

### DALivelihoods

| Folder | Main types |
|---|---|
| (root) | `DALivelihoodPersistence`, `UDALivelihoodSettings`, `DALivelihoodTime` |
| `Battles` | `UDABattleSubsystem`, `ADABattleSoldier`, `ADAWarBanner`, `FDAKillStandingRules` (`DAKillStanding.h`) |
| `Chronicle` | `UDAChronicleRecorder`, `UDAChronicleSettings` |
| `Farming` | `FDAFarmSimulation`, `UDAFarmSubsystem`, farm markers, `DAFarmPersistence`, `UDAFarmSettings` |
| `Gathering` | `ADAGatherNode`, `DAGathering` |
| `Guide` | `UDAGuideSubsystem`, `UDAGuideComponent`, `FDAGuideLogic`, `UDAGuideSettings` |
| `Hire` | `UDAHireSubsystem`, `UDAHireComponent`, `FDAHireRules` |
| `Loop` | `UDALoopSubsystem`, `UDALoopSettings` |
| `Merchant` | `ADAMerchant` |
| `Perishables` | `UDAPerishablesSubsystem`, `DAPerishables` |
| `Settlements` | `ADASettlement`, `ADAJobBoard` |
| `Shops` | `UDAShopSubsystem`, `UDAShopComponent`, `FDAShopLogic`, `DAHaggleBook` |
| `Tavern` | `ADATavernDiceTable` |
| `Towns` | `UDATownSubsystem`, `UDATownGrowthSubsystem`, `FDATownLedger`, `DATownCensusTaker`, `DATownPlots`, `DATownPersistence`, `UDATownSettings` |

### DAExploration

`UDADiscoverySubsystem` (server: watches player positions, marks places found, spawns markers near players, decides what studying gives), `UDADiscoveryComponent` (owner-only journal), `ADADiscoverySite` (the marker you press E on), `FDADiscoveryLogic`, `DADiscoveryTypes`, `DADiscoveryPersistence`, `DADiscoveryFile` (reads `Discoveries.json`), `UDAExplorationSettings`.

### DAAdmin

`UDAAdminSubsystem` (gives every player controller a `UDAAdminComponent` at login, decides roles, runs commands), `UDAAdminComponent` (replicates role, god mode, move mode, speed and overlay flags. `ServerRunCommand` is rate-limited by `MaxCommandsPerSecond`, default 10), `FDAAdminRegistry` and `FDAAdminCommand` (`DAAdminCommands.h`), `DAAdminExtraRules`, `DAAdminOverlayLayout`, `DAAdminPrefabs`, `UDAAdminSettings`, plus private extra views, props and save types. Commands start with `da` in the `~` console (`da help`). See [Admin Suite and Debugging](Admin-Suite-and-Debugging).

### DAAdminUI

`UDAAdminUISubsystem` (opens the panel for staff on the panel key, F10 by default), `UDAAdminPanel` (built entirely in C++), `UDAAdminCommandButton`, `UDAAdminDisconnectNotice` (game instance subsystem that tells a player why the server dropped them).

### DAUI

`UDAUISubsystem` (creates the root widget, `RootClass` configurable), `UDAUIRoot`, `UDAUIHud` with `DAUIHudLogic`, `UDAUIMinimap`, `ADAUIMinimapCapture` (live ground view, not replicated) with `DAUIMinimapLogic` and `UDAUIMinimapSettings`, `UDAUIMapPanel` with `DAUIMapLogic`, `UDAUIChatBox` with `UDAUIChatSubsystem`, `UDAUIDialogueWindow`, `UDAUIMarketPanel`, `UDAUIBankPanel`, `UDAUIBountyPanel`, `UDAUICharacterPanel`, `UDAUIHirePanel`, `UDAUIJobBoardPanel`, `UDAUIQuestPanel`, `UDAUIPartyFrame`, `UDAUISettingsPanel`, `DAUINameplates`, `UDAUITheme` (data asset), `UDAUIUserPrefs` (per-user `GameUserSettings`), plus `Guide/`, `Journal/` (window, banner, subsystem, settings) and `Loop/` (feed, window, text, subsystem). Most screens pair a widget with a pure `...Logic` file that has its own tests.

### DAAudio

`UDAAudioSubsystem` (tickable world subsystem, runs only where there is a screen, never on a dedicated server, and only reads game state), `DASoundscape`, `DAMusic`, `DAAudioVolumes`, `DASoundLibrary` (reads `Content/DarkAge/Data/Audio.json`), `UDAAudioSettings`.

---

## Project Settings

Every DarkAge settings class is a `UDeveloperSettings` with `Config = Game, DefaultConfig`, so values are written to `Config/DefaultGame.ini`. All appear under **Project Settings > Game** with the display name shown. The ini section is `[/Script/<Module>.<ClassName without the U>]`.

| Display name | Class | Module | Header | ini section | Config properties | Categories |
|---|---|---|---|---|---|---|
| DarkAge Combat | `UDACombatSettings` | DAGameplay | `Private/Combat/DACombatSettings.h` | `[/Script/DAGameplay.DACombatSettings]` | 1 | Combat |
| DarkAge Server Saving | `UDAPersistenceSettings` | DAGameplay | `Private/Persistence/DAPersistenceSettings.h` | `[/Script/DAGameplay.DAPersistenceSettings]` | 6 | Saving |
| DarkAge Skills | `UDASkillSettings` | DAGameplay | `Private/Skills/DASkillSettings.h` | `[/Script/DAGameplay.DASkillSettings]` | 3 | Skills |
| DarkAge World Dice | `UDAWorldDiceSettings` | DAGameplay | `Private/Dice/DAWorldDiceSettings.h` | `[/Script/DAGameplay.DAWorldDiceSettings]` | 1 | World Dice |
| DarkAge Simulation | `UDASimulationSettings` | DASimulation | `Public/DASimulationSettings.h` | `[/Script/DASimulation.DASimulationSettings]` | 19 | Simulation, Time, Memory and Rumour, Naming, NPC Bodies (Glance, Greetings, Performance) |
| DarkAge World Environment | `UDAWorldEnvironmentSettings` | DASimulation | `Public/World/DAWorldEnvironmentSettings.h` | `[/Script/DASimulation.DAWorldEnvironmentSettings]` | 8 | World Environment, Time, Weather, Network |
| DarkAge Wildlife | `UDAWildlifeSettings` | DAEncounters | `Public/Wildlife/DAWildlifeSettings.h` | `[/Script/DAEncounters.DAWildlifeSettings]` | 3 | Ambient Birds, Animal Bodies |
| DarkAge Dungeons | `UDADungeonSettings` | DAEncounters | `Public/Dungeon/DADungeonSettings.h` | `[/Script/DAEncounters.DADungeonSettings]` | 5 | Barrow Kit, Torches |
| DarkAge Quests | `UDAQuestSettings` | DAQuests | `Public/DAQuestSettings.h` | `[/Script/DAQuests.DAQuestSettings]` | 8 | Quests, Quests\|Hunt, Dialogue |
| DarkAge Building | `UDAStructureSettings` | DABuilding | `Public/DAStructureSettings.h` | `[/Script/DABuilding.DAStructureSettings]` | 7 | Limits, Pieces, House, Time, Network |
| DarkAge Livelihoods | `UDALivelihoodSettings` | DALivelihoods | `Public/DALivelihoodSettings.h` | `[/Script/DALivelihoods.DALivelihoodSettings]` | 22 | Battles, Hirelings, Perishables, Shops |
| DarkAge Towns | `UDATownSettings` | DALivelihoods | `Public/Towns/DATownSettings.h` | `[/Script/DALivelihoods.DATownSettings]` | 7 | Towns, Growth |
| DarkAge Chronicle | `UDAChronicleSettings` | DALivelihoods | `Public/Chronicle/DAChronicleSettings.h` | `[/Script/DALivelihoods.DAChronicleSettings]` | 8 | Chronicle |
| DarkAge Farming | `UDAFarmSettings` | DALivelihoods | `Public/Farming/DAFarmSettings.h` | `[/Script/DALivelihoods.DAFarmSettings]` | 4 | Farming |
| DarkAge First Loop | `UDALoopSettings` | DALivelihoods | `Public/Loop/DALoopSettings.h` | `[/Script/DALivelihoods.DALoopSettings]` | 4 | Starter Kit |
| DarkAge First Hour Guide | `UDAGuideSettings` | DALivelihoods | `Public/Guide/DAGuideSettings.h` | `[/Script/DALivelihoods.DAGuideSettings]` | 6 | Guide |
| DarkAge Exploration | `UDAExplorationSettings` | DAExploration | `Public/DAExplorationSettings.h` | `[/Script/DAExploration.DAExplorationSettings]` | 9 | Rules, Look |
| DarkAge Admin | `UDAAdminSettings` | DAAdmin | `Public/DAAdminSettings.h` | `[/Script/DAAdmin.DAAdminSettings]` | 33 | Roles, Roles\|Development, Commands, Panel, Overlays, Spawning, World, Building, Fly, Feedback, Audit |
| DarkAge UI | `UDAUISettings` | DAUI | `Public/DAUISettings.h` | `[/Script/DAUI.DAUISettings]` | 23 | Theme, HUD, Map, Nameplates, Talking, Audio, Accessibility |
| DarkAge UI - Minimap | `UDAUIMinimapSettings` | DAUI | `Public/DAUIMinimapSettings.h` | `[/Script/DAUI.DAUIMinimapSettings]` | 60 | General, Layout, Look, Markers, Roads, Zoom, Ground View, Keys, Performance |
| DarkAge UI - Journal | `UDAUIJournalSettings` | DAUI | `Public/Journal/DAUIJournalSettings.h` | `[/Script/DAUI.DAUIJournalSettings]` | 2 | Banner, Keys |
| DarkAge Audio | `UDAAudioSettings` | DAAudio | `Public/DAAudioSettings.h` | `[/Script/DAAudio.DAAudioSettings]` | 9 | Ambience, Music |

"Config properties" counts `UPROPERTY(Config...)` lines in each header. That is 22 settings classes in all. Detail pages give each property and its default.

**Config-backed subsystems** (no Project Settings page; set keys in `DefaultGame.ini` by hand):

| Class | Module | Config keys |
|---|---|---|
| `UDAGuildSubsystem` | DAGameplay | `GuildRulesAsset`, `TerritoryRulesAsset`, `TickIntervalSeconds`, `bInstallInfamyHooks`, `bRequireSavedPlayerForCoin` |
| `UDAZoneRiskSubsystem` | DAGameplay | `DefaultProfile`, `LootContainerClass` |
| `UDASeasonSubsystem` | DAGameplay | `Calendar`, `CheckIntervalSeconds`, `StartupForcedSeason` |
| `UDAPartySubsystem` | DAGameplay | `RulesAsset`, `TickIntervalSeconds`, `bInstallInfamyHooks` |
| `UDAInfamySubsystem` | DAGameplay | `RulesAsset`, `SeasonRule`, `TickIntervalSeconds`, `bInstallGearScorePowerRating` |
| `UDAChatSubsystem` | DAGameplay | `MaxMessageLength`, `NearbyRadius`, `BurstSize` (5), `RefillPerSecond` (0.5), `RepeatWindowSeconds`, `MaxIgnored` |
| `UDADiceSubsystem` | DAGameplay | `bDnDRollsEnabled` |
| `UDASimulationNpcProxySubsystem` | DASimulation | `SimulationNpcClass` (for example a Blueprint NPC body) |
| `UDAUIChatSubsystem` | DAUI | `ChatBoxClass`, `bEnabled` |
| `UDAUISubsystem` | DAUI | `RootClass` |

**Per-user settings** (`Config = GameUserSettings`): `UDAUIUserPrefs` and `UDAUIMinimapPrefs` (DAUI).

**Sections currently set in `Config/DefaultGame.ini`:** `DASimulationSettings` (`TimeRatio=4.0`, `StepSimSeconds=60.0`, `MaxStepsPerFrame=8`, `bSimulationEnabled=True`), `DAWorldEnvironmentSettings` (`bEnabled=True`, `TimeSyncIntervalSeconds=2.0`, `SkyDayRealSeconds=0.0`, so the sky follows world time), `DALivelihoodSettings` (three `+FactionWars` pairs), `DAUISettings` (theme asset, `WorldMin`/`WorldMax` ±400000), `DAAdminSettings` (comments explaining `+Grants` and `+CommandRules`). Every other class uses its C++ defaults.

---

## Data assets and the Asset Manager

`Config/DefaultGame.ini` registers seven primary asset types, all scanned under `/Game/DarkAge` and always cooked:

| Primary asset type | Class | Module |
|---|---|---|
| `DAItem` | `UDAItemDefinition` | DAGameplay |
| `DARecipe` | `UDARecipeDefinition` | DAGameplay |
| `DASkill` | `UDASkillDefinition` | DAGameplay |
| `DANpcArchetype` | `UDANpcArchetype` | DASimulation |
| `DAMarketRegion` | `UDAMarketRegionDefinition` | DAGameplay |
| `DAEnemy` | `UDAEnemyDefinition` (and `UDABossDefinition`) | DAEncounters |
| `DASpawnTable` | `UDASpawnTable` | DAEncounters |

"The asset name is the stable ID: do not rename shipped items or recipes; add PrimaryAssetIdRedirects instead" (comment in `DefaultGame.ini`). Saves and markets store item IDs by asset name.

Other `UDataAsset` classes: `UDACombatTuningDataAsset`, `UDAEquipmentLayoutAsset`, `UDAZoneRiskProfile`, `UDAInfamyRulesAsset`, `UDAPvPSeasonRule`, `UDASeasonDefinition`, `UDASeasonCalendar`, `UDAGuildRulesAsset`, `UDATerritoryRulesAsset`, `UDATerritoryDefinition`, `UDAPartyRulesAsset` (all DAGameplay), and `UDAUITheme` (DAUI).

**JSON data** read at run time from `Content/DarkAge/Data` (staged with `DirectoriesToAlwaysStageAsUFS`): `World.json`, `Naming.json`, `Items.json`, `ItemsExploration.json`, `ItemIcons.json`, `Rumours.json`, `QuestPremises.json`, `Discoveries.json`, `CharacterCreation.json`, `CreatureLooks.json`, `NpcLooks.json`, `Audio.json`. From `Data/World` (also staged): `sundered_reach_sites.json`. See [World and Lore](World-and-Lore#lore-in-the-games-data).

---

## Repeating patterns

### 1. Plain data and rules, thin engine wrappers

Almost every system is a plain C++ struct or class with no actor and no world, wrapped by a thin component or subsystem that adds replication, RPCs, timers and saving. The plain part is what the tests drive, and what the NPC simulation reuses without spawning actors.

| Plain core | Wrapper(s) | Module |
|---|---|---|
| `FDAInventory` | `UDAInventoryComponent` (players), NPC records (simulation) | DAGameplay, DASimulation |
| `FDACoinPurse` | `UDAWalletComponent` | DAGameplay |
| `FDAEquipmentLayout` and equipment rules | `UDAEquipmentComponent` | DAGameplay |
| `FDARegionalMarket` | `UDAMarketSubsystem`, `UDAMarketComponent` | DAGameplay |
| `FDAInfamyLedger`, `FDABountyPayouts` | `UDAInfamySubsystem`, `UDAInfamyComponent` | DAGameplay |
| `FDAGuildRoster`, `FDATerritoryMap` | `UDAGuildSubsystem`, `UDAGuildComponent`, `ADATerritoryVolume` | DAGameplay |
| `FDAPartyRoster` | `UDAPartySubsystem`, `UDAPartyComponent` | DAGameplay |
| `FDAChatRouter` | `UDAChatSubsystem`, `UDAChatComponent` | DAGameplay |
| `FDASkillSet`, `FDASkillLogic` | `UDASkillSubsystem`, `UDASkillComponent` | DAGameplay |
| `FDASeasonSchedule` | `UDASeasonSubsystem`, `ADASeasonState` | DAGameplay |
| `FDAMerchantLogic` | `ADAMerchant`, `UDAShopperComponent` | DAGameplay, DALivelihoods |
| `FDAPersistenceCore`, `FDASaveCodec`, `IDASaveStore` | `UDAPersistenceSubsystem` | DAGameplay |
| `FDANpcSimulation`, `FDANpcSocialSystem` | `UDANpcSimulationSubsystem`, `ADASimulationNpc` | DASimulation |
| `FDAWorldTime` and weather | `ADAWorldEnvironment`, `UDAWorldEnvironmentSubsystem` | DASimulation |
| `FDAChronicleLog` | `UDAChronicleSubsystem` | DASimulation |
| `FDAEnemyBrain`, `FDAAnimalBrain` | `ADAEnemyCharacter` | DAEncounters |
| `FDADungeonPlanner`, `FDADungeonKit` | `ADADungeon` | DAEncounters |
| `FDAQuestLogic` | `UDAQuestSubsystem`, `UDAQuestComponent` | DAQuests |
| `FDAStructureLedger` | `UDAStructureSubsystem`, `ADAStructureActor` | DABuilding |
| `FDAFarmSimulation` | `UDAFarmSubsystem` | DALivelihoods |
| `FDATownLedger` | `UDATownSubsystem` | DALivelihoods |
| `FDAShopLogic` | `UDAShopSubsystem`, `UDAShopComponent` | DALivelihoods |
| `FDAHireRules` | `UDAHireSubsystem`, `UDAHireComponent` | DALivelihoods |
| `FDAGuideLogic` | `UDAGuideSubsystem`, `UDAGuideComponent` | DALivelihoods |
| `FDADiscoveryLogic` | `UDADiscoverySubsystem`, `UDADiscoveryComponent` | DAExploration |
| `DAUI*Logic` (HUD, map, minimap, market, quest, party, character, settings, journal, loop) | The matching `UDAUI*` widget | DAUI |

### 2. Per-player state on the player state

Anything that must survive death and respawn is a component on `ADAPlayerState`, not on the pawn. Server subsystems in other modules add their own component to the player state at login and mark it replicated (`SetIsReplicated(true)`): `UDAQuestComponent` (DAQuests), `UDAShopComponent`, `UDAHireComponent`, `UDAGuideComponent` (DALivelihoods), and the discovery journal (DAExploration). This keeps `DAGameplay` free of dependencies on those modules.

### 3. Presets in code, assets override

Every system works before any asset exists. A code preset provides defaults, and an asset with the same ID replaces it.

| Presets | Overridden by |
|---|---|
| `DAItemPresets` (and `Items.json`) | `DAItem` and `DARecipe` assets |
| `DASkillPresets` (17 skills) | `DASkill` assets |
| `DANpcArchetypePresets` | `DANpcArchetype` assets |
| `DAEnemyPresets`, `DAEnemyLorePresets` (`DAEnemyPresets::FindDefinition`) | `DAEnemy` and `DASpawnTable` assets |
| `FDASeasonPresets` (six rules) | `UDASeasonDefinition` and `UDAPvPSeasonRule` |
| `DAAdminPrefabs` | Saved admin prefabs |

The item catalog's order is assets first, then code presets, then `Items.json` and `ItemsExploration.json`. Both assets and presets win over JSON on the same ID ([13-World-Content](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/13-World-Content.md)).

### 4. Server-only subsystems

These world subsystems refuse to exist on a client (`ShouldCreateSubsystem` checks `NM_Client`): skills, treasures, dowsing, fable renown, characters, world populator, discovery, quests, town growth, towns, hire, perishables, chronicle recorder, farms, battles, shops, loop, guide, NPC simulation, chronicle, world environment, NPC proxies, herds, structures. Persistence is created everywhere but disables itself on a client.

### 5. Save sections, not schema changes

Systems add their own versioned section to the server checkpoint with `RegisterPlayerSection` or `RegisterWorldSection` instead of changing the core save layout. See [Server Persistence](Server-Persistence).

### 6. Intent-only RPCs

Clients send what they want to do (slot indices, counts, IDs, an actor to use), never what the result is. The server re-checks range, liveness, ownership, catalog data and a rate limit. See [Networking and Server Authority](Networking-and-Server-Authority).

### 7. Automation tests in every module

Each module (except `DA`) has `Private/Tests/*.cpp` with `IMPLEMENT_SIMPLE_AUTOMATION_TEST`. Names start `DA.<Area>.`. Always run with the filter `DA.` including the dot: plain `DA` also matches engine tests and crashes.

| Module | Test name prefixes |
|---|---|
| DAGameplay | `DA.Gameplay.` (Infamy, Combat, Persistence, Skills, Party, Season, Equipment, ZoneRisk, Inventory, Market, Guild, Chat, Stamina, Loop, Territory, Character, World, Weapons, DndWorld, Vitals, ItemIcons, Items, ItemData, Crafting, BountyListing, and more) |
| DASimulation | `DA.Simulation.` (NpcBody, World, Trade, Naming, Rumour, Work, Persistence, Memory, WorldNames, WorldContent, Needs, Chronicle, PlayerPersons, Family, Death, Clock, Spawn, Determinism) and `DA.Sim.` (Memories, Kill, Gossip, Beliefs, AddNpc, Dump) |
| DALivelihoods | `DA.Livelihoods.` (Shop, Towns, Battles, Saving, Perishables, Hire, Gathering, Chronicle, Guide, Settlements, KillStanding), `DA.Simulation.Farming`, `DA.Simulation.WorldYear`, `DA.Battle.Muster` |
| DAEncounters | `DA.Encounters.` (Lore, Dungeon, Wildlife, Animals, CombatWeight, Shape, Presets, Loot, Contribution, Brain, Boss, Attacks), `DA.Dungeon.Show` |
| DAUI | `DA.UI.` (Minimap, Market, Settings, Loop, Hud, Map, Shop, Journal, Guide, Format, Character, Root, Accessibility), `DA.Gameplay.Party` (party frame) |
| DAQuests | `DA.Quests.` (Generator, Saving, Work, Dialogue, Hostiles, Subsystem, Premises, Logic) |
| DAAdmin | `DA.Admin.` (ExtraRules, Roles, Prefabs, Parse, ExtraViews, OverlayLabelsDoNotOverlap, Build) |
| DABuilding | `DA.Building.` (Ledger, Pieces, TestCastle, Persistence, Parts, ShowStates, Shape, Measure, ClearDebug) |
| DAAudio | `DA.Audio.` (Music, Soundscape, Volumes, Library) |
| DAExploration | `DA.Exploration.` (View, Study, ShippedPlaces, Save, Find, Catalog) |
| DACharacters | `DA.Characters.Movement` |
| DAAdminUI | `DA.Admin.Disconnect` |

### 8. Stable IDs everywhere

Items and recipes by asset name, factions and regions by `Faction_*` and `Region_*` IDs, NPCs by `FDANpcId`, players by their online-ID key, structures and merchants by stable keys. Display names come from data and can change freely.

---

## Data flow (server frame, simplified)

```mermaid
flowchart LR
    Client[Owning client] -- "Server RPC (intent only)" --> Comp[Player-state component]
    Comp -- "validate: range, alive, rate, catalog" --> Sub[Server subsystem]
    Sub -- mutate --> Core["Plain data: FDAInventory, FDARegionalMarket, FDAInfamyLedger..."]
    Core -- "replicate (owner-only or public)" --> Client
    Sim["UDANpcSimulationSubsystem (fixed 60 s steps, 4:1)"] -- same item rules --> Core
    Core -- capture --> Save[UDAPersistenceSubsystem checkpoint]
```

---

## Known gaps and open work

- Template leftovers: `Source/DA/Variant_*` (76 files, about 6,240 lines), `ADACharacter`, `Content/Variant_*`, and `GameDefaultMap`, `ServerDefaultMap` and `EditorStartupMap` in `DefaultEngine.ini` still pointing at `/Game/ThirdPerson/Lvl_ThirdPerson`, with `GlobalDefaultGameMode` set to `BP_ThirdPersonGameMode`.
- The `DA` module has no automation tests.
- `DA.Build.cs` lists `DASimulation` as both public and private.
- `EnhancedInput` is used as a module but not listed as a plugin in `DA.uproject`.
- The README's module graph and counts ("10 modular C++ subsystems", "DAUI → DACharacters", a `DAEditor` module) do not match the build files.

---

## Related pages

- [Vision and Design Pillars](Vision-and-Design-Pillars)
- [Networking and Server Authority](Networking-and-Server-Authority)
- [Server Persistence](Server-Persistence)
- [World and Lore](World-and-Lore)
- [Build and Test Guide](Build-and-Test-Guide), [CI and Automation](CI-and-Automation), [Dedicated Server and Hosting](Dedicated-Server-and-Hosting)
- [Editor Scripts and Tools](Editor-Scripts-and-Tools)
- [Contributing and Project Rules](Contributing-and-Project-Rules)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- Module systems: [Items, Recipes and Inventory](Items-Recipes-and-Inventory), [Combat](Combat), [NPC Simulation](NPC-Simulation), [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns), [Quests](Quests), [Building](Building), [Livelihoods and Jobs](Livelihoods-and-Jobs), [Exploration and Discoveries](Exploration-and-Discoveries), [UI, HUD and Minimap](UI-HUD-and-Minimap), [Audio](Audio)
