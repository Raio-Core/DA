# Items, Recipes and Inventory

The item foundation every other economic system in DarkAge stands on. One kind of item is one `UDAItemDefinition`, one recipe is one `UDARecipeDefinition`, and an inventory is the plain struct `FDAInventory`, whose rules run the same way for a player, a bank vault, a market account, an NPC record in the server simulation or a unit test. Players and NPCs share the same item definitions, the same recipes and the same inventory rules, so markets, shops, loot, Tether slots and the NPC economy all trade in the same goods by the same rules. Every change is made on the server and is all or nothing: a failed operation leaves the inventory exactly as it was.

Module: `DAGameplay` (folder `Source/DAGameplay/Public/Items` and `Private/Items`).

---

## How it plays

1. A new character spawns with a 30-slot bag (`UDAInventoryComponent::SlotCount = 30`) and, if the first-loop starter kit is on, a bearded axe, three roast meat and 20 coin (see [First Playable Loop](First-Playable-Loop)).
2. Pressing **I** opens the Character screen (bags, worn gear and the three Tether slots). Click a bag slot to select it, then click another bag slot to move or merge; the Split and Discard buttons split a stack or destroy items (`UDAUICharacterPanel`). The client only asks; the server decides, a refusal is shown at the bottom of the screen, and the result replicates back to that player alone.
3. Items arrive from gathering nodes, butchering, loot containers, the market, merchants, NPC shops, quest rewards and crafting. None of these paths lets the client name an item it receives.
4. Items leave by crafting, selling, discarding, death drops (in Partial and Full loot zones), market escrow, bank deposits and eating or drinking consumables.
5. A recipe is crafted from the crafting window that opens at a station (workbench, forge, tannery, hearth). The craft takes `CraftSeconds` (less with skill), and the inputs are only taken when the timer finishes, after a fresh check. Walk away from the station or run out of inputs and the craft fails with nothing spent.
6. Some goods go off. Raw meat turns into spoiled meat after 24 world hours; salt meat keeps a season (2160 world hours).

---

## Rules and numbers

### Inventory limits

| Constant / setting | Value | Where |
|---|---|---|
| `FDAInventory::MaxSlotCount` | 512 | Hard cap on slots in any inventory. `Initialize` clamps to 0..512. |
| `FDAInventory::MaxRequestCount` | 1,000,000 | Largest count any single add, remove or move may name. Counts of 0, negative or above this fail with `InvalidCount`. |
| `UDAInventoryComponent::SlotCount` | 30 (clamp 1..512) | Player bag size. Blueprint default only. |
| `UDAInventoryComponent::MaxWeight` | 0 (no limit) | Player weight limit. 0 means unlimited. Blueprint default only. |
| `UDABankComponent::DefaultVaultSlots` | 40 | Bank vault size, no weight limit (see [Town Bank](Town-Bank)). |
| Weight tolerance | 0.001 | Float rounding allowed when comparing summed weights against the limit (`DAInventoryPrivate::WeightTolerance`). |

### Item definition fields

All fields are `EditDefaultsOnly` on `UDAItemDefinition` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAItemDefinition.h)).

| Field | Default | Meaning |
|---|---|---|
| `DisplayName`, `Description` | empty | Shown in UI. Validation warns if `DisplayName` is empty. |
| `Icon` | none | `TSoftObjectPtr<UTexture2D>`, soft so a dedicated server never loads textures. Filled from `ItemIcons.json` when empty (see Icons below). |
| `MaxStack` | 1 | Most of this item one slot holds. 1 = does not stack. Validation error if below 1. |
| `Weight` | 0.0 | Weight of one unit. Validation error if negative. |
| `ItemTags` | empty | Free-form classification such as `Item.Material.Ore` or `Item.Gear.Weapon`. |
| `bTetherEligible` | false | May go in one of the three Tether slots (see [Equipment and Tether Slots](Equipment-and-Tether-Slots)). |
| `SpoilsAfterWorldHours` | 0 | World hours a stack lasts before it goes bad. 0 = keeps forever. `IsPerishable()` is true when above 0. |
| `SpoilsInto` | None | What a spoiled unit becomes. None = it rots to nothing. |
| `EquipSlot` | none | An `Equip.Slot.*` tag. Empty = cannot be worn. `IsEquippable()` checks it. |
| `EquippedEffects` | empty | Infinite gameplay effects applied while worn. Validation error if any is null or not Infinite. |
| `EquippedEffectLevel` | 1.0 | Level passed to the equipped effects (min 1). |
| `bIsWeapon` | false | Wielded in the main hand, this item is a weapon and `Weapon` decides how it fights. |
| `Weapon` | `FDAWeaponStats` | Reach, damage, damage type, swing timing, stamina, projectile and ammo. Start from `FDAWeaponRules::MakePreset`. |
| `ArmourClass` | `None` | Worn, the item counts as Cloth, Leather, Mail or Plate. The heaviest worn piece decides how blows land. |
| `MaxDurability` | 100 | Durability when worn. 0 = indestructible (see [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)). |
| `bIsConsumable` | false | Can be used from the bag. |
| `Consumable` | `FDAConsumableStats` | Restore and buff numbers when `bIsConsumable` is set. |

