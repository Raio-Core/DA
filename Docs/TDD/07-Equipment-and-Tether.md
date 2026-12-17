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

An item in a Tether slot grants its stats like any other gear. Be deliberate about which items are
Tether eligible: if, say, weapons should not stack stats from a Tether slot and the main hand, keep
weapons ineligible or narrow the Tether slots' accepted tags in the layout asset.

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

On the server, when a slot's item changes, the component removes the effects that slot granted and applies
the new item's `EquippedEffects` to the player state's ability system (source object: the item definition).
Only Infinite effects are applied; anything else is skipped with a warning, and item data validation flags it,
because an instant or timed effect would re-apply on every equip. Effects live on the player state's ASC, so
gear stats survive death and respawn until a drop rule takes the gear.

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
eligibility, swaps, unequip targets, weight, moves, the protected-items query and the default layout. Failed
requests are checked to leave both equipment and inventory unchanged.

```
UnrealEditor-Cmd.exe "D:\Work Station\Projects\UE\DA\DA.uproject" -ExecCmds="Automation RunTests DA.Gameplay.Equipment;Quit" -unattended -nopause -nullrhi -nosound -stdout
```
