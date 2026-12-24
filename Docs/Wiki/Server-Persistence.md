# Server Persistence

The dedicated server saves the world and every player to disk, and loads them again on start, so a restart or crash loses nothing and never duplicates anything. In one atomic **checkpoint** it writes player bags and coin, every regional market (orders, escrow, claims) and about twenty "sections" that other systems register: the living NPC world, infamy and bounties, guilds and territory, skills, quests, farms, towns, structures, the world clock, the chronicle and more. Everything runs on the server. Clients never send, see or touch save data. This page covers the record layout, the codec and versioning, atomic file writes, checkpoint timing and crash recovery, every registered section with its owner and contents, the listen-server host hookup, settings, tests and known gaps.

> Main design doc: [Docs/TDD/09-Server-Persistence.md](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/09-Server-Persistence.md). Code: `Source/DAGameplay/Public/Persistence/` and `Private/Persistence/`. Where the doc and the code differ, this page follows the code.

---

## How it plays

1. **The server starts.** Every regional market is held **closed**. The server reads `World/Checkpoint`, checks it, repairs any player file left behind by a crash, imports each market and opens only the ones that pass their conservation check. Registered systems receive their world sections.
2. **A player logs in.** Their record is read (a record waiting for the next checkpoint first, then their file) and applied: inventory slots, coin, then each player section. A new player starts with whatever the components give them. Until this finishes the player cannot trade.
3. **The player plays.** Nothing is written per action.
4. **Every 5 minutes** (`AutosaveIntervalSeconds = 300`), a checkpoint is written.
5. **The player logs out.** Their record is captured and held ("staged"), and a checkpoint follows within `MinSecondsBetweenCheckpoints` (2 s).
6. **The server shuts down.** A final checkpoint is written on world teardown and on engine exit.
7. **The server restarts.** Back to step 1. Bags, coin, markets, NPCs, guilds, bounties, the date and time of day are where they were.

---

## Rules and numbers

### Settings (Project Settings > Game > DarkAge Server Saving)

Class `UDAPersistenceSettings` (`Source/DAGameplay/Private/Persistence/DAPersistenceSettings.h`), ini section `[/Script/DAGameplay.DAPersistenceSettings]`. The section is not in `Config/DefaultGame.ini`, so the defaults below apply.

| Setting | Default | Effect |
|---|---|---|
| `bPersistenceEnabled` | `true` | Off: nothing is loaded or written, and markets open at once. |
| `bPersistInPIE` | `true` | Also save in Play In Editor, to a separate folder. |
| `AutosaveIntervalSeconds` | `300` | Seconds between automatic checkpoints. `0` turns autosave off (logout and shutdown still save). |
| `MinSecondsBetweenCheckpoints` | `2` | Throttle for checkpoints started by logouts, "so a crowd leaving at once costs one write". |
| `SaveFolderName` | `DarkAgeServer` | Folder under the project's `Saved/` for a dedicated or listen server. |
| `PIESaveFolderName` | `DarkAgeServer_PIE` | Folder under `Saved/` for PIE. |

`scripts/smoke-server.ps1` overrides the folder on the command line (`-ini:Game:[/Script/DAGameplay.DAPersistenceSettings]:SaveFolderName=DarkAgeSmoke`), so smoke tests never touch a real server's saves.

### Files on disk

| Path | What |
|---|---|
| `Saved/DarkAgeServer/World/k-~43heckpoint.dasave` | The world checkpoint (key `Checkpoint`, category `World`; the uppercase `C` is encoded as `~43`) |
| `Saved/DarkAgeServer/Players/k-<encoded key>.dasave` | One file per saved player (category `Players`) |
| `*.dasave.tmp` | The copy being written |
| `*.dasave.bak` | The previous good copy |

**Key encoding** (`FDAFileSaveStore::EncodeKey`): the prefix `k-`, then lowercase letters, digits, `_` and `-` as they are, and every other UTF-8 byte (uppercase included) as `~XX`. Names stay safe and distinct on Windows and other case-insensitive disks. Never rename these files by hand: the file name is the decoded key.

Admin bookmarks, test states and build prefabs are **not** part of the checkpoint. The admin suite writes them as JSON under `Saved/DAAdmin/` (`DAAdminBuild.cpp`).

### Limits and constants

| Constant | Value | Source |
|---|---|---|
| Envelope magic | `"DASV"` | `DASaveCodec.cpp` |
| `FDASaveCodec::EnvelopeVersion` | `1` | `DASaveCodec.h` |
| `FDASaveCodec::PlayerSchemaVersion` | `1` | `DASaveCodec.h` |
| `FDASaveCodec::WorldSchemaVersion` | `1` | `DASaveCodec.h` |
| Record types | `"Player"`, `"World"` | `PlayerRecordType`, `WorldRecordType` |
| Revision | Unix milliseconds, forced to rise even if the clock steps back | `FDAPersistenceCore::NextRevision`, persistence TDD |
| Coin per purse | capped at 10^15 | `FDACoinPurse` |