Validation warnings also fire for: an item that is Tether eligible but has no `EquipSlot`, an item with `EquippedEffects` but no `EquipSlot`, and a weapon with no `EquipSlot`. A weapon whose stats fail `FDAWeaponRules` validation is an error.

### Recipe definition fields

`UDARecipeDefinition` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DARecipeDefinition.h)):

| Field | Default | Meaning |
|---|---|---|
| `DisplayName` | empty | Shown in the crafting window. |
| `Icon` | none | Falls back to the first output's icon, then a recipe page texture. |
| `Inputs` | empty | `FDAItemAmount` list consumed when the craft completes. |
| `Outputs` | empty | `FDAItemAmount` list produced when the craft completes. |
| `CraftSeconds` | 0 | Real seconds for a player craft. NPCs scale it by the simulation time ratio. 0 = instant. |
| `RecipeTags` | empty | The first `Station.*` tag here is the station the recipe needs. Other tags become skill activities (`Craft.Smithing` and so on). |

`IsWellFormed()` requires at least one input and one output, every count at least 1, every ID set, and every `FDAItemAmount` typed as `DAItem`. A malformed recipe is a data validation error and `FDAInventory::Craft` refuses it with `UnknownRecipe`.

### Result codes

Every inventory call returns an `EDAInventoryResult` ([DAItemTypes.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAItemTypes.h)):

| Value | Meaning |
|---|---|
| `Success` | Done. |
| `UnknownItem` | The item ID is not a known definition. |
| `InvalidCount` | Count zero, negative or above 1,000,000. |
| `InvalidSlot` | Slot index out of range, or source and target are the same slot. |
| `NotEnoughSpace` | No room in the slots. |
| `OverWeight` | Would pass the weight limit. |
| `NotEnoughItems` | The inventory or source slot holds too few. |
| `SlotOccupied` | A partial stack cannot move onto a slot holding a different item. |
| `UnknownRecipe` | Not a known recipe, or the recipe is malformed. |
| `Busy` | A craft is already running. |
| `NoAuthority` | Called somewhere other than the server. |
| `MissingStation` | The recipe needs a station and the player is not at one. |

### The operations

All live on `FDAInventory` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAInventory.h), [source](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Items/DAInventory.cpp)). Each mutating call either fully succeeds or returns a failure with nothing changed.

| Call | What it does, exactly |
|---|---|
| `AddItem(Catalog, ItemId, Count)` | Counts room first (empty slots x `MaxStack` plus top-up room in matching stacks). Fails with `NotEnoughSpace` if short, `OverWeight` if the new total weight passes `MaxWeight` (when set). Then tops up existing stacks in slot order, then fills empty slots in slot order. |
| `RemoveItem(ItemId, Count)` | Fails with `NotEnoughItems` unless the inventory holds at least `Count` in total. Takes from the **last** slots first. Emptied slots are cleared. |
| `RemoveFromSlot(SlotIndex, Count)` | Takes from one slot only. Used for discards and consumables. |
| `MoveItem(Catalog, From, To, Count)` | One call covers move, split, merge and swap: empty target = move (a partial count splits the stack); same item in target = merge, only if all of `Count` fits under the stack size; different item in target = swap the two slots, only when moving the whole source stack (otherwise `SlotOccupied`). A retired item (its definition gone) can be swapped or removed but not merged or split (`UnknownItem`). |
| `Exchange(Catalog, ToRemove, ToAdd)` | Removes a list, then adds a list, on a working copy, and commits only if every step succeeds. Every amount must be typed `DAItem`. This is the base of crafting, trades, gathering yields and NPC production. |
| `Craft(Catalog, Recipe)` | `Exchange(Recipe.Inputs, Recipe.Outputs)` after `IsWellFormed`. Timing is the caller's job. |
| `CanAddItem`, `CanExchange`, `CanCraft` | The same checks on a copy, changing nothing. |
| `CountItem`, `HasItems`, `GetTotalWeight` | Queries. `HasItems` sums duplicate entries before checking. Items the catalog no longer knows weigh nothing. |

Weight is only checked when something is **added**. Removing or moving never fails for weight, and a lowered weight limit never deletes items; it only stops new ones going in.

---

## How it works

### Classes and structs

