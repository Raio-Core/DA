# Editor Scripts and Tools

DarkAge builds a lot of its world and content with scripts rather than by hand: the Sundered Reach terrain, settlements, roads, dressing, wildlife and treasure are all placed by Python from data files, so they can be re-run whenever the terrain or the plan changes. This page lists every script under `scripts/editor`, `scripts/data`, `scripts/tools`, `scripts/ci` and the Python scripts at the top of `scripts/`: what each does, when to run it, how to run it, and what it reads and writes. The PowerShell and shell scripts for building, testing and hosting are on [Build and Test Guide](Build-and-Test-Guide) and [Dedicated Server and Hosting](Dedicated-Server-and-Hosting).

Source: [scripts/](https://github.com/Raio-Core/DA/tree/master/scripts). Each script's own docstring is the reference; this page summarises them.

---

## Three ways a script runs

| Kind | How to run | Notes |
|---|---|---|
| **Plain Python** (no editor) | `python scripts/editor/<script>.py` from the repository root | Standard library only, unless noted (`shape_world.py --build` needs numpy and scipy). |
| **Editor commandlet** (editor CLOSED) | `UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=<full path to the script>" -unattended -nullrhi` | No window, no GPU. Fine for creating assets and placing actors. |
| **Real editor session** (editor otherwise CLOSED) | `UnrealEditor.exe DA.uproject -ExecCmds="py C:/path/without/spaces/<script>.py"` | Needed when the GPU must work (landscape heights are baked on the GPU over many ticks, which a commandlet or `-nullrhi` never does), and used for the big placement scripts. **Copy the script to a path without spaces first**: `-ExecCmds="py ..."` splits at spaces. These scripts usually save and quit by themselves. |

Several editor scripts start with a hard-coded `ROOT = "<the author's project folder>"` (`build_start_town.py`, `dress_world.py`, `import_terrain.py`, `move_player_start.py`, `place_chests_and_bells.py`, `place_settlements.py`, `place_wildlife.py`). **Set `ROOT` to your project folder** before running a copy from another path. Plain-Python scripts work out the root from their own location.

Scripts that place actors label them with a prefix and **remove their own prefixed actors first**, so they are safe to re-run and never touch each other's work:

| Prefix | Owner |
|---|---|
| `SR_` | `place_settlements.py` (grey boxes, roads, `SR_Settlement_<id>`) |
| `SR_dress_` | `dress_world.py` |
| `ST_` | `build_start_town.py` |
| `WL_` | `place_wildlife.py` |
| `TR_` | `place_chests_and_bells.py` |

Most need packs that live only on your machine (never in git; see [Contributing and Project Rules](Contributing-and-Project-Rules)). A missing mesh is logged and left out; the rest is still built.

---

## The Sundered Reach pipeline

The 8 km by 8 km Sundered Reach (`/Game/DarkAge/Maps/Lvl_SunderedReach`) is built in stages. Run them in this order the first time; later, re-run from the stage that changed.

```mermaid
flowchart TD
    A[gen_heightmap.py<br/>base heightmap .r16] --> B[shape_world.py --build<br/>finished heightmap, sites, water, lands, resources]
    P[plan_settlements.py<br/>sites and roads from height] --> B
    B --> U[shape_world.py<br/>unpack heightmap to Saved/Terrain]
    U --> S[stamp_start_town.py<br/>valley, river, overlook]
    S --> C[check_start_town.py<br/>layout checks]
    S --> L[survey_land.py<br/>what each site's land gives]
    U --> BR[build_sundered_reach.py<br/>first time: create level and landscape]
    S --> IT[import_terrain.py<br/>later: new heights onto the landscape]
    BR --> PS[place_settlements.py]
    IT --> PS
    L --> PS
    PS --> EH[export_houses.py] --> DW[dress_world.py]
    DW --> BST[build_start_town.py]
    BST --> PW[place_wildlife.py]
    PW --> PC[place_chests_and_bells.py]
    PC --> MP[move_player_start.py]
    S --> PD[plan_discoveries.py<br/>Discoveries.json]
```

Data produced along the way (`Data/World/`, in git; staged with packaged builds through `DirectoriesToAlwaysStageAsUFS`):

| File | Made by | Read by |
|---|---|---|
| `Saved/Terrain/sundered_reach.r16` | `gen_heightmap.py`, `shape_world.py` (unpack), `stamp_start_town.py` | Builders, planners, checks (not in git) |
| `Data/World/sundered_reach_height.bin` | `shape_world.py --build` | `shape_world.py` (unpack) |
| `Data/World/sundered_reach_sites.json` | `plan_settlements.py`, `shape_world.py --build`, `stamp_start_town.py` | `place_settlements.py`, `dress_world.py`, `place_wildlife.py`, `place_chests_and_bells.py`, the minimap (roads), the server world populator |
| `Data/World/site_names.json` | `shape_world.py --build`, `import_world_pack.py --sites` | World scripts |
| `Data/World/sundered_reach_water.json` | `shape_world.py --build` | Water builder, `plan_discoveries.py`, `place_chests_and_bells.py` |
| `Data/World/sundered_reach_lands.json` | `shape_world.py --build` | Biome, weather and mood by area |
| `Data/World/sundered_reach_resources.json` | `shape_world.py --build` | `survey_land.py` |
| `Data/World/sundered_reach_land.json` | `survey_land.py` | `place_settlements.py` (copied onto each `DASettlement` as `FDATownLand`) |
| `Data/World/start_town_exclusions.json` | (kept in git) | `shape_world.py`, `plan_discoveries.py` |
| `Data/World/discoveries_source.json` | Hand-written | `plan_discoveries.py` |

---

## scripts/editor

### `gen_heightmap.py` (plain Python)

Writes `Saved/Terrain/sundered_reach.r16`: a 1009 x 1009 16-bit little-endian heightmap, deterministic by `SEED` (20261217). No numpy. Layout (x east, y north, 0 to 1): rolling lowlands in the middle, a river valley with a flat flood plain, a ridged mountain range along the north edge, a terraced eastern plateau, and a gentle fall to sea level at the west and south edges. 32768 is the landscape's Z origin (the plain); the builder sets the Z scale. Run first.

```
python scripts/editor/gen_heightmap.py
```

### `plan_settlements.py` (plain Python)

Plans where the settlements and roads go from the heightmap alone. Sites sit on flat dry ground (slope and height limits in the script), keep their distance, and are joined by roads (a nearest-neighbour tree plus a few loops). Names are placeholders; the faction follows the region (`Faction_EmberCrown`, `Faction_Wyrdkin`, `Faction_GreyCloister`, `Faction_SteppeHosts`, `Faction_FreeCompanies`). Writes `Data/World/sundered_reach_sites.json` (`seed`, `sites` with id such as `village_03`, kind, x, y, z and more, `roads` with from, to, `length_m`), with the starting town added at the end by `start_town_layout.add_to_plan`. Grid `N = 1009`, `SCALE_XY = 800` cm per quad, `SCALE_Z = 200`, `SEED = 17`. Re-run with a new seed for a different layout.

### `shape_world.py` (plain Python; `--build` needs numpy and scipy)

Shapes the Sundered Reach to match the lore map (`Docs/Lore/Maps`) and plans rivers, lakes, settlements, roads and resources.

```
python scripts/editor/shape_world.py            # unpack the finished heightmap to Saved/Terrain (standard library only)
python scripts/editor/shape_world.py --build    # work everything out again (needs numpy and scipy)
```

`--build` starts from `gen_heightmap.py`'s terrain and writes, under `Data/World`: `sundered_reach_height.bin` (zlib-packed finished heightmap), `sundered_reach_sites.json` (adds settlements marked `"origin": "shape_world"`, keeps the others), `site_names.json`, `sundered_reach_water.json` (sea, lakes, rivers), `sundered_reach_lands.json` (named lands: biome, weather, mood by area), `sundered_reach_resources.json` (salt, ore, stone, clay). Rules: old ground above about 9 m is untouched, and so is everything inside `start_town_exclusions.json`. Heights are metres in the script and centimetres in every file; sea level is 0. `SEED = 20261222`. Tables in the script include `RIVERS`, buildings per kind (`BUILDINGS`: city 45, hold 14, town 22, village 8, hamlet 3) and the flattened radius per kind (`FLAT`: city 190 m, hold 130, town 150, village 85, hamlet 55).

### `start_town_layout.py` (library, plain Python)

The starting town laid out from a reference picture, as data: no unreal, no numpy, so the same numbers feed the terrain stamp, the editor build and the checks. The picture is treated as a photo taken from the overlook where new players start; wall, gates, bridges, roads and fields are pixel positions read off it and turned into the valley floor (`pix()`). Local frame in metres: r to the right of the overlook, d away from it; `to_world()` gives Unreal centimetres; `SCALE` makes the town bigger or smaller. Also defines `ZONES`, `ROADS`, `GATES`, `ASSETS`, `GROUPS`, `SQUARE_CLEAR`, `WATER` and `add_to_plan`. Edit this file, not `build_start_town.py`, to move or swap things.

### `stamp_start_town.py` (plain Python)

Shapes the starting town's valley, river and overlook into `Saved/Terrain/sundered_reach.r16`, only inside the circles of `start_town_layout.ZONES`, and puts the town into the site plan. Keeps the file as it was as `sundered_reach_before_town.r16`, so running it again starts from untouched ground (if something else has rewritten the terrain since, that new file becomes the untouched ground). Run after `shape_world.py` and after any other terrain change, then `build_start_town.py`.

### `check_start_town.py` (plain Python, about a minute)

Checks the starting town without the editor and exits with 1 if any check fails:

```
python scripts/editor/check_start_town.py [path to an unstamped or stamped sundered_reach.r16]
```

Checks: terrain outside the town's area unchanged; houses at least 1.5 m apart; houses at least 1 m inside the wall; the square clear (`SQUARE_CLEAR`); the town garden clear; gates at least 7 m from houses; props clear of houses; the wall closed (openings only at the tower and the gates); roads dry (above water except on bridges); road slopes below 36 percent; each bridge's length, step and bed; the river wet and wadeable (deeper than 0.8 m, shallower than 1.6 m); water covering the river; no open water edges; the square reachable from the overlook; and water ringing the town (without its bridges it cannot be reached dry). Built to fit 100 players.

### `survey_land.py` (plain Python)

Works out what the land around each settlement can give, from the heightmap and site plan, and writes `Data/World/sundered_reach_land.json`, which `place_settlements.py` copies onto each `DASettlement` (`FDATownLand`). Read from the shape of the ground (the map has no forest, rock or ore data yet):

| Value | Meaning |
|---|---|
| `fertility` | Flat, low ground near water |
| `field_room` | 30 m strips (14 cells of 8 m) that fit on dry, gentle ground |
| `woodland` | Gentle to middling slopes above the plain |
| `stone` | Steep ground |
| `ore` | Steep ground high up |
| `salt` | Low ground by the sea on the west and south edges, or named deposits |
| `water_m` | Metres to the nearest ground at or below water level (-1 = none within 800 m) |
| `road_links` | Roads that end here |

Fields and woods within `REACH` (200 m, the same as `FDAFarmRules::WorkRadius`), stone, ore and salt within `QUARRY_REACH` (600 m). If `sundered_reach_resources.json` exists, a site within `QUARRY_REACH` of a deposit's edge gets at least that deposit's richness; salt then comes from deposits only. Clay is listed and left out (towns do not use it yet).

### `build_sundered_reach.py` (real editor session)

Stage 1, first time only: creates `/Game/DarkAge/Maps/Lvl_SunderedReach` (one persistent level) with an 8 km landscape from `Saved/Terrain/sundered_reach.r16`. `SCALE_XY = 800` cm per quad (8.06 km square), `SCALE_Z = 200` (plus or minus 512 m around the plain). Copy it to a path without spaces, point `R16` at the file, run with `-ExecCmds="py ..."`; it saves the level and quits by itself after about 240 ticks.

### `import_terrain.py` (real editor session)

Puts the heightmap onto the landscape already in the level; the landscape, its material and every other actor stay. Afterwards re-run `place_settlements.py`, `dress_world.py`, `place_wildlife.py` and `move_player_start.py` so things stand on the new ground. Run `shape_world.py` (unpack) first. It waits 240 ticks (`TICKS`) for the GPU bake, saves only if the landscape's heights match the file, then quits. Look for `SR terrain` in the log.

### `place_settlements.py` (editor)

Stage 2: grey-box settlements and roads from `Data/World/sundered_reach_sites.json`. Everything visual is in the `PLACEHOLDERS` table (point a kind at another mesh, material or scale and re-run; meshes are the prototype kit's). Each site also gets one `DASettlement` actor (label `SR_Settlement_<id>`, region `Region_<id>`) that founds its NPCs on the server the first time the world runs; re-running keeps the region names, so a saved world keeps its people. Who lives there (`PEOPLE`):

| Kind | People |
|---|---|
| hamlet | 2 Labourer, 1 Farmer, 1 Cook, 1 Carpenter |
| village | 3 Labourer, 2 Farmer, 1 Cook, 1 Carpenter, 1 Tanner, 1 Smith, 1 Soldier |
| town | 4 Labourer, 2 Farmer, 2 Cook, 1 Carpenter, 1 Tanner, 2 Smith, 3 Soldier |
| hold | 2 Labourer, 2 Farmer, 1 Cook, 1 Smith, 8 Soldier |
| city | 6 Labourer, 3 Farmer, 3 Cook, 2 Carpenter, 2 Tanner, 2 Smith, 6 Soldier |

Homes scatter around the centre by kind (`SETTLEMENT_RADIUS`: hamlet 2000 cm, village 3000, town 4500, hold 3500, city 6000). Editor closed; set `ROOT`; `-ExecCmds="py ..."`. It also reads `sundered_reach_land.json` for each settlement's land.

### `export_houses.py` (editor commandlet)

Reads the house maps of the Medieval Houses kit into `Saved/Export/houses_raw.json` for `dress_world.py`.

### `dress_world.py` (real editor session)

Stage 3: ground material, foliage, rocks and real houses in the Sundered Reach. Needs (local only) the packs brought over with `migrate_assets.py`: Megascans, the Medieval Houses Modular Vol 2 kit (and its house maps) and the Medieval Village pine. Run after `place_settlements.py`; safe to re-run (replaces its own `SR_dress_` actors and the grey houses and walls). Swap art by editing its tables: `STAGES` (`ground`, `foliage`, `houses`, `mood`), `HOUSE_MAPS`, `BIOMES`, `LANTERNS` per kind (hamlet 2, village 4, town 8, city 14, hold 6) and `SETTINGS` (cull distances: houses and trees 250000 cm, rocks 150000, props 40000). Layout stays in `sundered_reach_sites.json`. The starting town and its valley are left alone (only their roads are painted here).

### `build_start_town.py` (real editor session)

Builds the starting town from `start_town_layout.py`: palisade, gates, bridges, houses, river water, fields, woods and the overlook where new players start. Everything is labelled `ST_` and its own actors are removed first. Needs, in order: `stamp_start_town.py`, `import_terrain.py`, `place_settlements.py`, `dress_world.py`, and the packs listed in `Docs/TDD/16-Starting-Town.md`. A missing mesh is logged as `ST missing`.

### `place_wildlife.py` (editor)

Hunting grounds: `DAEnemySpawnRegion` actors in open country between settlements, each using a built-in starter table (no assets needed):

| Table | Where | Animals |
|---|---|---|
| `HuntingGrounds` | Lowland | Deer herds, hares, boar, foxes, the odd bear and wolves |
| `Uplands` | High ground | Wolf packs, a few deer, foxes, the odd bear |
| `WildHerds` | Every `HERD_EVERY`-th (4th) lowland ground | A herd of wild horses, hares, the odd fox |

Constants: `REGION_COUNT` 28, `REGION_RADIUS` 4000 cm, `MIN_BETWEEN` 60000 cm, `MAX_SLOPE` 0.35, `EDGE_MARGIN` 20000 cm, `SEED` 41. It also stands town animals (`DAStandingAnimal`) in the gaps between each settlement's buildings (`TOWN_ANIMALS`: horses, saddled horses, pigs and rats by kind; `TOWN_MAX_SLOPE` 0.2). Run after the settlements are placed and dressed. Labels `WL_`. Looks come from `Content/DarkAge/Data/CreatureLooks.json`.

### `place_chests_and_bells.py` (editor; `--plan` without Unreal)

Barrow chests in open country, well away from settlements, and buried bells in the fields just outside a settlement. Constants: `CHEST_COUNT` 24, `CHEST_BETWEEN` 40000 cm, `CHEST_SLOPE` 0.30, `BELL_COUNT` 14, `BELL_SLOPE` 0.20, `MIN_FROM_ROAD` 2500 cm, `EDGE_MARGIN` 20000 cm, `SEED` 84, town radius by kind (`TOWN_RADIUS`). Uses the water and starting-town files when they exist. Labels `TR_`; new actors get new save IDs, so after a re-run every chest is full and every bell is back in the ground. Difficulty, contents and refill times are properties of each placed actor (category Treasure). See the plan without Unreal:

```
python scripts/editor/place_chests_and_bells.py --plan [project folder]
```

### `move_player_start.py` (editor)

Puts the Sundered Reach `PlayerStart` at the edge of a settlement, facing it (change `SITE`). Once `build_start_town.py` has run, new players start on its overlook and this script does nothing.

### `build_hollow_level.py` (editor commandlet)

Builds the first grey-box level, `/Game/DarkAge/Maps/Lvl_Hollow`, from the prototype kit: a 120 m square floor, a ring wall, cover blocks, two enemy spawn regions, a raised boss platform at the far end, a nav mesh over everything, and a gate back to the test map (`/Game/ThirdPerson/Lvl_ThirdPerson`).

### `place_gate_in_test_map.py` (editor commandlet)

Places a `DALevelGate` named `Gate_ToHollow` in `Lvl_ThirdPerson`, 8 m in front of the player start, pointing at `Lvl_Hollow`, if none is there yet; logs actor counts of both levels as proof.

### `build_ui_theme.py` (editor commandlet)

Creates `/Game/DarkAge/UI/DA_UITheme` (a `DAUITheme` data asset): dark umber panels with gold edges, from the tintable white `T_UI_Square` and `T_SelectionBorder` of the Adventurer's Inventory Kit (copy it to `Content/InventoryKit` first). The `BRUSHES` table sets the tint, 9-slice and margin for `window_frame`, the four slot states, `bar_background`, the four bar fills (health red, stamina yellow, shield blue, mana purple), `minimap_background` and `minimap_frame`. Restyle by editing the table; no UI code changes. See [UI, HUD and Minimap](UI-HUD-and-Minimap).

### `build_horse_coats.py` (editor commandlet)

Creates `M_HorseCoat` and one `MI_HorseCoat_<name>` per `COATS` row in `/Game/DarkAge/Materials/Horses`: Dun (0.42, 0.27, 0.13; markings 0.30), Bay (0.16, 0.06, 0.025; 0.20), Grey (0.36, 0.35, 0.33; 0.15). The wild horses wear the African Animals zebra body; this material keeps the zebra's normal, roughness and mane cut-out but replaces its colour with a plain coat, letting a little of the original pattern through (`MARKINGS`) so hooves and muzzle stay darker and a dun keeps faint leg bars. Copy the pack's Zebra folder to `Content/AfricanAnimalsPack/Zebra` first. Safe to re-run. New coat: add a row here and a look in `Content/DarkAge/Data/CreatureLooks.json`.

### `link_enemy_skeletons.py` (editor commandlet)

One-time setup for the enemy bodies in `CreatureLooks.json` once the packs are in Content: lists the clip packs' skeletons as Compatible Skeletons on every body's skeleton (they all use the UE4 mannequin's bone names), and ticks Force Root Lock on attack and death clips so a body does not slide out of its capsule. Changes and saves pack assets on this machine only (they are git-ignored). Safe to re-run; prints what is missing. Copy to a path without spaces.

---

## scripts/data

### `import_world_pack.py` (plain Python)

Turns the world content pack in `Data/WorldPack/source/` (`items.csv`, `lore.csv`, `personal_names.csv`, `quests.csv`, `rumours.csv`, `settlements.csv`, `surnames.csv`) into the JSON the game reads at runtime in `Content/DarkAge/Data/`: `World.json` (factions and regions), `Naming.json`, `Items.json`, `Rumours.json`, `QuestPremises.json`, plus `Docs/Lore/Lore.md` generated from `lore.csv` (it is overwritten on every run).

```
python3 scripts/data/import_world_pack.py
python3 scripts/data/import_world_pack.py --sites Data/World/sundered_reach_sites.json
```

`--sites` also names the planned settlement sites and writes `Data/World/site_names.json`. Designer tables at the top: which pack faction maps to which faction ID, display names, surname rules, and keyword rules that infer item stats. Deterministic. Edit the CSVs and re-run rather than editing the output.

### `plan_discoveries.py` (plain Python)

Puts the hand-written places in `Data/World/discoveries_source.json` on the real map and writes `Content/DarkAge/Data/Discoveries.json`, read by `DAExploration`.

```
python3 scripts/editor/shape_world.py          # only if Saved/Terrain/sundered_reach.r16 is missing or old
python3 scripts/data/plan_discoveries.py [--check]
```

Re-run after the terrain, the settlements or the source file change; same input, same output. Riddles are filled in from the final positions, so they are always true. World +X is north and +Y is east, as on the in-game map. `--check` writes nothing and fails if the written file is out of date or breaks a rule. Constants: `SEED` 53, `PACE` 75 cm, `SITE_CLEAR` 30000 cm from a settlement centre, `SPACING` 32000 cm between two open places, `MARGIN` 14 quads at the map edge. Optional inputs: `sundered_reach_landmarks.json` (a place somebody already built goes exactly there), `sundered_reach_water.json` (nothing in or beside water), `start_town_exclusions.json` (circles nothing is placed in).

---

## scripts/tools

### `migrate_assets.py` (plain Python)

Copies chosen assets from a source pack project's `Content` folder into this project's `Content`, at the **same relative path**, together with everything they reference (found by the `/Game/...` package names inside each file), plus their `.uexp` and `.ubulk`. Same paths keep the references intact. Prints missing references, the size, and how many files are new. The copies are purchased content: never commit them.

```
python scripts/tools/migrate_assets.py "<pack>/Content" Content <root> [<root> ...] [--dry]
```

A root is a path under the source Content without extension, or a folder (all assets under it). `--dry` copies nothing.

---

## scripts/ci

| File | What it is |
|---|---|
| `precompile_check.py` | Engine-free pre-build check for MSVC-only errors: C4456 to C4459 shadowing (including unity-build leaks and engine base-class members), the automation test flags argument (C2065, C2872), Windows macro names (`WINMACRO`), and preset recipe data (`DATA`). Usage `python3 scripts/ci/precompile_check.py [--repo DIR] [--only-module NAME]...`; prints `file:line: CODE message` and exits 1 on any error. Details on [CI and Automation](CI-and-Automation). |
| `ue_known_members.py` | The data members of Unreal base classes that DarkAge classes inherit (`UE_MEMBERS`, for example `UWidget::Slot`, `AActor::Owner`, `ABrush::Brush`) and each engine class's parent (`UE_BASES`), because the checker cannot read engine headers on a GitHub runner. Add a name when MSVC reports a new C4458. |
| `requirements.txt` | `tree-sitter==0.27.0`, `tree-sitter-cpp==0.23.4` |

---

## Python scripts at the top of scripts/

### `assign_item_icons.py` (inside the editor)

Assigns `Icon` textures to `DAItem` definitions by matching names. Run from the editor's Output Log (Cmd: Python) or Tools > Execute Python Script:

```
py scripts/assign_item_icons.py --textures /Game/ThirdParty/RPGIcons            # dry run: prints what it would do
py scripts/assign_item_icons.py --textures /Game/ThirdParty/RPGIcons --apply    # sets Icon and saves
```

The item ID is its asset name (`Item_IronIngot`); tokens are split on underscores and camel case after dropping `Item` (`iron`, `ingot`), and a texture matches when its lower-cased name contains all tokens. Items that already have an icon are skipped; items with no match or more than one are listed and left alone. Migrate the icon textures into the project first (for example `Content/ThirdParty/<Pack>`). Crafting materials, foods and salves can instead get icons from `Content/DarkAge/Data/ItemIcons.json`.

### `generate_badges.py` (plain Python with requests, matplotlib, numpy)

Generates SVG charts for the README from the GitHub API for this repository: `commit-activity.svg`, `languages.svg` and `contributors.svg` in `.github/assets/`. Uses the `GITHUB_TOKEN` environment variable if set (for a higher rate limit).

```
pip install requests matplotlib numpy
python scripts/generate_badges.py
```

---

## Other scripts

| Script | Page |
|---|---|
| `build-and-test.ps1`, `build-and-test.sh` | [Build and Test Guide](Build-and-Test-Guide) |
| `package-server.ps1`, `smoke-server.ps1`, `host-server.ps1`, `host-server.sh`, `join-client.ps1`, `join-client.sh`, `server-common.ps1`, `server-gui.ps1`, `DarkAge-Launcher.ps1`, `Start-DarkAge-Launcher.bat`, `publish-release.ps1`, `host-pixel-streaming.ps1`, `package-mac.sh`, `host-mac-backup-server.sh`, `sync-to-mac.ps1` | [Dedicated Server and Hosting](Dedicated-Server-and-Hosting) |

---

## Known gaps

- `place_water.py` and `deepen_water.py` now draw and deepen the water that `shape_world.py` plans. Newer scripts (placeholder and living art, screenshot tour, combat feedback, renown and music set builders, pack material marking, texture memory) are described on [Placeholder and Living Art](Placeholder-and-Living-Art) and in each script's own header.
- Hard-coded `ROOT` paths in several editor scripts must be edited on another machine.
- Most world scripts need local-only packs, so on a fresh clone they place grey boxes or log missing meshes.

---

## Related pages

- [Contributing and Project Rules](Contributing-and-Project-Rules)
- [Build and Test Guide](Build-and-Test-Guide)
- [UI, HUD and Minimap](UI-HUD-and-Minimap)
- [CI and Automation](CI-and-Automation)
- [Home](Home)
- [World Map and Terrain](World-Map-and-Terrain)
- [Living Towns](Living-Towns)
- [Wildlife and Animals](Wildlife-and-Animals)
- [Barrow Dungeons and Treasure](Barrow-Dungeons-and-Treasure)
- [Exploration and Discoveries](Exploration-and-Discoveries)
- [World and Lore](World-and-Lore)
