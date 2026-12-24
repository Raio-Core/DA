# Gathering, Crafting and Quality

How raw materials come out of the land and turn into tools, food, arms and armour in DarkAge. Gathering nodes (trees, rocks, iron veins, herb patches, salt deposits) yield materials into the player's bag on the server; crafting stations (workbench, forge, tannery, hearth) gate which recipes can be made where; skills make gathering richer and crafting faster. Around that core sit consumables (food, potions, bandages), gear durability and repair, and a set of d20 rules for craft quality, monster catalysts and salvage that exist in code but are not yet wired into crafting. Everything is server-authoritative and every step is all or nothing.

Code lives in `DALivelihoods` (gathering), `DAGameplay` (crafting rules, stations, consumables, durability, catalysts, craft quality) and `DASimulation` (NPC crafting).

The rule behind it: **raw materials come from the land**, never from an NPC's stock or a client request. Gather nodes, butchery and a labourer's daily haul are the sources (from the Livelihoods TDD).

---

## How it plays

### Gathering

1. Walk up to a node. The prompt reads "{Verb} {NodeName}", for example "Fell tree", "Mine iron vein", "Pick herbs". A spent node reads "tree (spent)".
2. Press **E**. The client asks; the server checks the wielded main-hand item carries the right tool tag (an axe for trees, a pickaxe for rock, veins and salt; bare hands for herbs), that your own cooldown on that node is over, and that the node has charges left.
3. The server rolls the node's yield, adds your skill bonus, and puts it all in your bag. If it does not all fit, nothing is given and no charge is spent ("no room").
4. Each use spends one charge. A node that runs out starts to regrow on the world clock and comes back full after its regrow time.
5. Each successful use trains the matching gathering skill (Woodcutting, Mining or Herbalism). The node itself is the skill "source", so camping one rock teaches less than working a hillside.

### Crafting

1. Walk up to a crafting station and press **E**: "Use Forge" opens the crafting window for that station.
2. Pick a recipe. The window shows how many times you could make it from what you carry and why not, when you can't.
3. The server checks the station is in reach (from its own view of your body), that you hold the inputs and that the outputs will fit, then starts a timer (`CraftSeconds`, shortened by skill).
4. When the timer ends, the server checks again: still at a station of the right kind, still holding the inputs, still room. Only then are the inputs taken and the outputs given. Walk away, die, or drop an input mid-craft and nothing is spent.
5. A successful craft trains the recipe's crafting skill (Smithing, Leatherworking, Woodworking or Cooking).

### Consumables

Use a consumable from the bag: one unit is eaten or drunk, restores happen at once, food gives a 30-minute buff, and each kind (food, potion, bandage) has its own cooldown. Bandages cannot be used in combat.

---

## Rules and numbers

### Gathering node presets (`FDAGatherLogic::MakePreset`)