---

## How it works

### The pieces

| Type | File | What it is |
|---|---|---|
| `UDAPersistenceSubsystem` | `Public/Persistence/DAPersistenceSubsystem.h` | Server world subsystem. Loads on start, loads players on login, saves on logout, autosave and shutdown. The place where sections register. |
| `FDAPersistenceCore` | `Public/Persistence/DAPersistenceCore.h` | The save rules with no engine world: checkpoint reading and recovery, player loading, checkpoint writing. Tests drive it directly. |
| `FDASaveCodec`, `FDASaveMigrations` | `Public/Persistence/DASaveCodec.h` | Records to bytes and back: a versioned envelope with a CRC32, plus migration steps. Plain field-by-field writing (`FDASaveWriter`, `FDASaveReader`), no reflection. |
| `IDASaveStore` | `Public/Persistence/DASaveStore.h` | Where records live, as opaque bytes by category and key: `Write`, `Read`, `ListKeys`, `Describe`. "The one seam a database backend replaces." |
| `FDAFileSaveStore` | same | The current backend: one file per record, written atomically, with `.tmp` and `.bak` copies. |
| `IDASaveFileSystem` | same | The few file calls the store needs (`FileExists`, `ReadFile`, `WriteFileDurable`, `ReplaceFileAtomic`, `CopyFile`, `DeleteFile`, `MakeDirectory`, `ListFiles`). The platform one is in `Private/Persistence/DASavePlatformFileSystem.cpp`. Tests use an in-memory one that fails on purpose. |
| `FDAPlayerSaveRecord`, `FDAWorldSaveRecord`, `FDAMarketSaveRecord`, `FDAMarketLedger`, `FDASaveSection` | `Public/Persistence/DASaveRecords.h` | The saved data as plain C++ |
| `FDAMarketConservation` | `Public/Persistence/DAMarketConservation.h` | The escrow and claims ledger, and the checks that a saved or loaded market matches it |
| `FDAPersistenceRules` | `Public/Persistence/DAPersistenceRules.h` | Restoring a saved inventory into today's slot count and stack sizes without losing anything. Validating a player record. |
| `UDAPersistenceSettings` | `Private/Persistence/DAPersistenceSettings.h` | Project Settings |

### What a record holds

**`FDAPlayerSaveRecord`** (file `Players/<key>`, and a copy inside the checkpoint):