| Type | File | Role |
|---|---|---|
| `UDAItemDefinition` | [`Public/Items/DAItemDefinition.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAItemDefinition.h) | Primary data asset, type `DAItem`. One kind of item. |
| `UDARecipeDefinition` | [`Public/Items/DARecipeDefinition.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DARecipeDefinition.h) | Primary data asset, type `DARecipe`. Items in, items out, time. |
| `FDAItemAmount` | [`Public/Items/DAItemTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAItemTypes.h) | An item ID (an `FPrimaryAssetId` picked from `DAItem` assets) and a count. Used by recipes, loot tables, trades and the NPC economy. |
| `FDAItemCatalog` | same | Abstract lookup from IDs to definitions. Inventory logic only ever asks this, so it works in the player component, the NPC simulation and tests alike. |
| `FDAInventorySlot` | [`Public/Items/DAInventory.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAInventory.h) | One slot: `ItemId` and `Count`. Empty when `Count` is 0 or the ID is None. |
| `FDAInventory` | same | The whole inventory as plain data plus every rule. |
| `UDAInventoryComponent` | [`Public/Items/DAInventoryComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAInventoryComponent.h) | Thin player wrapper on `ADAPlayerState`. |
| `UDAItemCatalogSubsystem` | [`Public/Items/DAItemCatalogSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAItemCatalogSubsystem.h) | Game instance subsystem that loads every item and recipe and implements `FDAItemCatalog`. |
| `DAItemPresets` | [`Public/Items/DAItemPresets.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAItemPresets.h) | Items and recipes defined in code so the game works before any asset exists. |
| `DAItemDataImport` | [`Public/Items/DAItemDataImport.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAItemDataImport.h) | Reads world-content items from JSON. |
| `DAItemIcons` | [`Public/Items/DAItemIcons.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAItemIcons.h) | Fills missing icons from `ItemIcons.json`. |
| `DAItemTags` | [`Public/Items/DAItemTags.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAItemTags.h) | Native gameplay tags for items, damage types and armour classes. |

### IDs

An item's ID is its Asset Manager primary asset name, which is the asset's own name (for example `Item_IronIngot`). `UDAItemDefinition::GetItemId()` returns `GetFName()`. A recipe's ID works the same way (`GetRecipeId()`). Inventories, saves, market orders, merchant lines and NPC records store these IDs, never object pointers or paths, so nothing is loaded just to hold an item.

Do not rename an item or recipe asset once it has shipped. If one must change, add a `PrimaryAssetIdRedirects` entry under `[/Script/Engine.AssetManagerSettings]` so old IDs still resolve.

`Config/DefaultGame.ini` registers both types for scanning under `/Game/DarkAge` (recursively, always cooked):

```ini
+PrimaryAssetTypesToScan=(PrimaryAssetType="DAItem",AssetBaseClass="/Script/DAGameplay.DAItemDefinition",...,Directories=((Path="/Game/DarkAge")),...)
+PrimaryAssetTypesToScan=(PrimaryAssetType="DARecipe",AssetBaseClass="/Script/DAGameplay.DARecipeDefinition",...,Directories=((Path="/Game/DarkAge")),...)
```

### Where definitions come from: three layers

`UDAItemCatalogSubsystem::Initialize` builds the catalog once per game instance, synchronously, so lookups work on the first server tick:

```mermaid
flowchart TD
    A[Asset Manager: every DAItem and DARecipe asset under /Game/DarkAge] -->|loaded first, always wins| C[(Item catalog)]
    B[DAItemPresets: code items and recipes] -->|added only where no asset has that ID| C
    D[Items.json + ItemsExploration.json] -->|added only where neither an asset nor a preset has that ID| C
    C --> E[DAItemIcons::Apply fills missing icons, skipped on dedicated servers]
```

1. **Assets** (`LoadType` for `DAItem` then `DARecipe`). A designer takes over a preset by creating an asset with the same name.
2. **Code presets** (`AddCodePresets` -> `DAItemPresets::CreateItem` / `CreateRecipe`). Transient objects named after the ID.
3. **World-content JSON** (`DAItemDataImport::LoadProjectItems`). Items only; no recipes come from JSON.

If the Asset Manager is not initialized the catalog logs an error and loads code presets only. The log line `Item catalog: N items, M recipes.` reports the totals, followed by how many presets and world-content items were added.

Lookups: `FindItemDefinition`, `FindRecipeDefinition` (C++), `BP_FindItemDefinition`, `BP_FindRecipeDefinition` (Blueprint), `GetRecipeIds()` and `GetItemIds()` (sorted, for the crafting window and admin listings), `NumItems()`, `NumRecipes()`.

### Code presets (`DAItemPresets`)