Source: [`DALivelihoods/Private/Gathering/DAGathering.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Private/Gathering/DAGathering.cpp). Yield entries are `item min-max`, rolled once per use; a chance is in basis points (10000 = always).

| `EDAGatherNodeKind` | Prompt | Required tool tag | Yield per use | Charges | Regrow (world hours) | Use cooldown (real s) | Skill activity |
|---|---|---|---|---|---|---|---|
| `Tree` | Fell tree | `Item.Tool.Woodcutting` | `Item_Log` 1-2 | 6 | 48 | 3.0 | `Gather.Tree` |
| `Rock` | Mine rock | `Item.Tool.Mining` | `Item_Stone` 1-2, plus `Item_IronOre` 1 at 25% (2500) | 8 | 24 | 3.0 | `Gather.Rock` |
| `IronVein` | Mine iron vein | `Item.Tool.Mining` | `Item_IronOre` 1-2 | 5 | 72 | 3.5 | `Gather.IronVein` |
| `HerbPatch` | Pick herbs | none (bare hands) | `Item_Herbs` 1-3 | 3 | 12 | 1.5 | `Gather.HerbPatch` |
| `SaltDeposit` | Mine salt deposit | `Item.Tool.Mining` | `Item_Salt` 1-2 | 6 | 48 | 3.0 | `Gather.SaltDeposit` |
| `Custom` | Gather resources | none | (none: set `CustomRules`) | 5 | 12 | 2.5 | `Gather.Custom` |

`FDAGatherNodeRules` struct defaults (used by `Custom` and as the base): `Charges = 5`, `RegrowWorldHours = 12`, `UseCooldownSeconds = 2.5`. Coin in a yield table is ignored: "nature does not pay".

Tool items among the code presets: `Item_Axe` carries `Item.Tool.Woodcutting`; `Item_Pickaxe` carries `Item.Tool.Mining`. The tool must be the **wielded** item (`UDAEquipmentComponent::GetWieldedWeaponItem`), which includes a Tether tool standing in for an empty main hand.

World time runs at the simulation's time ratio: `TimeRatio=4.0` in `Config/DefaultGame.ini` (4 sim seconds per real second, a world day is six real hours). So a tree's 48 world hours is 12 real hours.

### Gathering checks (`FDAGatherLogic::Check`)

In order, the first failure wins:

| Check | `EDAGatherCheck` | Reported to the player as (`EDAInteractResult`) |
|---|---|---|
| Charges left > 0 | `Depleted` | `NotAvailable` |
| Tool in hand (`HasTool`: no tool needed, or the wielded item has the tag) | `MissingTool` | `MissingRequirement` |
| Seconds since this player's last use >= `UseCooldownSeconds` | `TooSoon` | `TooFrequent` |
| Yield fits the bag (checked after the roll) | | `NoRoom` |

### Skill bonus on yield

The yield bonus is the player's `EDASkillEffect::GatherYield` for the node's activity. Gathering skills (`Skill_Woodcutting`, `Skill_Mining`, `Skill_Herbalism`) have `GatherYield` +1.0 at max level, growing linearly from 0 at level 1 to the full value at level 100 (`FDASkillLogic::EffectAtLevel`).

`FDASkillLogic::ScaleYield(Count, Bonus, Roll01)`: `Count + floor(Count x Bonus) + (Roll01 < fractional part ? 1 : 0)`, with `Bonus` capped at 10. Skill only ever adds to a yield. Example: 2 logs at level 50 (bonus about 0.495) gives 2 + 0 + 1 extra with chance 0.99.

The yield seed mixes the node's name hash, its use count and the frame counter, and the bonus roll is seeded from the same value, so a disputed roll can be replayed from logs.

### Gathering skill activities (from `DASkillPresets`)

| Skill | Activity | XP per use | Challenge |
|---|---|---|---|
| `Skill_Woodcutting` | `Gather.Tree` | 80 | 10 |
| `Skill_Mining` | `Gather.Rock` | 80 | 10 |
| `Skill_Mining` | `Gather.SaltDeposit` | 90 | 20 |
| `Skill_Mining` | `Gather.IronVein` | 110 | 35 |
| `Skill_Mining` | `Check.Dowse` | 40 | (server works it out) |
| `Skill_Herbalism` | `Gather.HerbPatch` | 80 | 10 |
| `Skill_Herbalism` | `Check.Medicine` | 40 | (server works it out) |

### Crafting stations

`ADACraftingStation` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Crafting/DACraftingStation.h)):

| Property | Default | Meaning |
|---|---|---|
| `StationTag` | `Station.Workbench` | What kind of station this is (`Categories = "Station"`). |
| `DisplayName` | empty | Prompt and window title. Empty uses the last part of the tag ("Forge"). |
| `InteractionRange` | 250 cm (min 50) | How close the prompt appears. |
| `ServerCraftRange` | 450 cm (min 50) | How close the server requires the body to stay, at the start and end of a craft. A little above `InteractionRange`. |
| `Mesh` | engine cube | A placeholder `/Engine/BasicShapes/Cube` so a freshly placed or spawned station is visible and the interaction trace can find it. Give a Blueprint a real mesh from the purchased packs. |

Station tags (`DACraftingTags`):

| Tag | Comment in code |
|---|---|
| `Station` | Parent of every crafting station kind |
| `Station.Workbench` | Sawing, fletching, bows, spears, staves, leatherwork |
| `Station.Forge` | Smelting and smithing: ingots, blades, tools, mail and plate |
| `Station.Tannery` | Turning hides into leather |
| `Station.Hearth` | Cooking: a campfire or a kitchen hearth |

A child tag serves its parent: a station tagged `Station.Forge.Master` serves `Station.Forge` recipes (`FDACraftingRules::StationServes`: no requirement = always; otherwise the station's tag must match the required tag).

**Which station a recipe needs** (`FDACraftingRules::GetRequiredStation`): the first tag in the recipe's `RecipeTags` that is a child of `Station`; otherwise the built-in starter mapping for code preset recipes (`GetPresetStation`); otherwise none, which means "made by hand anywhere". An asset recipe with its own `Station.*` tag always wins.

**Is a station in reach** (`FindStationInReach`): the nearest `ADACraftingStation` in the body's world that serves the requirement and is within its own `ServerCraftRange`. Stations are few and this runs twice per craft, so it iterates actors instead of keeping a registry. A missing body (dead, not spawned) can only make hand recipes (`CanCraftHere`).

### Recipes

The 26 code preset recipes ([`DAItemPresets.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Items/DAItemPresets.cpp)), their stations ([`DACraftingStation.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Crafting/DACraftingStation.cpp), `GetPresetStation`) and the skill each trains ([`DASkillPresets.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Skills/DASkillPresets.cpp)):

