# World Map and Terrain

DarkAge's open world is the Sundered Reach, an 8 km by 8 km landscape in one persistent level, `Lvl_SunderedReach`, which is the default map for the editor, the game and the dedicated server. Its ground, rivers, settlements, roads, resources and the starting town are all data under `Data/World`, worked out by plain Python scripts and put into the map by editor scripts, so the level file never has to be merged by hand. The map on master has real water (sea, lakes, rivers and the town moat) with natural shores and swimming, forests, ruins, farms and windmills, fuller settlements, jetties with fishing spots, and the rebuilt starting town with its houses, palisade and the Ashen Bell. At run time the server reads the same data: `UDAWorldPopulatorSubsystem` spawns each settlement's shrine, bank, crafting stations, gather nodes, merchant, job board, lore marker and safe zone, plus enemy spawn regions and the sky driver. Tools to stream the map in chunks with World Partition are on master, but the map has not been converted yet. This page covers the levels, the map, the settlements and roads, water and swimming, the terrain pipeline, world streaming, the starting town, and the runtime populator.

---

## How it plays

1. New players appear on an overlook above Lower Brant, a palisaded village on a river island, looking down at it in the dawn light (when `build_start_town.py` has been run; 120 player starts are placed there).
2. They walk down a winding road, over a timber bridge and through a gate in the closed palisade into the town square. A respawn shrine stands in the middle; around it, on a ring 7 m out and facing it, stand a merchant, a hearth, an alchemy bench, the bank vault, the milestone, a workbench, a forge, a tannery and the job board. Market stalls make an outer ring from about 13 m. Four gather nodes lie beyond. When a new player first comes near, the Ashen Bell in the square tolls three times and the townsfolk gather round it.
3. Every larger settlement (city, hold, town, village) has the same kit and a safe zone around it. Outside, the whole Sundered Reach is a partial-loot zone (see [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)).
4. Rivers, lakes and the sea are deep enough to swim in, while road fords stay wadeable. Jetties stand by every settlement with water near, each with a fishing spot at its end.
5. 75 settlements of ten powers are joined by 94 roads. Settled NPCs live and work in them (see [NPC Simulation](NPC-Simulation)).
6. Between them lie forests, farms and windmills, ruined keeps and chapels, hunting grounds (see [Wildlife and Animals](Wildlife-and-Animals)), outlaw camps (see [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)), barrow chests and buried bells (see [Barrow Dungeons and Treasure](Barrow-Dungeons-and-Treasure)) and 53 places to discover (see [Exploration and Discoveries](Exploration-and-Discoveries)).
7. The map screen (M) and the corner minimap draw the roads and settlements from the same site file.

---

## The levels

| Level | Path | What it is |
|---|---|---|
| `Lvl_SunderedReach` | `/Game/DarkAge/Maps/Lvl_SunderedReach` | The open world and the default map: one persistent 8 km landscape, populated at run time by `UDAWorldPopulatorSubsystem` |
| `Lvl_Hollow` | `/Game/DarkAge/Maps/Lvl_Hollow` | The first grey-box level, a small combat arena, built by `scripts/editor/build_hollow_level.py`: a 120 m square floor inside an 8 m ring wall, a small village of six box houses and a well, a ruined keep, cover blocks, enemy spawn regions, a raised circular boss platform with a ring of pillars, a nav mesh, and an exit gate. The script now points the gate at the Sundered Reach (the saved level keeps its old gate until the script is run again). The populator adds a combat-arena kit |
| `Lvl_ThirdPerson` | `/Game/ThirdPerson/Lvl_ThirdPerson` | The Unreal template test map, no longer a default. `scripts/editor/place_gate_in_test_map.py` puts an `ADALevelGate` (module `DACharacters`) in front of its player start, pointing at `Lvl_Hollow` |
| `Lvl_Combat`, `Lvl_Platforming`, `Lvl_SideScrolling` | `/Game/Variant_*` | Template variant maps from the starter project; not part of DarkAge's world |

`Config/DefaultEngine.ini` sets `GameDefaultMap`, `ServerDefaultMap` and `EditorStartupMap` to `/Game/DarkAge/Maps/Lvl_SunderedReach`. `GlobalDefaultGameMode` is still `BP_ThirdPersonGameMode`, and `TransitionMap` is unset (nothing uses seamless travel). `scripts/smoke-server.ps1` and `scripts/package-server.ps1` default to `Lvl_SunderedReach`, `scripts/server-common.ps1` maps `Lvl_SunderedReach` and `Lvl_Hollow` to their paths, and `scripts/server-gui.ps1` lists only the Sundered Reach. Because a packaged client opens the game default map first, the Sundered Reach has to be cooked. Test runs (`build-and-test`, CI) open the empty engine map `/Engine/Maps/Entry` instead, so a test run does not load the whole world first.

### Level gates (`ADALevelGate`)

A level gate (`DACharacters`) sends the server to its `DestinationLevel` with `ServerTravel` when a player walks into its box. If the travel cannot start (for example the map is not in the packaged maps list, or travel is already under way), the gate stays armed and logs an error naming the map, so it works on the next try instead of going dead until a restart.

---

## Rules and numbers

### Map size and coordinates

