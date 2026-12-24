# Server Persistence

[← Regional Markets](08-Regional-Markets.md) | [TDD Overview](00-Overview.md)

The dedicated server saves player bags, coin and every region's market, and loads them again on start, so a
restart loses nothing. Everything runs on the server; clients never send, see or touch save data.

> Numbering: `09` follows the market doc this builds on. Renumber freely when the open branches merge.

## Pieces

| Type | File | What it is |
|------|------|------------|
| `FDASaveCodec` | `Public/Persistence/DASaveCodec.h` | Records to bytes and back: a versioned envelope with a checksum, plus migration steps. |
| `IDASaveStore` | `Public/Persistence/DASaveStore.h` | Where records live, as opaque bytes by category and key. The one seam a database backend replaces. |
| `FDAFileSaveStore` | `Public/Persistence/DASaveStore.h` | First backend: one file per record, written atomically, with `.tmp` and `.bak` copies. |
| `IDASaveFileSystem` | `Public/Persistence/DASaveStore.h` | The handful of file calls the file store needs. The real one wraps the platform file layer; tests use an in-memory one that fails on purpose. |
| `FDAPersistenceCore` | `Public/Persistence/DAPersistenceCore.h` | The save rules with no world: checkpoints, crash recovery, player loading. Tests drive it directly. |
| `FDAMarketConservation` | `Public/Persistence/DAMarketConservation.h` | The escrow and claims ledger, and the checks that a saved or loaded market matches it. |
| `FDAPersistenceRules` | `Public/Persistence/DAPersistenceRules.h` | Restoring a saved inventory into today's slot count and stack sizes without losing anything. |
| `UDAPersistenceSubsystem` | `Public/Persistence/DAPersistenceSubsystem.h` | Server world subsystem: loads on start, loads players on login, saves on logout, autosave and shutdown. |
| `UDAPersistenceSettings` | `Private/Persistence/DAPersistenceSettings.h` | Project Settings > Game > DarkAge Server Saving. |

Existing types gained small hooks: `FDARegionalMarket::ExportSaveRecord`/`ImportSaveRecord`,
`UDAInventoryComponent::RestoreFromSave`, `UDAWalletComponent::RestoreFromSave`, `FDATraderId::SessionFallback`/
`IsPersistable`, `UDAMarketComponent::MakeTraderId`, and `EDAMarketResult::MarketClosed`.

## What is saved

| Record | Key | Holds |
|--------|-----|-------|
| `World/Checkpoint` | fixed | Every region's market, every online player, players who logged out since the last checkpoint, and world sections. |
| `Players/<key>` | the player's stable ID | That player's slots (item ID, count, wear), coin and player sections (worn gear, skills, quests and so on). |

A market record is its open orders (owner, item ID, side, price, quantity, remaining, time order), every trader's
uncollected claims (coin and items from sales, refunds and cancels), the order and time counters, fee and tax totals,
last trade prices, and a **ledger**: the totals of escrowed coin, escrowed items per item, claim coin and claim items
per item. Region tuning (fees, tax, limits) is not saved; it always comes from the region asset.