| Recipe ID | Name | Inputs | Outputs | Seconds | Station | Skill |
|---|---|---|---|---|---|---|
| `Recipe_CookMeat` | Roast Meat | 1 Raw Meat | 1 Roast Meat | 4 | Hearth | Cooking |
| `Recipe_SaltMeat` | Salt Meat | 2 Raw Meat, 1 Salt | 2 Salt Meat | 6 | none (by hand) | Cooking |
| `Recipe_BakeBread` | Bake Bread | 3 Grain | 2 Bread | 5 | Hearth | Cooking |
| `Recipe_Bandage` | Roll Linen Bandages | 2 Wild Herbs | 2 Linen Bandage | 3 | Hearth | Cooking |
| `Recipe_HealingPoultice` | Steep Herbal Poultice | 3 Wild Herbs, 1 Grey Water | 1 Herbal Poultice | 6 | Hearth | Cooking |
| `Recipe_TanHide` | Tan Hides | 2 Hide | 1 Leather | 10 | Tannery | Leatherworking |
| `Recipe_TanBlightedHide` | Salt and Tan Grey-Veined Hides | 3 Grey-Veined Hide, 1 Salt | 1 Leather | 14 | Tannery | Leatherworking |
| `Recipe_LeatherJerkin` | Stitch Leather Jerkin | 4 Leather, 2 Sinew | 1 Leather Jerkin | 15 | Workbench | Leatherworking |
| `Recipe_SawPlanks` | Saw Planks | 1 Log | 2 Plank | 5 | Workbench | Woodworking |
| `Recipe_FletchArrows` | Fletch Arrows | 1 Plank, 1 Bone | 10 Arrow | 5 | Workbench | Woodworking |
| `Recipe_Spear` | Make Boar Spear | 1 Iron Ingot, 2 Plank | 1 Boar Spear | 12 | Workbench | Woodworking |
| `Recipe_Bow` | Make Hunting Bow | 2 Plank, 2 Sinew | 1 Hunting Bow | 12 | Workbench | Woodworking |
| `Recipe_WarBow` | Tiller Yew Warbow | 3 Plank, 3 Sinew | 1 Yew Warbow | 18 | Workbench | Woodworking |
| `Recipe_WoodShield` | Join Ashwood Roundshield | 3 Plank, 1 Iron Ingot | 1 Ashwood Roundshield | 12 | Workbench | Woodworking |
| `Recipe_Staff` | Make Quarterstaff | 2 Plank, 1 Antler | 1 Quarterstaff | 8 | Workbench | Woodworking |
| `Recipe_SmeltIron` | Smelt Iron | 2 Iron Ore | 1 Iron Ingot | 8 | Forge | Smithing |
| `Recipe_Dagger` | Forge Dagger | 1 Iron Ingot, 1 Leather | 1 Dagger | 10 | Forge | Smithing |
| `Recipe_Sword` | Forge Arming Sword | 3 Iron Ingot, 1 Leather | 1 Arming Sword | 20 | Forge | Smithing |
| `Recipe_Axe` | Forge Bearded Axe | 2 Iron Ingot, 1 Plank | 1 Bearded Axe | 15 | Forge | Smithing |
| `Recipe_Pickaxe` | Forge Pickaxe | 2 Iron Ingot, 1 Plank | 1 Pickaxe | 15 | Forge | Smithing |
| `Recipe_MailShirt` | Link Mail Shirt | 6 Iron Ingot, 1 Leather | 1 Mail Shirt | 30 | Forge | Smithing |
| `Recipe_PlateCuirass` | Forge Plate Cuirass | 10 Iron Ingot, 2 Leather | 1 Plate Cuirass | 45 | Forge | Smithing |
| `Recipe_IronShield` | Forge Iron-Bossed Shield | 4 Iron Ingot, 2 Plank | 1 Iron-Bossed Kite Shield | 22 | Forge | Smithing |
| `Recipe_Greataxe` | Forge Two-Handed Greataxe | 5 Iron Ingot, 2 Plank | 1 Two-Handed Greataxe | 25 | Forge | Smithing |
| `Recipe_SteelSword` | Forge Tempered Bastard Sword | 6 Iron Ingot, 2 Leather | 1 Tempered Bastard Sword | 28 | Forge | Smithing |
| `Recipe_SteelPlate` | Forge Tempered Plate Harness | 14 Iron Ingot, 3 Leather | 1 Tempered Plate Harness | 55 | Forge | Smithing |

