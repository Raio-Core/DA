# Equipment and Tether Slots

Worn gear in DarkAge. DarkAge has no classes: what a character wears decides its role, so equipment is where gear stats enter the ability system (GAS). The layout has ten regular gear slots and three **Tether slots**, whose contents never drop on death in any zone tier. A Tether slot protects an item; it does not add a second weapon, helm or ring on top of what is worn, so a Tether item only grants its stats while it stands in for an empty regular slot.

Like the inventory, the rules are plain data (`FDAEquipment`) that run without an actor, and a thin component (`UDAEquipmentComponent`) on `ADAPlayerState` applies them on the server. Module: `DAGameplay` (`Source/DAGameplay/Public/Items`).

---

## How it plays

1. Open the Character screen (**I**). It shows the bag and the worn gear: Head, Chest, Hands, Legs, Feet, MainHand, OffHand, Neck, Ring1, Ring2, then Tether1, Tether2, Tether3. Click a bag slot and then a gear slot to wear an item; click a worn item and then a bag slot to take it off. The Equip, Tether and Unequip buttons do the same without a second click (`UDAUICharacterPanel`).
2. Equip from the bag: one item leaves its bag slot and goes into the chosen gear slot. If something was already worn there, it comes back into the bag (into the same bag slot if that is now empty, otherwise wherever it fits).
3. Unequip to a chosen bag slot (empty, or the same item with stack room), or anywhere it fits.
4. Move between gear slots, for example from MainHand into Tether1. If the target is occupied the two swap, as long as each item fits its new slot.
5. Only items marked **Tether eligible** can go in a Tether slot. A Tether slot accepts any kind of gear (weapon, helm, ring, and so on).
6. When the character dies in a Partial or Full loot zone, gear may drop. Items in Tether slots never drop. See [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot).
7. Other players see your visible gear (for drawing it) but never what is in your Tether slots.
8. The new-player starter kit wears the first starter item that fits a regular slot (the axe), so the first tree can be felled at once (`UDALoopSettings::bWearStarterGear`).

### Example: the Tether stand-in rule

| Worn | Tether slots | Who grants stats |
|---|---|---|
| Main hand empty | Tether blade | The Tether blade counts as the worn weapon and grants its stats. |
| Sword in main hand | Tether blade | The sword grants stats. The blade is kept safe and grants nothing. |
| Head and main hand empty | Tether helm, Tether blade | Both Tether items count. |
| Main hand empty | Two Tether blades | Only the earlier Tether slot counts. |
| Both ring slots empty | Two Tether rings | Both count. |

---

## Rules and numbers

### Default layout (`FDAEquipmentLayout::MakeDefault`)

| Index | `SlotName` | Accepts (`AcceptedItemSlots`) | `bTether` | `bVisibleToOthers` |
|---|---|---|---|---|
| 0 | Head | `Equip.Slot.Head` | false | true |
| 1 | Chest | `Equip.Slot.Chest` | false | true |
| 2 | Hands | `Equip.Slot.Hands` | false | true |
| 3 | Legs | `Equip.Slot.Legs` | false | true |
| 4 | Feet | `Equip.Slot.Feet` | false | true |
| 5 | MainHand | `Equip.Slot.MainHand` | false | true |
| 6 | OffHand | `Equip.Slot.OffHand` | false | true |
| 7 | Neck | `Equip.Slot.Neck` | false | true |
| 8 | Ring1 | `Equip.Slot.Ring` | false | true |
| 9 | Ring2 | `Equip.Slot.Ring` | false | true |
| 10 | Tether1 | `Equip.Slot` (any gear) | true | false |
| 11 | Tether2 | `Equip.Slot` (any gear) | true | false |
| 12 | Tether3 | `Equip.Slot` (any gear) | true | false |

Slot **order is part of the network and save format**: append new slots, never reorder shipped ones. Code and the network refer to slots by index; `SlotName` is for UI and logs.

| Constant | Value | Meaning |
|---|---|---|
| `FDAEquipmentLayout::ExpectedTetherSlots` | 3 | The design calls for three Tether slots. Layout validation warns on any other number. |
| `FDAEquipmentLayout::MaxSlots` | 64 | Hard cap on layout size. |

### Gear slot tags (`DAEquipmentTags`)

