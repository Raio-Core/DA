# Equipment and Tether Slots

[← Items and Inventory](06-Items-and-Inventory.md) | [TDD Overview](00-Overview.md)

Worn gear in `DAGameplay`, built on the shared item foundation. DarkAge is classless: what a character
wears decides its role, so equipment is where gear stats enter the ability system. Three of the slots are
Tether slots, whose contents never drop on death in any zone tier.

## Pieces

| Type | File | What it is |
|------|------|------------|
| `FDAEquipmentLayout` | `Public/Items/DAEquipment.h` | The slots as plain data: name, accepted gear tags, `bTether`, `bVisibleToOthers`. `MakeDefault()` builds the built-in layout. |
| `UDAEquipmentLayoutAsset` | `Public/Items/DAEquipment.h` | Data asset holding a layout, for tuning. Validation warns if it does not have exactly three Tether slots. |
| `FDAEquipment` | `Public/Items/DAEquipment.h` | What is worn, as plain data (one item ID per slot), plus every equip rule. No actor needed. |
| `UDAEquipmentComponent` | `Public/Items/DAEquipmentComponent.h` | Player wrapper on `ADAPlayerState`: server-only changes, gear effects through GAS, split replication, request RPCs. |
| `DAEquipmentTags` | `Public/Items/DAEquipmentTags.h` | `Equip.Slot.*` gear slot tags. |

Item definitions gained three fields: `EquipSlot` (an `Equip.Slot.*` tag; empty means not wearable),
`EquippedEffects` (Infinite gameplay effects) and `EquippedEffectLevel`. `bTetherEligible` already existed.

## Default layout

Head, Chest, Hands, Legs, Feet, MainHand, OffHand, Neck, Ring1, Ring2, then Tether1-3.
Tether slots accept any gear (`Equip.Slot`) as long as the item is `bTetherEligible`, and are hidden
from other players. Assign a `UDAEquipmentLayoutAsset` on the component to change any of this.
Slot order is part of the network and save format: append slots, do not reorder shipped ones.

### Tether stats: stand-in rule

A Tether slot protects an item; it does not add a second copy of a gear type. An item in a Tether slot
grants its stats only while it stands in for an empty regular slot that would accept it
(`FDAEquipment::GetStatActiveSlots`):

- Tether blade, main hand empty: the blade counts as the worn weapon and grants its stats.
- Tether blade, sword in the main hand: the sword grants stats; the blade is kept safe and grants nothing.
- Tether helm and Tether blade, head and main hand empty: both count.
- Two Tether blades, one empty main hand: only the earlier Tether slot counts. Two Tether rings and two empty
  ring slots: both count.

Each empty regular slot covers at most one Tether item. When regular slots accept overlapping gear types,
items are matched so as many count as possible, earlier Tether slots first. Regular slots always grant stats.
Tether slots stay hidden from other players, including an item standing in for an empty regular slot.

## Rules

`CanItemGoInSlot` checks, in order: the slot exists, the item is known, it has an `EquipSlot`, that tag
matches one of the slot's accepted tags (parents match children), and Tether slots need `bTetherEligible`.

- **Equip from inventory:** takes one item from an inventory slot. If the equip slot was occupied, the old
  item goes back to that inventory slot when it is now empty, otherwise anywhere it fits.
- **Unequip to inventory:** into a chosen slot (empty, or the same item with stack room) or anywhere.
- **Move between equipment slots:** swaps if the target is occupied; both items must fit their new slots.
- **Weight:** equipped items do not count toward inventory weight. A change is refused only if the bag ends
  up over its limit and heavier than before, so a swap that lightens an over-weight bag still works.
- Every failed call returns an `EDAEquipmentResult` and leaves equipment and inventory exactly as they were.
  The component runs each rule on copies and commits inventory and equipment together.

## Authority and networking

- Only the server changes equipment. Clients call `RequestEquip(InventorySlot, EquipSlot)`,
  `RequestUnequip(EquipSlot, InventorySlot)` and `RequestMoveEquipped(From, To)`. The RPCs carry slot
  indices only; the server re-checks against its own inventory, equipment, layout and catalog.
- The inventory side is committed through `UDAInventoryComponent::CommitServerInventory`, which is C++ only,
  server only, and refuses a copy with a different slot count or weight limit.
- Replication is split. `Equipment` (full contents, Tether slots included) is `COND_OwnerOnly`.
  `AppearanceItems` (item IDs for slots marked visible, None elsewhere) is `COND_SkipOwner`, so other
  players can draw your gear but cannot see what is in your Tether slots. `GetAppearanceItem` returns the
  right view on every machine.

## Gear stats through GAS

On the server, when a slot's item changes, or a Tether item starts or stops standing in for an empty slot,
the component applies the item's `EquippedEffects` to the player state's ability system (source object: the
item definition) and then removes the effects that slot granted before. New effects go on first so a swap
never briefly lowers a max value and costs current health.
Only Infinite effects are applied; anything else is skipped with a warning, and item data validation flags it,
because an instant or timed effect would re-apply on every equip. Effects live on the player state's ASC, so
gear stats survive death and respawn until a drop rule takes the gear.

### Max and current values

`UDAAttributeSet` (server only) pulls Health, Shield, Stamina and Mana down when their max drops below them,
for example when gear comes off or a debuff lands. Raising a max never refills the current value. MaxHealth
and MaxStamina never go below 1 (`DAVitalRules`), so removing gear can never kill a character.

## Death drops (future)

Zone-tier loot rules are not built yet. They should use:

- `FDAEquipment::IsProtectedSlot` / `GetProtectedItems`: Tether contents, never dropped in any tier.
- `FDAEquipment::GetUnprotectedOccupiedSlots`: the candidates a tier may drop.
- `UDAEquipmentComponent::RemoveFromSlot`: empties a slot (and removes its effects) and returns the item ID.
  It refuses Tether slots unless the caller passes `bAllowProtected`.

## NPC simulation

An NPC can hold an `FDAEquipment` next to its `FDAInventory` and call the same rules with the item catalog
and a layout. Applying stats to NPCs without actors is up to the simulation; item `EquippedEffects` are the
shared description of what a piece of gear does.

## Tests

`Source/DAGameplay/Private/Tests/DAEquipmentTests.cpp`, under `DA.Gameplay.Equipment`: slot types, Tether
eligibility, swaps, unequip targets, weight, moves, the protected-items query, the Tether stand-in rule and
the default layout. Failed requests are checked to leave both equipment and inventory unchanged.

Under `DA.Gameplay.Vitals`: `DAVitalRulesTests.cpp` checks the plain clamp rules, and `DAVitalClampTests.cpp`
runs a real ability system with Infinite effects in a throwaway world to check that lowering MaxHealth or
MaxStamina clamps the current value and that MaxHealth never reaches zero.

```
UnrealEditor-Cmd.exe "D:\Work Station\Projects\UE\DA\DA.uproject" -ExecCmds="Automation RunTests DA.Gameplay.Equipment+DA.Gameplay.Vitals;Quit" -unattended -nopause -nullrhi -nosound -stdout
```