Recipe presets set no `RecipeTags`; stations come from the starter mapping. Tests check that every preset recipe either has a station or is hand-made on purpose (only `Recipe_SaltMeat`), and that every preset recipe is trained by a skill. The Rootrot items and the grey-veined hide tanning recipe are checked by `DA.Encounters.Lore.RootrotItemsAndRecipe`.

### Craft time and craft skill

| Rule | Value | Where |
|---|---|---|
| Player craft time | `max(0, CraftSeconds) x CraftTime multiplier` | `UDAInventoryComponent::ServerRequestCraft` |
| `CraftTime` multiplier | `max(0.1, 1 + effect)`; the four crafting skills have `CraftTime` -0.4 at max level, so a level-100 crafter takes 60% of the time | `FDASkillLogic::MultiplierForUse`, `DASkillPresets` |
| Skill levels | 1..100 (`MaxLevel = 100`); effects grow linearly from 0 at level 1 | `DASkillTypes.h` |
| XP per craft use | 100 per recipe activity (`Recipe.<RecipeId>`) | `DASkillPresets` `Crafting(...)` |
| Craft challenge | `CraftSeconds x ChallengePerCraftSecond` (default 2.0) | `UDASkillComponent::HandleCraftFinished`, `FDASkillRules` |
| Craft weight (uses counted) | `max(1, CraftSeconds / CraftSecondsPerUse)` (default 5.0) | same |
| Source key | none: the fatigue rule already slows grinding one recipe | same |

Skill activities for a recipe (`DASkillActivities::ForRecipe`) are `Recipe.<RecipeId>` followed by the name of every tag in `RecipeTags`, so a skill can train on a tag such as `Craft.Smithing`. Skills themselves are covered on the skills page.

### Settlement kit

The world populator (`UDAWorldPopulatorSubsystem::SpawnSettlementKit`, module `DA`) gives every city, hold, town and village site from the world data a starter set, offset from the site centre (cm):

| Actor | Offset (X, Y) |
|---|---|
| `ADARespawnShrine` | (0, 0) |
| `ADABankVault` | (0, -350) |
| Workbench station | (400, 0) |
| Forge station | (-400, 0) |
| Tannery station | (0, 400) |
| Hearth station | (250, 250) |
| Tree node | (1400, 600) |
| Rock node | (-1400, 600) |
| Iron vein node | (600, -1400) |
| Herb patch node | (-600, -1400) |
| `ADAMerchant` | (-250, -250) |

No salt deposit is spawned by the kit; place one by hand.

---

## Consumables

`FDAConsumableStats` on the item ([DAConsumableTypes.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAConsumableTypes.h)), used when `bIsConsumable` is true.

| Field | Default | Meaning |
|---|---|---|
| `Kind` | `None` | `Food`, `Potion` or `Bandage`. `None` = not consumable. |
| `RestoreHealth`, `RestoreStamina`, `RestoreMana` | 0 | Instant restore, capped at the max. |
| `BonusMaxHealth`, `BonusMaxStamina`, `BonusStaminaRegenRate` | 0 | Timed additive buff. |
| `BuffDurationSeconds` | 0 | Buff length. 0 = instant only. |
| `CooldownSeconds` | 1.5 | Per-kind cooldown before another consumable of the same kind. |

`FDAConsumableStats::MakePreset(Kind)` starting points:

| Kind | Restore HP | Restore stamina | Buff | Duration | Cooldown |
|---|---|---|---|---|---|
| Food | 15 | 25 | +25 MaxHealth, +20 MaxStamina, +4 StaminaRegenRate | 1800 s | 2 s |
| Potion | 45 | 0 | none | | 15 s |
| Bandage | 35 | 0 | none | | 10 s |