Source: [`Private/Items/DAItemPresets.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Items/DAItemPresets.cpp). Numbers are first-pass tuning. Spoil times are world hours.

| ID | Name | Stack | Weight | Tags | Slot / kind | Spoils |
|---|---|---|---|---|---|---|
| `Item_RawMeat` | Raw Meat | 20 | 0.5 | Food, Food.Meat | | 24 h -> `Item_SpoiledMeat` |
| `Item_Hide` | Hide | 10 | 2.0 | Material, Material.Animal | | |
| `Item_Fur` | Fur Pelt | 10 | 2.5 | Material, Material.Animal | | |
| `Item_Bone` | Bone | 30 | 0.4 | Material, Material.Animal | | |
| `Item_Sinew` | Sinew | 30 | 0.1 | Material, Material.Animal | | |
| `Item_Antler` | Antler | 10 | 1.0 | Material, Material.Animal | | |
| `Item_CookedMeat` | Roast Meat | 20 | 0.4 | Food, Food.Meat | | 72 h -> `Item_SpoiledMeat` |
| `Item_SaltedMeat` | Salt Meat | 20 | 0.4 | Food, Food.Meat | | 2160 h (90 days) -> `Item_SpoiledMeat` |
| `Item_SpoiledMeat` | Spoiled Meat | 20 | 0.4 | Spoiled | | |
| `Item_Grain` | Grain | 50 | 0.2 | Food | | |
| `Item_Turnip` | Turnip | 30 | 0.4 | Food | | 480 h (20 days), rots away |
| `Item_Cabbage` | Cabbage | 20 | 0.8 | Food | | 240 h (10 days), rots away |
| `Item_Egg` | Egg | 30 | 0.05 | Food | | 336 h (14 days), rots away |
| `Item_GoatMilk` | Goat Milk | 10 | 1.0 | Food | | 48 h, rots away |
| `Item_Bread` | Loaf of Bread | 20 | 0.5 | Food | | 96 h (4 days), rots away |
| `Item_Log` | Log | 20 | 4.0 | Material, Material.Wood | | |
| `Item_Stone` | Stone | 20 | 5.0 | Material, Material.Stone | | |
| `Item_IronOre` | Iron Ore | 20 | 3.0 | Material, Material.Metal | | |
| `Item_Herbs` | Wild Herbs | 30 | 0.1 | Material, Material.Herb | | 96 h, rots away |
| `Item_Salt` | Salt | 50 | 0.2 | Material, Material.Stone | | |
| `Item_Plank` | Plank | 40 | 1.5 | Material, Material.Wood | | |
| `Item_IronIngot` | Iron Ingot | 20 | 2.0 | Material, Material.Metal | | |
| `Item_Leather` | Leather | 20 | 1.0 | Material, Material.Animal | | |
| `Item_Arrow` | Arrow | 100 | 0.05 | Ammo | | |
| `Item_Dagger` | Dagger | 1 | 1.0 | Gear.Weapon | MainHand, Dagger | |
| `Item_Sword` | Arming Sword | 1 | 3.0 | Gear.Weapon | MainHand, Sword | |
| `Item_Axe` | Bearded Axe | 1 | 4.0 | Gear.Weapon, Tool.Woodcutting | MainHand, Axe | |
| `Item_Spear` | Boar Spear | 1 | 3.5 | Gear.Weapon | MainHand, Spear | |
| `Item_Bow` | Hunting Bow | 1 | 1.5 | Gear.Weapon | MainHand, Bow | |
| `Item_Pickaxe` | Pickaxe | 1 | 4.0 | Gear.Weapon, Tool.Mining | MainHand, Axe preset with Pierce damage and base damage 20 | |
| `Item_Staff` | Quarterstaff | 1 | 2.5 | Gear.Weapon | MainHand, Staff | |
| `Item_Robe` | Wool Robe | 1 | 1.5 | Gear.Armour | Chest, Cloth | |
| `Item_LeatherJerkin` | Leather Jerkin | 1 | 5.0 | Gear.Armour | Chest, Leather | |
| `Item_MailShirt` | Mail Shirt | 1 | 12.0 | Gear.Armour | Chest, Mail | |
| `Item_PlateCuirass` | Plate Cuirass | 1 | 18.0 | Gear.Armour | Chest, Plate | |
| `Item_PaleRoot` | Pale Root | 20 | 1.0 | Material, Material.Rootrot | | |
| `Item_GreySap` | Grey Water | 10 | 0.5 | Material, Material.Rootrot | | |
| `Item_BlightedMeat` | Grey-Veined Meat | 20 | 0.5 | Spoiled, Material.Rootrot | | |
| `Item_BlightedHide` | Grey-Veined Hide | 10 | 2.0 | Material, Material.Animal, Material.Rootrot | | |
| `Item_RootWardensTally` | Root-Warden's Tally | 1 | 0.1 | (none) | | |
| `Item_GraftingKnife` | Root-Reeve's Grafting Knife | 1 | 0.8 | Gear.Weapon | MainHand, Dagger | |
| `Item_RootHook` | Root-Cutter's Hook | 1 | 3.0 | Gear.Weapon | MainHand, Spear | |
| `Item_WarlordBanner` | The Hollow Warlord's Banner | 1 | 4.0 | Trophy | | |
| `Item_GraftHeartwood` | Graft-Knot Heartwood | 5 | 3.0 | Trophy, Material, Material.Rootrot | | |
| `Item_CompanySeal` | The Seal-Eater's Broken Seal | 1 | 0.2 | Trophy | | |
| `Item_PyreBell` | Cracked Pyre-Bell | 1 | 1.5 | Trophy | | |
| `Item_RootBoundTorc` | Root-Bound Torc | 1 | 1.0 | Trophy | | |
| `Item_Bandage` | Linen Bandage | 10 | 0.2 | Material | | |
| `Item_HealingPoultice` | Herbal Poultice | 5 | 0.4 | Material | | |
| `Item_WoodShield` | Ashwood Roundshield | 1 | 3.0 | Gear.Armour | OffHand, Cloth | |
| `Item_IronShield` | Iron-Bossed Kite Shield | 1 | 6.0 | Gear.Armour | OffHand, Mail | |
| `Item_Greataxe` | Two-Handed Greataxe | 1 | 7.0 | Gear.Weapon | MainHand, Axe preset: damage 44, reach 175, swing 1.1 s, stamina 18 | |
| `Item_WarBow` | Yew Warbow | 1 | 2.2 | Gear.Weapon | MainHand, Bow preset: damage 36, reach 4500, projectile speed 4200, ammo `Item_Arrow` | |
| `Item_SteelSword` | Tempered Bastard Sword | 1 | 3.8 | Gear.Weapon | MainHand, Sword preset: damage 34 | |
| `Item_SteelPlate` | Tempered Plate Harness | 1 | 20.0 | Gear.Armour | Chest, Plate | |

No preset item is `bTetherEligible`, none has `EquippedEffects`, and none sets `bIsConsumable` (the bandage and poultice are tagged `Item.Material`). All presets keep the default `MaxDurability` of 100. The 26 preset recipes are listed with their stations and skills on [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality#recipes).

### World-content items (`Items.json`, `ItemsExploration.json`)

`Content/DarkAge/Data/Items.json` is generated from the world pack by `scripts/data/import_world_pack.py`. `ItemsExploration.json` is written by hand (finds and keepsakes, such as `Item_OldKingsSilver` and `Item_WayfarersStaff`). Both are JSON arrays of `FDAItemDataRow`, and both are staged into packaged builds (`+DirectoriesToAlwaysStageAsUFS=(Path="DarkAge/Data")` in `DefaultGame.ini`).

On master `Items.json` holds 596 rows: 149 Weapons, 124 Tools, 123 Armour, 100 Crafted Goods and 100 Trade Goods. 30 rows spoil. `ItemsExploration.json` holds 9 rows.

| JSON key (`FDAItemDataRow`) | Becomes |
|---|---|
| `Id` | The item ID. Rows with no `Id` are dropped. |
| `Name`, `Description` | `DisplayName`, `Description`. |
| `Category` | Informational only (the pack's category). |
| `MaxStack` | `MaxStack`, at least 1. |
| `Weight` | `Weight`, at least 0. |
| `Tags` | Gameplay tag names. Unknown tags are skipped with a warning. |
| `EquipSlot` | `Equip.Slot.*` tag name. Empty = not wearable. |
| `WeaponKind` | `Unarmed` = not a weapon. Any other kind with a valid `EquipSlot` makes `bIsWeapon` true. |
| `DamageType`, `DamageScale`, `SpeedScale`, `ReachScale` | `MakeWeaponStats`: start from `FDAWeaponRules::MakePreset(WeaponKind)`, set the damage type, multiply base damage by `DamageScale` (clamped 0.25..3), multiply hit delay, swing duration and stamina cost by `SpeedScale` (clamped 0.5..2; above 1 is slower), multiply reach by `ReachScale` (clamped 0.5..2, at least 50). Retuning a weapon kind retunes every JSON item of that kind. |
| `ArmourClass` | `ArmourClass`. |
| `SpoilHours` | `SpoilsAfterWorldHours`. No `SpoilsInto` from JSON: they rot to nothing. |

An asset or a code preset with the same ID always wins over a JSON row.

### Item icons (`DAItemIcons`, `ItemIcons.json`)

`Content/DarkAge/Data/ItemIcons.json` is an `FDAItemIconTable`. The catalog calls `DAItemIcons::Apply` after loading (never on a dedicated server, which draws nothing). An icon set on an asset always wins; only empty icons are filled.

| Key | Purpose | On master |
|---|---|---|
| `TextureRoot` | Content folder holding every texture named below. | `/Game/CraftResourcesIcons/Textures` |
| `Items` | Exact item ID to texture name. Beats every rule. | 63 entries |
| `ItemSuffixRules` | `{Match, Icon}` by the end of the item ID, for goods with regional variants (`NorthernSmokedHam` ends in `SmokedHam`). First match wins. | 10 rules (`SaltCake`, `WaxBlock`, `HoneyPot`, `DriedFishBundle`, `SmokedHam`, `WoolFleece`, `FlaxBale`, `IronBar`, `TinIngot`, `AmberBeadString`) |
| `ItemTagRules` | `{Match, Icon}` by item tag; child tags match. First match wins. | 5 rules: Herb, Wood, Stone, Metal, Animal materials |
| `RecipeOutputTagRules` | For recipes whose product has no icon: by the first output's tags. | 3 rules: Gear.Weapon and Ammo (`Tex_recipes_11`), Gear.Armour (`Tex_recipes_03`) |
| `RecipeDefault` | For recipes nothing else matched. | `Tex_recipes_02` |

Lookup order for an item: exact ID, then ID suffix, then tag. For a recipe: the first output's icon if it has one, otherwise the recipe-output tag rules, otherwise `RecipeDefault`. Each texture package is checked once with `FPackageName::DoesPackageExist`; missing textures are left unset and counted in the log line `Item icons: N texture(s) not found under ...`.

The textures come from the purchased Craft Resources Icons pack, which is **not in git**. Copy its `CraftResourcesIcons` folder into `Content/CraftResourcesIcons` on each machine. Without it items show their names only. Use the `Tex_<group>_NN` textures (the `_b` ones have a painted background). Because the cooker cannot follow names written in JSON, `DefaultGame.ini` has `+DirectoriesToAlwaysCook=(Path="/Game/CraftResourcesIcons/Textures")`. The Ultimate Inventory System `T_Icon_SM_*` textures do not work as icons (inverted alpha). The pack has nothing for bread, eggs, pies or cheese, and gear, tools and household goods are not mapped yet (from the TDD).

### Players and NPCs share the same definitions

This is a project rule, not a coincidence of code:

- The NPC simulation (`DASimulation`) holds an `FDAInventory` per NPC record and calls `AddItem`, `RemoveItem`, `Exchange`, `CanCraft` and `Craft` with `UDAItemCatalogSubsystem` as the catalog. No actor is spawned.
- NPC work recipes (`UDANpcArchetype::WorkRecipes`) point at the same `DARecipe` IDs players craft. An NPC craft takes `CraftSeconds x TimeRatio x WorkTimeMultiplier` sim seconds (`FDANpcSimulation::CraftDurationSimSeconds`), so at multiplier 1 an NPC produces at the same real-world pace as a player. Like players, inputs are only taken at the end, after a fresh `Craft` call.
- NPC market accounts (`FDAInventoryMarketAccount`) wrap the NPC's own `FDAInventory` and `FDACoinPurse`, so NPCs trade the same goods under the same market rules as players.
- NPC shops sell from, and buy into, that same NPC inventory (see [NPC Shops and Haggling](NPC-Shops-and-Haggling)).
- The server simulation reads inventories without spawning actors, and no client input ever creates or moves an item.

---

## Server authority and replication

### `UDAInventoryComponent` on `ADAPlayerState`

The component lives on the player state (created in `ADAPlayerState`'s constructor as `InventoryComponent`), so it survives death and respawn; death-drop rules decide what leaves it.

- **Server only changes it.** `AddItem` and `RemoveItem` are `BlueprintAuthorityOnly` and return `NoAuthority` off the server. They are for loot, rewards and trades. There is no client entry point that creates items.
- `CommitServerInventory(const FDAInventory& Updated)` is C++ only and server only. Another server system (equipment, the bank, gathering, merchants, shops) runs the `FDAInventory` rules on a copy and commits it here as one step. It is refused (`InvalidSlot`) unless the copy has the same slot count and weight limit.
- `RestoreFromSave(SavedSlots)` is C++ only, used by `UDAPersistenceSubsystem`.

**Replication.** The authoritative `FDAInventory Inventory` is `Transient` and not replicated itself. A mirror, `FDAInventoryList ReplicatedSlots` (a `FFastArraySerializer` of `FDAInventorySlotEntry`, one entry per slot keyed by `SlotIndex`), replicates with `COND_OwnerOnly`: nobody else sees what is in a player's bags. After any successful change the server calls `SyncReplicatedSlots`, which marks only the slots that changed dirty, so only changed slots go over the wire, and broadcasts `OnSlotChanged(SlotIndex)` for each. The owning client rebuilds its copy in `HandleReplicatedEntry` and fires the same event. Entries are never removed on the server; a removed entry on a client is treated as an emptied slot.

### Client requests

Each `Request*` call sends a reliable Server RPC carrying intent only. The server re-checks everything against its own copy and the catalog; nothing the client sends describes an item.

| Client call | Server RPC | Server checks |
|---|---|---|
| `RequestMoveItem(From, To, Count)` | `ServerMoveItem` | Catalog present, then `FDAInventory::MoveItem` (slot range, count, stack sizes, swap rule). |
| `RequestDiscardFromSlot(Slot, Count)` | `ServerDiscardFromSlot` | `FDAInventory::RemoveFromSlot`. The items are destroyed. |
| `RequestCraft(RecipeId)` | `ServerRequestCraft` | Not already crafting (`Busy`); the ID is typed `DARecipe` and known (`UnknownRecipe`); `FDACraftingRules::CanCraftHere` with the player's pawn (`MissingStation`); `CanCraft` (inputs held, outputs fit). |
| `RequestUseConsumable(Slot)` | `ServerUseConsumable` | `UseConsumableOnServer`: consumable, not on cooldown, bandages not in combat. |

Refusals come back through `ClientRequestRejected(EDAInventoryResult)`, which is **unreliable** on purpose so a client spamming bad requests cannot fill its own reliable buffer from the server side. It fires `OnRequestRejected` on the owning client. Each refusal is logged at Verbose as `<owner>: rejected <what> (<reason>)`.

### Timed crafting

```mermaid
sequenceDiagram
    participant C as Owning client
    participant S as Server UDAInventoryComponent
    C->>S: ServerRequestCraft(RecipeId)
    S->>S: not Busy? recipe known? station in reach? CanCraft?
    S->>S: Seconds = CraftSeconds x skill CraftTime multiplier
    S-->>C: ClientCraftStarted(RecipeId, Seconds)
    Note over S: timer runs (inventory may change meanwhile)
    S->>S: FinishCraft: station still in reach? Craft() from scratch
    S-->>C: ClientCraftFinished(RecipeId, Result)
```

- Only one craft at a time (`ActiveRecipeId`, `IsCrafting()`).
- The craft time is decided on the server: `max(0, CraftSeconds)` multiplied by the player's `EDASkillEffect::CraftTime` multiplier for the recipe's activities (`DASkillActivities::ForRecipe`). A craft of 0 seconds finishes at once.
- `FinishCraft` re-validates from scratch: the station check runs again with the pawn's current position (walked away or died = `MissingStation`, nothing spent), and `Inventory.Craft` checks inputs and output room again.
- `OnCraftStarted(RecipeId, Seconds)` and `OnCraftFinished(RecipeId, Result)` fire on the server and the owning client (the listen-server host is not told twice). The skill component listens for successful crafts to award skill use (see [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)).
- The craft timer is cleared in `EndPlay`.

### Consumables

`UseConsumableOnServer(Slot)` (server only, also callable from Blueprint with authority) checks `FDAConsumableRules::CanConsume`, removes one unit with `RemoveFromSlot(Slot, 1)`, starts a per-kind cooldown, then applies restores and a timed buff directly to the player state's ability system. Details and preset numbers are on [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality#consumables).

---

## Data assets, settings and content

| What | Where |
|---|---|
| Item assets | `UDAItemDefinition` under `Content/DarkAge/Items/` (any folder under `/Game/DarkAge` is scanned). |
| Recipe assets | `UDARecipeDefinition` under `Content/DarkAge/Recipes/`. |
| Inventory size and weight | Blueprint defaults on `UDAInventoryComponent` (`SlotCount`, `MaxWeight`). |
| World-content items | `Content/DarkAge/Data/Items.json`, `Content/DarkAge/Data/ItemsExploration.json`. |
| Icons | `Content/DarkAge/Data/ItemIcons.json` plus the purchased pack copied to `Content/CraftResourcesIcons`. |
| Asset scanning | `[/Script/Engine.AssetManagerSettings]` in `Config/DefaultGame.ini`. |
| Perishing | Per-item `SpoilsAfterWorldHours` / `SpoilsInto`; the spoilage pass and its settings are in `DALivelihoods` (Project Settings > Game > DarkAge Livelihoods > Perishables). |

### Item tags (`DAItemTags`)

| Tag | Comment in code |
|---|---|
| `Item.Food` | Something people eat |
| `Item.Food.Meat` | Meat, raw or prepared |
| `Item.Material` | Crafting material |
| `Item.Material.Animal` | Hides, bone, sinew, antler |
| `Item.Material.Wood` | Logs and planks |
| `Item.Material.Stone` | Stone and salt |
| `Item.Material.Metal` | Ore and ingots |
| `Item.Material.Herb` | Gathered plants |
| `Item.Material.Rootrot` | Root, sap and blighted goods from the Rootrot |
| `Item.Ammo` | Used up by ranged weapons |
| `Item.Gear.Weapon` | Wielded weapon |
| `Item.Gear.Armour` | Worn armour |
| `Item.Spoiled` | Gone bad; worth little |
| `Item.Trophy` | Proof of a notable kill; one per boss |
| `Item.Tool` | Parent of tool kinds |
| `Item.Tool.Woodcutting` | Fells trees |
| `Item.Tool.Mining` | Breaks rock and ore |

The same file also declares `Damage.Type.*` (Slash, Pierce, Blunt, Arcane) and `Armour.Class.*` (Cloth, Leather, Mail, Plate).

---

## Saving

The player's bag is part of the core player record, not a separate section. `FDAPlayerSaveRecord` ([DASaveRecords.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Persistence/DASaveRecords.h)) holds `Slots` (every inventory slot in order, empty ones included) and `Coins`. Items are always stored by their stable ID.

`FDAPersistenceRules::RestoreInventory` ([DAPersistenceRules.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Persistence/DAPersistenceRules.h)) puts a saved bag back without ever dropping an item:

- Each saved slot goes back to the same index if it fits.
- Stacks above the item's current `MaxStack`, and slots beyond the current slot count, are re-added through the normal stacking rules.
- Items whose definition no longer exists are kept by ID, so restoring the asset later brings them back.
- The weight limit is not applied on restore.
- If anything still does not fit, the inventory is left unchanged and `NotEnoughSpace` is returned. The persistence subsystem then blocks that player from saving, so the save on disk is never overwritten with less.

Until a player's record is loaded, systems that move goods in or out of the bag (markets, merchants) refuse to trade (`UDAPersistenceSubsystem::IsPlayerReadyToTrade`). The player's spoil ledger is saved next to the bag as the player section `DAPerishables`. See [Server Persistence](Server-Persistence).

---

## Console and admin commands

Admin commands are typed in the `~` console as `da <command>` (see [Admin Suite and Debugging](Admin-Suite-and-Debugging)).

| Command | Aliases | Arguments | Role | Does |
|---|---|---|---|---|
| `da items` | `itemids` | `[filter]` | Moderator | Read-only list of catalog item IDs, optionally only those containing the filter. Shows up to 240. |
| `da give` | `item` | `<item id> [count] [player]` | Developer, developer builds only (`DA_WITH_DEV_CHEATS`) | Puts items in a bag. Count 1..100000. |
| `da take` | `takeitem` | `<item id> [count] [player]` | GameMaster | Removes items from a bag (refunds, exploit clean-up). Count 1..100000. |

---

## Tests

Run with the automation filter `DA.` (with the dot; plain `DA` also runs engine tests). The inventory tests need no world: definitions are transient objects served by a test catalog.

| Prefix | File | Covers |
|---|---|---|
| `DA.Gameplay.Inventory.Add.*` | [`DAInventoryTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAInventoryTests.cpp) | `StacksThenFillsEmptySlots`, `RejectsWhenNoSpace`, `RejectsBadInput`, `RespectsWeightLimit` |
| `DA.Gameplay.Inventory.Remove.ByItemAndBySlot` | same | Remove by ID and by slot |
| `DA.Gameplay.Inventory.Move.*` | same | `SplitAndMerge`, `SwapAndRejectBadRequests` |
| `DA.Gameplay.Inventory.Craft.*` | same | `ConsumesAndProduces`, `ChecksRoomForOutputs`, `RejectsBadRecipes` |
| `DA.Gameplay.Inventory.Exchange.IsAtomic` | same | A failed exchange changes nothing |
| `DA.Gameplay.Inventory.RetiredItemsCanOnlyBeRemoved` | same | Items with no definition |
| `DA.Gameplay.ItemData.*` | [`DAItemDataImportTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAItemDataImportTests.cpp) | `ParsesRowsAndBuildsDefinitions`, `ProjectItemsAreValid` (the real JSON files) |
| `DA.Gameplay.ItemIcons.*` | [`DAItemIconsTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAItemIconsTests.cpp) | `LooksUpByIdSuffixThenTag`, `FillsOnlyMissingIcons`, `ProjectTableCoversMaterialsAndRecipes` |
| `DA.Gameplay.ItemPresets.ItemsAndRecipesAreConsistent` | [`DAWeaponTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAWeaponTests.cpp) | No duplicate IDs, names set, valid stacks, weapons validate and go in the main hand, only perishables name a spoiled form, recipes reference preset items |
| `DA.Gameplay.Combat.ItemAndRecipeCatalogExpanded` | `Combat/DACombatTests.cpp` | The Tier II and healing presets exist |
| `DA.Gameplay.Persistence.*` | `DAPersistenceTests.cpp` | Saved bags restore without loss (see [Server Persistence](Server-Persistence)) |

Command line (replace the path with your own project path):

```
UnrealEditor-Cmd.exe "<your project folder>\DA.uproject" -ExecCmds="Automation RunTests DA.Gameplay.Inventory;Quit" -unattended -nopause -nullrhi -nosound -stdout
```

---

## Known gaps and open work

- `UDARecipeDefinition::RecipeTags` is commented "Not enforced yet", but the first `Station.*` tag in it **is** enforced by `FDACraftingRules`, and the other tags feed skill activities. The comment is out of date.
- No preset item is consumable, Tether eligible, or has gear stats (`EquippedEffects`). Those need assets.
- `Items.json` tags 124 items `Item.Tool` but only one carries `Item.Tool.Woodcutting` and none carries `Item.Tool.Mining`, so almost none of the world-content tools can work gathering nodes.
- Untradeable or bound items (quest items, bound gear) have no flag yet; the market TDD lists it as a follow-up.
- The icon pack has no art for bread, eggs, pies or cheese; gear, tools and household goods are not mapped.
- JSON items cannot set `SpoilsInto`, `bTetherEligible`, `EquippedEffects`, `MaxDurability` or consumable stats.
- The CHANGELOG marks several of these pieces "(unbuilt)", meaning written before a local compile; see CHANGELOG for history.

---

## Related pages

- [Equipment and Tether Slots](Equipment-and-Tether-Slots)
- [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)
- [Town Bank](Town-Bank)
- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [NPC Shops and Haggling](NPC-Shops-and-Haggling)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Server Persistence](Server-Persistence)
- [NPC Simulation](NPC-Simulation)
- [Architecture and Modules](Architecture-and-Modules)
