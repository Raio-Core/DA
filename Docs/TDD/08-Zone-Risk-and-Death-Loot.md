# Zone Risk Tiers and Death Loot

[← Equipment and Tether](07-Equipment-and-Tether.md) | [TDD Overview](00-Overview.md)

Where a player dies decides what they lose. DarkAge has three zone tiers: **Safe** (nothing drops),
**Partial** (a tunable share drops) and **Full** (everything drops). Tether slots never drop in any tier.
Everything here runs on the server: no client input creates, moves or chooses items at any point.

## Pieces

| Piece | Where | Job |
| --- | --- | --- |
| `EDAZoneRiskTier`, `FDADeathDropRules`, `UDAZoneRiskProfile` | `Zones/DAZoneRiskTypes.h` | Tier enum, drop tuning, and a data asset designers edit |
| `ADAZoneRiskVolume` | `Zones/DAZoneRiskVolume.h` | Brush volume placed in a level; marks an area with a tier or a profile |
| `UDAZoneRiskSubsystem` | `Zones/DAZoneRiskSubsystem.h` | World subsystem: tier lookup at a location, death handling, the death event |
| `FDADeathDrop` | `Loot/DADeathDrop.h` | Actor-free drop computation from an `FDAInventory` and `FDAEquipment` |
| `ADALootContainer` | `Loot/DALootContainer.h` | Server-owned remains holding the dropped items |
| `FDALootRules` | `Loot/DALootRules.h` | Actor-free access and take rules for looting |
| `UDALooterComponent` | `Loot/DALooterComponent.h` | On `ADAPlayerState`; carries loot requests to the server |

## Zone lookup

`UDAZoneRiskSubsystem::GetZoneAt(Location)` returns an `FDAZoneRiskInfo` (tier, rules, display name,
`bIsDefault`). Volumes register themselves on `BeginPlay`. Where volumes overlap, the highest `Priority`
wins; on a tie the riskier tier wins, so a mistake in level design never makes an area safer than intended.
Where no volume covers the point, the subsystem's config default applies (Safe unless set):

```ini
[/Script/DAGameplay.DAZoneRiskSubsystem]
DefaultTier=Safe
DefaultProfile=/Game/DarkAge/Zones/DA_ZoneRisk_Heartland.DA_ZoneRisk_Heartland
LootContainerClass=/Game/DarkAge/Loot/BP_LootRemains.BP_LootRemains_C
```

A volume with a `Profile` uses the profile's tier and rules; without one it uses its own `Tier` with the
built-in defaults for that tier. The volume's brush collides with nothing and generates no overlaps; it is
only a shape to test points against.

## Drop rules

`FDADeathDrop::Compute(Catalog, Tier, Rules, Inventory, Layout, Equipment, Seed)` returns the drops and the
inventory and equipment as they would be afterwards. It changes nothing itself.

- **Safe:** nothing drops, whatever the rules say.
- **Full:** every eligible carried item and every eligible worn item drops. The shares are ignored.
- **Partial:** `InventoryDropShare` of the carried items and `EquipmentDropShare` of the worn items drop
  (defaults 0.5 and 0.25).
- **Never dropped:** anything in a Tether slot, items with a tag in `ExemptItemTags` (quest items, for
  example), and item IDs the catalog no longer knows. Equipment that does not match the layout is left alone.

Shares are converted to whole basis points (10000 = 100%) so the result does not depend on float rounding
on different machines. For carried items, each stack drops its floored share, and the items still owed to
reach the rounded total (round half up) are picked one at a time from a seeded shuffle of the eligible stacks.
Worn items are shuffled with the same seed and the first N drop. The random source is SplitMix64, so the same
seed and the same inputs always give the same drops on every platform. The server logs the seed with each
death, which makes any reported loss reproducible.

## Death flow

1. `ADACharacterBase::HandleOutOfHealth` (server) calls `UDAZoneRiskSubsystem::HandlePlayerDeath` with the
   victim's player state, the damage instigator and the death location.
2. The subsystem resolves the zone and the killer (null for no player or a self kill) and computes the drops.
3. It spawns the loot container (deferred) **before** taking anything, so a failed spawn costs nothing.
4. It commits the new inventory through `UDAInventoryComponent::CommitServerInventory` and removes each
   dropped worn item with `UDAEquipmentComponent::RemoveFromSlot(..., bAllowProtected = false)`, which also
   removes that gear's effects. Only what actually left the player goes into the container.
5. It broadcasts `OnPlayerDied` / `OnPlayerDiedNative` with an `FDAPlayerDeathEvent`.

## Infamy hook

`FDAPlayerDeathEvent` carries the victim, the killer, the instigating actor, the location, the zone tier, the
loot container, the number of items dropped, the drop seed, and a power gap (`KillerPower - VictimPower`).
The power gap is filled only once something calls `SetPowerRatingProvider` (for example, gear score or skill
totals); until then `bHasPowerGap` is false. `IsPlayerKill()` is true when a different player did the killing.
The infamy and bounty system can bind to the native delegate on the server without touching this code.

## Looting

The container's contents are an `FDAInventory`, one slot per dropped stack, replicated to nearby clients for
display. Only the server changes it.

A client calls `UDALooterComponent::RequestTakeSlot(Container, SlotIndex)` or `RequestTakeAll(Container)`.
The Server RPC carries only the container reference and a slot index. The server then checks, in order:

1. Requests are not coming faster than `MinSecondsBetweenRequests` (0.1 s).
2. The container exists and was initialised.
3. The looter has a living pawn within `LootRange` (300 cm) of the container.
4. During `ExclusiveLootSeconds` after the death (Partial default 60 s, Full 0 s), only the victim or the killer
   may loot.
5. The slot index is valid and not empty, the item is still in the catalog, and the whole stack fits in the
   looter's bag (slots and weight).

A take moves a whole stack and is all or nothing: both sides are changed on copies, the looter's inventory is
committed first, then the container's. Take all moves every stack that fits and leaves the rest. A rejected
request changes nothing and the client gets `ClientRequestRejected` with the reason.

The container destroys itself when it is empty, or after `ContainerLifetimeSeconds` (default 600 s), at which
point any items left in it are gone (logged).

## Tests

`Source/DAGameplay/Private/Tests/DAZoneRiskTests.cpp`, under `DA.Gameplay.ZoneRisk`: drops per tier, Tether
always kept, exact shares, determinism with a seed (including fixed SplitMix64 values), exempt and unknown
items, mismatched equipment, zone priority, rejected loot requests, and all-or-nothing takes. Every drop test
checks that no item is created or lost.

```
UnrealEditor-Cmd.exe "D:\Work Station\Projects\UE\DA\DA.uproject" -ExecCmds="Automation RunTests DA.Gameplay.ZoneRisk;Quit" -unattended -nopause -nullrhi -nosound -stdout
```

## Not built yet

- The infamy and bounty system that listens to the death event.
- A power rating to feed the power gap.
- A remains Blueprint (mesh, interaction prompt) on top of `ADALootContainer`.
- NPC deaths: the drop computation is actor-free and can be reused by the simulation when NPCs carry loot.
