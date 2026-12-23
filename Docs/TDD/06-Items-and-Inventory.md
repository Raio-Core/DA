# Items, Recipes and Inventory

[← Networking](04-Networking.md) | [TDD Overview](00-Overview.md) | [Equipment and Tether →](07-Equipment-and-Tether.md)

The shared item foundation in `DAGameplay`. Players and NPCs use the same item definitions, the same
recipes and the same inventory rules, so markets, loot tiers, Tether slots and the NPC economy can all
sit on top of it.

## Pieces

| Type | File | What it is |
|------|------|------------|
| `UDAItemDefinition` | `Public/Items/DAItemDefinition.h` | Primary data asset (`DAItem`): display data, `MaxStack`, `Weight`, `ItemTags`, `bTetherEligible`. |
| `UDARecipeDefinition` | `Public/Items/DARecipeDefinition.h` | Primary data asset (`DARecipe`): `Inputs`, `Outputs`, `CraftSeconds`, `RecipeTags`. |
| `FDAItemAmount` | `Public/Items/DAItemTypes.h` | An item ID (picked from `DAItem` assets) and a count. |
| `FDAItemCatalog` | `Public/Items/DAItemTypes.h` | Abstract ID-to-definition lookup used by inventory logic. |
| `UDAItemCatalogSubsystem` | `Public/Items/DAItemCatalogSubsystem.h` | Game instance subsystem that loads every `DAItem` and `DARecipe` at startup and implements the catalog. |
| `FDAInventory` | `Public/Items/DAInventory.h` | The inventory as plain data: slots of (item ID, count, wear) and an optional weight limit, plus all the rules. |
| `FDARepairRules`, `FDARepairTuning` | `Public/Items/DARepair.h` | What a repair costs and takes, and the settings for it. |
| `UDAInventoryComponent` | `Public/Items/DAInventoryComponent.h` | Thin player wrapper on `ADAPlayerState`: server-only changes, owner-only fast-array replication, client request RPCs. |

## IDs

An item's ID is its Asset Manager primary asset name, which is the asset's name (for example
`Item_IronIngot`). Inventories, saves and the NPC simulation store IDs, never object pointers.

Do not rename an item or recipe asset once it has shipped. If one must change, add a
`PrimaryAssetIdRedirects` entry under `[/Script/Engine.AssetManagerSettings]` so old IDs still resolve.

The Asset Manager scans `/Game/DarkAge` for both types (see `Config/DefaultGame.ini`). Put item assets
under `Content/DarkAge/Items/` and recipes under `Content/DarkAge/Recipes/`.

## Icons

`Content/DarkAge/Data/ItemIcons.json` says which texture each item shows; the catalog fills in every missing `Icon`
when it loads (`DAItemIcons`). An icon set on an asset always wins. The order is exact item ID, then the end of the ID
(regional goods such as `NorthernSmokedHam`), then item tag, so a new herb or ore gets a fitting picture by itself.
A recipe shows its first output's icon, or a weapon, armour or plain recipe page if that has none.

The textures are the Craft Resources Icons pack, which is purchased and not in git. Copy its
`Content/CraftResourcesIcons` folder to `Content/CraftResourcesIcons` on each machine. Without it, items show their
name only, as before, and the log says how many textures are missing. Use the `Tex_<group>_NN` textures; the `_b` ones have a
painted background. The Ultimate Inventory System `T_Icon_SM_*` textures do not work as icons: their alpha is inverted.

The pack has nothing for bread, eggs, pies or cheese, and gear, tools and household goods are not mapped yet.

## Authority

- Only the server changes an inventory. `FDAInventory` mutations are the rules; the component calls them on the server.
- Clients call `RequestMoveItem`, `RequestDiscardFromSlot` and `RequestCraft`. Each sends a Server RPC carrying
  slot indices, counts or a recipe ID. The server re-checks everything against its own copy and the catalog.
- No client entry point creates items. `AddItem` is `BlueprintAuthorityOnly` and is for loot, rewards and trades.
- Every failed operation leaves the inventory unchanged and returns an `EDAInventoryResult`. Refused client
  requests come back through `OnRequestRejected`.
- Crafts are timed on the server by `CraftSeconds`. Inputs are only consumed when the timer fires, after a fresh check.
- Replication is `COND_OwnerOnly`: nobody else sees a player's bags.

## Maker's marks

Crafted gear carries its maker, place, quality and history in `FDAInventorySlot::Provenance`. Move items with
`FDAInventory::Transfer` or `AddStack`, not `AddItem`, or the mark is lost. See [Maker's Marks](18-Makers-Marks.md).

## Wear and repair

`FDAInventorySlot::Wear` and `FDAEquipment::Wear` hold the durability an item has **lost** (0 = as new); what is left is
`MaxDurability - Wear`. It goes with the item: on and off, between slots, bank, death drops, remains, saves.

- Only equally worn items share a slot. Moving one onto another swaps them.
- Code that moves an item must pass its wear on (`AddItem`'s last argument), or use `FDAInventory::Transfer`.
- Regional markets, merchants, NPC shops and delivery quests keep goods without their wear, so **only items that are as new can
  be sold or delivered** (`CountUnwornItem`, `RemoveUnwornItem`). Merchants and shops take marked copies one by one and the rest
  through `CountPlainItem` and `RemovePlainItem`.
- `MaxDurability` is multiplied by the item's quality (`FDAQualityEffects::MaxDurability`).

**Repair:** a forge's crafting window lists worn-down gear the player has on, with cost, time and a Repair button
(`UDAEquipmentComponent::RequestRepairSlot`). It is timed like a craft: the server checks the station, skill and materials when it
starts and again when it ends, and only then takes the materials. Moving the item, or a blow that wears it, breaks it off.

- **Cost:** `MaterialShare` (0.5) of the item's recipe for a repair from broken, less for less wear, at least one of the main
  material. `RepairMaterials` on the item replaces the recipe. An item with neither cannot be repaired.
- **Time:** 2 s plus 0.06 s a point.
- **Skill:** Smithing. Materials go from x1.5 untrained to x0.75 at level 100, time from x1.25 to x0.6. Repairs train it.

All of it is in Project Settings > Game > **DarkAge Combat** > Repair, with the station, a required level and an off switch. The
numbers are proposals.

## NPC simulation

The server-side NPC simulation can hold an `FDAInventory` per NPC and call the same `AddItem`, `RemoveItem`,
`Exchange` and `Craft` functions with `UDAItemCatalogSubsystem` as the catalog. No actor is spawned.
`Exchange` (remove a list, then add a list, as one step) is the base for crafting, trades and NPC production.

## Tests

Wear and repair: `DAItemWearTests.cpp`, under `DA.Gameplay.Items.Wear` and `DA.Gameplay.Items.Repair`.

`Source/DAGameplay/Private/Tests/DAInventoryTests.cpp`, under `DA.Gameplay.Inventory`. They need no world:
definitions are transient objects served by a test catalog.

- Editor: Window > Test Automation, filter `DA.Gameplay.Inventory`, run.
- Command line:
  ```
  UnrealEditor-Cmd.exe "D:\Work Station\Projects\UE\DA\DA.uproject" -ExecCmds="Automation RunTests DA.Gameplay.Inventory;Quit" -unattended -nopause -nullrhi -nosound -stdout
  ```
