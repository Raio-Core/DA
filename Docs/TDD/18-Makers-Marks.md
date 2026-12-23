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
- When a craft or a sale takes an item by ID, unmarked ones go first, then crude up to masterwork.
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
| History Lines | 4 | How many lines an item keeps, 0 to 16. The oldest falls off. |
| Settlement Reach | 1.25 | How far out still counts as "made in" a settlement, times its radius. 0 never names a place. |

## Where players see it

Hovering gear in the bag, worn or in the bank shows the mark. The bag also shows the tier under the name, the character
panel's details include the mark, and loot rows spell it out.

## Saves

- Bags: the section `DAItemMarks` (version 1), written by the codec only when something is marked. Older saves load unmarked.
- Worn gear: `DAEquipment` is now version 2. Version 1 is still read. An older build can't read version 2.

## Tests

`DA.Gameplay.Items.MakersMark`. The stamping in `FinishCraft`, the settlement lookup and the tooltips need a running world,
so they are not covered.

## Check in play

1. Craft a sword at a forge in a settlement. The tier in the feed is the one on the sword, and the place is right.
2. Equip it, bank it, log out and in, restart the server: the mark is unchanged.
3. Die with it in a Full zone. Another player who loots it sees the new line; looting your own remains adds none.

## Not done

- Quality changes nothing yet: not stats, not price.
- Merchants, NPC shops and regional markets keep goods as an ID and a count, so **a sold item loses its mark**. Player
  stalls (PRs 160 and 163) need the mark added to their listings and claims.
- The bank moves items by ID, so with several copies the one that moves may not be the one clicked. The bank itself isn't
  saved, marked or not.
- Goods made by NPCs are unmarked.
- `CarriedAtSiege` has its text but nothing records it.