Rules (`FDAConsumableRules::CanConsume`): not consumable or `Kind == None` -> `NotConsumable`; a bandage while the player has `State.InCombat` -> `BlockedInCombat`; before the kind's cooldown ends -> `OnCooldown`. On success (`UDAInventoryComponent::UseConsumableOnServer`) one unit is removed, the cooldown starts, restores are applied as base values capped at the current max, and if the item has a buff duration and any bonus, a transient `HasDuration` gameplay effect with additive modifiers is applied. Only one **food** buff is kept: a new food replaces the old food buff.

### Bandaging ability

Separate from bag consumables, `UDAGA_Heal` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Abilities/DAGA_Heal.h)) is an out-of-combat bandage/remedy heal over time. Tuning from `UDACombatTuningDataAsset`: `BandageTotalHeal` 45, `BandageDurationSeconds` 4.5, `BandageTickIntervalSeconds` 0.5, `BandageOutOfCombatDelaySeconds` 4.0. With `FDAWorldDiceRules::bBandageRolls` on (default), the total heal rolls a d20 on `Skill_Herbalism` against `BandageDC` 8: full healing when met, half when missed, 1.5x on a natural 20, none on a natural 1. One roll counts for `BandageRollSeconds` (20 s) so stopping and starting again cannot throw a bad roll away. Each try records a `Check.Medicine` skill use. Taking damage or entering combat interrupts the channel. The ability does not consume an `Item_Bandage`.

---

## Durability and repair

Pure rules in `FDADurabilityRules` ([DADurability.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DADurability.h)), applied per equipment slot by `UDAEquipmentComponent`.

| Condition (`EDADurabilityCondition`) | Durability share | Effectiveness multiplier |
|---|---|---|
| `Pristine` | 75% to 100% (or `Max <= 0`) | 1.00 |
| `Worn` | 35% to 74% | 0.90 |
| `Damaged` | 1% to 34% | 0.70 |
| `Broken` | 0 | 0.25 until repaired |

| Function | Rule |
|---|---|
| `ApplyWear(Current, Max, Amount)` | `clamp(Current - Amount, 0, Max)`; no change for `Max <= 0` or `Amount <= 0`. |
| `ApplyRepair(Current, Max, Amount)` | `clamp(Current + Amount, 0, Max)`. |
| `ComputeRepairCost(Current, Max, CostPerPoint = 2)` | `missing points x CostPerPoint`; 0 when `Max <= 0` or `CostPerPoint <= 0`. |

On the component:

- `SlotDurabilities` (owner-only replicated) holds current durability per gear slot. When a slot's item changes, its durability is set to the new item's `MaxDurability` (100 by default), or 0 for an empty slot.
- `GetSlotDurability`, `GetSlotMaxDurability`, `GetSlotCondition`, `GetSlotEffectiveness` read it.
- `ApplySlotWear(EquipSlot, Amount = 1)` (server) wears a slot down.
- `ServerRepairSlot(EquipSlot, Wallet, CostPerPoint = 2)` (server) repairs to full, paying `ComputeRepairCost` from the wallet; fails without a wallet that can pay. The coin is removed from the game (a coin sink).
- `RequestRepairSlot(EquipSlot)` is a client-callable Server RPC that repairs with the player's own wallet at 2 coin per point, anywhere (no smith or station needed).

---

## Craft quality, catalysts and salvage (in code, not wired)

These are pure, seeded d20 rules with tests, but **no crafting, loot or forge code calls them yet**. A craft today always produces the plain output item.

### Craft quality (`FDAFableRenownAndCraftLogic::RollCraftQuality`)

Source: [`World/DAFableRenownAndCraftQuality.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/World/DAFableRenownAndCraftQuality.h). One d20 + `CrafterSkillMod` against `RecipeDC` (at least 1). A natural 20 always succeeds and is critical; a natural 1 always fails (`UDADiceSubsystem::RollD20`).

| Result | Tier (`EDACraftQualityTier`) | `StatAndValueMultiplier` | `MakersStamp` |
|---|---|---|---|
| Natural 20, or total >= DC + 10 | `Masterwork` | 1.25 | "Masterwork by {name}" |
| Total >= DC + 5 | `Fine` | 1.12 | "Fine ({name})" |
| Success | `Standard` | 1.00 | "{name}" |
| Failure | `Crude` | 0.85 | "{name}" |

`UDAFableRenownSubsystem::ServerRollCraftQuality` (server-only world subsystem) wraps it with a stream seeded from a counter and the frame number. The same file holds the Fable-style renown record (`FDAFableReputation`: Morality -100..100, Renown 0..1000, earned titles such as "Master of the Anvil" at renown 150 with the `MasterCrafter` deed) and a merchant price multiplier; nothing calls `ServerRecordDeed` or `GetMerchantPriceMultiplier` yet, and reputations are not saved.

### Monster catalysts (`FDACatalystAndSalvageLogic`)

Source: [`Crafting/DACatalystAndSalvage.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Crafting/DACatalystAndSalvage.h). Rare monster parts, Rootrot cores or relic shards that temper player-forged gear, intended to replace finished-gear drops.

