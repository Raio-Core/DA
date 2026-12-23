# Exploration: places to find

**State:** written, not yet compiled. Module `DAExploration`, screens in `DAUI/Journal`.

## What the player does

1. Walk near one of 53 places. The server sees it and the place is **found**: a banner, a map pin, a journal line.
2. Press E on the marker to **study** it: its lore, sometimes something small to take. Buried places need a spade or a pickaxe in the bag.
3. Some places teach a **riddle** with real directions and paces to a hidden place. Lookouts pin every open place in view, roughly.
4. Studying all of a **collection** gives a title line, a keepsake and sometimes a last riddle.

K opens the journal (Project Settings > DarkAge UI - Journal). The first person on the server to find a place is announced and remembered.

## Rules

- The server decides everything from the pawn position it simulates. A client can only say "I use this marker" (`UDAInteractionComponent`).
- Each player gets a place's finds once. Finds and the save bit change together; with full bags nothing changes and the place can be studied later.
- No coin is ever made. Old King's Silver is an item a merchant buys from its own purse.
- No finished weapons or armour are ever found: crafters make those. `plan_discoveries.py` refuses them and `DA.Exploration.ShippedPlaces` checks again.
- A player's client is sent only what that player knows: exact positions once found, rounded to 100 m from a lookout, none for a riddle.

## Changing things

| To change | Edit |
|---|---|
| Places, lore, finds, collections | `Data/World/discoveries_source.json`, then run the planner |
| Where places stand | `python3 scripts/data/plan_discoveries.py` (after the terrain, sites, water or landmarks change; `--check` to verify) |
| Keepsake items | `Content/DarkAge/Data/ItemsExploration.json` |
| Distances, digging tools, marker meshes | Project Settings > DarkAge Exploration |
| One place by hand | Put an `ADADiscoverySite` (or a Blueprint of it) in the level and pick its Site Id; it wins over the plan |

Never rename a place's `Id`: saves store it. Names and text are free to change.

Admin: `da discoveries`, `da discover <place|all>`, `da gotosite <place>`.

## Saving

Player section `DADiscoveries` and world section `DAFirstFinders`, both version 1 (`DADiscoveryPersistence.h`).

## Known gaps

- Markers are plain engine shapes until the map work dresses them.
- `Discoveries.json` ships with the client, so somebody who unpacks the game can read the hidden places. Moving hidden rows to the server only is a later step if it matters.
- Titles are shown in the banner only; there is no title system to wear them yet.