| Fact | Value | Source |
|---|---|---|
| Heightmap | 1009 x 1009 samples, 16-bit little-endian (`.r16`) | `gen_heightmap.py`, `shape_world.py` |
| Horizontal scale | 800 cm per quad | `SCALE_XY = 800.0` in the editor scripts |
| Landscape width | 1008 x 8 m = 8,064 m; half width 403,200 cm | `HALF = (N - 1) * SCALE_XY / 2` |
| Vertical scale | `SCALE_Z = 200.0`, about plus or minus 512 m around the plain | `build_sundered_reach.py` |
| Height formula | z (cm) = (stored value - 32768) x 200 / 128 | `build_sundered_reach.py`, `plan_settlements.py` |
| Sea level | z = 0 | `Docs/TDD/15-World-Terrain.md` |
| Units in all `Data/World` files | world centimetres | same |
| Map screen bounds | X and Y from -400,000 to 400,000 cm ("8 km Sundered Reach") | `[/Script/DAUI.DAUISettings]` `WorldMin` / `WorldMax` in `Config/DefaultGame.ini` |
| Axes | X is north, Y is east on the in-game map | `DefaultGame.ini` comment, `plan_discoveries.py` |
| Wilds zone | one `Partial` zone, half extents 4,500 m x 4,500 m x 1,000 m at the origin, priority 0 | `UDAWorldPopulatorSubsystem::PopulateSunderedReach` |

### Settlement kinds

Counts are from `Data/World/sundered_reach_sites.json` (seed 17). Founding people are the `PEOPLE` table in `scripts/editor/place_settlements.py` (roles are `DANpcArchetypePresets` roles; the year test `DA.Simulation.WorldYear` mirrors this table in `DAWorldYear::GetFoundingRoles`).

| Kind | Count | Buildings each | Home scatter radius | Founding people |
|---|---|---|---|---|
| city | 3 | 45 | 60 m | 6 Labourer, 3 Farmer, 3 Cook, 2 Carpenter, 2 Tanner, 2 Smith, 6 Soldier |
| hold | 4 | 14 | 35 m | 2 Labourer, 2 Farmer, 1 Cook, 1 Smith, 8 Soldier |
| town | 12 | 22 to 24 | 45 m | 4 Labourer, 2 Farmer, 2 Cook, 1 Carpenter, 1 Tanner, 2 Smith, 3 Soldier |
| village | 26 | 8 | 30 m | 3 Labourer, 2 Farmer, 1 Cook, 1 Carpenter, 1 Tanner, 1 Smith, 1 Soldier |
| hamlet | 30 | 3 | 20 m | 2 Labourer, 1 Farmer, 1 Cook, 1 Carpenter |
| total | 75 | 755 | | |

Settlements by power (faction IDs; display names in `Docs/TDD/13-World-Content.md`):

| Faction ID | Display name | Cities | Holds | Towns | Villages | Hamlets | Total |
|---|---|---|---|---|---|---|---|
| `Faction_SteppeHosts` | the Saltgrass Hosts | 2 | 2 | 4 | 13 | 18 | 39 |
| `Faction_EmberCrown` | the Hearthcrown | 1 | 0 | 1 | 3 | 2 | 7 |
| `Faction_Wyrdkin` | the Barrow Clans | 0 | 0 | 2 | 2 | 3 | 7 |
| `Faction_FreeCompanies` | the Coinsworn Companies | 0 | 0 | 1 | 2 | 2 | 5 |
| `Faction_GreyCloister` | the Order of the Ashen Bell | 0 | 0 | 1 | 2 | 1 | 4 |
| `Faction_Netwardens` | the Netwardens | 0 | 0 | 1 | 2 | 1 | 4 |
| `Faction_Wellkeepers` | the Wellkeepers | 0 | 0 | 1 | 1 | 1 | 3 |
| `Faction_Rootwise` | the Rootwise | 0 | 0 | 1 | 1 | 0 | 2 |
| `Faction_LastWard` | the Last Ward | 0 | 1 | 0 | 0 | 1 | 2 |
| `Faction_IronholdClans` | the Ironhold Clans | 0 | 1 | 0 | 0 | 1 | 2 |

### Roads

- 94 roads: 53 from the original plan and 41 added by `shape_world.py` (marked `"origin": "shape_world"`).
- 44 roads carry a `points` list (they bend round hills); the rest are straight between site centres.
- Each road has `from`, `to` and `length_m`; together they run 53,795 m.
- Five fords take roads across rivers (`fords` in `sundered_reach_water.json`): two on the River Longwater between `village_16` and `city_03` and between `town_10` and `town_09`, one on the Longwater between `village_15` and `village_17`, one on Salt Creek between `village_23` and `hamlet_26`, and one on the River Brant between `city_03` and `village_18`.
- Roads are painted into the ground material (`/Game/DarkAge/World/T_SR_RoadMask`, `M_SR_Ground`) by `dress_world.py`. `place_settlements.py` draws no road meshes.
- `UDATownGrowthSubsystem` reads the same roads so new houses avoid them, and the minimap reads them (`UDAUIMinimapSettings` road file for `Lvl_SunderedReach`).

### Water, lands and resources

`sundered_reach_water.json` (made by `shape_world.py`) holds 48 bodies and 5 fords:

| Kind | Count | Named |
|---|---|---|
| sea | 1 | the Widow Sea |
| lake | 4 | the Grey Mere, the Saltlick Springs, Heronstand Water, the Drowned Bell Pool (each a 72-point `shore`) |
| river | 4 | the River Longwater, the River Brant, the Mere Water, Salt Creek (each a `points` list of x, y, surface z and half width) |
| pan | 39 | two sets of salt pans |