| Source (`EDACatalystSourceKind`) | Default catalyst ID | Trait |
|---|---|---|
| `BeastTrophy` | `cat_dire_tendon` | `Trait_KeenEdge` |
| `RootrotCore` | `cat_graft_heartwood` | `Trait_Blightbane` |
| `OutlawSalvage` | `cat_tempered_scrap` | `Trait_StoutRivets` |
| `BarrowRelicShard` | `cat_barrow_alloy` | `Trait_AncientWard` |

- `RollMonsterCatalystDrop(SourceKind, EnemyTier, HunterSkillMod, HunterName, Stream, Out)`: tier clamped 1..5; d20 + skill vs DC `10 + tier`. On success, `QualityBonus = clamp(tier + clamp((total - DC) / 4, 0, 3) - (critical ? 0 : 1), 1, 6)` and the hunter's name is recorded.
- `CraftWithCatalyst(CrafterSkillMod, Catalyst, RecipeDC, CrafterName, Stream)`: d20 + skill + `QualityBonus` (0..6) vs `max(1, RecipeDC)`. Masterwork on a natural 20 or total >= DC + 10. The trait applies on success. Provenance: "Forged by {smith} with trophy from {hunter}" ("Unknown Smith" / "Unknown Hunter" when empty).
- `SalvageBrokenGear(RawMaterialId, BaseScrapCount, SmelterSkillMod, Stream)`: d20 + skill vs DC 12. Success yields `BaseScrapCount + 1` (+2 on a natural 20); failure yields `max(1, BaseScrapCount / 2)`.

---

## How it works