| Field | Meaning |
|---|---|
| `PlayerKey` | The player's trader key (`UDAMarketComponent::MakeTraderId`, their online unique ID) |
| `Revision` | Server-wide save order. Higher is newer. |
| `SavedAtUnixSeconds` | Wall-clock time |
| `Slots` | Inventory slots in order, empty slots included. Each is an item ID (asset name) and a count. |
| `Coins` | Wallet coin |
| `Sections` | Player sections (see the [section catalogue](#section-catalogue)) |

**`FDAWorldSaveRecord`** (file `World/Checkpoint`):

| Field | Meaning |
|---|---|
| `Revision`, `SavedAtUnixSeconds` | As above |
| `Markets` | One `FDAMarketSaveRecord` per region |
| `Players` | Every online player, plus every player who logged out since the last checkpoint |
| `Sections` | World sections |

**`FDAMarketSaveRecord`**: `RegionId`, `NextOrderId`, `NextSequence`, `ListingFeesCollected`, `SalesTaxCollected`, the open `Orders` (owner, item, side, price, quantity, remaining, time order), `Claims` per trader (coin and items waiting from sales, refunds and cancels), `ItemStats` (last trade price, traded quantity), and an **`FDAMarketLedger`** (order count, escrowed coin = sum of unit price times remaining on buy orders, escrowed items per item, claim coin, claim items per item). Region tuning (fees, tax, limits) is never saved. It always comes from the region asset.

**Why one checkpoint.** "A player's coin and the coin escrowed by their buy order move together. If the market and the player were saved separately, a crash between the two writes would either duplicate that coin ... or lose it. One atomic write rules that out." (`DASaveRecords.h`)

### The codec and versioning

Every record, of any kind, has the same little-endian envelope:

```
"DASV"  u16 envelope version  string record type  u32 schema version  u64 payload size  u32 CRC32  payload
```

| Problem | Result (`EDASaveLoadResult`) | What happens |
|---|---|---|
| Wrong magic, size or checksum | `Corrupt` | The next copy (`.tmp`, `.bak`) is tried |
| Wrong record type | `WrongType` | Refused |
| A body that does not parse, an out-of-range field, trailing bytes, an absurd count | `BadData` | Refused. Counts are checked against the bytes left before anything is allocated. |
| From a newer build (envelope or schema) | `VersionTooNew` | Refused, and **that file is never overwritten**, so rolling a server back does not destroy newer data. Falling back to an older copy is also refused. |
| From an older build with a registered step | (migrated) | `FDASaveMigrations::Upgrade` chains steps (1 to 2 to 3) |
| From an older build with no step | `NoMigration` | Refused, "never guessed at" |
| File missing | `NotFound` | A new player, or a first start |
| Disk error | `IoError` | Logged. The previous save stays. |

**To change a record layout:** bump `PlayerSchemaVersion` or `WorldSchemaVersion`, write the new layout, and register a step from the old version with `FDASaveCodec::GetMigrations().Register(RecordType, FromVersion, Step)`. No core migration steps are registered today: both schemas are still version 1.

**Sections version themselves.** Each section carries its own `Version`, and its reader handles old versions. Example: `DANpcSim` is version 2. Version 1 has the same bytes, but its NPCs predate archetype starting items, so a version 1 save loads with `bFromBeforeStarterItems` set and the simulation tops every living NPC up once (test `DA.Simulation.Persistence.OldSavesGetStartingItems`).

### Atomic writes (`FDAFileSaveStore::Write`)

```mermaid
flowchart TD
    A[Encode record] --> B["Write file.dasave.tmp and flush to disk (WriteFileDurable, full flush)"]
    B --> C{Read back equals bytes?}
    C -- no --> X[IoError: old file untouched]
    C -- yes --> D["Copy file.dasave to file.dasave.bak (failure only loses the extra copy)"]
    D --> E["ReplaceFileAtomic(tmp, file)"]
    E --> F[Success]
```

`ReplaceFileAtomic` (`DASavePlatformFileSystem.cpp`, inside `AtomicReplace`) swaps the file in one step instead of deleting the target first, because `IFileManager::Move` with replace "leaves a moment with no file at all":

| Platform | Call |
|---|---|
| Windows | `MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING \| MOVEFILE_WRITE_THROUGH)` |
| Linux and Mac | `rename()`, then `fsync` on the directory so the rename itself is durable |
| Other | The engine's `IFileManager::Move` (not atomic, but readers still have `.tmp` and `.bak`) |

A crash before the replace leaves the old file. A crash after it leaves the new one. **Reads** try the file, `.tmp` and `.bak`, and the newest valid one wins. If any copy is from a newer build, the read is refused rather than falling back.

The method was renamed `ReplaceFileAtomic` when the persistence branch was merged. Older notes may call it `ReplaceFile`.

### Checkpoints: no duplicates, no losses

Rules enforced by `FDAPersistenceCore` (from its header):

- **The checkpoint is the one commit point.** It holds every market and every relevant player in one atomic write.
- **Player files are written only after a checkpoint succeeds**, stamped with its revision. A player file is never newer than the newest checkpoint. There is deliberately **no "save one player now" call**: "a player file written outside a checkpoint could hold coin that the checkpointed market also holds in escrow".
- **On start**, any player file older than its copy in the checkpoint (a crash between the two writes) is rewritten from the checkpoint (`PlayerFilesRepaired`).
- **A player file newer than the checkpoint** means the newest checkpoint was lost (restored from an old backup, deleted by hand). The server refuses to open markets, says which file and revisions, and enters `Blocked`. Put the right checkpoint back and restart.
- **Logging out** stages the player's record until the next checkpoint, which is requested right away. If that checkpoint fails, the record stays staged and goes into the next one. A relog in the meantime gets the staged record, not the older file.
- **A market that does not balance against its own ledger is never written.**
- **A checkpoint is refused** if an online player's state can't be read ("left without a logout?"), because saving markets without them could duplicate or lose what they had in escrow.
- Player files that fail to write after a good checkpoint are retried next time (`PlayerFileFailures`).

### When it saves

| Trigger | Code | What |
|---|---|---|
| Server start | `OnWorldBeginPlay`, `EnsureStarted` (or the first login, whichever comes first) | Read and check, then start the autosave timer |
| Login | `FGameModeEvents::GameModePostLoginEvent`, `HandlePostLogin`, `LoadPlayer` | Load and apply the player |
| Logout | `GameModeLogoutEvent`, `HandleLogout` | Stage the player, `RequestCheckpointSoon` (throttled by `MinSecondsBetweenCheckpoints`) |
| Autosave | Timer every `AutosaveIntervalSeconds` | `SaveNow("autosave")` |
| World teardown | `FWorldDelegates::OnWorldBeginTearDown` | `SaveForShutdown("world shutting down")`, then state `ShutDown` |
| Engine exit | `FCoreDelegates::OnEnginePreExit` | `SaveForShutdown("server exiting")` |
| Subsystem shutdown | `Deinitialize` | A last `SaveForShutdown` if still running |
| On demand | `UDAPersistenceSubsystem::SaveNow(Reason)` | A checkpoint now. Returns false if saving is not running or the write failed (the previous save stays). |

### States (`EDAPersistenceState`)

| State | Meaning |
|---|---|
| `Disabled` | Turned off in settings, PIE with `bPersistInPIE` off, or not a server. Trading is never held back. |
| `NotStarted` | Waiting to read the saved world. Markets are closed. |
| `Running` | Loaded and saving. |
| `Blocked` | "The saved world could not be used safely. Markets stay closed and nothing is written, so no data is lost." |
| `ShutDown` | The final checkpoint was written. Nothing more is saved this session. |

### Loading and the market conservation check

On start, before anyone can trade (`UDAPersistenceSubsystem::EnsureStarted`):

1. `UDAMarketSubsystem::HoldTradingUntilLoaded()` keeps every region closed (`EDAMarketResult::MarketClosed`), including regions registered later.
2. `FDAPersistenceCore::Startup()` reads and checks the checkpoint and repairs older player files. If it fails, the state becomes `Blocked` and the log says why and where.
3. For each saved market: if the same region appears twice, the first copy is used. If the region has no asset, the record is kept unchanged ("carried"). Otherwise it is imported (`ImportRegion`):
   - Saved orders and claims must add up exactly to the saved ledger.
   - Every order must be in range, owned by a stable ID, with a unique ID and a time order below the saved counters.
   - After the books are rebuilt, the market's invariant check runs (books match orders, no crossed book), and live totals are compared with the ledger again.
4. A region that passes **opens**. A region that fails **stays closed**, the reason is logged, and its saved record is carried unchanged into every later checkpoint. Regions with no saved data open empty.
5. World sections go to their registered readers. A section with no reader yet, or one whose reader refuses it, is carried and written back unchanged.

When a player logs in (`LoadPlayer`):

| Case | Result |
|---|---|
| No stable online ID (key starts with the session prefix `Session_`, or cannot be encoded) | `Unsaved`. Plays and trades, never saved. Their market orders and claims are left out of saves, so that escrow is lost at restart. |
| Same ID already online | `Blocked` for the second session: can't trade, never saved |
| No saved record | `Ready` (new player) |
| Record can't be read | `Blocked`. The record on disk is kept as is. |
| Inventory, coin or a section can't be applied | `Blocked` |
| All applied | `Ready`. Their live state now supersedes any staged record. |

Inventory restore rules (`FDAPersistenceRules`, `UDAInventoryComponent::RestoreFromSave`): slots go back by index. If a stack size went down or the slot count shrank, the extra goes into free space through normal stacking, ignoring the weight limit, so nothing is dropped. If it truly can't fit, the load fails. Items whose definition no longer exists are kept by ID in their slot, so restoring the asset brings them back.

**What "ready" gates.** `UDAPersistenceSubsystem::IsPlayerReadyToTrade` is true when saving is off, or the player is loaded (or new, or unsaved). It is false while loading and for blocked players. Merchants (`NotReady`), markets and character creation use it. `UDAPersistenceSubsystem::IsPlayerSaved` is stricter: true only while saving is running and the player's bags and coin are written with every checkpoint. Guild treasury deposits and withdrawals use it (`EDAGuildResult::SaveNotReady`, `bRequireSavedPlayerForCoin`) because coin moves between a player and saved world data. Bounty coin uses a similar check (`DAWalletBountyBank.cpp`).

### Sections: how other systems plug in

```cpp
UDAPersistenceSubsystem* Saves = World->GetSubsystem<UDAPersistenceSubsystem>();

// Player section: written per player in every checkpoint, read on login.
Saves->RegisterPlayerSection(TEXT("MySystem"), /*Version*/ 1,
    [](const APlayerState& Player, TArray<uint8>& OutData) { /* FDASaveWriter...; return false to write nothing */ return true; },
    [](APlayerState& Player, uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError) { /* FDASaveReader... */ return true; });

// World section: written once per checkpoint, read on start.
Saves->RegisterWorldSection(TEXT("MyWorld"), 1,
    [](TArray<uint8>& OutData) { return true; },
    [](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError) { return true; });
```

(Signatures from `DAPersistenceSubsystem.h`. The TDD's older example shows `FDASaveSection&` parameters. The code takes raw bytes and a version.)

Behaviour:

- Sections are written in sorted ID order.
- A section with no handler (code removed, or not loaded yet) is **carried through saves unchanged**.
- A **world** section handler registered after the world loaded is handed its saved data at once.
- If a reader fails, the saved bytes are kept and **win over the next capture**, so nothing is overwritten. For a **player** section, a failed read also blocks that player from trading and saving. Some readers (`DAGuide`) choose to start over rather than refuse, because "hints are not worth that".
- Every DarkAge section reader checks all values before touching live data, refuses damaged or oversized data whole (with hard caps on counts), and leaves live data untouched on failure. Writers are deterministic: the same data gives the same bytes.

### Section catalogue

Every section registered on master. The section ID is the exact `FName` string.

#### World sections (one per checkpoint)

| Section ID | Version | Owner (registers it) | Persistence code | What it stores |
|---|---|---|---|---|
| `DANpcSim` | 2 | `UDANpcSimulationSubsystem` (DASimulation) | `DANpcPersistence` (`DANpcPersistence.h`) | "The whole living world": sim time, next NPC ID, social clocks (next fact ID, pending gossip seconds, gossip ticks, last speaker), and every NPC record, alive or dead, with needs, inventory, coin, current action, family and memories. Archetypes by ID only. Caps: 2,000,000 NPCs, 4,096 memories per NPC, 4,096 relatives per list. |
| `DAPlayerPersons` | 1 | `UDANpcSimulationSubsystem` | `DAPlayerPersonPersistence` (`DAPlayerPersons.h`) | The permanent number given to each saved player key, so an NPC who saw someone rob, kill or help "remembers the same person after they reconnect or the server restarts". Numbers are never reused. Session keys are not saved. |
| `DAWorldClock` | 1 | `ADAWorldEnvironment` (DASimulation), in `RegisterWithPersistence()` at begin play | `DAWorldClockPersistence` | `WorldSeconds` (sets the date, season, moon phase and weather) and `SkyDayFraction`. Weather needs nothing of its own, because it is a pure function of the seed and world seconds. |
| `DAChronicle` | 1 | `UDAChronicleSubsystem` (DASimulation) | `FDAChronicleLog::SectionVersion` | The Living Chronicle: player and guild feats (`BossSlain`, `KeepClaimed`, `KeepFallen`, `MasterworkForged`, `BountyClaimed`, `TownFallen`, `TownReclaimed`, `WarWon`, `HeroicFeat`). Deterministic eviction past `MaxEntries` (default 256), with milestones kept longest. |
| `DAInfamy` | 1 | `UDAInfamySubsystem` (DAGameplay) | `DAInfamyPersistence` | Every player's infamy record, the bounty board (player bounties hold real escrowed coin), anti-abuse histories, and bounty payments still owed. Server-clock times are saved relative to the save and rebased at load ("a bounty with 2 days left still has 2 days left"). Live fights (self-defence) are not saved. Cap 1,000,000 entries. |
| `DAGuilds` | 1 | `UDAGuildSubsystem` (DAGameplay) | `DAGuildPersistence` | Guilds, members, treasuries, invites, join cooldowns, who owns each territory with its timers, open sieges. **Not** territory definitions (costs, zone tier, objective count), which come from the placed volumes. Cap 100,000 guilds. |
| `DATreasures` | 1 | `UDATreasureSubsystem` (DAGameplay) | `FDATreasureLedger` (`DATreasureTypes.h`) | Which barrow chests and buried bells are emptied and until when (UTC seconds, or `Forever`), so a chest "neither refills early nor pays out twice across a restart". Refilled entries are pruned. |
| `DACharacterNames` | 1 | `UDACharacterSubsystem` (DAGameplay), registered in `Initialize` | `DACharacterPersistence::WriteNames` | Claimed character names and their player keys, so a taken name is refused while its owner is offline |
| `DAMerchants` | 1 | `UDALoopSubsystem` (DALivelihoods) | `DAMerchantPersistence` (DAGameplay) | Each `ADAMerchant`'s stock, restock progress and purse, keyed by the merchant's stable level path. Prices and limits always come from the level. Saved next to players "so a crash never leaves coin in both a player's purse and a merchant's". A merchant that isn't spawned yet receives its state when it appears. |
| `DAFactions` | 1 | `UDABattleSubsystem` (DALivelihoods) | `DALivelihoodPersistence::WriteFactions` | Player standing per power, region influence, and the next battle time on each war front. Kill standing uses the same ledger. |
| `DAHireContracts` | 1 | `UDAHireSubsystem` (DALivelihoods) | `DALivelihoodPersistence::WriteHire` | Every hire contract whose employer has a stable key, plus the next contract ID |
| `DANpcPerishables` | 1 | `UDAPerishablesSubsystem` (DALivelihoods) | `DALivelihoodPersistence::WriteNpcLedgers` | Spoilage ledgers for NPC stock, used when `bSpoilNpcStock` is on (default `false`) |
| `DAFarms` | 1 | `UDAFarmSubsystem` (DALivelihoods) | `DAFarmPersistence` | Every plot and pen: crops, growth, care, animals, feed and waiting produce. Caps: 20,000 sites, 512 animals per pen. |
| `DATowns` | 1 | `UDATownSubsystem` (DALivelihoods) | `DATownPersistence` | The town ledger: daily counts, 7-day averages and mood per settlement. The last count's details and the land are not saved. Cap 20,000 towns. |
| `DAQuests` | 1 | `UDAQuestSubsystem` (DAQuests) | `DAQuestPersistence::WriteWorld` | Every offered quest on every region's board, and the next quest ID. Quests reference NPCs and items by ID. |
| `DAFirstFinders` | 1 | `UDADiscoverySubsystem` (DAExploration) | `DADiscoveryPersistence::WriteFirsts` | For each place, the name of the first player on the server to find it |
| `DAStructures` | 1 | `UDAStructureSubsystem` (DABuilding) | `DAStructurePersistence` | Every structure (NPC household, town, guild or player) with its pieces, and the next ID. Project Settings limits are not checked on read, so "lowering one must never make an existing world unreadable". Caps: 200,000 structures, 20,000 parts each. |

Markets are not a section. They are part of the core world record.

#### Player sections (one per player, in the player file and the checkpoint)

| Section ID | Version | Owner | What it stores |
|---|---|---|---|
| `DASkills` | 1 | `UDASkillSubsystem` (DAGameplay) | Per skill: `SkillId`, `Xp`, `Lock`. Levels are recomputed from XP on load, "so a retuned curve applies to everyone". Cap 1,024 skills. |
| `DACharacter` | 1 | `UDACharacterSubsystem` (DAGameplay), registered in `Initialize` | Character ID (4 x u32), creation time, name, homeland, sex, height percent, and the look choices (slot and option) |
| `DAQuestLog` | 1 | `UDAQuestSubsystem` (DAQuests) | The player's active quests in the order they took them |
| `DADiscoveries` | 1 | `UDADiscoverySubsystem` (DAExploration) | Per place: ID and state bits. The rewarded collections. Caps 4,096 entries, 64-character names. |
| `DAPerishables` | 1 | `UDAPerishablesSubsystem` (DALivelihoods) | The player's own spoilage ledger, saved and loaded with their inventory |
| `DALoopStarter` | 1 | `UDALoopSubsystem` (DALivelihoods) | One byte: whether this player has had the starter kit |
| `DAGuide` | 1 | `UDAGuideSubsystem` (DALivelihoods), registered in `Initialize` | One byte: first-hour guide progress. A damaged section restarts the guide instead of blocking the player. |

#### What is not saved

| Not saved | Why, or status |
|---|---|
| **Equipment (worn gear and Tether slots)** | No section is registered for `UDAEquipmentComponent`. The persistence TDD expected one, but it has not been written. Worn items do not come back after a restart. |
| **Bank vault** (`UDABankComponent` items and stored coins) | No section is registered. |
| Competitive season | By design: "the calendar is data and the clock is real time, so a restart works out the same season" ([14-Seasonal-PvP-Rules](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/14-Seasonal-PvP-Rules.md)). |
| Weather | Rebuilt from the world clock. |
| Territory definitions, market region tuning, merchant prices | Always from assets and placed actors |
| Self-defence and live fights | Everyone is disconnected by a restart, so those fights are over. |
| Parties | Server-only groups. No section is registered. |
| NPC body actors | Only the simulation records are saved. Stand-ins are respawned near players. |
| Anything of a player with a session-only ID | Their key means nothing after a restart. |

### The listen-server host hookup

The persistence subsystem loads a player in `HandlePostLogin`. On a **listen server**, the host's own player logs in **before** the world begins play, while most systems register their sections in `OnWorldBeginPlay`:

- **World sections** are safe either way. A late world handler is handed its carried data at once (`RegisterWorldSection`).
- **Player sections** are only read during `LoadPlayer`. A player section registered after a player has loaded is not applied to that player. Their saved bytes are carried and written back unchanged, which also means the player's live data for that section is not saved that session (carried sections win over capture).

So the two player sections whose absence would do harm register in `Initialize`, through `Collection.InitializeDependency<UDAPersistenceSubsystem>()`:

| Subsystem | Comment in code |
|---|---|
| `UDACharacterSubsystem` | "Registered now rather than at begin play: a listen-server host logs in before the world begins play, and a character that was not read then would look like a player who may create a new one." |
| `UDAGuideSubsystem` | "Registered now rather than at begin play: a listen-server host logs in before the world begins play." |

`DASkills`, `DAQuestLog`, `DADiscoveries`, `DAPerishables` and `DALoopStarter` register in `OnWorldBeginPlay`. On a dedicated server this is fine, because nobody logs in before begin play. For a listen-server host it means those sections are carried rather than applied (see Known gaps).

`EnsureStarted` itself runs from whichever comes first: the persistence subsystem's own `OnWorldBeginPlay`, or the first login.

### Data flow

```mermaid
sequenceDiagram
    participant GM as Game mode events
    participant P as UDAPersistenceSubsystem
    participant C as FDAPersistenceCore
    participant S as FDAFileSaveStore
    participant Sys as Registered systems

    Note over P: Initialize: markets held closed
    P->>C: Startup()
    C->>S: Read World/Checkpoint (+ .tmp/.bak)
    C->>S: List and repair Players/*
    C-->>P: FDAPersistenceStartup
    P->>Sys: World section readers
    GM->>P: PostLogin(player)
    P->>C: LoadPlayer(key)
    P->>Sys: Player section readers
    GM->>P: Logout(player)
    P->>C: Stage record, request checkpoint
    P->>Sys: World and player section writers
    P->>C: WriteCheckpoint(markets, players, sections)
    C->>S: Write World/Checkpoint atomically
    C->>S: Then write each Players/<key>
```

---

## Server authority and replication

Saving is server-only. `UDAPersistenceSubsystem` supports `Game` and `PIE` worlds, and disables itself when the world is a client (`IsServerWorld()` checks `NetMode != NM_Client`). No RPC reaches it. Clients learn the effects only through normal replication (their restored inventory, wallet, skills and so on) and through refusals such as `NotReady`, `MarketClosed` or `SaveNotReady`.

---

## Data assets, settings and content

- Item IDs are asset names. "Renaming a shipped item asset breaks saves just as it breaks markets." Use `PrimaryAssetIdRedirects` (`Config/DefaultGame.ini`).
- NPC archetypes are saved by ID, so balance changes apply to saved NPCs.
- Merchants are keyed by level path: moving a merchant to another level gives it a fresh state.

---

## Console and admin commands

There is no admin command for saving on master (`SaveNow` is called by autosave, logout and shutdown). To check what happened, read the `LogDAGameplay` lines starting `Saving:`. For example: `Saving: running from ... (checkpoint found, revision ..., N markets, N player files repaired).`, `Saving: <key> restored (revision ..., ... coin).`, `Saving: checkpoint <rev> (autosave): N markets, N players, X ms.`, or `Saving: BLOCKED. ...`.

To test by hand (from the TDD): start a dedicated server and a client, buy and sell a little, note your bags, coin and open orders, stop the server, start it again and log back in.

---

## Tests

All run without a world or disk, using an in-memory file system that can tear writes, fail the replace or corrupt what was written (`Source/DAGameplay/Private/Tests/DAPersistenceTests.cpp` and each module's own tests). Run with the filter `DA.` (with the dot).

| Test | Checks |
|---|---|
| `DA.Gameplay.Persistence.Codec.PlayerRoundTrip` | Every field survives, including non-ASCII keys and opaque sections |
| `DA.Gameplay.Persistence.Codec.RejectsDamage` | Every truncation and single-byte flip refused. Trailing bytes, wrong type, bad body, absurd counts. |
| `DA.Gameplay.Persistence.Codec.VersionMismatch` | Newer schema and envelope refused. Older with no migration refused. |
| `DA.Gameplay.Persistence.Codec.MigrationHook` | An old layout loads through a registered step. A refusing step fails the load. |
| `DA.Gameplay.Persistence.Store.KeyEncoding` | Keys round-trip, are safe file names and stay distinct on case-insensitive disks |
| `DA.Gameplay.Persistence.Store.AtomicWrites` | Torn write, bad read-back and failed replace leave the old record. Success keeps a backup. |
| `DA.Gameplay.Persistence.Market.ConservedAfterReload` | Escrow, claims, fees and prices match after save and load. Session orders left out. The reloaded book trades identically. |
| `DA.Gameplay.Persistence.Market.RefusesBadData` | Unbalanced ledgers, duplicates, counters, crossed book, session owners, bad claims, overflowing totals |
| `DA.Gameplay.Persistence.Rules.RestoreInventory` | Same layout, lower stack size, fewer slots, over weight, unknown items, refusal when it can't fit |
| `DA.Gameplay.Persistence.Core.SessionIdsNeverSaved` | Session keys never staged, loaded or written |
| `DA.Gameplay.Persistence.Core.CheckpointRoundTrip` | Markets, players and sections survive a restart. Revisions rise. Unbalanced markets are not written. |
| `DA.Gameplay.Persistence.Core.CrashRecovery` | A crash between checkpoint and player file is repaired. Damaged copies fall back or block. |
| `DA.Gameplay.Persistence.Core.RefusesUnsafeStart` | Missing checkpoint with newer player files, newer-build checkpoint (untouched), newer-build player, temp copy recovery |
| `DA.Gameplay.Persistence.Core.FailedSaveLosesNothing` | A failed checkpoint keeps the old one and the staged player. A relog sees the staged record. |
| `DA.Gameplay.Persistence.Guilds.*` | `RoundTrip`, `RefusesBadData`, `SameDataSameBytes`, `TreasuryAfterTransfers` |
| `DA.Gameplay.Persistence.Infamy.*` | `RoundTripRebasesTimes`, `RefusesBadData`, `SameDataSameBytes`, `EscrowSurvivesRestartAndRefunds` |
| `DA.Gameplay.Skills.Persistence` | `DASkills` section |
| `DA.Gameplay.Character.Saving` | `DACharacter` and `DACharacterNames` |
| `DA.Gameplay.Loop.Merchant.SaveRoundTripAndRetune` | `DAMerchants`, with retuned prices taken from the level |
| `DA.Gameplay.World.Treasure.EmptiedSitesAreSaved` | `DATreasures` |
| `DA.Simulation.Persistence.*` | `RoundTripThenSameFuture`, `RefusesBadData`, `OldSavesGetStartingItems` (`DANpcSim`) |
| `DA.Simulation.World.Persistence.*` | `RoundTripIsExact`, `BadSectionsAreRefusedAndChangeNothing` (`DAWorldClock`) |
| `DA.Simulation.Chronicle.PersistenceRoundTrip` | `DAChronicle` |
| `DA.Simulation.Farming.SaveRoundTripAndRejectsBadData` | `DAFarms` |
| `DA.Livelihoods.Saving.Factions`, `.HireContracts`, `.Perishables` | `DAFactions`, `DAHireContracts`, `DANpcPerishables` and `DAPerishables` |
| `DA.Livelihoods.Towns.Saving` | `DATowns` |
| `DA.Quests.Saving.*` | `BoardsRoundTrip`, `BoardsSurviveRestart`, `PlayerLogRoundTrip`, `RefusesDamagedData` |
| `DA.Exploration.Save` | `DADiscoveries`, `DAFirstFinders` |
| `DA.Building.Persistence.*` | `RoundTrip`, `RefusesDamage` (`DAStructures`) |

Example command line (from the TDD; replace the path with your own project path):

```
UnrealEditor-Cmd.exe "<your project folder>\DA.uproject" -ExecCmds="Automation RunTests DA.Gameplay.Persistence;Quit" -unattended -nopause -nullrhi -nosound -stdout
```

---

## Known gaps and open work

- **Equipment and the bank vault are not saved.** Tether slots never drop on death, but they are not written to disk either, so worn gear is lost on a server restart. This is the largest gap.
- **Player sections that register at begin play are not applied to a listen-server host** (`DASkills`, `DAQuestLog`, `DADiscoveries`, `DAPerishables`, `DALoopStarter`). The saved bytes are carried unchanged, and the host's live data for those sections is not saved that session. Dedicated servers are unaffected. Moving those registrations to `Initialize` (as `DACharacter` and `DAGuide` do) would fix it.
- **Saving runs on the game thread** and writes the whole checkpoint each time. "Fine for a test server; a large world wants the encode moved off the frame and a database backend."
- **Startup reads every player file** to check revisions. A large player count wants an index or a database.
- **Seamless travel is not handled.** `PostLogin` does not fire for travelling players. DarkAge uses hard travel.
- **Single server.** One process owns the save folder.
- **Stable IDs need a real online subsystem.** With the engine's `NULL` subsystem, IDs belong to a machine or session. In PIE they may change between editor runs. Turn off `bPersistInPIE` if that gets in the way. Run Steam or EOS for anything that matters.
- **No admin save command** and no save-state readout in the admin suite.
- **Future database backend** (from the TDD): implement `IDASaveStore` with one table `records (category, key, revision, schema_version, bytes)`, keep the codec envelope as the stored format, make a checkpoint one transaction (which removes the checkpoint and player-file ordering and the repair step), check revisions per player at login instead of `ListKeys` at start, and run database calls off the game thread.

---

## Related pages

- [Networking and Server Authority](Networking-and-Server-Authority)
- [Architecture and Modules](Architecture-and-Modules)
- [Dedicated Server and Hosting](Dedicated-Server-and-Hosting)
- [Regional Markets and Coin](Regional-Markets-and-Coin): the market records and conservation check
- [Equipment and Tether Slots](Equipment-and-Tether-Slots), [Town Bank](Town-Bank): not saved yet
- [Infamy and Bounties](Infamy-and-Bounties), [Guild Territory and Sieges](Guild-Territory-and-Sieges), [Skills and Progression](Skills-and-Progression), [Character Creation](Character-Creation)
- [NPC Simulation](NPC-Simulation), [NPC Memory, Rumour and Family](NPC-Memory-Rumour-and-Family), [World Time and Weather](World-Time-and-Weather), [Living Chronicle](Living-Chronicle)
- [Farms and Food](Farms-and-Food), [Living Towns](Living-Towns), [Livelihoods and Jobs](Livelihoods-and-Jobs), [Quests](Quests), [Exploration and Discoveries](Exploration-and-Discoveries), [Building](Building), [Barrow Dungeons and Treasure](Barrow-Dungeons-and-Treasure)
- [One-Year World Test](One-Year-World-Test)
- [Build and Test Guide](Build-and-Test-Guide)