Items are saved by their stable item ID (the item asset's name), never by object path or pointer. Renaming a
shipped item asset breaks saves just as it breaks markets.

## Stable player IDs only

A player's key is `UDAMarketComponent::MakeTraderId`: their online unique ID. When the online subsystem gives none,
the market falls back to a per-session ID (`Session_<PlayerId>`) so the player can still trade in that session.
Those IDs change every login, so:

- A record with a session key is never written, staged or loaded. The core refuses it outright.
- Market orders and claims owned by a session ID are left out of the market record. Their escrow is lost at restart,
  exactly as before this change. Run with a real online subsystem (Steam, EOS) for anything that matters.
- In PIE with the Null online subsystem, IDs may not be stable across editor runs. Turn off **Persist In PIE** if
  that gets in the way.

## File format

Every record, of any kind, has the same envelope (little-endian):

```
"DASV"  u16 envelope version  string record type  u32 schema version  u64 payload size  u32 CRC32  payload
```

- **Damaged** (wrong magic, size or checksum) → `Corrupt`. **Wrong kind** → `WrongType`. A body that does not
  parse, an out-of-range field or trailing bytes → `BadData`. Counts are checked against the bytes left before
  anything is allocated.
- **From a newer build** → `VersionTooNew`. Refused, and that file is never overwritten, so rolling a server back
  does not destroy the newer data.
- **From an older build** → migrated. Each record type has a schema version (`PlayerSchemaVersion`,
  `WorldSchemaVersion`). To change a layout: bump the version, write the new layout, and register a step from the
  old version in `FDASaveCodec::GetMigrations()` that rewrites an old payload into the new layout. Steps chain
  (1→2→3). An old version with no step is refused (`NoMigration`), never guessed at.

## Atomic writes

`FDAFileSaveStore::Write`:

1. Write `<file>.tmp` and flush it to disk.
2. Read it back and compare byte for byte.
3. Copy the current file to `<file>.bak` (a failure here only loses the extra copy).
4. Atomically replace `<file>` with `<file>.tmp` (`MoveFileExW` with `REPLACE_EXISTING | WRITE_THROUGH` on
   Windows; `rename` plus a directory `fsync` on Linux).

A crash before step 4 leaves the old file; after it, the new one. Reads try the file, `.tmp` and `.bak`, and the
newest valid one wins, so a damaged file falls back to a good copy. If any copy is from a newer build, the read is
refused rather than falling back to an older copy.

Keys become file names that are safe on Windows and case-insensitive disks: `k-` then lowercase letters, digits,
`_` and `-` as they are, and every other UTF-8 byte (uppercase included) as `~XX`.

Files live under `<Project>/Saved/DarkAgeServer/` (`DarkAgeServer_PIE` in PIE), in `World/` and `Players/`.

## Checkpoints: no duplicates, no losses

Coin can sit in two places: a player's purse, and a market's escrow or claims. If a player's file and the market
were saved at different moments, a restart could hand the same coin back twice, or lose it. So:

- **The checkpoint is the one commit point.** It holds every market and every relevant player in one atomic write.
- **Player files are written only after a checkpoint commits**, stamped with its revision. A player file is never
  newer than the newest checkpoint. There is deliberately no "save this one player now" call.
- **On start**, a player file older than its copy in the checkpoint (a crash between the two writes) is rewritten
  from the checkpoint.
- **A player file newer than the checkpoint** means the newest checkpoint was lost (restored from an old backup,
  deleted by hand). The markets would not match those players' bags, so the server refuses to open markets and
  says which file and revisions. Put the right checkpoint back and restart.
- **Logging out** captures the player's record and holds it ("staged") until the next checkpoint, which is
  requested right away. If that checkpoint fails, the record stays staged and goes into the next one; a relog in the
  meantime gets the staged record, not the older file.
- **A market that does not balance** against its own ledger is never written.

Revisions are Unix milliseconds, forced to rise even if the clock steps back.

## Loading and the conservation check

On server start, before anyone can trade:

1. Every region's market is held **closed** (`MarketClosed`), including regions registered later.
2. The checkpoint is read and checked as above.
3. Each region's saved market is checked and imported:
   - The saved orders and claims must add up exactly to the saved ledger (escrowed coin, escrowed items per item,
     claim coin, claim items per item).
   - Every order must be in range, owned by a stable ID, with unique IDs and time order below the saved counters.
   - After rebuilding the books, the market's own invariant check runs (books match orders, no crossed book), and the
     live market's totals are compared against the ledger again.
4. A region that passes opens. **A region that fails stays closed**, the reason is logged, and its saved record is
   carried forward unchanged into every later checkpoint so nothing is lost while someone fixes it. Saved regions
   whose asset no longer exists are carried too.
5. If the checkpoint itself is unusable, every market stays closed and nothing is written.

When a player logs in, their record (staged first, then file) is checked (key, coin range, slot shape) and applied:

- Slots go back by index. If a stack size went down or the slot count shrank, the extra goes into free space through
  normal stacking, ignoring the weight limit, so nothing is dropped. If it truly cannot fit, the load fails.
- Items whose definition no longer exists are kept, by ID, in their slot, so restoring the asset brings them back.
- A player whose record can't be loaded is **blocked**: they can't trade and are never saved, so the good data on disk
  is not overwritten. A second login with the same ID while the first is still on is blocked too.
- A new player starts with whatever the components give them.
- On a listen server and in Play In Editor the host logs in before the world begins play, when most systems have not
  registered their sections yet. The host waits (`TDALoginGate`) and is loaded once every subsystem and actor has begun
  play, so they load exactly as a player on a dedicated server does. Until then they can't trade and are not saved.

## When it saves

| Trigger | What |
|---------|------|
| Logout | Stage the player, request a checkpoint (throttled by **Min Seconds Between Checkpoints**). |
| Autosave | A checkpoint every **Autosave Interval Seconds** (0 turns it off). |
| Shutdown | A final checkpoint on world teardown and on engine exit. |
| `SaveNow` | A checkpoint now, for an admin command or a test. |

A checkpoint is refused if a player who is being tracked has lost their player state without a logout, because
saving then would silently drop that player.

## Plugging in more data

Skills, quests, the NPC simulation and anything later add **sections** rather than changing the
player or world layout:

```cpp
UDAPersistenceSubsystem* Saves = World->GetSubsystem<UDAPersistenceSubsystem>();
Saves->RegisterPlayerSection(TEXT("MySystem"), /*Version*/ 1,
    [](const APlayerState& Player, FDASaveSection& Out) { /* write bytes with FDASaveWriter */ return true; },
    [](APlayerState& Player, const FDASaveSection& In, FString& OutError) { /* read with FDASaveReader */ return true; });
Saves->RegisterWorldSection(TEXT("NpcSimulation"), 1, Capture, Apply);
```

- A section carries its own version; the handler migrates its own old versions.
- Wear on bag items is a section the codec itself writes and reads (`DAItemWear`: slot, item ID, wear), only when something is
  worn. Records from before it load as unworn, so `PlayerSchemaVersion` did not change.
- Maker's marks on bag items work the same way (`DAItemMarks`: slot, item ID, mark).
- A section with no handler (code removed, or not loaded yet) is carried through saves unchanged.
- A world handler registered after load still gets its saved data. A player handler does not: register it in `Initialize`
  or `OnWorldBeginPlay`, before any player is loaded.
- If applying a section fails, the saved bytes are kept and win over the next capture, so nothing is overwritten.

NPC traders already use stable IDs (`FDATraderId::Npc`), and their market orders and claims are saved with the
markets. Their bags and purses belong in the NPC simulation's world section.

### Worn gear

What a player is wearing is the player section `DAEquipment` (`DAEquipmentPersistence`): slot name and index, item ID and wear for
each occupied slot, Tether slots included. The persistence subsystem registers it itself, and it is applied after the bags.

- Items go back by slot **name**, so reordering the layout is safe. Renaming or removing a slot sends its item to the bags.
- An item its slot no longer takes goes to the bags too, ignoring the weight limit, or stays where it was if they are full.
  An item with neither slot nor bag space blocks the player's load, like bags that don't fit, so the save is kept.
- Saves from before this have no such section and load with nothing worn.
- A slot switched off in the settings is not written: what is worn there is **lost** at logout and restart. Gear already in
  a save is still put back on.
- Version 2 adds each item's [maker's mark](18-Makers-Marks.md), which holds its craft quality. Version 1 is still read.

