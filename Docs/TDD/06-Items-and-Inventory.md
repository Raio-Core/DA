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
| `FDAInventory` | `Public/Items/DAInventory.h` | The inventory as plain data: slots of (item ID, count) and an optional weight limit, plus all the rules. |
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

## NPC simulation

The server-side NPC simulation can hold an `FDAInventory` per NPC and call the same `AddItem`, `RemoveItem`,
`Exchange` and `Craft` functions with `UDAItemCatalogSubsystem` as the catalog. No actor is spawned.
`Exchange` (remove a list, then add a list, as one step) is the base for crafting, trades and NPC production.

## Tests

`Source/DAGameplay/Private/Tests/DAInventoryTests.cpp`, under `DA.Gameplay.Inventory`. They need no world:
definitions are transient objects served by a test catalog.

- Editor: Window > Test Automation, filter `DA.Gameplay.Inventory`, run.
- Command line:
  ```
  UnrealEditor-Cmd.exe "D:\Work Station\Projects\UE\DA\DA.uproject" -ExecCmds="Automation RunTests DA.Gameplay.Inventory;Quit" -unattended -nopause -nullrhi -nosound -stdout
  ```
