# Networking and Server Authority

DarkAge is a dedicated-server game. The server owns every decision that matters: damage, death, items, coin, skills, infamy, markets, quests and the whole NPC world. Clients send only intent ("move slot 3 to slot 7", "use this actor", "buy line 2 at the price I saw") and receive what they are allowed to see. This page explains the model: which state lives on the player state and which on the pawn, the replication patterns used (one fast array, owner-only properties, skip-owner and initial-only conditions, multicasts, dormancy), how every server RPC is checked, how the Gameplay Ability System is set up for a server-authoritative game, and the project rule that clients never create or move items.

> The older [ADR-008](https://github.com/Raio-Core/DA/blob/master/Docs/ADR/008-NetworkModel.md) ("Proposed", single-player first) and [TDD 04-Networking](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/04-Networking.md) ("Planned") describe the general Unreal client-server model that DarkAge follows. Their specific tables (update rates, lag compensation, StateTree on the player) were written for the template framework and do not describe the code. Everything below is taken from the code on master.

---

## How it plays (what a player experiences)

1. **Connect** to a dedicated server (UDP 7777 by default, see [Running a server](#running-a-server)). The engine's `NULL` online subsystem gives the player an ID. Saving keys players by that ID.
2. **Load in.** The server loads that player's saved bags, coin and sections. Until that finishes, trading requests answer "not ready" (`UDAPersistenceSubsystem::IsPlayerReadyToTrade`).
3. **Move.** Movement is predicted locally by `UDACharacterMovementComponent`. Sprint travels in the saved move's compressed flags, so the server replays exactly what the client did.
4. **Fight.** Pressing attack activates a GAS ability on the client at once (local prediction of animation and stamina cost). The server runs the same ability, sweeps for hits and applies the damage. Health, shield and posture replicate to everyone. Stamina, mana and combat stats replicate only to you.
5. **Use things.** Pressing E on a carcass, gather node, job board, war banner or downed player sends one request: the actor. The server checks you are alive, in range and not spamming, and the actor decides the rest.
6. **Trade, loot, craft, equip.** Every one of these is a request. The server re-checks it against its own copy of your bags and the item catalog, then the changed slots replicate back to you only.
7. **See others.** You see other players' visible gear, name, homeland and look, guild name and tag, party ID, infamy tier and bounty flag. You never see their bags, coin, skills, stamina or quest log.

---

## Rules and numbers

### Network frequencies, relevancy and dormancy

| Actor | Setting | Value | Source file |
|---|---|---|---|
| `ADAPlayerState` | `SetNetUpdateFrequency` / `SetMinNetUpdateFrequency` | 100 / 30 Hz | `DAGameplay/Private/DAPlayerState.cpp` |
| `ADASimulationNpc` | Net update frequency | 10 Hz default, then `Perf.NetUpdateFrequency` and `Perf.NetCullDistance` from simulation settings (NPC Bodies, Performance) | `DASimulation/Private/SimulationNpc/DASimulationNpc.cpp` |
| `ADALootContainer` | Frequency / cull distance | 10 Hz / 50 m (`FMath::Square(5000.f)`) | `DAGameplay/Private/Loot/DALootContainer.cpp` |
| `ADAWorldEnvironment` | Always relevant, frequency | `bAlwaysRelevant`, 2 Hz | `DASimulation/Private/World/DAWorldEnvironment.cpp` |
| `ADASkyWeatherDriver` | Always relevant | `bAlwaysRelevant` | `DA/Private/DASkyWeatherDriver.cpp` |
| `ADASeasonState` | Frequency | 0.2 Hz | `DAGameplay/Private/Season/DASeasonState.cpp` |
| `ADATerritoryVolume` | Frequency | 1 Hz | `DAGameplay/Private/Territory/DATerritoryVolume.cpp` |
| `ADASiegeObjective` | Frequency | 2 Hz | `DAGameplay/Private/Territory/DASiegeObjective.cpp` |
| `ADATreasureSite` | Frequency | 1 Hz | `DAGameplay/Private/World/DATreasureSite.cpp` |
| `ADADiscoverySite` | Frequency / cull | 1 Hz / 300 m, then the exploration settings' visible distance | `DAExploration/Private/Discovery/DADiscoverySite.cpp` |
| `ADAGatherNode`, `ADATavernDiceTable` | Frequency | 1 Hz | DALivelihoods |
| `ADAMerchant` | Frequency | 2 Hz | `DALivelihoods/Private/Merchant/DAMerchant.cpp` |
| `ADACraftingStation`, `ADAJobBoard` | Dormancy | `DORM_Initial` | DAGameplay, DALivelihoods |
| `ADADungeon` | Dormancy / frequency / cull | `DORM_DormantAll` / 2 Hz / 600 m. `FlushNetDormancy()` when the layout changes. | `DAEncounters/Private/Dungeon/DADungeon.cpp` |
| `ADAStructureActor` | Dormancy / frequency / cull | `DORM_DormantAll` / 2 Hz / building settings' visible distance. Flushed on change. | DABuilding |

### Actors that never replicate

| Actor | Why | Source |
|---|---|---|
| `ADAZoneRiskVolume` | Server-side tier lookup only | `DAZoneRiskVolume.cpp` (`bReplicates = false`) |
| `ADAEnemySpawnRegion` | "The region is a server-side placer; clients only need the enemies it spawns" | `DAEnemySpawnRegion.cpp` |
| `ADALevelGate` | "Only the server needs to act on it" | `DALevelGate.cpp` |
| `ADAStandingAnimal`, `ADAAmbientBird` | Cosmetic wildlife made locally | DAEncounters |
| Farm markers (`ADAFarmSiteMarker`, `ADAFarmPlotMarker`, `ADAAnimalPenMarker`) | Editor and server placement only | `DAFarmMarkers.cpp` |
| `ADAUIMinimapCapture` | Client-only ground view | DAUI |

### Request rate limits

Every request component rejects requests that come too fast. The client is told `TooFrequent` or `RateLimited`, and nothing changes.

| Component | Limit | Default | Source |
|---|---|---|---|
| `UDAInteractionComponent` | `MinRequestInterval` | 0.25 s | `DAGameplay/Public/Interaction/DAServerInteraction.h` |
| `UDALooterComponent` | `MinSecondsBetweenRequests` | 0.1 s | `DAGameplay/Public/Loot/DALooterComponent.h` |
| `UDAShopperComponent` (merchants) | `MinRequestInterval` | 0.15 s | `DAGameplay/Public/Merchant/DAShopperComponent.h` |
| `UDAMarketComponent` | Token bucket `RequestsPerSecond` / `RequestBurst` | 4 per second / 10 | `DAGameplay/Public/Market/DAMarketComponent.h` |
| `UDAGuildComponent` | `MinSecondsBetweenRequests` | 0.25 s | `DAGameplay/Public/Guilds/DAGuildComponent.h` |
| `UDAPartyComponent` | `MinSecondsBetweenRequests` | 0.25 s | `DAGameplay/Public/Parties/DAPartyComponent.h` |
| `UDAInfamyComponent` | `MinSecondsBetweenRequests` (constant) | 0.5 s | `DAGameplay/Private/Infamy/DAInfamyComponent.cpp` |
| Chat (`UDAChatSubsystem`) | Token bucket `BurstSize` / `RefillPerSecond` | 5 / 0.5 per second | `DAGameplay/Public/Chat/DAChatSubsystem.h` |
| `UDAQuestComponent` | `MinRequestInterval` (constant) | 0.2 s | `DAQuests/Private/DAQuestComponent.cpp` |
| `UDAShopComponent` (NPC shops) | `UDALivelihoodSettings::ShopRequestInterval` | 0.2 s | `DALivelihoods/Public/DALivelihoodSettings.h` |
| `UDAHireComponent` | `UDALivelihoodSettings::HireRequestInterval` | 0.5 s | same |
| `UDAAdminComponent` | `UDAAdminSettings::MaxCommandsPerSecond` | 10 | `DAAdmin/Public/DAAdminSettings.h` |
| Skill gains (not an RPC) | `MinSecondsBetweenGains` | 0.2 s | `DAGameplay/Public/Skills/DASkillTypes.h` |

### Server range checks (examples)

| Check | Default | Source |
|---|---|---|
| Server interaction range (`IDAServerInteractable::GetServerInteractRange`) | 350 cm, "a little above the client's prompt range" | `DAServerInteraction.h` |
| Loot range (`ADALootContainer::LootRange`) | 300 cm. The client prompt uses 80% of it. | `DALootContainer.h` |
| Merchant trade range | `GetServerTradeRange()` per merchant, measured from the server's copy of the pawn | `DAShopperComponent.cpp` |
| Crafting at a station | `FDACraftingRules::CanCraftHere` from the server's view of the body, checked at the start and again when the craft timer ends | `DAInventoryComponent.cpp` |

---

## How it works

### Server model

```mermaid
flowchart LR
    subgraph Server["Dedicated server (DAServer or UnrealEditor-Cmd -server)"]
        GM[ADAGameMode] --> PS[ADAPlayerState + components]
        PS --> ASC[UDAAbilitySystemComponent - Mixed]
        Subs["Server-only subsystems: NPC sim, quests, shops, farms, towns, persistence..."]
        Pawn[ADAPlayerCharacter]
        Enemy[ADAEnemyCharacter - ASC Minimal]
        NPC[ADASimulationNpc proxies - ASC Minimal]
    end
    subgraph Client["Owning client"]
        CPS[ADAPlayerState copy: owner-only data]
        CPawn[Autonomous proxy pawn: predicted move + abilities]
        UI[DAUI / DAAudio / DAAdminUI, client-only modules]
    end
    CPawn -- "Server RPCs (intent)" --> PS
    PS -- "replication (owner-only / public)" --> CPS
    Pawn -- movement corrections --> CPawn
```

- **`ADAGameMode`** (DA module) sets `PlayerStateClass = ADAPlayerState`. The game mode exists only on the server.
- **Client-only modules** (`DAUI`, `DAAdminUI`, `DAAudio`) are not built into `DAServer` at all. The audio subsystem "runs only where there is a screen". See [Architecture and Modules](Architecture-and-Modules#build-targets).
- **Server-only subsystems.** About two dozen world subsystems return false from `ShouldCreateSubsystem` on a client (NPC simulation, quests, shops, farms, towns, hire, battles, structures, discovery, chronicle, skills, characters, treasures, the world populator and others). A client cannot reach them, because they do not exist there.
- **The NPC world is server-only.** NPCs are plain records in `FDANpcSimulation`. Clients see only `ADASimulationNpc` stand-ins that `UDASimulationNpcProxySubsystem` (server) spawns at the homes of living NPCs near a player and removes when everyone leaves.
- **Building is server-only.** `UDAStructureSubsystem`: "never created on a client, and nothing here can be reached from an RPC". Clients see `ADAStructureActor`s.

### What lives on the player state, and what lives on the pawn

**On `ADAPlayerState`**, so it survives death and respawn (source: `DAGameplay/Public/DAPlayerState.h`):

| Component or property | What | Replicates to |
|---|---|---|
| `UDAAbilitySystemComponent` + `UDAAttributeSet` | Abilities, effects, attributes. Replication mode `Mixed`: "full effect info to the owner, minimal to everyone else" | Owner full, others minimal |
| `UDAInventoryComponent` | Bags (`FDAInventoryList` fast array) | Owner only |
| `UDAEquipmentComponent` | Worn gear, Tether slots, durability | Owner full. Others see only visible gear (`AppearanceItems`). |
| `UDAWalletComponent` | Coin purse | Owner only |
| `UDABankComponent` | Vault inventory and stored coins | Owner only |
| `UDAMarketComponent` | Current market region | Owner only |
| `UDALooterComponent` | Loot requests | (RPCs only) |
| `UDAInfamyComponent` | Infamy tier, bounty flag | Everyone (nameplates) |
| `UDAGuildComponent` | Guild ID, name, tag, rank to everyone. Members, invites, treasury to the owner. | Mixed |
| `UDAPartyComponent` | Party ID to everyone. Leader flag, members, invites to the owner. | Mixed |
| `UDAInteractionComponent` | World-use requests and notices | (RPCs only) |
| `UDAShopperComponent` | Merchant trade requests | (RPCs only) |
| `UDAChatComponent` | Chat requests and delivered lines. Ignore list to the owner. | Owner (ignore list) |
| `UDASkillComponent` | Skills | Owner only |
| `UDACharacterComponent` | Created character: name, homeland, look | Everyone |
| `LastDeathSummary` | Death summary and preferred respawn | Owner only |
| Added at run time by server subsystems | `UDAQuestComponent`, `UDAShopComponent`, `UDAHireComponent`, `UDAGuideComponent`, `UDADiscoveryComponent` | Mostly owner only (see table below) |

**On the pawn** (`ADACharacterBase`, `ADAPlayerCharacter` in DACharacters): movement (predicted), `DownedState` (replicated to everyone), `bInFirstPerson` (`COND_SkipOwner`), and death (`MulticastOnDeath`). The pawn is the ASC's avatar: `ADACharacterBase` calls `ASC->InitAbilityActorInfo(PlayerState, this)`.

**On the controller:** `UDAAdminComponent`, added by `UDAAdminSubsystem` at login.

### Replication patterns

#### 1. Fast array (delta) replication

There is exactly one `FFastArraySerializer` in the codebase: the player inventory.

| Type | File | Notes |
|---|---|---|
| `FDAInventoryList` (`FFastArraySerializer`) of `FDAInventorySlotEntry` (`FFastArraySerializerItem`) | `DAGameplay/Public/Items/DAInventoryComponent.h` | "Delta-replicated slot list. Only changed slots go over the wire." Entries are keyed by `SlotIndex` and created once per slot. `PostReplicatedAdd`, `PostReplicatedChange` and `PreReplicatedRemove` raise `OnSlotChanged` on the client. Replicated `COND_OwnerOnly` (`ReplicatedSlots`). The server keeps the authoritative `FDAInventory` and calls `SyncReplicatedSlots()` after every change. |

#### 2. Owner-only (`COND_OwnerOnly`)

Private player data is sent only to its owner:

| Class | Properties |
|---|---|
| `ADAPlayerState` | `LastDeathSummary` |
| `UDAAttributeSet` | `Stamina`, `MaxStamina`, `StaminaRegenRate`, `StaminaRegenDelay`, `Mana`, `MaxMana`, `DamageReduction`, `CritChance`, `CritDamage` (all `REPNOTIFY_Always`) |
| `UDAInventoryComponent` | `ReplicatedSlots` |
| `UDAEquipmentComponent` | `Equipment` (`REPNOTIFY_Always`), `SlotDurabilities` |
| `UDAWalletComponent` | `Purse` |
| `UDABankComponent` | `VaultInventory`, `StoredCoins` |
| `UDAMarketComponent` | `CurrentRegionId` |
| `UDASkillComponent` | `Skills` |
| `UDAGuildComponent` | `Members`, `Invites`, `Treasury` |
| `UDAPartyComponent` | `bIsLeader`, `Members`, `Invites` |
| `UDAChatComponent` | `IgnoredNames` |
| `UDAQuestComponent` | `ActiveView` |
| `UDADiscoveryComponent` | `Entries` |
| `UDAHireComponent` | `Hirelings` |
| `UDAGuideComponent` | `Progress`, `bGuiding`, `bHasPointer`, `Pointer` |

#### 3. Public (everyone who is relevant)

| Class | Properties |
|---|---|
| `UDAAttributeSet` | `Health`, `MaxHealth`, `Shield`, `MaxShield`, `Posture`, `MaxPosture` (`COND_None`, `REPNOTIFY_Always`) |
| `UDAInfamyComponent` | `Tier`, `bHasBounty` |
| `UDAGuildComponent` | `GuildId`, `GuildName`, `GuildTag`, `Rank` |
| `UDAPartyComponent` | `PartyId` |
| `UDACharacterComponent` | `Profile` |
| `ADACharacterBase` | `DownedState` |
| `ADAEnemyCharacter` | `DefinitionId`, `Region`, `Telegraph`, `bStaggered`, `bButchered`, `LookSeed` |
| `ADABossCharacter` | `Phase` |
| `ADASimulationNpc` | `NpcId`, `HomeRegion`, `Title`, `Archetype`, `LookFaction`, `LookRole`, `LookSex`, `bCanTalk`, `bKeepsShop`, `Errand`, `bAtSpot`, `bDead` |
| `ADAWorldEnvironment` | `TimeSync`, `Regions` (one world time read from the simulation clock) |
| `ADASeasonState` | `Snapshot` (season, rule, window, next season, forced and off-season flags) |
| `ADATerritoryVolume` | `OwnerGuildId`, `OwnerGuildTag`, `SiegeWindowHourOfWeek`, `bHasOpenSiege`, `SiegePhase`, `SiegeStartsAt`, `SiegeEndsAt`, `AttackerGuildTag` |
| `ADASiegeObjective` | `bSiegeActive`, `Progress`, `Holder` |
| `ADALootContainer` | `Contents` |
| `ADATreasureSite` | `State` |
| `ADAGatherNode` | `ReplicatedCharges` |
| `ADAMerchant` | `ReplicatedLines`, `ReplicatedCoins` |
| `ADAJobBoard` | `Region` |
| `ADAWarBanner` | `BattleId`, `Side`, `FactionId`, `Phase`, `FriendlyCount`, `EnemyCount`, `Winner` |
| `ADADiscoverySite` | `SiteId` |
| `ADADungeon` | `Layout`, `Dressing`, `MeshOverrides` |
| `ADAStructureActor` | `Looks`, `PartChunks` |
| `UDAAdminComponent` | `Role`, `bGodMode`, `MoveMode`, `SpeedMultiplier`, `OverlayFlags` |

#### 4. Skip-owner and initial-only

| Class | Property | Condition | Why |
|---|---|---|---|
| `UDAEquipmentComponent` | `AppearanceItems` | `COND_SkipOwner`, `REPNOTIFY_Always` | Others see what you wear. The owner already has the full `Equipment` array. |
| `ADAPlayerCharacter` | `bInFirstPerson` | `COND_SkipOwner` | The owner decides locally, and others need it for the body pose. |
| `ADALootContainer` | `Tier`, `ExclusiveUntilServerTime` | `COND_InitialOnly` | Fixed at spawn. |
| `ADAGatherNode` | `Kind` | `COND_InitialOnly` | Fixed at spawn. |

#### 5. Multicast RPCs

| Function | Class | Reliability | Use |
|---|---|---|---|
| `MulticastOnDeath` | `ADACharacterBase` | Reliable | Death presentation for players |
| `MulticastOnDeath` | `ADAEnemyCharacter` | Reliable | Death presentation for enemies |
| `MulticastGreet` | `UDANpcAttentionComponent` | Unreliable | NPC greeting line and gesture toward a player |
| `Multicast_RoundPlayed` | `ADATavernDiceTable` | Unreliable | Show a dice round (player roll, house roll, coin change) |

Cosmetic state that is not worth replicating is worked out on each client: `ADAMoodDirector` (time of day and Rootrot mood), ambient wildlife, NPC body looks (`UDACreatureBodyComponent` makes nothing cosmetic on a dedicated server).

#### 6. Need-to-know data

- **Markets.** "Nothing is replicated except what a player asks to see about their own region" ([08-Regional-Markets](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/08-Regional-Markets.md)). Listings, summaries and your orders come back as client RPCs (`ClientListings`, `ClientItemSummary`, `ClientMyOrders`).
- **Exploration.** "A player's client is sent only what that player knows: exact positions once found, rounded to 100 m from a lookout, none for a riddle" ([16-Exploration](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/16-Exploration.md)).
- **Bounty board.** Requested with `ServerRequestBountyBoard` and answered with `ClientBountyBoard`.
- **Admin overlays.** Sent unreliably to staff only (`ClientOverlayData`).

### Server RPCs and how they are checked

No RPC uses `WithValidation`. Each `_Implementation` runs its own checks on the server and answers with a typed result enum through a client RPC or a replicated field. **Anything but `Ok` or `Success` changed nothing.**

| Component | Server RPCs | Server checks (in order, roughly) | Answer |
|---|---|---|---|
| `UDAInventoryComponent` | `ServerMoveItem(From, To, Count)`, `ServerDiscardFromSlot(Slot, Count)`, `ServerRequestCraft(RecipeId)`, `ServerUseConsumable(Slot)` | Catalog present, slot valid, `FDAInventory` rules (stacking, weight), recipe known, not already crafting, at the right station (checked again when the timer ends) | `ClientRequestRejected(EDAInventoryResult)`, `ClientCraftStarted`, `ClientCraftFinished` |
| `UDAEquipmentComponent` | `ServerEquip`, `ServerUnequip`, `ServerMoveEquipped`, `RequestRepairSlot` | Slot accepts the item's slot tags, Tether eligibility, inventory room, all or nothing with the inventory | `ClientRequestRejected(EDAEquipmentResult)` |
| `UDALooterComponent` | `ServerTakeSlot(Container, Slot)`, `ServerTakeAll(Container)` | Container exists, looter has a body and is alive, within `LootRange`, exclusivity window (victim, killer and killer's party), slot valid, room, weight, known item, rate | `ClientRequestRejected(EDALootResult)` |
| `UDAInteractionComponent` | `Server_Interact(Target)`, `Server_Dowse()` | Rate, alive (not dead or downed), distance from the server's pawn to the target within `GetServerInteractRange()`, then the actor's own `ServerInteract` | `Client_InteractResult(Target, EDAInteractResult)`, `Client_Notice` |
| `UDAShopperComponent` | `Server_Trade(Merchant, LineIndex, Count, ExpectedUnitPrice, bPlayerBuys)` | Authority, rate, merchant valid and in this world, pawn alive, within the merchant's trade range, player's save loaded, then `FDAMerchantLogic`: the price must still equal `ExpectedUnitPrice` (`PriceChanged` otherwise), "so a player never pays a price they did not see" | `Client_TradeResult(FDAMerchantTradeReport)` |
| `UDAShopComponent` (NPC shopkeepers) | `Server_Shop`, `Server_Buy(Npc, Item, Count, MaxTotal)`, `Server_Sell(Npc, Item, Count, MinTotal)`, `Server_Haggle` | Rate, NPC and shop state from the simulation, price guard (`MaxTotal` / `MinTotal`, 0 means "whatever it costs now") | `Client_View`, `Client_Result` |
| `UDAMarketComponent` | `ServerPlaceOrder`, `ServerCancelOrder`, `ServerCollect`, `ServerItemSummary`, `ServerListings`, `ServerMyOrders` | Token bucket, region must equal `CurrentRegionId` (set by `ADAMarketRegionVolume` on the server), region exists and is open (`MarketClosed` while loading), item type is `DAItem`, trader ID valid, escrow from inventory and wallet | `ClientRequestRejected(EDAMarketResult)`, `ClientOrderPlaced`, `ClientTrade`, `ClientCollected`, and more |
| `UDAGuildComponent` | `ServerCreateGuild`, `ServerRespondToInvite`, `ServerKick`, `ServerTransferLeadership`, `ServerDeposit`, `ServerClaimTerritory`, `ServerDeclareSiege` | Rate, roster rules (rank, one guild per player), coin only while the player's save is loaded (`IsPlayerSaved`, `SaveNotReady` otherwise) | `ClientGuildResult`, `ClientTerritoryResult` (unreliable) |
| `UDAPartyComponent` | `ServerInvite`, `ServerLeave`, `ServerTransferLeadership` | Rate, roster rules (size cap, invite timeout, flood cap) | `ClientPartyResult` (unreliable) |
| `UDAInfamyComponent` | `ServerRequestBountyBoard`, `ServerPostBounty(Target, Coins)` | Rate, coin, target rules | `ClientBountyBoard`, `ClientBountyPostResult` |
| `UDAChatComponent` | `ServerSendChat(Channel, Text, WhisperTarget)`, `ServerSetIgnored` | Token bucket, `MaxMessageLength`, repeat window, channel routing on the server (`FDAChatRouter`, `NearbyRadius` for local chat) | `ClientReceiveChat`, `ClientChatResult` |
| `UDASkillComponent` | `ServerSetSkillLock(SkillId, Lock)` | Known skill. Gains themselves are never requested: the server grants them from uses it saw. | `ClientSkillLevelChanged` |
| `UDACharacterComponent` | `ServerCreateCharacter(Request)` | One character per player, name length and characters, name not taken or reserved (`DACharacterNames`), homeland and look options exist in `CharacterCreation.json`, the player's save is loaded, rate (`EDACharacterCreateResult`: `AlreadyCreated`, `BadName`, `NameTaken`, `BadHomeland`, `BadLook`, `NotReady`, `TooManyRequests`) | `ClientCreateResult` |
| `UDABankComponent` | `RequestDepositItem`, `RequestWithdrawItem`, `RequestDepositCoins`, `RequestWithdrawCoins` | Server-side vault rules | Replicated vault |
| `ADAPlayerState` | `RequestSetPreferredRespawn(Target)` | Server stores the choice | `LastDeathSummary` |
| `UDAQuestComponent` | `Server_RequestBoard`, `Server_RequestAccept`, `Server_RequestTurnIn`, `Server_RequestAbandon`, `Server_RequestTalk` | Rate, board and quest state on the server, kill counting by the server | `Client_ReceiveBoard`, `Client_ReceiveResult`, `Client_ReceiveDialogue` |
| `UDAHireComponent` | `Server_Quote`, `Server_Hire`, `Server_Collect`, `Server_Dismiss` | Rate, NPC availability, wage and coin | `Client_Quote`, `Client_Result` |
| `UDAGuideComponent` | `Server_NoteShopVisit(Merchant)` | Server-side guide progress | Replicated progress |
| `ADAPlayerCharacter` | `ServerSetFirstPerson`, `ServerDebugEngage` | `ServerDebugEngage` is compiled out of Shipping (`#if !UE_BUILD_SHIPPING`) | n/a |
| `UDAAdminComponent` | `ServerRunCommand(Line)` | Token bucket (`MaxCommandsPerSecond`), line cut to `MaxLineLength` (512 characters), role check per command in `UDAAdminSubsystem::RunCommand` | `ClientCommandResult` |

### The item rule: clients never create or move items

This is a project rule from the owner: **never trust client input that creates or moves items.** The code follows it:

- `UDAInventoryComponent`'s class comment: "Clients call the Request* functions, which send a Server RPC carrying intent only (slot indices, counts, a recipe ID). The server re-checks every request against its own copy and the item catalog; **nothing the client sends describes an item.** Adding items (loot, rewards, trades) is server-only and has no client entry point."
- `AddItem` and `RemoveItem` are `BlueprintAuthorityOnly` and return `NoAuthority` off the server. `RestoreFromSave` refuses without authority.
- A replace-all path for combined operations (equipment) is "Server only, C++ only", and refused unless the replacement has the same slots and weight limit.
- Market orders name an item by `FPrimaryAssetId`, which must be of type `DAItem` and is escrowed from the server's inventory. Loot moves happen in the container on the server. Crafting takes inputs when the server timer ends.
- `IDAServerInteractable`: "Implementations decide everything from server state. **The client only says which actor it wants to use.**"
- Exploration: "No coin is ever made", and finds go to the player's bags on the server together with the save bit.
- Coin follows the same rule (`FDACoinPurse` add and remove "fail without changing anything", wallet changes are server-only, owner-only replication).

### Gameplay Ability System on the server

| Topic | How DarkAge does it | Source |
|---|---|---|
| Where the ASC lives | On `ADAPlayerState` (owner), with the pawn as avatar. It survives death and respawn. | `DAPlayerState.cpp`, `DACharacterBase.cpp` (`InitAbilityActorInfo(PS, this)`) |
| Replication mode | Players `Mixed`. Enemies and NPC bodies `Minimal`. | `DAPlayerState.cpp`, `DAEnemyCharacter.cpp`, `DASimulationNpc.cpp` |
| Granting | `UDAAbilitySystemComponent::GrantAbilities` returns unless `IsOwnerActorAuthoritative()`. Grants once (`bStartupAbilitiesGranted`), tagging each spec with the ability's `InputTag`. | `DAAbilitySystemComponent.cpp` |
| Default attributes | `ApplyDefaultAttributes` is server-only and applies `UDAGE_PlayerDefaultAttributes`. | same |
| Ability policies | `UDAGameplayAbility`: `InstancedPerActor`, `NetExecutionPolicy = LocalPredicted`, `NetSecurityPolicy = ClientOrServer` | `DAGameplay/Private/Abilities/DAGameplayAbility.cpp` |
| Melee | `UDAGA_MeleeAttack` predicts animation and stamina cost on the owning client. Only `HasAuthority(&CurrentActivationInfo)` runs `ServerSweepAndApplyDamage` or `ServerShootAndApplyDamage`. Damage goes through `FDACombatHits::ServerApply`, and the weapon skill is trained with `FDACombatHits::ServerTrainWeaponSkill`. | `DAGA_MeleeAttack.cpp` |
| Stamina | One shared cost effect (`UDAGE_StaminaCost` + `UDAMMC_StaminaCost`). The regen timer runs on the server (`StartStaminaRegen`). The client predicts. | [07-Stamina-and-Dodge](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/07-Stamina-and-Dodge.md) |
| Globals | `AbilitySystemGlobalsClassName=/Script/DAGameplay.DAAbilitySystemGlobals`, a custom effect context (`FDAGameplayEffectContext`) | `Config/DefaultGame.ini`, `DAGameplayEffectContext.h` |
| Downed, revive, death | Server functions on `ADACharacterBase` (`ServerRevive`, `ServerExecuteDowned`, `ServerRespawn`). `DownedState` replicates. Death plays through `MulticastOnDeath`. | `DACharacterBase.h` |

### Timing and the world clock

The server runs one world clock (the NPC simulation's). `ADAWorldEnvironment` replicates `TimeSync` at most every `TimeSyncIntervalSeconds` (2.0 in `DefaultGame.ini`), and clients compute sun, moon, season and weather from it. Weather is a pure function of the seed and world seconds, so clients agree without extra traffic. Competitive seasons use real UTC time and replicate through `ADASeasonState`.

---

## Running a server

Full guide: [Dedicated Server and Hosting](Dedicated-Server-and-Hosting). Summary from [Docs/Dedicated-Server.md](https://github.com/Raio-Core/DA/blob/master/Docs/Dedicated-Server.md) and `scripts/`:

| Way | Command | Engine |
|---|---|---|
| Editor binary as server | `UnrealEditor-Cmd.exe DA.uproject <map> -server` (what `host-server.ps1` runs by default) | Launcher install |
| Packaged `DAServer.exe` | `.\scripts\package-server.ps1 -EngineDir "<your engine folder>" -WithClient`, then `.\scripts\host-server.ps1 -UseStandaloneServer -Map Lvl_ThirdPerson` | Source build only |
| Smoke test | `.\scripts\smoke-server.ps1` (add `-Map Lvl_SunderedReach` or `-Mode Packaged`). Listens on UDP 17777, logs one headless client in, checks both still run 15 s later, prints `PASSED` or `FAILED`. Saves go to `Saved\DarkAgeSmoke`. | Either |
| Join | `.\scripts\join-client.ps1` | |

`host-server.ps1` defaults: `-Map Lvl_SunderedReach`, `-Port 7777`. It restarts the server 5 seconds after it exits unless `-Once` is given. Logs go to `Saved\Logs\Server_<map>_<stamp>.log`. Open UDP 7777 in the firewall for other machines.

The client must come from the same engine build as the server. A launcher-built client cannot join a source-built `DAServer.exe`.

---

## Data assets, settings and content

| Setting | Where | Default | Effect |
|---|---|---|---|
| `TimeSyncIntervalSeconds` | Project Settings > Game > DarkAge World Environment | 2.0 (ini) | How often world time is sent |
| NPC body performance (`Perf.NetUpdateFrequency`, `Perf.NetCullDistance`) | DarkAge Simulation > NPC Bodies > Performance | see the settings class | NPC stand-in replication |
| Visible distance | DarkAge Building, DarkAge Exploration | see the settings classes | Net cull distance for structures and discovery sites |
| `MaxCommandsPerSecond` | DarkAge Admin | 10 | Admin RPC rate |
| `ShopRequestInterval`, `HireRequestInterval` | DarkAge Livelihoods | 0.2 s, 0.5 s | Request rate for NPC shops and hiring |
| Chat `BurstSize`, `RefillPerSecond` | `[/Script/DAGameplay.DAChatSubsystem]` in `DefaultGame.ini` | 5, 0.5 | Chat flood control |
| `bRequireSavedPlayerForCoin` | `[/Script/DAGameplay.DAGuildSubsystem]` | see the class | Guild coin only for saved players |

---

## Saving

Networking and saving meet in three places:

- Trading and coin transfers wait for the player's save to load (`IsPlayerReadyToTrade`, `IsPlayerSaved`).
- Markets stay closed (`EDAMarketResult::MarketClosed`) until the checkpoint has loaded and each region has passed its conservation check.
- Players are keyed by their online ID. Session-only IDs are never saved.

See [Server Persistence](Server-Persistence).

---

## Console and admin commands

All admin commands run on the server through `UDAAdminComponent::ServerRunCommand`, subject to roles and the rate limit. Type `da help` in the `~` console. In PIE and single player, non-Shipping builds make you a Developer automatically. Packaged and server builds use `+Grants` in `[/Script/DAAdmin.DAAdminSettings]` (type `da whoami` to get your ID). See [Admin Suite and Debugging](Admin-Suite-and-Debugging).

---

## Tests

Most network rules are tested through their pure cores, with no network:

| Filter | Covers |
|---|---|
| `DA.Gameplay.Inventory` | Inventory rules behind every inventory RPC |
| `DA.Gameplay.Equipment` | Equipping, Tether eligibility, all-or-nothing with the inventory |
| `DA.Gameplay.Market` | Order books, escrow, region checks |
| `DA.Gameplay.Loop` | Crafting stations and merchants (including `DA.Gameplay.Loop.Merchant.SaveRoundTripAndRetune`) |
| `DA.Gameplay.Chat` | Routing, rate limits, ignore lists |
| `DA.Gameplay.Party`, `DA.Gameplay.Guild`, `DA.Gameplay.Territory` | Roster rules, rate and coin guards |
| `DA.Gameplay.Combat`, `DA.Gameplay.Stamina`, `DA.Gameplay.Vitals` | Combat and stamina rules |
| `DA.Characters.Movement` | Predicted sprint |
| `DA.Admin.Roles`, `DA.Admin.Parse` | Admin role checks and command parsing |

`scripts/smoke-server.ps1` is the end-to-end check that a dedicated server starts and a client connects. Use the filter `DA.` (with the dot).

---

## Known gaps and open work

- **Accounts.** Players are identified by the engine's `NULL` online service, "so an ID belongs to a machine or session, not a person" (Dedicated-Server.md). A login service, a database and a Linux server build are listed as not covered yet.
- **No lag compensation.** Melee sweeps run on the server's current positions. ADR-008's "lag compensation for shooting/melee" is not in code.
- **Seamless travel is not handled** by saving: `PostLogin` does not fire for travelling players, and DarkAge uses hard travel ([09-Server-Persistence](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/09-Server-Persistence.md)).
- **Single server.** One process owns the world and the save folder. No sharding.
- **Default maps** in `DefaultEngine.ini` are still the template's `Lvl_ThirdPerson`. Pass `-Map Lvl_SunderedReach` (or use `host-server.ps1`'s default) for the real world.
- **`WithValidation` is not used.** Checks live in each `_Implementation`, so a malformed request is refused but does not disconnect the client.

---

## Related pages

- [Architecture and Modules](Architecture-and-Modules)
- [Server Persistence](Server-Persistence)
- [Dedicated Server and Hosting](Dedicated-Server-and-Hosting)
- [Vision and Design Pillars](Vision-and-Design-Pillars)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory), [Equipment and Tether Slots](Equipment-and-Tether-Slots), [Combat](Combat), [Stamina, Sprint and Dodge](Stamina-Sprint-and-Dodge)
- [Regional Markets and Coin](Regional-Markets-and-Coin), [NPC Shops and Haggling](NPC-Shops-and-Haggling), [Town Bank](Town-Bank)
- [Parties and Chat](Parties-and-Chat), [Guild Territory and Sieges](Guild-Territory-and-Sieges), [Infamy and Bounties](Infamy-and-Bounties)
- [NPC Bodies and Animation](NPC-Bodies-and-Animation)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- [Build and Test Guide](Build-and-Test-Guide)
