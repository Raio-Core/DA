# 13 — World Content Import (UNBUILT)

The world content pack (Dec 17 2026) is imported as data. Source: `Data/WorldPack/source/*.csv`. Converter:
`python3 scripts/data/import_world_pack.py [--sites <sundered_reach_sites.json>]`, deterministic; edit the CSVs or the
tables at the top of the script and re-run. Lore and the full pack text are in `Docs/Lore/` (not code).

## Approved names (Raioix, Dec 17 2026)
World: the Sundered Reach (byname for the settled heartland: the Broken Hundreds), continent Vesterholm. Blight: the Rootrot.
Faction IDs are unchanged so saves, war map and standing keep working; only display names changed.

| ID | Display name | Title word |
|---|---|---|
| Faction_EmberCrown | the Hearthcrown | Hearthcrown |
| Faction_Wyrdkin | the Barrow Clans | Barrow |
| Faction_GreyCloister | the Order of the Ashen Bell | Ashen Bell |
| Faction_SteppeHosts | the Saltgrass Hosts | Saltgrass |
| Faction_FreeCompanies | the Coinsworn Companies | Coinsworn |
| Faction_Netwardens (new) | the Netwardens | Netwarden |
| Faction_IronholdClans (new) | the Ironhold Clans | Ironhold |
| Faction_Rootwise (new) | the Rootwise | Rootwise |
| Faction_LastWard (new) | the Last Ward | Last Ward |
| Faction_Wellkeepers (new) | the Wellkeepers | Wellkeeper |

The five new factions have archetype presets (so settlements can seed them) and names, but no wars: `+FactionWars` is
unchanged until Raioix settles relations. The Coinsworn Companies stay neutral by design.

## Runtime files (`Content/DarkAge/Data`, staged in packaged builds via DefaultGame.ini)
| File | Read by | State |
|---|---|---|
| Naming.json | `FDANpcNaming::LoadDataProfiles`, merged in `UDANpcSimulationSubsystem::Initialize` (Project Settings profiles still win; built-ins are the fallback) | wired |
| Items.json (596 items) | `UDAItemCatalogSubsystem` via `DAItemDataImport`, after assets and code presets (both win on the same ID) | wired |
| World.json | world/blight names, 10 factions, 12 land regions + 1,488 settlement regions | data only |
| Rumours.json (330, deduped from the pack) | nothing yet | data only |
| QuestPremises.json (275 deduped; FitsKind Deliver 38 / Hunt 43 / None 194) | nothing yet | data only |

`Data/World/site_names.json` names the 43 planned sites on `feature/sundered-reach` (capitals and towns from the political
map first, then the pack's settlement list for that faction), each with a `Region` ID (`Region_<Name>`) to give the
ADASettlement placed there.

Item stats are inferred by keyword from name and category: weapon kind and damage type, scales on the kind's
`FDAWeaponRules::MakePreset` (so retuning a kind retunes its items), armour class and slot, food spoilage, tool tags.
Recipes and prices are not generated.

## Not done (stopped here at Raioix's request)
- Region display names in dialogue/quest text still print the region ID with underscores; World.json has the names.
- Rumours as ambient NPC hearsay, quest premises as quest flavour text: data only, no code reads them yet.
- War banner text still shows the faction ID without `Faction_`; should read World.json names.
- Rootrot spread is not simulated. Per the origin lore it should follow old survey lines, road verges, field drains and
  well-rings (a network, not a radius), be stopped by salt, and sucker sideways when burned incompletely.

## Build thread: verify
1. Compiles (DASimulation and DAGameplay gained private deps Json and JsonUtilities).
2. Tests pass: `DA.Simulation.WorldContent`, `DA.Gameplay.ItemData`, plus `DA.Simulation.Naming` (title text now "Barrow").
3. PIE log shows "Item catalog: added 596 world-content item(s)" and no Naming.json warning.
4. A seeded settlement's NPCs get pack names (e.g. Hearthcrown NPCs named Aldric, Aldmund...).
5. A packaged build still finds the JSON (staging line in DefaultGame.ini).

Next: [14 · First Playable Loop](14-First-Playable-Loop.md)