| Tag | Comment in code |
|---|---|
| `Equip.Slot` | Parent of every gear slot type; a layout slot accepting it takes any gear |
| `Equip.Slot.Head` | Helmets, hoods |
| `Equip.Slot.Chest` | Body armour |
| `Equip.Slot.Hands` | Gloves, gauntlets |
| `Equip.Slot.Legs` | Leg armour |
| `Equip.Slot.Feet` | Boots |
| `Equip.Slot.MainHand` | Main-hand weapon or tool |
| `Equip.Slot.OffHand` | Shield, off-hand weapon, torch |
| `Equip.Slot.Neck` | Amulets, pendants |
| `Equip.Slot.Ring` | Rings |

Parent tags match their children: a slot accepting `Equip.Slot` takes any gear.

### Can this item go in this slot?

`FDAEquipment::CanItemGoInSlot(Catalog, Layout, ItemId, SlotIndex)` checks, in order, and returns the first failure:

1. The slot exists in the layout (`InvalidSlot`).
2. The item is a known definition (`UnknownItem`).
3. The item has an `EquipSlot` (`NotEquippable`).
4. Its `EquipSlot` matches one of the slot's `AcceptedItemSlots`, parents matching children (`WrongSlotType`).
5. If the slot is a Tether slot, the item is `bTetherEligible` (`NotTetherEligible`).

### Operations

| Call | Behaviour |
|---|---|
| `EquipFromInventory(Catalog, Layout, Inventory, InventorySlot, EquipSlot)` | Takes **one** item from the bag slot (stacks of gear give one). If the gear slot was occupied, the old item goes back to `InventorySlot` if that slot is now empty, otherwise anywhere it fits. All or nothing across both. |
| `UnequipToInventory(Catalog, Layout, Inventory, EquipSlot, InventorySlot = INDEX_NONE)` | With a slot: only into that slot (empty, or the same item with stack room). With `INDEX_NONE` (`-1` from Blueprint): anywhere it fits, the given slot tried first if empty. An empty bag slot takes the item even if its definition was retired, so gear can always come off. |
| `MoveEquipped(Catalog, Layout, From, To)` | Moves between gear slots; swaps if the target is occupied. Both items must pass `CanItemGoInSlot` for their new slot. |
| `RemoveFromSlot(SlotIndex, OutItemId)` | Empties a slot and returns the ID, touching no inventory. For death drops. The component version refuses Tether slots unless `bAllowProtected`. |

**Weight.** Equipped items do not count toward bag weight. A change that puts an item into the bag is refused (`OverWeight`) only if the bag ends up both over its limit **and** heavier than before the change. So a swap that lightens an already over-weight bag still works, and an over-weight bag can still be rearranged.

Every failed call returns an `EDAEquipmentResult` and leaves both equipment and inventory exactly as they were:

| `EDAEquipmentResult` | Meaning |
|---|---|
| `Success` | Done. |
| `InvalidSlot` | Gear slot out of range, source equals target, or equipment does not match the layout. |
| `InvalidInventorySlot` | Bag slot out of range. |
| `EmptySlot` | Nothing in the source slot. |
| `UnknownItem` | Not a known item definition. |
| `NotEquippable` | No `EquipSlot`. |
| `WrongSlotType` | The slot does not take this kind of gear. |
| `NotTetherEligible` | Tether slot, item not eligible. |
| `NotEnoughSpace` | The bag has no room for the item coming off. |
| `OverWeight` | The item coming off would push the bag over its limit. |
| `SlotOccupied` | The chosen bag slot holds something the item cannot stack with. |
| `Protected` | A Tether slot and the caller may not take from it. |
| `NoAuthority` | Not on the server. |

### Tether stats: the stand-in rule, precisely

`FDAEquipment::GetStatActiveSlots(Catalog, Layout, OutActive)` decides which slots grant their item's stats:

- Every occupied **regular** slot grants stats.
- A **Tether** item grants stats only while it stands in for an **empty regular slot that would accept it**.
- Each empty regular slot covers at most one Tether item.
- When regular slots accept overlapping gear types, Tether items are matched so as many count as possible, earlier Tether slots first. The code uses Kuhn's augmenting-path matching (`DAEquipmentPrivate::TryClaimSlot`): a later Tether item may take a slot an earlier one could do without, but never unseats an earlier item, so the result is stable.
- Tether slots stay hidden from other players even when their item is standing in.