The water is drawn (see [Water, shores and swimming](#water-shores-and-swimming) below): `place_water.py` reads this file to place the sea, lakes, rivers and pans, and `deepen_water.py` cuts the beds deep enough to swim in.

`sundered_reach_lands.json` holds thirteen named lands with a biome and a climate, "for planting, weather and mood" (X and Y of the centre and the half extents, in km):

| ID | Name | Biome | Climate | Centre X, Y (km) | Half extents (km) |
|---|---|---|---|---|---|
| Region_AshenWaste | the Ashen Waste | rootrot | blight | 0.60, 0.20 | 0.45 x 0.45 |
| Region_RootwoodHeart | the Rootwood Heart | rootrot | blight | -1.33, -1.19 | 0.26 x 0.23 |
| Region_GreatMarsh | the Great Marsh | marsh | marsh | -2.38, -0.42 | 0.90 x 0.72 |
| Region_Rootwood | the Rootwood | rootwood | wood | -1.40, -1.12 | 0.76 x 0.66 |
| Region_RedWaste | the Red Waste | redwaste | dry | -0.10, -3.15 | 4.20 x 0.80 |
| Region_WidowCoast | the Widow Coast | coast | coast | -3.25, 0.30 | 0.33 x 1.90 |
| Region_IronPeaks | the Iron Peaks | mountain | mountain | -1.90, 3.10 | 2.30 x 1.00 |
| Region_CairnHills | the Cairn Hills | mountain | mountain | 1.50, 3.00 | 1.70 x 0.90 |
| Region_WolfbackHills | the Wolfback Hills | mountain | hills | 3.30, 2.40 | 0.90 x 0.80 |
| Region_CoinswornDowns | the Coinsworn Downs | downs | heartland | -0.45, -1.70 | 1.25 x 0.76 |
| Region_LongwaterVale | the Longwater Vale | heartland | heartland | -1.25, 0.50 | 1.50 x 1.20 |
| Region_BellwardMoor | the Bellward Moor | moor | moor | 0.50, 0.70 | 1.00 x 1.20 |
| Region_SaltgrassSteppe | the Saltgrass Steppe | steppe | steppe | 2.90, -0.30 | 1.90 x 2.30 |

The weather effects carry the same thirteen lands, copied into `UDAWeatherEffectsSettings::Lands`, to decide which biome's cold, wet and aim rules apply (see [World Time and Weather](World-Time-and-Weather)); no C++ reads the file itself. `place_rich_nodes.py` uses it, when present, to place seasoned and master gathering stands. The mood director's single Rootrot area (placed by `dress_world.py`) sits on the Ashen Waste.

`sundered_reach_resources.json` holds 14 deposits (6 ore, 3 salt, 3 stone, 2 clay):

| ID | Kind | Name | Centre X, Y (km) | Radius | Richness |
|---|---|---|---|---|---|
| salt_01 | salt | the Saltpan End pans | -1.50, -3.48 | 200 m | 1.0 |
| salt_02 | salt | the Ferrywick pans | -3.13, -1.33 | 170 m | 0.8 |
| salt_03 | salt | the Saltlick Springs | 1.51, -0.86 | 90 m | 0.5 |
| ore_04 | ore | the Gatesharn deeps | -2.33, 2.80 | 160 m | 0.9 |
| ore_05 | ore | the Coldforge pits | -2.95, 2.33 | 120 m | 0.7 |
| ore_06 | ore | the Bondwick bell-pits | -0.85, -1.83 | 120 m | 0.5 |
| ore_07 | ore | the Red Bench diggings | 0.06, -2.88 | 130 m | 0.6 |
| ore_08 | ore | the Hundred Step seam | 2.48, 1.01 | 150 m | 0.5 |
| ore_09 | ore | the Mound levels | 1.62, 2.62 | 140 m | 0.6 |
| stone_10 | stone | the Whitewall quarry | 0.33, -0.16 | 110 m | 0.8 |
| stone_11 | stone | the Barrowgate quarry | -0.42, 0.86 | 120 m | 0.7 |
| stone_12 | stone | the Staithe cliffs | -3.05, 1.00 | 130 m | 0.6 |
| clay_13 | clay | the Eelford clay banks | -2.60, 0.20 | 120 m | 0.8 |
| clay_14 | clay | the Reedhollow clay | -1.90, -0.76 | 90 m | 0.6 |

No C++ reads the resources file; `place_rich_nodes.py` uses its ore deposits when present, and ore, stone and salt shares per settlement come from `survey_land.py` (next section).

### Land survey per settlement (`sundered_reach_land.json`)

`scripts/editor/survey_land.py` reads the heightmap and the site plan and works out what the ground around each settlement can give, because the map has no forest, rock or ore data yet. Fields and woods are counted within 200 m of the site (`reach_m`), stone, ore and salt within 600 m (`quarry_reach_m`). Shares are 0..1 of the ground surveyed.

| Field | Means | Read from |
|---|---|---|
| `fertility` | flat, low ground near water | slope, height, water |
| `field_room` | 30 m strips that fit on dry, gentle ground | slope |
| `woodland` | gentle to middling slopes above the plain | slope, height |
| `stone` | steep ground | slope |
| `ore` | steep ground high up | slope, height |
| `salt` | low ground by the sea on the west and south edges | height, position |
| `water_m` | metres to the nearest ground at or below water level (-1 = none in reach) | heightmap |
| `road_links` | roads that end here | site plan |

`place_settlements.py` copies each row onto the settlement's `ADASettlement` as `FDATownLand` (`DALivelihoods`, `Towns/DATownTypes.h`: `bSurveyed`, `Fertility`, `FieldRoom`, `Woodland`, `Stone`, `Ore`, `Salt`, `WaterDistanceMetres`, `RoadLinks`). Lower Brant's row, for example: fertility 0.57, field room 82, woodland 0.09, stone 0.26, ore 0.11, salt 0, water 45 m, 2 road links. See [Living Towns](Living-Towns) for what towns do with it.

---

## Every settlement

From `Data/World/sundered_reach_sites.json` and `Data/World/site_names.json`. X and Y are the site centre in km (X north, Y east). "shape_world" marks the 31 settlements `shape_world.py` added so all ten powers have a home. Each name entry also carries a `Region` ID (`Region_<Name>`) and a `KnownFor` line.

| ID | Name | Kind | Faction | Buildings | X, Y (km) | Added by |
|---|---|---|---|---|---|---|
| city_01 | The Salt Lick Camps | city | SteppeHosts | 45 | 2.0, -0.4 |  |
| city_02 | Horsefair Hollow | city | SteppeHosts | 45 | 3.4, -2.1 |  |
| city_03 | Kingshearth | city | EmberCrown | 45 | -1.5, 0.3 | shape_world |
| hold_01 | Bittergrass Wells | hold | SteppeHosts | 14 | 2.1, -0.7 |  |
| hold_02 | Farwater Camp | hold | SteppeHosts | 14 | 2.6, 1.4 |  |
| hold_03 | Whitewall | hold | LastWard | 14 | 0.1, -0.2 | shape_world |
| hold_04 | Gatesharn | hold | IronholdClans | 14 | -2.2, 2.4 | shape_world |
| town_01 | Saltpan Edge | town | SteppeHosts | 22 | 2.4, -0.6 |  |
| town_02 | Mound of the First Fire | town | Wyrdkin | 22 | 3.2, 2.0 |  |
| town_03 | The Last Water | town | SteppeHosts | 22 | 2.5, -0.9 |  |
| town_04 | The Wind Graves | town | SteppeHosts | 22 | 1.8, -0.7 |  |
| town_05 | The Broken Wheel | town | SteppeHosts | 22 | 2.2, 1.7 |  |
| town_06 | Lower Brant | town | EmberCrown | 24 | -0.8, 2.4 |  |
| town_07 | Bellhouse Prime | town | GreyCloister | 22 | -0.1, 0.6 | shape_world |
| town_08 | Bondwick | town | FreeCompanies | 22 | -0.6, -1.6 | shape_world |
| town_09 | Mudhaven | town | Netwardens | 22 | -3.0, -0.3 | shape_world |
| town_10 | Stiltmere | town | Rootwise | 22 | -2.2, -0.6 | shape_world |
| town_11 | Firstwell | town | Wellkeepers | 22 | -0.6, -3.1 | shape_world |
| town_12 | Mound of the First Fire | town | Wyrdkin | 22 | 1.5, 2.2 | shape_world |
| village_01 | Mare's Rest | village | SteppeHosts | 8 | 2.4, 0.8 |  |
| village_02 | Coldford | village | Wyrdkin | 8 | 1.0, 2.0 |  |
| village_03 | Ashen Barrow | village | Wyrdkin | 8 | 2.9, 2.0 |  |
| village_04 | The Tall Grass Ford | village | SteppeHosts | 8 | 3.2, -0.5 |  |
| village_05 | Dustwell | village | SteppeHosts | 8 | 1.7, 0.6 |  |
| village_06 | The Smoking Ground | village | SteppeHosts | 8 | 3.6, 0.8 |  |
| village_07 | Foal Creek | village | SteppeHosts | 8 | 3.3, 0.5 |  |
| village_08 | The Red Saddle Camp | village | SteppeHosts | 8 | 3.3, 1.7 |  |
| village_09 | Long Mane Hollow | village | SteppeHosts | 8 | 3.3, -0.1 |  |
| village_10 | The Ash Wind Camp | village | SteppeHosts | 8 | 2.8, -0.3 |  |
| village_11 | Greymare Wells | village | SteppeHosts | 8 | 3.3, -0.5 |  |
| village_12 | The Cart Graves | village | SteppeHosts | 8 | 3.2, 0.4 |  |
| village_13 | Salt Creek Crossing | village | SteppeHosts | 8 | 3.4, -0.4 |  |
| village_14 | The Howling Camp | village | SteppeHosts | 8 | 3.3, -0.7 |  |
| village_15 | Emberford | village | EmberCrown | 8 | -1.3, 0.8 | shape_world |
| village_16 | Stonecross | village | EmberCrown | 8 | -0.9, -0.2 | shape_world |
| village_17 | Barrowgate | village | EmberCrown | 8 | -0.6, 1.0 | shape_world |
| village_18 | Eelford | village | Netwardens | 8 | -2.8, 0.1 | shape_world |
| village_19 | Herringstaithe | village | Netwardens | 8 | -3.1, 0.6 | shape_world |
| village_20 | Saint's Rest | village | GreyCloister | 8 | 0.3, 1.1 | shape_world |
| village_21 | The Muffled Tower | village | GreyCloister | 8 | 1.1, -0.2 | shape_world |
| village_22 | Oathcoin | village | FreeCompanies | 8 | 0.2, -1.4 | shape_world |
| village_23 | Paymere | village | FreeCompanies | 8 | 0.7, -2.2 | shape_world |
| village_24 | Saltpan End | village | Wellkeepers | 8 | -1.5, -3.3 | shape_world |
| village_25 | Reedhollow | village | Rootwise | 8 | -2.0, -0.9 | shape_world |
| village_26 | Bittergrass Wells | village | SteppeHosts | 8 | 1.3, 0.4 | shape_world |
| hamlet_01 | Wolfdene | hamlet | Wyrdkin | 3 | -1.7, 2.4 |  |
| hamlet_02 | Bridle Rock | hamlet | SteppeHosts | 3 | 3.7, -1.3 |  |
| hamlet_03 | The Mare Pools | hamlet | SteppeHosts | 3 | 2.2, -0.1 |  |
| hamlet_04 | Dry Sea Camp | hamlet | SteppeHosts | 3 | 2.1, 0.4 |  |
| hamlet_05 | The Bone Yards | hamlet | SteppeHosts | 3 | 3.0, -0.2 |  |
| hamlet_06 | Sweetwater Camp | hamlet | SteppeHosts | 3 | 3.5, 0.1 |  |
| hamlet_07 | The Lame Horse Camp | hamlet | SteppeHosts | 3 | 3.1, 0.8 |  |
| hamlet_08 | Wolfgrass Camp | hamlet | SteppeHosts | 3 | 3.7, -0.1 |  |
| hamlet_09 | The Farrier's Wells | hamlet | SteppeHosts | 3 | 3.1, -0.2 |  |
| hamlet_10 | High Grass Camp | hamlet | SteppeHosts | 3 | 2.2, 1.1 |  |
| hamlet_11 | Stonemark Hollow | hamlet | Wyrdkin | 3 | 1.1, 2.0 |  |
| hamlet_12 | The Salt Road Camp | hamlet | SteppeHosts | 3 | 3.6, 0.3 |  |
| hamlet_13 | Ember Grass Camp | hamlet | SteppeHosts | 3 | 2.4, 1.8 |  |
| hamlet_14 | Grimshaw's Mound | hamlet | Wyrdkin | 3 | 0.1, 2.0 |  |
| hamlet_15 | The Widow's Herd | hamlet | SteppeHosts | 3 | 2.7, -1.1 |  |
| hamlet_16 | Colt Creek | hamlet | SteppeHosts | 3 | 2.6, -0.5 |  |
| hamlet_17 | The Stone Horse | hamlet | SteppeHosts | 3 | 2.0, 0.2 |  |
| hamlet_18 | Bitter Well Camp | hamlet | SteppeHosts | 3 | 3.0, 0.8 |  |
| hamlet_19 | The Long Ride Camp | hamlet | SteppeHosts | 3 | 3.7, 0.2 |  |
| hamlet_20 | Milk Creek | hamlet | SteppeHosts | 3 | 3.2, 0.8 |  |
| hamlet_21 | Oxbridge | hamlet | EmberCrown | 3 | -2.0, 1.1 | shape_world |
| hamlet_22 | Grainthorpe | hamlet | EmberCrown | 3 | -0.9, -0.7 | shape_world |
| hamlet_23 | Ferrywick | hamlet | Netwardens | 3 | -3.0, -1.2 | shape_world |
| hamlet_24 | Sealgate | hamlet | LastWard | 3 | 0.4, -0.5 | shape_world |
| hamlet_25 | The Muster Field | hamlet | FreeCompanies | 3 | -0.4, -2.2 | shape_world |
| hamlet_26 | Final Bond | hamlet | FreeCompanies | 3 | 1.3, -2.6 | shape_world |
| hamlet_27 | Glassmarket | hamlet | Wellkeepers | 3 | 0.3, -3.3 | shape_world |
| hamlet_28 | The Last Water | hamlet | SteppeHosts | 3 | 1.7, -1.6 | shape_world |
| hamlet_29 | Coldforge | hamlet | IronholdClans | 3 | -2.8, 2.1 | shape_world |
| hamlet_30 | Last Bell | hamlet | GreyCloister | 3 | 1.0, -0.8 | shape_world |

---

## How it works

### The pipeline: data first, then the map

The ground and the layout are data. Plain Python works it out; editor scripts put it in the map. A full rebuild of the Sundered Reach goes:

```mermaid
flowchart TD
    G["gen_heightmap.py<br/>base terrain, seed 20261217"] --> S["shape_world.py --build<br/>lore-map country, rivers, lakes,<br/>31 settlements, 41 roads, lands, resources"]
    S --> D[("Data/World/*.json<br/>sundered_reach_height.bin")]
    D --> U["shape_world.py<br/>unpack heightmap to Saved/Terrain"]
    U --> ST["stamp_start_town.py<br/>valley, river and overlook"]
    ST --> CK["check_start_town.py<br/>must end '0 checks failed'"]
    CK --> IT["import_terrain.py (editor)"]
    IT --> PS["place_settlements.py (editor)"]
    PS --> DW["dress_world.py (editor)"]
    DW --> PW["place_wildlife.py (editor)"]
    PW --> BT["build_start_town.py (editor)"]
    BT --> PC["place_chests_and_bells.py (editor)"]
    D --> PD["plan_discoveries.py<br/>Content/DarkAge/Data/Discoveries.json"]
```

Which script builds what (the [Editor Scripts and Tools](Editor-Scripts-and-Tools) page has each one's parameters and run commands):

| Script | Kind | Builds |
|---|---|---|
| `gen_heightmap.py` | plain Python | `Saved/Terrain/sundered_reach.r16`, the base terrain: lowlands, a river valley, a ridged range along one edge, a terraced plateau, a fall to sea level at two edges. Deterministic by `SEED = 20261217` |
| `build_sundered_reach.py` | editor | Stage 1: creates `Lvl_SunderedReach` with the 8 km landscape from the `.r16`. Needs a real editor session (the merged heightmap is baked on the GPU over about 240 ticks) |
| `plan_settlements.py` | plain Python | The original site plan from the heightmap alone: flat dry sites kept apart (2 cities, 2 holds, 5 towns, 14 villages, 20 hamlets by its `KINDS` table) joined by a nearest-neighbour tree plus a few loops; faction by area of the map; names are placeholders |
| `shape_world.py` | plain Python | Turns the empty basin into the lore-map country and writes `sundered_reach_height.bin`, adds `shape_world` settlements and roads, `site_names.json` entries, `sundered_reach_water.json`, `sundered_reach_lands.json`, `sundered_reach_resources.json`. `--build` needs numpy and scipy (about half a minute); without it, it only unpacks the finished heightmap |
| `survey_land.py` | plain Python | `sundered_reach_land.json` |
| `import_terrain.py` | editor | Puts the heightmap onto the existing landscape; saves only if the landscape's heights match the file ("SR terrain" in the log) |
| `place_settlements.py` | editor | Stage 2: grey-box houses, halls, walls and towers (label `SR_`), one `ADASettlement` per site (`SR_Settlement_<id>`, region `Region_<id>`) with founding roles and its land survey |
| `dress_world.py` | editor | Stage 3: ground material, foliage, rocks, real houses from the house kit, props, street lamps tagged `DA.Lantern`, the mood director (all `SR_dress_`); follows curved roads and keeps plants, houses and walls out of water |
| `place_wildlife.py` | editor | 28 hunting-ground spawn regions and town animals (`WL_`) |
| `stamp_start_town.py`, `check_start_town.py`, `build_start_town.py`, `start_town_layout.py` | plain Python / editor | The starting town (`ST_`) |
| `move_player_start.py` | editor | Puts the PlayerStart at the edge of `town_04`, 13 m back, facing it. Does nothing once `build_start_town.py` has run |
| `place_chests_and_bells.py` | editor | 24 barrow chests and 14 buried bells (`TR_`) |
| `plan_discoveries.py` (`scripts/data`) | plain Python | Puts the 53 discovery places on the terrain |
| `build_hollow_level.py`, `place_gate_in_test_map.py` | editor | `Lvl_Hollow` and its gate |

Every editor script removes only its own labelled actors first (`SR_`, `SR_dress_`, `WL_`, `ST_`, `TR_`), so each is safe to re-run. They must be copied to a path without spaces and run with the editor otherwise closed.

### Terrain shaping (`shape_world.py`)

What `Docs/TDD/15-World-Terrain.md` records it changed:

- The basin west of the steppe was 48% of the map, below sea level, with no water drawn. It is now the country of `Docs/Lore/Maps`: heartland, Great Marsh, Rootwood, Coinsworn Downs, Ashen Waste, Red Waste, a west and south coast.
- Four rivers, four lakes and two sets of salt pans are cut into the ground.
- 31 new settlements give all ten powers a home, with 41 new roads that bend round hills and cross rivers at five fords.
- The straight steps the noise generator left where it repeats are closed.
- The ground inside `start_town_exclusions.json` is left bit for bit as before, for `stamp_start_town.py` to shape.

To change the world, edit the tables in `shape_world.py` (`RIVERS`, `LAKES`, `NEW`, `ROADS`, `LANDS`, `RES`, `PANS`) and run it with `--build`. The same seed gives the same map.

The lore maps the terrain follows are SVGs in `Docs/Lore/Maps`: `Physical.svg`, `Political.svg` ("The Sundered Reach — the ten powers") and `World.svg`.

### The starting town: Lower Brant

Site `town_06`, Lower Brant, a Hearthcrown town ("A river port of barges, ropewalks, and warehouses smelling of tar"), at about (-751, 2359) m. New players start on an overlook and see the owner's reference picture: a palisaded village on a river island, a stone watchtower, gates and timber bridges, a winding road, fields and forested mountains at dawn. The layout is measured off that picture (a pixel in it is a spot on the valley floor) and built 1.6 times its size so 100 players fit.

| Setting (`start_town_layout.py`) | Value | Meaning |
|---|---|---|
| `SCALE` | 1.6 | Town size compared with the picture |
| `ORIGIN` | (-83200, 206400) cm | The overlook |
| `YAW` | 63 degrees | Where the overlook faces; the dawn sun comes up on the right |
| `STARTS` | 12 columns x 10 rows, 3 m apart | 120 `PlayerStart` actors on the overlook |
| `SQUARE_CLEAR` | 15 m | Kept free round the square for the shrine, bank, stations and gather nodes |
| `SEED` | 20261222 | |
| `GARDEN` | (1350, -1500) to (2550, 1500) cm from the square | Where `FDASettlementPlanner::PlanFarm` puts the town's plots |
| `ZONES` | three circles | Where the terrain stamp may change the ground |

The town has a wall on a closed curve, a stone tower, three gates (main, east, west), a moat ring, a river in and a river out, bridges at each gate plus one on the right-hand road, roads, fields, fences and woods. The river's surface is 1.5 m above sea level and drains through a lake towards the River Longwater; since the Longwater's water is not drawn, the town's water ends at an open edge at the lake's southern outlet.

Three exclusion circles in `Data/World/start_town_exclusions.json` keep other scripts out (`shape_world.py` leaves the ground as is; `dress_world.py` plants nothing inside, only paints roads and fields; `place_chests_and_bells.py` and `plan_discoveries.py` place nothing there):

| ID | Centre (cm) | Radius | Why |
|---|---|---|---|
| `start_town` | (-74900, 234700) | 600 m | town, river ring, fields, overlook, roads; terrain reshaped, own water |
| `start_town_valley` | (-28700, 324500) | 950 m | valley and mountains in the opening view; terrain reshaped, own water |
| `start_town_lake` | (-106800, 169000) | 250 m | lake where the town's river ends; terrain reshaped, own water |

Order of work (editor closed; editor scripts copied to a folder without spaces):

1. Copy the art packs the town needs into `Content` with `scripts/tools/migrate_assets.py` (local only, never committed).
2. `python scripts/editor/shape_world.py`
3. `python scripts/editor/stamp_start_town.py` (writes the valley into the `.r16`, keeping the untouched file as `sundered_reach_before_town.r16`, and the town into the site plan and names)
4. `python scripts/editor/check_start_town.py` must end with `0 checks failed` (room for 100 players at 60 square metres each, no overlaps, no holes in the wall, dry roads, walkable slopes, a clear way from the overlook to the square)
5. In a real editor, one at a time: `import_terrain.py`, `place_settlements.py`, `dress_world.py`, `place_wildlife.py`, `build_start_town.py`. The last should log `ST placed ... 0 assets missing` and `ST save=True`. Leave out `move_player_start.py`.

`place_settlements.py` gives the town its people but no grey houses. To resize the town change `SCALE`; houses, fields, fences, roads and trees are tables in `start_town_layout.py`. After terrain, river or road changes repeat steps 3 to 5; after mesh changes run `build_start_town.py` alone. Things to tune in the editor: house door sides (last number of `house_a`, `house_b`, `house_c` or `tower` in `ASSETS`), gate roof yaw in `Town._gate`, chimney smoke (the first particle system with "chimney" or "smoke" in its name), and `WATER_MATERIALS` in `build_start_town.py`.

### Runtime: `UDAWorldPopulatorSubsystem`

Module `DA`, `Source/DA/Public/DAWorldPopulatorSubsystem.h`. A world subsystem created in every game world. In `OnWorldBeginPlay`, on the server or a standalone game (never on a client), and only if the level holds no `ADARespawnShrine` yet (hand-placed content is respected):

- In a map whose name contains `Lvl_SunderedReach`, it reads `<project>/Data/World/sundered_reach_sites.json` (`ParseSitesJson`: `id`, `kind`, `x`, `y`, `z`, `faction`; sites without an ID are skipped) and calls `PopulateSunderedReach`. If the file can't be read it logs an error naming the staging rule.
- In a map whose name contains `Lvl_Hollow`, it calls `PopulateHollow`.

`PopulateSunderedReach`:

1. Spawns the wilds zone: an `ADAZoneRiskVolume`, tier `Partial`, half extents 450,000 x 450,000 x 100,000 cm, priority 0, named "Sundered Reach Wilds".
2. For each site of kind `city`, `hold`, `town` or `village`:
   - `SpawnSettlementKit` at the site (see the table below);
   - if no `ADASettlement` stands within 65 m, spawns one configured with region = the site ID and the site's faction (default `Faction_EmberCrown`); otherwise uses the placed settlement's region;
   - an `ADAJobBoard` at (-250, +250) cm with the settlement's region;
   - an `ADALoreMarker` at (+220, +220) cm titled "<id> Milestone";
   - a `Safe` zone volume, half extents 4,500 x 4,500 x 10,000 cm, priority 10.
3. Every other site becomes an `ADAEnemySpawnRegion` named after the site: a `ruin` gets the next of the four lore bosses as a `BossLair` and a `Full` zone (3,500 x 3,500 x 10,000 cm, priority 5); otherwise the table is `OutlawCamp` for the site's faction, or `Wilds` if it has none.
4. Spawns an `ADASkyWeatherDriver` with region `SunderedReach`, and registers `SunderedReach` and every site ID as weather regions (see [World Time and Weather](World-Time-and-Weather)).
5. Logs "Populated Lvl_SunderedReach: N settlements (shrines/stations/nodes), M enemy regions".

The settlement kit (`SpawnSettlementKit`), offsets from the site centre in cm:

| Actor | Offset |
|---|---|
| `ADARespawnShrine` (named after the site ID) | (0, 0) |
| `ADABankVault` | (0, -350) |
| `ADACraftingStation` Workbench | (400, 0) |
| `ADACraftingStation` Forge | (-400, 0) |
| `ADACraftingStation` Tannery | (0, 400) |
| `ADACraftingStation` Hearth | (250, 250) |
| `ADAGatherNode` Tree | (1400, 600) |
| `ADAGatherNode` Rock | (-1400, 600) |
| `ADAGatherNode` IronVein | (600, -1400) |
| `ADAGatherNode` HerbPatch | (-600, -1400) |
| `ADAMerchant` | (-250, -250) |

`PopulateHollow`: a `Partial` zone "Hollow Proving Grounds" (100 x 100 x 50 m), a `Safe` zone "Hollow Shrine" (11 x 11 x 20 m) at (0, 0, 100), the settlement kit at (0, 0, 100) with the shrine named "Hollow Arena Shrine", a "Hollow Proving Stone" lore marker, two enemy spawn regions of radius 15 m (`Hollow_Outlaws` at (2200, 0) with `OutlawCamp`, `Hollow_Wilds` at (-2200, 0) with `Wilds`), a sky driver on region `Lvl_Hollow`, and that weather region.

### Packaging

`Config/DefaultGame.ini` stages `../Data/World` (relative to Content) as UFS, because the populator (server) and the minimap (client) read the site file at run time: "Without it a packaged Sundered Reach has no settlements or enemies." `DarkAge/Data` is staged the same way for the content JSON files.

### `ADAInstancedScatter`

Module `DA`, `Source/DA/DAInstancedScatter.h`. Static level dressing (foliage, rocks, building parts, props) as hierarchical instanced static meshes: one component per mesh, material and collision combination. The editor scripts fill it and it is saved with the level, so it is the same on server and clients and needs no replication. Re-running a script destroys the actor and fills a new one.

- `AddInstances(Mesh, Materials, Transforms, bCollision, CullEnd)` adds world-space instances. With `bCollision` the component uses `BlockAll` and affects navigation; without, `NoCollision`. `CullEnd` above 0 sets cull distances from 80% to 100% of it.
- Every scatter actor carries the tag `DA.Scenery`; villagers' ground traces look past anything with that tag (`DASimulationNpcProxySubsystem`).
- `dress_world.py` makes one per group, with these collision and cull settings:

| Group | Collision | Cull distance |
|---|---|---|
| houses | yes | 2,500 m |
| trees | yes | 2,500 m |
| rocks | yes | 1,500 m |
| props | yes | 400 m |
| shrubs | no | 400 m |
| grass | no | 90 m |

---

## Server authority and replication

- The populator runs on the server only. Everything it spawns that clients need (shrines, stations, nodes, merchants, boards, markers, settlements, enemies, the sky driver) replicates through its own class; zone volumes and spawn regions are server-side.
- Landscape, grey boxes, scatter actors, lanterns, the mood director and town animals are saved in the level, so every machine already has them; nothing is sent.
- The minimap reads the site file on each client for roads and settlements.

---

## Data assets, settings and content

| File | Holds | Read by |
|---|---|---|
| `Data/World/sundered_reach_height.bin` | the finished heightmap, zlib-packed | `shape_world.py` (unpacks to `Saved/Terrain/sundered_reach.r16`) |
| `Data/World/sundered_reach_sites.json` | `seed` (17), 75 `sites` (id, kind, x, y, z, faction, buildings; some name, layout, water_m, origin), 94 `roads` | `UDAWorldPopulatorSubsystem`, `UDATownGrowthSubsystem`, the minimap, the year test harness, every editor script |
| `Data/World/site_names.json` | per site: Name, Region, Faction, Kind, KnownFor | editor scripts, content importer |
| `Data/World/sundered_reach_water.json` | sea, lakes, rivers, pans, fords | `dress_world.py`, `place_chests_and_bells.py`, `plan_discoveries.py` |
| `Data/World/sundered_reach_lands.json` | 13 named lands | not read by code yet |
| `Data/World/sundered_reach_resources.json` | 14 deposits | not read by code yet |
| `Data/World/sundered_reach_land.json` | per-settlement land survey | `place_settlements.py` (into `FDATownLand`) |
| `Data/World/start_town_exclusions.json` | three keep-out circles | `shape_world.py`, `place_chests_and_bells.py`, `plan_discoveries.py` |
| `Data/World/discoveries_source.json` | hand-written discovery places | `plan_discoveries.py` |
| `Content/DarkAge/World/M_SR_Ground`, `T_SR_RoadMask` | ground material and road mask | `dress_world.py` |

Project settings that touch the map: `[/Script/DAUI.DAUISettings]` `WorldMin` / `WorldMax` for the map screen; the minimap's road file entry in `UDAUIMinimapSettings`.

---

## Saving

The map itself is not saved by the server; it is the level. What changes in it is saved by the systems that own it: settlement people ([NPC Simulation](NPC-Simulation)), structures (`DAStructures`), chests and bells (`DATreasures`), discoveries (`DADiscoveries`, `DAFirstFinders`), and the world clock (`DAWorldClock`). See [Server Persistence](Server-Persistence).

---

## Console and admin commands

There are no map-specific `da` commands. Useful neighbours: `da gotosite <place>` (exploration), teleport and spawn commands (see [Admin Suite and Debugging](Admin-Suite-and-Debugging)).

---

## Tests

| Test | Covers |
|---|---|
| `DA.Simulation.WorldYear` | A one-year run over the real site file, with founding roles mirrored from `place_settlements.py` |
| `DA.Simulation.WorldContent` | The imported world content pack data (`Docs/TDD/13-World-Content.md`) |
| `DA.Simulation.WorldNames` | `FDAWorldNames`: faction and region names from `Content/DarkAge/Data/World.json` |

`check_start_town.py` is a plain Python check of the starting-town layout (about a minute) and exits with 1 if any check fails. `plan_discoveries.py --check` verifies the discovery plan against the terrain.

---

## Known gaps and open work

- Water is drawn and swimmable since the world refresh, but water surfaces and shores were checked by eye on the PC only; a dedicated server and several swimmers have not been tried.
- The lands file is copied into the weather effects settings by hand; nothing reads it or the resources file directly at run time (no biome-based planting or mood).
- The site file has no `ruin` kind, so `PopulateSunderedReach` never makes a `BossLair` or a `Full` zone in the Sundered Reach; the four lore bosses do not spawn there on their own.
- Every site that is not a city, hold, town or village becomes an enemy spawn region. All 30 hamlets have a faction, so each hamlet site gets an `OutlawCamp` spawn region on top of its settlement, its NPCs and no safe zone.
- Region names differ between sources: `place_settlements.py` names a settlement's region `Region_<site id>`, `site_names.json` lists `Region_<Name>`, and a settlement the populator spawns itself (none within 65 m) uses the bare site ID.
- `Hollow_Outlaws` in `Lvl_Hollow` asks for an `OutlawCamp` without a `StarterFaction`, so `CreateOutlawCampTable` returns no table and that region stays empty (the log warns).
- Grey-box houses remain wherever the house kit is not on the machine.
- World Partition streaming settings and `scripts/partition-world.ps1` exist, but the conversion has not been run on the current map, so the Sundered Reach is still one persistent level.

---

## Related pages

- [World Time and Weather](World-Time-and-Weather)
- [Wildlife and Animals](Wildlife-and-Animals)
- [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)
- [Barrow Dungeons and Treasure](Barrow-Dungeons-and-Treasure)
- [Exploration and Discoveries](Exploration-and-Discoveries)
- [Editor Scripts and Tools](Editor-Scripts-and-Tools)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [NPC Simulation](NPC-Simulation)
- [Living Towns](Living-Towns)
- [World and Lore](World-and-Lore): the powers, the Rootrot and the lore maps
- [UI, HUD and Minimap](UI-HUD-and-Minimap): the map screen and minimap
- [Dedicated Server and Hosting](Dedicated-Server-and-Hosting): choosing the map when hosting

Source files and docs:
- https://github.com/Raio-Core/DA/blob/master/Source/DA/Public/DAWorldPopulatorSubsystem.h
- https://github.com/Raio-Core/DA/blob/master/Source/DA/Private/DAWorldPopulatorSubsystem.cpp
- https://github.com/Raio-Core/DA/blob/master/Source/DA/DAInstancedScatter.h
- https://github.com/Raio-Core/DA/blob/master/Data/World/sundered_reach_sites.json
- https://github.com/Raio-Core/DA/blob/master/Docs/TDD/13-World-Content.md
- https://github.com/Raio-Core/DA/blob/master/Docs/TDD/15-World-Terrain.md
- https://github.com/Raio-Core/DA/blob/master/Docs/TDD/16-Starting-Town.md
- https://github.com/Raio-Core/DA/tree/master/Docs/Lore/Maps
