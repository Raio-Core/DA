# 18 · Maker's Marks

[TDD Overview](00-Overview.md) · [Crafting Screen](17-Crafting-Screen.md) · [Items and Inventory](06-Items-and-Inventory.md) · [Server Persistence](09-Server-Persistence.md)

Crafted gear remembers who made it, where, how well, and who took it from whom:

> Fine work by Edda, made in the Old Mill
> Taken from the remains of Bram by Wulf.

The mark is `FDAItemProvenance`, kept in the slot that holds the item (`FDAInventorySlot::Provenance`,
`FDAEquipment::Provenance`). It is also where an item keeps its **quality tier**.

## Rules

- `UDAInventoryComponent::FinishCraft` rolls quality once and stamps that tier on what was made. Nothing rolls again.
- Only items that don't stack are marked. Each copy from one craft has its own `InstanceId`.
- With quality rolls off, the mark names the maker and says nothing about quality (`bRated` false).
- A mark goes wherever its item goes: between slots, on and off, bank, death drops, remains, saves. Moving a marked item
  onto another swaps them; they never merge.
- When a craft or a market order takes an item by ID, unmarked ones go first, then crude up to masterwork.
- Another player taking a marked item from someone's remains adds a line. The owner taking their own back does not.
- Only the server writes marks. `MakerKey` identifies an account, so it is saved but never sent to clients.

**For new code:** move whole slots with `FDAInventory::Transfer` or `AddStack`. `AddItem` takes an ID and a count, so it
makes an unmarked item.

## What designers can change

**Project Settings > Game > DarkAge Crafting > Maker's Marks.** The numbers are proposals.

| Setting | Default | |
|---|---|---|
| Mark Crafted Gear | on | Off: new gear has no mark, and so no quality. Existing marks stay. |
| Record Plunder | on | Adds the line for gear taken from remains. |
| Traders Strip Marks | on | Gear a merchant or NPC shop sells on loses its maker, place, date and history. Its quality stays. |
| History Lines | 4 | How many lines an item keeps, 0 to 16. The oldest falls off. |
| Settlement Reach | 1.25 | How far out still counts as "made in" a settlement, times its radius. 0 never names a place. |

## What quality does

One multiplier per tier and stat (`FDAQualityEffects`), from the first of these that is there:

1. A **Quality Effects Table** asset (`UDAQualityEffectsTable`), picked in **Project Settings > Game > DarkAge Crafting > Quality
   Table**. To make one: Content Browser > Miscellaneous > Data Asset, under `Content/DarkAge` so that it is always cooked. It
   starts with the numbers below, and edits apply at once.
2. **Quality Effects** on the same settings page.

The tiers are the four the craft roll gives (Standard reads "Sound" to players). The numbers are proposals.

| Setting | Crude | Sound | Fine | Masterwork | |
|---|---|---|---|---|---|
| Weapon Damage | 0.9 | 1 | 1.1 | 1.2 | Times the weapon's damage, before armour. Melee, heavy and ranged. |
| Armour Resistance | 0.9 | 1 | 1.1 | 1.2 | Damage is divided by the average over head, chest, hands, legs and feet. An empty slot counts as 1. Arcane damage ignores it. |
| Durability | 0.8 | 1 | 1.25 | 1.5 | Times the item's Max Durability. Only shields wear today. A full repair costs the same materials. |
| Gather Speed | 0.85 | 1 | 1.15 | 1.3 | Divides the wait between strikes at nodes that need a tool. |
| Price | 0.6 | 1 | 1.5 | 2.5 | Times what merchants and NPC shops pay (rounded down) and ask (rounded up). |

Unmarked gear, and gear made with quality rolls off, counts as 1. `Enabled` off does the same for everything. Only the tier is
kept on the item, so a change applies to gear already made. Server and clients must ship the same values.

## Trading

- **Merchants and NPC shops** sell plain goods by count, and each marked copy on its own row with its price. A
  request names the copy by `InstanceId` (`Copy`); without one, the server never touches a marked item.
- What they sell on reads "by an unknown hand", even to its maker buying it back (`FDAItemProvenanceRules::SoldOnByTrader`). The
  shelf keeps the whole mark until then, so switching Traders Strip Marks off brings it back for goods not yet sold.
- A merchant's restocking counts plain goods only. What NPCs keep back or still want counts both.
- **Regional markets** price every unit of an item alike, so quality doesn't change the price there. The mark is held with the
  order (`FDAMarketOrder::Marks`) and the claim, and comes out with the item. Plain units are sold first.
- Worn gear still can't be sold to any of them.
- **Market stalls** list each marked copy by itself, worn or not, and hand on the whole mark (`17-Market-Stalls.md`).

## Where players see it

Hovering gear in the bag, worn or in the bank shows the mark. The bag also shows the tier under the name, the character
panel's details include the mark, and loot rows spell it out.

## Saves

- Bags: the section `DAItemMarks` (version 1), written by the codec only when something is marked. Older saves load unmarked.
- Worn gear: `DAEquipment` is now version 2. Version 1 is still read. An older build can't read version 2.

- Merchants: `DAMerchants` is now version 2, NPCs: `DANpcSim` version 3. Older versions still read; an older build can't read
  these.
- Market stalls: `DAMarketStalls` is now version 3. Versions 1 and 2 still read; an older build can't read version 3.
- Regional markets: the world section `DAMarketMarks` (version 1), written by the codec only when a market holds something marked.

## Tests

`DA.Gameplay.Items.MakersMark`, `DA.Gameplay.Items.QualityEffects`, `DA.Livelihoods.Shop.MarkedCopiesKeepTheirQuality`,
`DA.Simulation.Persistence.MakersMarks`. The damage calculation, the swing, the stamping in `FinishCraft`, the settlement
lookup and the tooltips need a running world, so they are not covered.

## Check in play

1. Craft a sword at a forge in a settlement. The tier in the feed is the one on the sword, and the place is right.
2. Equip it, bank it, log out and in, restart the server: the mark is unchanged.
3. Sell it to a merchant and to an NPC shop: it has its own row, a price for its tier, and buying it back returns the same tier with no maker.
4. Hit the same target with a crude and a masterwork sword, then wear crude and masterwork armour: the damage differs.
5. Die with it in a Full zone. Another player who loots it sees the new line; looting your own remains adds none.

## Not done

- `FDAItemProvenance::Soul` is empty on every item, and not saved: see [Soul of the Maker](18-Soul-Of-The-Maker.md).
- The regional market's book doesn't show quality, so a buyer can't tell what they will get until they collect.
- Quality doesn't scale the `EquippedEffects` of gear, and tooltips don't list the changed numbers (durability excepted).
- The bank moves items by ID, so with several copies the one that moves may not be the one clicked. The bank itself isn't
  saved, marked or not.
- Goods made by NPCs are unmarked.
- `CarriedAtSiege` has its text but nothing records it.