| Type | Module / file | Role |
|---|---|---|
| `ADAGatherNode` | [`DALivelihoods/Public/Gathering/DAGatherNode.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Gathering/DAGatherNode.h) | Placeable node actor: `IDAInteractable` (prompt), `IDAServerInteractable` (server use), `IDADowsable`. |
| `FDAGatherNodeRules`, `FDAGatherNodeState`, `FDAGatherLogic` | [`DALivelihoods/Public/Gathering/DAGathering.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Gathering/DAGathering.h) | Tuning, server state and pure rules. |
| `ADACraftingStation`, `FDACraftingRules` | [`DAGameplay/Public/Crafting/DACraftingStation.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Crafting/DACraftingStation.h) | Stateless station actor plus the station rules. The station runs no crafts. |
| `DACraftingTags` | [`DAGameplay/Public/Crafting/DACraftingTags.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Crafting/DACraftingTags.h) | `Station.*` tags. |
| `UDAInventoryComponent` | [`DAGameplay/Public/Items/DAInventoryComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAInventoryComponent.h) | `RequestCraft`, the craft timer, consumables. |
| `FDAConsumableStats`, `FDAConsumableRules` | `DAGameplay/Public/Items/DAConsumableTypes.h` | Consumable data and checks. |
| `FDADurabilityRules` | `DAGameplay/Public/Items/DADurability.h` | Durability maths. |
| `FDAFableRenownAndCraftLogic`, `UDAFableRenownSubsystem` | `DAGameplay/Public/World/` | Craft quality and renown (not wired). |
| `FDACatalystAndSalvageLogic` | `DAGameplay/Public/Crafting/DACatalystAndSalvage.h` | Catalysts and salvage (not wired). |
| `DASkillActivities` | `DAGameplay/Public/Skills/DASkillActivities.h` | Activity names: `Recipe.<id>`, `Gather.<kind>`. |

### Gathering on the server (`ADAGatherNode::ServerInteract`)

```mermaid
flowchart TD
    A[Player presses E on node] --> B[UDAInteractionComponent::RequestInteract]
    B --> C[Server: alive, range, rate checked by interaction component]
    C --> D[ServerInteract: Refresh regrowth on world clock]
    D --> E{Check: charges, tool, cooldown}
    E -- fail --> F[NotAvailable / MissingRequirement / TooFrequent]
    E -- ok --> G[Roll yield table, seeded]
    G --> H[ScaleYield by GatherYield skill effect]
    H --> I{Exchange into bag copy and CommitServerInventory}
    I -- no room --> J[NoRoom, no charge spent]
    I -- ok --> K[Consume a charge, record last use, ServerRecordUse skill, replicate charges]
```

- On `BeginPlay` (server) the node validates its rules (warning on a bad rule: empty yield, a yield entry with no item or count, or charges below 1), fills up, and starts a 15-second repeating regrowth check with a random first delay so nodes don't all tick together.
- `ReplicatedCharges` replicates to everyone (for the prompt). `Kind` replicates once (`COND_InitialOnly`) so a node spawned at runtime reads right on clients. Net update frequency is 1 Hz.
- `OnChargesChanged(ChargesLeft)` is a `BlueprintImplementableEvent` for cosmetics (swap to a stump, play a falling-tree effect).
- The per-player cooldown map (`LastUseByPlayer`) is keyed by player state and is in memory only.
- Placeholder mesh: `/Engine/BasicShapes/Cone`, so a runtime node is visible and traceable.
- `bCustomRules` switches from the preset for `Kind` to `CustomRules`.
- Dowsing: `CanBeDowsed()` is true only for `IronVein` and `SaltDeposit` with charges left and `bCanBeDowsed` on (default true). Dowsing itself (`/dowse`, range 15000 cm, DC 8 near to 18 far, up to 3 finds, 20 s cooldown) is tuned in `FDAWorldDiceRules`.

### NPC crafting

NPCs craft from the same recipes in the server simulation, with no station check. `FDANpcSimulation::ChooseAction` picks the first `WorkRecipes` entry the NPC can craft (`CanCraft`), works for `CraftSeconds x TimeRatio x WorkTimeMultiplier` sim seconds, then calls `Craft` with a fresh check, all or nothing. With nothing to craft during shift hours, NPCs work their trade in blocks and make nothing. Preset crafters: carpenter (`Recipe_SawPlanks`, `Recipe_FletchArrows`), smith (`Recipe_SmeltIron`, `Recipe_Pickaxe`, `Recipe_Dagger`, `Recipe_Axe`, `Recipe_Spear`, `Recipe_Sword`), tanner (`Recipe_TanHide`, `Recipe_LeatherJerkin`), cook (`Recipe_CookMeat`, `Recipe_SaltMeat`, `Recipe_BakeBread`). See [NPC Simulation](NPC-Simulation).

---

## Server authority and replication

- Gathering: the client sends only "interact with this actor". The server picks the yield from the node's own rules, checks the tool from its own view of the player's equipment, and moves items with `CommitServerInventory`. Only the charge count replicates.
- Crafting: the client sends a recipe ID only (`RequestCraft(FPrimaryAssetId)`); the server checks type, recipe, station (from the pawn it knows), inputs and room, decides the time, and re-checks everything when the timer fires. See [Items, Recipes and Inventory](Items-Recipes-and-Inventory#timed-crafting).
- Stations replicate (so a runtime-spawned Blueprint exists on clients) with `NetDormancy = DORM_Initial`, since nothing changes after spawn. The station opens the window client-side through `FDALoopClientEvents::OnOpenStation`; it holds no state and runs no crafts.
- Consumables: `RequestUseConsumable(Slot)` carries a slot index; everything else is decided on the server.
- Repair: `RequestRepairSlot(EquipSlot)` carries a slot index; the cost is computed on the server.

---

## Data assets, settings and content

| What | Where |
|---|---|
| Node tuning | Per placed node: `Kind`, or `bCustomRules` + `CustomRules`. |
| Station kind | Per placed station: `StationTag`, `DisplayName`, ranges. |
| Recipe station | `Station.*` tag in the recipe asset's `RecipeTags`. |
| Craft skill numbers | `FDASkillRules::ChallengePerCraftSecond` (2.0), `CraftSecondsPerUse` (5.0) in skill settings. |
| Bandaging and dowsing | Project Settings > Game > DarkAge World Dice (`FDAWorldDiceRules`), saved in `Config/DefaultGame.ini`. |
| Bandage heal amounts | `UDACombatTuningDataAsset`. |
| Consumable stats | `bIsConsumable` + `Consumable` on item assets. |
| Durability | `MaxDurability` on item assets. |
| World time ratio | `TimeRatio` under `[/Script/DASimulation.DASimulationSettings]`. |

---

## Saving

- Gathering node charges, regrowth times and per-player cooldowns are **not saved**; a restarted server starts every node full.
- Crafting has nothing to save: a craft in progress is lost on restart with nothing spent (inputs are only taken at the end).
- Consumable cooldowns and the active food buff handle are in memory only.
- Slot durabilities are not saved (equipment itself is not saved yet; see [Equipment and Tether Slots](Equipment-and-Tether-Slots#saving)).
- Item spoilage is saved: `DAPerishables` (player section) and `DANpcPerishables` (world section).

---

## Console and admin commands

| Command | Does |
|---|---|
| `da give <item id> [count] [player]` | Developer builds: put materials, tools or consumables in a bag for testing. |
| `da items [filter]` | List item IDs, for example `da items Ore`. |
| `da skip <length>` | Advance world time (regrowth, spoilage); see [Admin Suite and Debugging](Admin-Suite-and-Debugging). |
| `da.DnDRolls 0/1` | Console variable toggling d20 rolls at runtime (`UDADiceSubsystem`). |

---

## Tests

| Prefix | File | Covers |
|---|---|---|
| `DA.Livelihoods.Gathering.*` | [`DAGatheringTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Private/Tests/DAGatheringTests.cpp) | `PresetsValidAndYieldKnownItems`, `RightToolForTheJob`, `ChargesCooldownAndRegrowth` |
| `DA.Gameplay.Loop.Crafting.StationRules` | [`DACraftingStationTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DACraftingStationTests.cpp) | Station serving, preset mapping (salting by hand), every preset recipe has a station or is hand-made on purpose, own tag wins, no body = hand recipes only. |
| `DA.Gameplay.Skills.Wiring.EveryPresetRecipeHasASkill` | [`DASkillWiringTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DASkillWiringTests.cpp) | Each preset recipe trains a skill. |
| `DA.Gameplay.Inventory.Craft.*` | `DAInventoryTests.cpp` | Craft consumes and produces, checks output room, rejects bad recipes. |
| `DA.Gameplay.Items.Consumables.RulesAndCooldowns` | [`DAConsumableTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAConsumableTests.cpp) | Consumable checks and cooldowns. |
| `DA.Gameplay.Items.Durability.*` | [`DADurabilityTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DADurabilityTests.cpp) | `WearAndEffectiveness`, `RepairAndCoinCost` |
| `DA.Gameplay.Crafting.D20CraftQuality` | [`DAFableRenownAndCraftQualityTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAFableRenownAndCraftQualityTests.cpp) | Quality tiers. Same file: `DA.Gameplay.World.FableRenownAndTitles`. |
| `DA.Gameplay.Crafting.MonsterCatalysts`, `DA.Gameplay.Crafting.OutlawSalvage` | [`DACatalystAndSalvageTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DACatalystAndSalvageTests.cpp) | Catalyst drops and crafts, salvage yields. |
| `DA.Simulation.Work.*` | DASimulation tests | `CraftsFromSharedRecipes`, `CraftRechecksInputsAtTheEnd`, `ShiftWorkWithNothingToCraft` |
| `DA.UI.Loop.RecipeRow` | DAUI tests | Crafting window row logic. |

