# 17 · Crafting Screen

[TDD Overview](00-Overview.md) · [Items and Inventory](06-Items-and-Inventory.md) · [Skills](14-Skills.md) · [First Playable Loop](14-First-Playable-Loop.md)

Press **E** at a workstation. The window lists what that station makes on the left. On the right is the chosen recipe:
what it makes, materials held against needed, the skill and level, the time, the chance of each quality tier, and **Craft**.

| Station | Tag | Makes |
|---|---|---|
| Smith's Forge | `Station.Forge` | ingots, blades, tools, mail and plate |
| Tanner's Yard | `Station.Tannery` | leather |
| Carpenter's Workbench | `Station.Workbench` | planks, bows, shields, spears, stitched leather |
| Alchemist's Table | `Station.Alchemy` (new) | poultices, salves, draughts (moved from the hearth) |
| Hearth | `Station.Hearth` | food and bandages |

The world populator puts one of each in every settlement it fills. **A level with hand-placed stations needs an
alchemist's table placed**, or its players can't make remedies.

## What designers can change

**Project Settings > Game > DarkAge Crafting** (rules; server and clients must ship the same values)
- *Stations*: name, description, extra recipes a kind of station can make, whether it also lists by-hand recipes. A child
  tag such as `Station.Forge.Master` uses its parent's entry unless it has its own.
- *Recipes*: one row per recipe to switch it off, move it to another station, change its skill gate or its difficulty,
  without making an asset. A row wins over the recipe asset, which wins over the code presets.
- *Enforce Skill Gates*: off lets anyone make anything.
- *Quality*: every number below.

**On assets and actors:** `UDARecipeDefinition` has inputs, outputs, time, station tag, skill gate and `QualityDifficulty`.
A placed `ADACraftingStation` has its tag, name, ranges and `QualityBonus`.

**Project Settings > Game > DarkAge UI**: *Crafting* has the default filter, how many levels ahead to show, the sort
order, window and icon sizes. *Trading* has the icon size in market, merchant and loot rows.

## Quality

Gear rolls one d20 when it is finished. All numbers are proposals.

- Difficulty = 8 + required level x 0.1 + craft seconds x 0.05, from 1 to 30.
- Bonus = effective skill level x 0.1 + the station's bonus.
- Below the difficulty is crude, at it is sound, 5 over is fine, 10 over is a masterwork. A natural 20 is always a
  masterwork and a natural 1 always crude. A crude roll never loses the materials.

`FDACraftQuality::TierFor` decides both the server's roll and the odds on screen, so they can't disagree. The server
rolls in `UDAInventoryComponent::FinishCraft`, before the craft's own skill gain, and tells the crafter through
`OnCraftQualityRolled`.

**The tier isn't kept on the item yet.** Inventory slots hold an item ID and a count, so a masterwork sword is the same
sword. Maker's marks (PR 69) are where it will be stored: stamp from the roll in `FinishCraft`.

## Authority

The screen reads replicated state and sends only `RequestCraft` with a recipe ID. The server checks again that the
recipe is enabled, the station is in reach, the skill is high enough, and the materials and room are there.

## Tests

`DA.Gameplay.Crafting.Quality`, `DA.Gameplay.Loop.Crafting`, `DA.UI.Crafting`.

## Check in play

1. As a client on a dedicated server, each station in a settlement opens with its own name and recipes. Before this
   change clients saw every spawned station as a workbench, because the tag wasn't replicated.
2. Filters switch the list, and the list keeps the chosen recipe while materials change.
3. A gear craft shows its roll in the feed and under the list.
4. Icons show in the crafting list, market, merchant and loot rows with the icon pack copied in, and names alone without it.

## Not done

- Quality on the item, and any effect on its stats or price (PR 69 first).
- Catalysts (`FDACatalystAndSalvageLogic`) as an extra slot on this screen.
- Making several in a row with one press.
- Icons for gear and tools: the table has none yet, so those recipes show a recipe page.