### Town bank

What a player keeps in the bank is the player section `DATownBank` (`DABankPersistence`), version 1: coin, then slot, item ID,
count, wear and [maker's mark](18-Makers-Marks.md) for each filled slot. The persistence subsystem registers it itself.

- It is a player section, not a world section, because a bank is one account per player, open at every town's vault. It
  therefore commits in the same record as the bags and purse, so a deposit or withdrawal can't be saved on one side only.
- Saves from before this have no such section and load with an empty bank. An empty bank writes no section.
- Items go back by the same rules as the bags. A damaged section, or items that no longer fit the vault, block the player's
  load, so the save is kept.

## Settings

Project Settings > Game > DarkAge Server Saving, stored in `Config/DefaultGame.ini` under `[/Script/DAGameplay.DAPersistenceSettings]`. The defaults below apply when the section is absent:

| Setting | Default | |
|---------|---------|-|
| `bPersistenceEnabled` | `True` | Off: nothing is loaded or saved and markets open empty, as before. |
| `bPersistInPIE` | `True` | Save in Play In Editor, to a separate folder. |
| `AutosaveIntervalSeconds` | `300` | 0 turns autosave off. |
| `MinSecondsBetweenCheckpoints` | `2` | Throttle for logout-triggered checkpoints. |
| `SaveFolderName` | `DarkAgeServer` | Under `Saved/`. |
| `PIESaveFolderName` | `DarkAgeServer_PIE` | Under `Saved/`. |
| `bSaveTownBank` | `True` | Off: bank items and coin are lost at logout and restart. |
| `bSaveWornGear` | `True` | Off: no worn gear is saved. |
| `SavedGearSlots` | every slot on | One switch per gear slot, by name. A slot that isn't listed is saved. |

## Tests

`Private/Tests/DAPersistenceTests.cpp`, filter `DA.Gameplay.Persistence`. No world or disk: an in-memory file
system that can tear writes, fail the replace or corrupt what was written.

| Test | Checks |
|------|--------|
| `Codec.PlayerRoundTrip` | Every field survives, including non-ASCII keys and opaque sections. |
| `Codec.RejectsDamage` | Every truncation and every single-byte flip is refused; trailing bytes, wrong type, bad body, absurd counts. |
| `Codec.VersionMismatch` | Newer schema and envelope refused; older with no migration refused. |
| `Codec.MigrationHook` | An old layout loads through a registered step; a refusing step fails the load. |
| `Store.KeyEncoding` | Keys round-trip, are safe file names and stay distinct on case-insensitive disks. |
| `Store.AtomicWrites` | Torn write, bad read-back and failed replace all leave the old record; success keeps a backup. |
| `Market.ConservedAfterReload` | Escrow, claims, fees and prices match after save and load through the file format; session orders left out; the reloaded book trades identically. |
| `Market.RefusesBadData` | Unbalanced ledgers, duplicates, counters, crossed book, session owners, bad claims and overflowing totals are refused. |
| `Rules.RestoreInventory` | Same layout, lower stack size, fewer slots, over-weight, unknown items, and refusal when it can't fit. |
| `Core.SessionIdsNeverSaved` | Session keys are never staged, loaded or written. |
| `Core.CheckpointRoundTrip` | Markets, players and sections survive a restart; revisions rise; unbalanced markets are not written. |
| `Core.CrashRecovery` | A crash between checkpoint and player file is repaired; damaged copies fall back or block. |
| `Core.RefusesUnsafeStart` | Missing checkpoint with newer player files, newer-build checkpoint (untouched), newer-build player, temp copy recovery. |
| `Host.WaitsForWorld` | Early logins wait, load once in order when the world begins play, and are forgotten if they leave. |
| `Core.FailedSaveLosesNothing` | A failed checkpoint keeps the old one and the staged player; a relog sees the staged record. |

Worn gear: `Private/Tests/DAEquipmentPersistenceTests.cpp`, filter `DA.Gameplay.Equipment.Save`.
Town bank: `Private/Tests/DABankPersistenceTests.cpp`, filter `DA.Gameplay.Bank.Save`.

```
UnrealEditor-Cmd.exe "D:\Work Station\Projects\UE\DA\DA.uproject" -ExecCmds="Automation RunTests DA.Gameplay.Persistence;Quit" -unattended -nopause -nullrhi -nosound -stdout
```

To try it by hand: start a dedicated server and a client, buy and sell a little, note your bags, coin and open orders,
stop the server, start it again and log back in. The log category `LogDAGameplay` reports what loaded, what was
repaired and any region kept closed.

## Known limits

- **Saving runs on the game thread** and writes the whole checkpoint each time. Fine for a test server; a large
  world wants the encode moved off the frame and a database backend.
- **Seamless travel** is not handled: `PostLogin` does not fire for travelling players. Today DA uses hard travel.
- **Startup reads every player file** to check revisions. A large player count wants an index or a database.
- **Single server.** One process owns the save folder. Several shards need the database backend below.

## Future: a database backend

`IDASaveStore` is the only seam. A database backend implements `Write`, `Read`, `ListKeys` and `Describe`:

- One table `records (category, key, revision, schema_version, bytes)`; the codec envelope stays the stored format.
- A checkpoint becomes one transaction that writes the world and every player row together. That removes the
  checkpoint/player-file ordering and the repair step, since both commit at once.
- `ListKeys` at start goes away: check revisions per player at login instead.
- Run the database calls off the game thread, with the game thread only snapshotting records.
- Keep `.tmp`/`.bak` semantics as database backups and point-in-time recovery.