---

## Known gaps and open work

- **Craft quality, catalysts and salvage are not wired in.** Crafted items have no quality, maker's mark, trait or provenance; no enemy drops catalysts; nothing salvages gear. Items have no per-instance data to hold a quality yet (inventory slots are just ID and count).
- **Durability never wears down in play.** Nothing calls `ApplySlotWear`, and `GetSlotEffectiveness` is not read by combat. Repair works and costs coin, from anywhere, without a smith.
- Durability resets to full whenever an item goes into a gear slot.
- No code preset is consumable, so food, potions and bandages in the bag do nothing until an asset sets `bIsConsumable`. The bandage ability (`UDAGA_Heal`) heals without spending an `Item_Bandage`.
- NPC crafting ignores stations.
- Gathering node state is not saved.
- Almost no world-content tools (`Items.json`) carry `Item.Tool.Woodcutting` or `Item.Tool.Mining`, so only the axe and pickaxe presets gather.
- The settlement kit spawns no salt deposit.

---

## Related pages

- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Equipment and Tether Slots](Equipment-and-Tether-Slots)
- [NPC Shops and Haggling](NPC-Shops-and-Haggling) (haggling and other d20 world checks)
- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [First Playable Loop](First-Playable-Loop)
- [NPC Simulation](NPC-Simulation)