`UDAEquipmentComponent::GetWieldedWeaponItem()` uses the same rule: the wielded weapon is the first main-hand weapon (`bIsWeapon` and `EquipSlot` matching `Equip.Slot.MainHand`) among the stat-granting slots. So a Tether blade fights when the main hand is empty. None means unarmed. Server and owning client agree, so a predicted swing uses the same numbers the server checks. Gathering nodes use the wielded item to check tools.

### Armour class tag

After any change to which slots grant stats, `UpdateArmourTag` sets a loose gameplay tag on the wearer's ability system to the heaviest armour among the stat-granting slots (`FDAWeaponRules::HeaviestArmour`): exactly one of `Armour.Class.Cloth`, `Armour.Class.Leather`, `Armour.Class.Mail`, `Armour.Class.Plate`, or none. The tag replicates as tag-only. Combat uses it to scale damage by type (see the combat docs).

### Vitals clamp

Gear stats are Infinite gameplay effects, so taking gear off can lower a max value. `UDAAttributeSet` (server only) handles that with the plain rules in [`DAVitalRules.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/DAVitalRules.h):

| Rule | Value |
|---|---|
| `DAVitalRules::MinMaxHealth` | 1.0: MaxHealth never goes below 1, so removing gear or a debuff never kills a character by itself. |
| `DAVitalRules::MinMaxStamina` | 1.0: a character can always act a little. |
| MaxShield, MaxMana floor | 0. |
| MaxPosture floor | 1. |
| `CurrentAfterMaxChange(Current, NewMax)` | When a max drops below the current value, current is pulled down to the new max. Raising a max **never** refills the current value. |

`UDAAttributeSet::ClampCurrentToMax` applies this to Health, Shield, Stamina, Mana and Posture whenever their max changes (attribute defaults: MaxHealth 100, MaxStamina 100, MaxMana 50, MaxPosture 100).

---

## How it works

| Type | File | Role |
|---|---|---|
| `FDAEquipmentSlotDefinition` | [`Public/Items/DAEquipment.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAEquipment.h) | One slot: `SlotName`, `AcceptedItemSlots`, `bTether`, `bVisibleToOthers`. |
| `FDAEquipmentLayout` | same | The slots as plain data. `MakeDefault()` builds the layout above. Players and NPCs can share one layout. |
| `UDAEquipmentLayoutAsset` | same | `UDataAsset` holding a layout, for tuning. |
| `FDAEquipment` | same | What is worn: one item ID per layout slot (None = empty), plus every equip rule. No actor, component or world needed. |
| `UDAEquipmentComponent` | [`Public/Items/DAEquipmentComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAEquipmentComponent.h) | Player wrapper on `ADAPlayerState`: server-only changes, gear effects through GAS, split replication, request RPCs, durability. |
| `DAEquipmentTags` | [`Public/Items/DAEquipmentTags.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAEquipmentTags.h) | `Equip.Slot.*` tags, kept apart from the shared tag list. |
| `DAVitalRules` | [`Public/DAVitalRules.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/DAVitalRules.h) | Plain clamp rules for max and current vitals. |

Item definitions add three equipment fields: `EquipSlot` (an `Equip.Slot.*` tag; empty = not wearable), `EquippedEffects` (Infinite gameplay effects) and `EquippedEffectLevel`. `bTetherEligible` lives on the item too. See [Items, Recipes and Inventory](Items-Recipes-and-Inventory).

### Server change flow

Every component change goes through `RunServerChange`:

```mermaid
flowchart LR
    A[Request or server call] --> B{Has authority?}
    B -- no --> X[NoAuthority]
    B -- yes --> C[Copy equipment and inventory]
    C --> D[Run the FDAEquipment rule on the copies]
    D -- failed --> Y[Return result, nothing changed]
    D -- ok --> E[CommitServerInventory on the copy]
    E --> F[CommitEquipment]
    F --> G[Swap gear effects, update armour tag, appearance, durability, OnSlotChanged]
```

`CommitServerInventory` only validates the copy's shape (same slot count and weight limit); the rules already ran. If it fails, nothing has changed yet.

### Gear stats through GAS

In `CommitEquipment`, on the server:

1. Work out the new stat-active slots (`GetStatActiveSlots`).
2. Find slots whose item changed, and slots whose effects need redoing (item changed, or a Tether item started or stopped standing in).
3. Apply the **new** effects first, then remove the old ones. Removing first would briefly lower max values and clamp current Health, so swapping a helm for an equal one would cost health.
4. For each effect class in `EquippedEffects`: skip and warn if it is not Infinite (an instant or timed effect would re-apply on every equip and could be farmed; data validation flags it too). Otherwise build a spec at `max(1, EquippedEffectLevel)` with the item definition as source object and apply it to the player state's ability system. Handles are stored per slot (`SlotEffectHandles`).
5. Update the armour class tag if any stats changed.
6. Update `AppearanceItems` and broadcast `OnSlotChanged` for each changed slot.

Effects live on the player state's ability system, so gear stats survive death and respawn until a drop rule takes the gear. If the owner has no ability system the component logs a warning and applies nothing.

### NPC simulation

An NPC can hold an `FDAEquipment` next to its `FDAInventory` and call the same rules with the item catalog and a layout. Applying stats to NPCs without actors is up to the simulation; item `EquippedEffects` are the shared description of what a piece of gear does.

---

## Server authority and replication

- Only the server changes equipment. `EquipFromInventory`, `UnequipToInventory` and `MoveEquipped` are `BlueprintAuthorityOnly`. `RemoveFromSlot(SlotIndex, OutItemId, bAllowProtected = false)` is C++ only and refuses Tether slots (`Protected`) unless `bAllowProtected`, so a drop rule cannot take Tether gear by mistake.
- Clients call the requests below. The RPCs carry slot indices only; nothing the client sends names or describes an item. The server re-checks against its own inventory, equipment, layout and catalog.

| Client call | Server RPC | Notes |
|---|---|---|
| `RequestEquip(InventorySlot, EquipSlot)` | `ServerEquip` | |
| `RequestUnequip(EquipSlot, InventorySlot = -1)` | `ServerUnequip` | -1 = anywhere it fits. |
| `RequestMoveEquipped(FromSlot, ToSlot)` | `ServerMoveEquipped` | |
| `RequestRepairSlot(EquipSlot)` | (itself a Server RPC) | Calls `ServerRepairSlot` with the player's wallet at 2 coin per missing point. See [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality#durability-and-repair). |

Refusals come back through the unreliable `ClientRequestRejected(EDAEquipmentResult)` and fire `OnRequestRejected` on the owning client. They are logged at Verbose.

**Replication is split:**

| Property | Condition | Who sees what |
|---|---|---|
| `Equipment` (`FDAEquipment`) | `COND_OwnerOnly`, `REPNOTIFY_Always` | The owner gets full contents, Tether slots included. |
| `AppearanceItems` (`TArray<FName>`) | `COND_SkipOwner`, `REPNOTIFY_Always` | Everyone else gets item IDs for slots marked `bVisibleToOthers`, None elsewhere. So others can draw your gear but cannot read off what will not drop. |
| `SlotDurabilities` (`TArray<int32>`) | `COND_OwnerOnly` | Current durability per slot. |

`GetAppearanceItem(SlotIndex)` returns the right view on every machine; use it to draw gear. `GetEquippedItem` returns real contents on the server and owning client only. `OnSlotChanged` fires on the server and owning client for full contents, and on other clients for visible slots.

Server-only queries: `GetProtectedItems()` (IDs in Tether slots, which death-drop rules must never take) and `GetUnprotectedOccupiedSlots()` (occupied non-Tether slots; zone-tier loot rules choose which of these drop). Death drops remove gear with `RemoveFromSlot` without `bAllowProtected`.

---

## Data assets, settings and content

| What | How |
|---|---|
| Layout | Assign a `UDAEquipmentLayoutAsset` to `UDAEquipmentComponent::LayoutAsset` (Blueprint default). Leave it empty for the built-in default (ten gear slots + three Tether slots). The layout is cached once per component (`CachedLayout`) and is the same on every machine. |
| Layout validation | `UDAEquipmentLayoutAsset::IsDataValid`: error if the layout has 0 or more than 64 slots, error for any slot accepting no gear types, warning for an empty or repeated `SlotName`, warning if the number of Tether slots is not 3. |
| Gear stats | `EquippedEffects` on item assets (Infinite gameplay effects only). |
| Tether eligibility | `bTetherEligible` on item assets. No code preset is eligible. |
| Starter gear | `UDALoopSettings::bWearStarterGear` (default true), Project Settings > Game. |

---

## Saving

**Equipment is not saved on master.** The persistence system was designed so that equipment adds a player save section (`FDASaveSection` comment: "equipment and Tether slots add a player section"), but no code registers one (`RegisterPlayerSection` is never called for equipment). On a server restart, worn gear and Tether gear are not restored. The bag (`Slots`) and coin are saved; see [Server Persistence](Server-Persistence). The starter kit is remembered in the save, so a returning player does not get the starter axe again after it was lost this way.

`SlotDurabilities` is not saved either.

---

## Console and admin commands

No admin command changes equipment directly. `da give` puts gear in the bag (developer builds) and the player equips it. `da inspect` shows actor state (see [Admin Suite and Debugging](Admin-Suite-and-Debugging)).

---

## Tests

| Prefix | File | Covers |
|---|---|---|
| `DA.Gameplay.Equipment.Equip.*` | [`DAEquipmentTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAEquipmentTests.cpp) | `MovesItemFromInventoryToMatchingSlot`, `RejectsWrongSlotTypeAndNonGear`, `RejectsBadIndicesAndEmptySlots`, `SwapReturnsOldItemToInventory`, `SwapFailsCleanlyWithNoRoom`, `SwapThatLightensAnOverWeightBagIsAllowed` |
| `DA.Gameplay.Equipment.Unequip.*` | same | `ToAnySlotOrChosenSlot`, `RespectsInventoryWeight` |
| `DA.Gameplay.Equipment.Move.BetweenSlotsChecksBothItems` | same | Moves and swaps check both items. |
| `DA.Gameplay.Equipment.Tether.*` | same | `OnlyEligibleItemsGoInTetherSlots`, `ProtectedQueryListsOnlyTetherSlots`, `StatsOnlyStandInForEmptyRegularSlots`, `StandInsUseEveryFittingEmptySlot` |
| `DA.Gameplay.Equipment.Layout.DefaultHasThreeHiddenTetherSlots` | same | The default layout. |
| `DA.Gameplay.Vitals.Rules.CurrentFollowsLowerMaxOnly` | [`DAVitalRulesTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAVitalRulesTests.cpp) | Plain clamp rules. |
| `DA.Gameplay.Vitals.GAS.LoweringMaxClampsCurrent` | [`DAVitalClampTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAVitalClampTests.cpp) | A real ability system with Infinite effects in a throwaway world: lowering MaxHealth or MaxStamina clamps current, MaxHealth never reaches zero. |
| `DA.Gameplay.Items.Durability.*` | [`DADurabilityTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DADurabilityTests.cpp) | Durability rules used by the component. |

Failed requests are checked to leave both equipment and inventory unchanged. Filter: `DA.Gameplay.Equipment+DA.Gameplay.Vitals`.

---

## Known gaps and open work

- **Equipment and Tether slots are not persisted** (see Saving). This is the biggest gap: Tether gear is protected from death but not from a server restart.
- No code preset is Tether eligible and none has `EquippedEffects`, so out of the box the Tether stand-in rule and gear stats only come into play with designer-made assets. Weapon and armour behaviour comes from `Weapon` and `ArmourClass` on the item instead.
- Durability resets to the item's `MaxDurability` whenever a slot's item changes (`CommitEquipment` sets it), so taking gear off and putting it back restores it fully. Nothing applies wear in gameplay yet. See [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality#durability-and-repair).
- NPCs can hold `FDAEquipment` but the simulation does not apply gear stats to NPCs.
- Two-handed weapons do not block the off hand; the Greataxe is a normal main-hand item.

---

## Related pages

- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)
- [Server Persistence](Server-Persistence)
- [Infamy and Bounties](Infamy-and-Bounties) (the power rating reads worn gear)
- [First Playable Loop](First-Playable-Loop)
