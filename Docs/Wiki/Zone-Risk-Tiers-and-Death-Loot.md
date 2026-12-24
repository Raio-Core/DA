# Zone Risk Tiers and Death Loot

Where a player dies decides what they lose. DarkAge splits the world into three risk tiers: **Safe** (heartland, nothing drops), **Partial** (borderland, a tunable share of what you carry and wear drops) and **Full** (wilds, everything drops). Gear in the three **Tether slots** never drops in any tier. Everything on this page runs on the server: no client input creates, moves or chooses items at any point, which is one of the project's hard rules.

The system lives in the `DAGameplay` module, under `Zones/` (tiers, volumes, the subsystem) and `Loot/` (drop maths, remains, looting). The drop maths is actor-free, so it is tested without a world and can be reused for NPCs.

---

## How it plays

1. **You walk through the world.** Each place has a tier. Towns, villages, holds and cities are Safe; the open Sundered Reach is Partial; ruins are Full (see [World placement](#world-placement-what-the-generated-world-uses)). The world map draws the zones as coloured areas (green / amber / red by default, with colour-blind palettes).
2. **You die.** The server works out the tier at the spot where your body fell (not where the killer stood) and rolls what you drop with a seeded random roll.
3. **Your items go into remains.** A server-owned container (`ADALootContainer`) is spawned where you died, holding exactly what left your bag and your body. Its interaction prompt reads "Search the remains".
4. **The death screen tells you what happened.** Your player state gets a `FDADeathSummary`: where you died, where the remains are, the zone tier, how many items dropped and who killed you. `FDADeathSummary::FormatDeathText()` produces lines like `Slain by <killer> | Items dropped: 7 | Remains at (x, y, z)`; with no player killer it says "Slain by the wilds", and with no drop "No remains dropped".
5. **Someone loots the remains.** For a short window (60 s by default in Partial zones, 0 s in Full zones) only you, your killer and your killer's party may loot. After that, anyone in range may. Each take moves one whole stack, or "take all" moves every stack that fits.
6. **The remains disappear** once they are empty, or when their lifetime runs out (600 s by default). Anything still inside at that point is gone for good.

What you keep, always:
- Everything in Safe zones.
- Everything in your three Tether slots, in every zone.
- Items carrying an exempt tag (for example quest items), in every zone.
- Items the item catalog no longer knows (they are left untouched rather than destroyed).

---

## Rules and numbers

### The three tiers

`EDAZoneRiskTier` in [`DAZoneRiskTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Zones/DAZoneRiskTypes.h). The order of the enum matters: a higher value is riskier, and ties between overlapping zones go to the riskier tier.

| Value | Display name | Carried items that drop | Worn gear (non-Tether) that drops |
| --- | --- | --- | --- |
| `Safe` | Safe (heartland) | none, whatever the rules say | none, whatever the rules say |
| `Partial` | Partial loot (borderland) | `InventoryDropShare` | `EquipmentDropShare` |
| `Full` | Full loot (wilds) | all, shares ignored | all, shares ignored |

The tier is the hard rule. The shares only fine-tune the Partial tier.

### Drop rules (`FDADeathDropRules`)

Fields and built-in defaults. A zone that has no profile asset uses `FDADeathDropRules::MakeDefault(Tier)` from [`DAZoneRiskTypes.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Zones/DAZoneRiskTypes.cpp). The code comment calls these "placeholder numbers until playtests".

| Field | Meaning | Struct default | `MakeDefault(Safe)` | `MakeDefault(Partial)` | `MakeDefault(Full)` |
| --- | --- | --- | --- | --- | --- |
| `InventoryDropShare` | Share (0..1) of carried items that drop, counted per item, not per stack | 0.0 | 0.0 | **0.5** | 1.0 |
| `EquipmentDropShare` | Share (0..1) of worn non-Tether gear that drops | 0.0 | 0.0 | **0.25** | 1.0 |
| `ExemptItemTags` | Items with any of these gameplay tags never drop in any tier | empty | empty | empty | empty |
| `ExclusiveLootSeconds` | Seconds after death when only the victim, the killer (and the killer's party) may loot | 0 s | 0 s | **60 s** | 0 s |
| `ContainerLifetimeSeconds` | Seconds the remains stay in the world (clamp min 10 s) | 600 s | 600 s | 600 s | 600 s |

Both shares are clamped to 0..1 in the editor.

### Exact integer maths (basis points)

Shares are turned into basis points before any maths, so the result does not depend on float rounding across machines.

- `FDADeathDropRules::FullShareBasisPoints = 10000` (100 %).
- `ShareToBasisPoints(Share)`: NaN and anything `<= 0` give 0; anything `>= 1` gives 10000; otherwise `round(Share * 10000)` clamped to 0..10000.
- `GetInventoryDropBasisPoints(Tier)` / `GetEquipmentDropBasisPoints(Tier)`: 0 for Safe, 10000 for Full, the converted share for Partial.
- `FDADeathDrop::ShareOf(Count, BasisPoints)`: `round(Count * BasisPoints / 10000)`, half rounds up, computed without overflow.

### Which carried items drop

From `FDADeathDrop::Compute` in [`DADeathDrop.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Loot/DADeathDrop.h):

1. Every non-empty inventory slot is eligible unless its item is unknown to the catalog or carries a tag in `ExemptItemTags` (`FDADeathDrop::IsItemEligible`).
2. With N eligible items (summed over stacks) and a share of S basis points, exactly `round(N * S / 10000)` items drop (half up).
3. Each eligible stack first gives up `floor(Count * S / 10000)`.
4. The items still owed to reach the total are taken one each from stacks that had a remainder, in a seeded random order.

So big stacks always lose their share, and which single items (a sword, a ring) go is down to the seed. Worked example with a share of 0.5 (5000 basis points), 10 arrows and 1 sword: N = 11, so `round(5.5)` = 6 items drop. The arrows give up `floor(10 x 0.5)` = 5 with no remainder, the sword gives up `floor(0.5)` = 0 with a remainder, so the one item still owed is the sword. (The comment on `InventoryDropShare` says "5 or 6 of the 11 items"; by the algorithm it is always 6 here.)

### Which worn items drop

1. Every occupied equipment slot that is **not** a Tether slot is eligible, unless its item is unknown or exempt.
2. With M eligible slots, exactly `round(M * S / 10000)` of them drop.
3. The eligible slots are shuffled with the same seed and the first ones drop.
4. Equipment that does not match the layout (wrong slot count) is left alone entirely.

### Tether slots

From [`DAEquipment.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAEquipment.h):

- The default layout is Head, Chest, Hands, Legs, Feet, MainHand, OffHand, Neck, Ring, Ring, then three Tether slots (`FDAEquipmentLayout::ExpectedTetherSlots = 3`; layout validation warns if a layout has a different number).
- A slot with `bTether = true` takes only Tether-eligible items, and what is in it never drops on death in any tier.
- `FDAEquipmentRules::IsProtectedSlot(Layout, SlotIndex)` is true for Tether slots.
- Death drops remove worn items with `UDAEquipmentComponent::RemoveFromSlot(..., bAllowProtected = false)`, so even a bug upstream cannot take Tether gear at that point.

See [Items, Recipes and Inventory](Items-Recipes-and-Inventory) and [Equipment and Tether Slots](Equipment-and-Tether-Slots) for the slot rules themselves.

### The seeded roll

- Random source: `FDADropRandom`, a small SplitMix64 generator written out by hand rather than using `FRandomStream`, so the sequence is identical on every platform, compiler and engine version. `Shuffle` is a Fisher-Yates shuffle; `NextBelow(Bound)` returns a value in `[0, Bound)` (0 for Bound 0).
- Seed: `UDAZoneRiskSubsystem::MakeDropSeed` mixes the victim's player id (upper 32 bits), a per-world death counter times `0x9E3779B97F4A7C15` and `GFrameCounter`. It is unpredictable to players.
- The server logs every death with its seed: `Death: <victim> killed by <killer|no player> in <tier> zone; dropped N items (seed S)`. The seed also goes out on the death event (`DropSeed`). Same seed plus same inputs always gives the same drops, so a disputed death can be replayed exactly.

### Overlapping zones

`FDAZoneResolver::PickZone`:

1. Highest `Priority` wins.
2. On a tie, the riskier tier wins (so a level-design mistake never makes an area safer than intended).
3. On a full tie, the earlier candidate wins.
4. No candidates: the world default applies (`bIsDefault = true`).

### Looting rules

| Number | Value | Where |
| --- | --- | --- |
| Loot range | 300 cm (`LootRange`, clamp min 50) | `ADALootContainer` |
| Interaction prompt range | `LootRange * 0.8` = 240 cm | `ADALootContainer::GetInteractionRange` |
| Interaction sphere radius | 60 cm, query only, blocks only the Visibility channel | `ADALootContainer` constructor |
| Minimum time between loot requests | 0.1 s (`MinSecondsBetweenRequests`) | `UDALooterComponent` |
| Container slots | one per dropped stack, capped at `FDAInventory::MaxSlotCount` (512) | `ADALootContainer::InitializeLoot` |

Past 512 stacks (a full bag plus gear), extra stacks join a slot that already holds the same item; if no such slot exists the stack is lost and logged as an error.

Access is checked in this order (`FDALootRules::CheckAccess`): container exists and was initialised, looter has a body, looter is alive, looter is within range, and the exclusive window allows them. Then the take itself checks the slot index, that the slot is not empty, that the item is in the catalog, and that the whole stack fits (slots and weight).

`EDALootResult` values, as the client sees them on rejection:

| Result | Meaning |
| --- | --- |
| `Success` | The take happened |
| `NoContainer` | Gone, never existed, or not a loot container |
| `OutOfRange` | No body in the world, or too far away |
| `LooterDead` | Dead characters cannot loot |
| `NotAllowedYet` | Only the victim, the killer and the killer's party may loot for now |
| `InvalidSlot` | Container slot index out of range |
| `EmptySlot` | Nothing in that slot |
| `NotEnoughSpace` | No room in the looter's bag for the whole stack |
| `OverWeight` | The stack would put the looter over their weight limit |
| `UnknownItem` | Not a known item definition |
| `TooFrequent` | Requests arriving faster than the server accepts |
| `NoAuthority` | Called somewhere other than the server |

A take moves a whole stack and is all or nothing: both inventories are changed on copies, the looter's inventory is committed first, then the container's. "Take all" (`FDALootRules::TakeAll`) moves every stack that fits, each one all or nothing, and returns `Success` if at least one stack moved, otherwise the reason the first non-empty stack could not move (`EmptySlot` if the container was empty).

---

## How it works

### Pieces

| Piece | File | Job |
| --- | --- | --- |
| `EDAZoneRiskTier` | [`Zones/DAZoneRiskTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Zones/DAZoneRiskTypes.h) | Tier enum |
| `FDADeathDropRules` | same | Drop tuning (shares, exempt tags, loot window, lifetime) |
| `UDAZoneRiskProfile` | same | Data asset designers edit: tier, display name, rules |
| `FDAZoneRiskInfo` | same | What a lookup returns: tier, rules, display name, `bIsDefault` |
| `FDAZoneCandidate`, `FDAZoneResolver` | same | Pure overlap rules |
| `ADAZoneRiskVolume` | [`Zones/DAZoneRiskVolume.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Zones/DAZoneRiskVolume.h) | Brush volume that marks an area |
| `UDAZoneRiskSubsystem` | [`Zones/DAZoneRiskSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Zones/DAZoneRiskSubsystem.h) | World subsystem: lookup, death handling, the death event, hooks |
| `FDAPlayerDeathEvent` | same | Server event payload for every player death |
| `FDADropRandom`, `FDADroppedStack`, `FDADeathDropResult`, `FDADeathDrop` | [`Loot/DADeathDrop.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Loot/DADeathDrop.h) | Actor-free drop computation |
| `ADALootContainer` | [`Loot/DALootContainer.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Loot/DALootContainer.h) | Server-owned remains |
| `EDALootResult`, `FDALootAccessContext`, `FDALootRules` | [`Loot/DALootRules.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Loot/DALootRules.h) | Pure access and take rules |
| `UDALooterComponent` | [`Loot/DALooterComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Loot/DALooterComponent.h) | On the player state; carries loot requests to the server |
| `FDADeathSummary`, `EDARespawnTarget`, `FDARespawnResolver` | [`Combat/DADeathSummary.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DADeathSummary.h) | What the death screen shows; respawn choice |

### The volume (`ADAZoneRiskVolume`)

- Placed in a level and sized with its brush (display name "DA Zone Risk Volume").
- A lookup shape only: its brush is query-only with every channel ignored, so it blocks and overlaps nothing, and nothing happens when you enter it. The physics shape stays so `EncompassesPoint` works.
- Registers itself with the subsystem in `BeginPlay` and unregisters in `EndPlay`.
- `Profile` (a `UDAZoneRiskProfile`) overrides `Tier` when set. Without a profile, the volume uses its own `Tier` (default `Partial`) with `FDADeathDropRules::MakeDefault(Tier)`.
- `Priority` (default 0): higher wins where volumes overlap. The header's example is a safe town at priority 10 inside wilds at priority 0.
- `ZoneName`: optional name for this one area; falls back to the profile's display name.
- `FallbackBoxHalfExtents` (default zero): when a volume is spawned at runtime with no editor brush, `ContainsPoint` and `GetZoneBounds` use this axis-aligned box instead. This is how the world populator creates zones in code.
- `GetZoneBounds()` returns brush bounds when placed in the editor, or the fallback box when spawned; the world map uses it.

### The subsystem (`UDAZoneRiskSubsystem`)

- A `UWorldSubsystem` that exists only in Game and PIE worlds (`DoesSupportWorldType`).
- `Initialize` loads `DefaultProfile` and `LootContainerClass` synchronously ("small assets; load now so a death never waits on disk"). A profile that fails to load logs a warning and falls back to `DefaultTier`.
- **Lookup (server and clients):** `GetZoneAt(Location)` asks every registered volume whether it contains the point, collects candidates and picks one with `FDAZoneResolver`. `GetTierAt(Location)` is a shortcut. `GetDefaultZone()` returns what applies where no volume does.
- **Death (server):** `HandlePlayerDeath(Victim, InstigatorActor, DeathLocation)` (see the flow below).
- `ResolvePlayerState(Actor)` (static): the player state behind an instigator, whether it is a player state, a pawn or a controller. Parties, infamy, enemies and NPC death code reuse this.
- **Hooks for other systems (server, C++ only):**
  - `SetPowerRatingProvider(TFunction<float(const ADAPlayerState&)>)`: fills the power fields on the death event. The infamy subsystem sets it (see [Infamy and Bounties](Infamy-and-Bounties)). Unset, events report `bHasPowerGap = false`.
  - `SetDeathDropRulesModifier(TFunction<void(EDAZoneRiskTier, FDADeathDropRules&)>)`: changes a copy of the zone's drop rules before each death drop. The season subsystem sets it while a season is active (see [Seasonal PvP Rules](Seasonal-PvP-Rules)). The tier itself is never changed. Pass `nullptr` to remove.
- **Events:** `OnPlayerDiedNative` (C++ multicast) and `OnPlayerDied` (Blueprint assignable), both fired on the server after drops are done. `Deinitialize` clears both, plus both hooks.

### Death flow

```mermaid
sequenceDiagram
    participant Char as ADACharacterBase (server)
    participant Zone as UDAZoneRiskSubsystem
    participant Drop as FDADeathDrop (pure)
    participant ChatBox as ADALootContainer
    participant Inv as Inventory / Equipment components
    participant Others as Infamy, seasons, kill feeds

    Char->>Zone: HandlePlayerDeath(PS, DamageInstigator, Location)
    Zone->>Zone: ResolvePlayerState(instigator) = killer (null if self)
    Zone->>Zone: GetZoneAt(Location), apply season modifier to a copy of the rules
    Zone->>Zone: power gap (if provider set and killer exists)
    Zone->>Drop: Compute(catalog, tier, rules, inventory, layout, equipment, seed)
    Drop-->>Zone: drops + inventory/equipment after
    Zone->>ChatBox: SpawnActorDeferred (before taking anything)
    Zone->>Inv: CommitServerInventory(InventoryAfter)
    Zone->>Inv: RemoveFromSlot(slot, bAllowProtected=false) per worn drop
    Zone->>ChatBox: InitializeLoot(only what actually moved), FinishSpawning
    Zone->>Char: SetLastDeathSummary (on the player state)
    Zone->>Others: OnPlayerDiedNative / OnPlayerDied (FDAPlayerDeathEvent)
```

Step by step:

1. `ADACharacterBase::Die` (server only, in [`DACharacterBase.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DACharacters/Private/DACharacterBase.cpp)) clears downed and posture-broken state, sets the `State_Dead` tag, cancels abilities, then calls `UDAZoneRiskSubsystem::HandlePlayerDeath(PS, DamageInstigator, GetActorLocation())`, then `MulticastOnDeath()`, then starts the respawn timer.
2. `HandlePlayerDeath` returns at once unless the victim exists and has authority.
3. The killer is the player state behind the instigator; it is set to null when it is the victim (self kill) or when no player was involved (creatures, falls).
4. The zone is resolved at the death location. If a drop-rules modifier is set, it changes a local copy of the rules.
5. With a killer and a power provider, `KillerPower`, `VictimPower` and `PowerGap = KillerPower - VictimPower` are filled and `bHasPowerGap` is set.
6. The seed is made and stored on the event.
7. `DropLoot` does nothing in Safe zones. Otherwise it computes the drop. If nothing drops, no container is made.
8. The container is spawned **deferred, before anything is taken**, so a failed spawn costs the player nothing (it logs an error and drops nothing).
9. The new inventory is committed through `UDAInventoryComponent::CommitServerInventory`. If the component refuses, carried items are kept (error logged).
10. Each dropped worn item is removed with `RemoveFromSlot(..., false)`, which also removes that gear's effects.
11. Only what actually left the player goes into the container (`InitializeLoot`), then the spawn finishes. If nothing moved, the container is destroyed.
12. `FDADeathSummary` is set on the victim's player state.
13. The death is logged with the seed, then both delegates fire.

### The death event (`FDAPlayerDeathEvent`)

| Field | Meaning |
| --- | --- |
| `Victim` | The dead player's `ADAPlayerState` |
| `Killer` | The player who made the kill, or null. Never the victim |
| `InstigatorActor` | Whatever the damage said caused it (player state, pawn, creature, hazard), or null |
| `Location` | Death location |
| `ZoneTier` | Tier at the death location |
| `bHasPowerGap` | True only when a power provider is set and there is a killer |
| `KillerPower`, `VictimPower`, `PowerGap` | `PowerGap = KillerPower - VictimPower`, positive when the killer was stronger |
| `LootContainer` | The remains, or null when nothing dropped |
| `ItemsDropped` | Total item count that went into the remains |
| `DropSeed` | The seed the roll used |

`IsPlayerKill()` is true when `Killer` is set.

### The remains (`ADALootContainer`)

- Created by the zone risk subsystem (or by enemy and barrow code, see below), filled before it finishes spawning by `InitializeLoot`. `InitializeLoot` runs once; later calls are ignored, so nothing can add items to an existing container.
- Records the victim, the killer, the tier, and `ExclusiveUntilServerTime = server time + ExclusiveLootSeconds` (server time from the game state's `GetServerWorldTimeSeconds`).
- Lifetime: `max(10, ContainerLifetimeSeconds)`. Before a deferred spawn finishes it sets `InitialLifeSpan` instead of calling `SetLifeSpan` (because `AActor::BeginPlay` would overwrite it).
- `CommitContents` broadcasts `OnContentsChanged` and destroys the container once it is empty.
- `LifeSpanExpired` logs "expired with items still inside; they are gone" when items were left.
- Implements `IDAInteractable`: prompt "Search the remains" (empty when the container is empty), and `OnInteractLocal` opens the loot window through `FDALoopClientEvents::OnOpenLoot()`. Taking items still goes through `UDALooterComponent`.
- To give the remains a mesh, make a Blueprint subclass and set it as `LootContainerClass` in config.

### Who else uses the zone tiers

| User | What it reads | File |
| --- | --- | --- |
| Seasons | Changes drop rules per tier, scales infamy per tier | [`DASeasonSubsystem.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Season/DASeasonSubsystem.cpp) |
| Infamy | Kill reports carry the zone tier; infamy per tier | [`DAInfamySubsystem.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Infamy/DAInfamySubsystem.cpp) |
| Parties | Friendly-fire blocking can depend on the tier (`FriendlyFireZoneTiers`) | [`DAPartySubsystem.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Parties/DAPartySubsystem.cpp) |
| Guild territory | Each territory's `ZoneTier` comes from `GetTierAt` at the territory volume | [`DAGuildSubsystem.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Guilds/DAGuildSubsystem.cpp) |
| Enemies | Enemy drops go into an `ADALootContainer` tagged with the local tier, with the enemy definition's `LootExclusiveSeconds` | [`DAEnemyCharacter.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Private/Enemies/DAEnemyCharacter.cpp) |
| Audio | `bWilds` surroundings flag is true in Full zones | [`DAAudioSubsystem.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAAudio/Private/DAAudioSubsystem.cpp) |
| World map | Draws every `ADAZoneRiskVolume`, sorted by priority, in the tier colour | [`DAUIMapPanel.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Private/DAUIMapPanel.cpp) |

### World placement (what the generated world uses)

`UDAWorldPopulatorSubsystem` in [`DAWorldPopulatorSubsystem.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DA/Private/DAWorldPopulatorSubsystem.cpp) spawns zone volumes at runtime (using `FallbackBoxHalfExtents`):

| Area | Tier | Priority | Half extents (cm) | Name |
| --- | --- | --- | --- | --- |
| Whole Sundered Reach | Partial | 0 | 450000 x 450000 x 100000 | "Sundered Reach Wilds" |
| Each city, hold, town and village site | Safe | 10 | 4500 x 4500 x 10000 | the site id |
| Each ruin site | Full | 5 | 3500 x 3500 x 10000 | the site id |

The comment there reads: "Default the Sundered Reach wilds to Partial loot so leaving town carries real risk." Note that the world-wide volume is named "Wilds" but is the Partial tier; Full loot is only at ruins.

### Map colours

`UDAUISettings::GetZoneRiskColor(Tier, ColorBlindMode)` in [`DAUISettings.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Private/DAUISettings.cpp):

| Mode | Safe | Partial | Full |
| --- | --- | --- | --- |
| Default | green (0.2, 0.7, 0.3) | amber (0.85, 0.65, 0.15) | red (0.85, 0.2, 0.15) |
| Deuteranopia / Protanopia | blue | yellow | vermilion |
| Tritanopia | teal | rose | red |
| HighContrast | cyan | gold | magenta |

Alpha is 0.30 (0.38 in HighContrast).

---

## Server authority and replication

| What | Where it runs | Replication |
| --- | --- | --- |
| Zone lookup | Server and clients (volumes register on both) | Volumes are level actors; no extra replication |
| Death drop roll, item removal, container spawn | Server only | n/a |
| `FDAPlayerDeathEvent` | Server only | Not replicated |
| `FDADeathSummary` | Set on the server on the victim's player state (`SetLastDeathSummary`, which keeps the player's chosen respawn target) | `ReplicatedUsing = OnRep_LastDeathSummary`, `COND_OwnerOnly` |
| Container `Contents` | Changed only on the server | `ReplicatedUsing = OnRep_Contents`, to every client the container is relevant to, so anyone near the remains sees what is there |
| Container `Tier`, `ExclusiveUntilServerTime` | Server | Replicated |
| Container `Victim`, `Killer`, `bLootInitialized` | Server only | Not replicated |

Loot requests:

- `UDALooterComponent` sits on `ADAPlayerState`.
- A client calls `RequestTakeSlot(Container, SlotIndex)` or `RequestTakeAll(Container)`. These send `ServerTakeSlot` / `ServerTakeAll` (Server, Reliable). The RPC carries only the container reference and a slot index, never an item id or count.
- The server rate-limits (0.1 s), then the container runs `CheckAccess` and the take rules against its own state.
- A rejected request changes nothing and the owning client gets `ClientRequestRejected(Reason)` (Client, Unreliable), which fires `OnRequestRejected` for UI.
- The access context is gathered from the world on the server (`FDALootAccessContext`) so the decision itself is pure and testable.

---

## Data assets, settings and content

### Config

`UDAZoneRiskSubsystem` is `UCLASS(Config = Game)`. Its header documents this section for `DefaultGame.ini`:

```ini
[/Script/DAGameplay.DAZoneRiskSubsystem]
DefaultTier=Safe
DefaultProfile=/Game/DarkAge/Zones/DA_ZoneRisk_Heartland.DA_ZoneRisk_Heartland
LootContainerClass=/Game/DarkAge/Loot/BP_LootRemains.BP_LootRemains_C
```

| Key | Default in code | Meaning |
| --- | --- | --- |
| `DefaultTier` | `Safe` | Tier where no volume applies and `DefaultProfile` is unset. Safe "so an unmapped corner never costs anyone" |
| `DefaultProfile` | unset | Optional profile used where no volume applies; overrides `DefaultTier` |
| `LootContainerClass` | unset | Remains class to spawn; unset means the bare `ADALootContainer` |

The repo's `Config/*.ini` files do not set this section on master, so the code defaults apply (Safe default, bare container). In the generated world this hardly matters, because the populator covers the whole map with a Partial volume.

### `UDAZoneRiskProfile` (data asset)

| Property | Default | Notes |
| --- | --- | --- |
| `Tier` | `Partial` | |
| `DisplayName` | empty | Shown to players ("Borderland: you will lose some of what you carry") |
| `Rules` | `FDADeathDropRules` defaults | Shown inline (`ShowOnlyInnerProperties`) |

Editor data validation (`IsDataValid`) warns when:
- a Safe profile has drop shares (they are ignored),
- a Full profile has shares below 1 (they are ignored),
- a Partial profile has no shares (it drops nothing; use a Safe profile),
- the display name is empty.

---

## Saving

Death drops are not saved as such: by the time anything is saved, the items have either left the player (and are in the remains) or not. The player's inventory and equipment are saved by the persistence system (see [Server Persistence](Server-Persistence)). Remains (`ADALootContainer`) are not saved; they live at most `ContainerLifetimeSeconds`.

---

## Console and admin commands

From the admin suite ([`DAAdminExtraRules.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraRules.cpp), [`DAAdminExtraViews.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraViews.cpp)). See [Admin Suite and Debugging](Admin-Suite-and-Debugging).

| Command | Aliases | Arguments | What it does | Role |
| --- | --- | --- | --- | --- |
| `da zone` | `da zoneinfo` | `[player]` | Shows the zone where you (or the player) stand: name, "(world default)" if no volume, tier, drop shares in percent, remains lifetime and killer-only window | view command |
| `da zonetier` | | `[safe \| partial \| full \| off]` | With no argument shows whether the override is on and the tier where you stand. With a tier, every lookup (and so every death) on the server reports that tier with its default rules until `off` | Developer, developer builds only |

`da zonetier` calls `UDAZoneRiskSubsystem::DevSetTierOverride`, which exists only outside Shipping builds and does nothing on a client. The override is logged as a warning.

---

## Tests

[`Source/DAGameplay/Private/Tests/DAZoneRiskTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAZoneRiskTests.cpp), filter `DA.Gameplay.ZoneRisk`:

| Test | Covers |
| --- | --- |
| `DA.Gameplay.ZoneRisk.Drops.SafeDropsNothing` | Safe tier drops nothing even with shares set |
| `DA.Gameplay.ZoneRisk.Drops.FullDropsEverythingButTether` | Full tier drops all carried and worn items except Tether |
| `DA.Gameplay.ZoneRisk.Drops.PartialDropsExactShare` | Partial drops the exact rounded share |
| `DA.Gameplay.ZoneRisk.Drops.SameSeedSameDrops` | Determinism, including fixed SplitMix64 values |
| `DA.Gameplay.ZoneRisk.Drops.TetherNeverDrops` | Tether slots kept in every tier |
| `DA.Gameplay.ZoneRisk.Drops.ExemptAndUnknownItemsStay` | Exempt tags and unknown item ids never drop |
| `DA.Gameplay.ZoneRisk.Drops.MismatchedEquipmentIsLeftAlone` | Equipment not matching the layout is untouched |
| `DA.Gameplay.ZoneRisk.Rules.ShareMathIsExact` | Basis-point conversion and rounding |
| `DA.Gameplay.ZoneRisk.Zones.PriorityThenRiskierTier` | Overlap resolution |
| `DA.Gameplay.ZoneRisk.Loot.RejectsBadRequests` | Access checks in order |
| `DA.Gameplay.ZoneRisk.Loot.TakeIsAllOrNothing` | A failed take changes neither side |
| `DA.Gameplay.ZoneRisk.Loot.TakeAllTakesWhatFits` | Take-all behaviour |
| `DA.Gameplay.ZoneRisk.VolumeFallbackBounds` | Runtime-spawned volumes use `FallbackBoxHalfExtents` |

Every drop test checks that no item is created or lost. Seasonal changes to drop rules are tested in `DA.Gameplay.Season` (see [Seasonal PvP Rules](Seasonal-PvP-Rules)); the party loot window in the party tests (see [Parties and Chat](Parties-and-Chat)).

Run from the editor with Window > Test Automation and the filter above, or with the whole suite filter `DA.` (with the dot) as described in [Build and Test Guide](Build-and-Test-Guide).

---

## Known gaps and open work

- **No remains Blueprint in config.** `LootContainerClass` is not set in the repo's config, so the bare `ADALootContainer` (no mesh) is spawned unless content sets it.
- **No zone-entry message.** Volumes trigger nothing on entry; the profile's `DisplayName` exists for a future "you are entering..." message, and the map shows the zones.
- **Profiles are not used by the generated world.** The populator spawns volumes with a plain `Tier` and built-in defaults; no `UDAZoneRiskProfile` assets are referenced in config.
- **NPC simulation deaths do not drop loot.** `ADASimulationNpc::HandleOutOfHealth` records the death in the simulation (and who did it) but does not run `FDADeathDrop`. Enemies (`ADAEnemyCharacter`) have their own drop tables that use `ADALootContainer`.
- **Default numbers are placeholders** until playtests (code comment on `MakeDefault`).

---

## Related pages

- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Equipment and Tether Slots](Equipment-and-Tether-Slots)
- [Infamy and Bounties](Infamy-and-Bounties) (listens to the death event)
- [Seasonal PvP Rules](Seasonal-PvP-Rules) (changes drop rules per season)
- [Parties and Chat](Parties-and-Chat) (party loot window, friendly fire per tier)
- [Guild Territory and Sieges](Guild-Territory-and-Sieges)
- [Server Persistence](Server-Persistence)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
