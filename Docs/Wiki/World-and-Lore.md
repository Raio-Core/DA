# World and Lore

DarkAge is set in **the Sundered Reach**, a cold, wet, iron-poor land on the western coast of the continent of **Vesterholm**. Its people still call the settled heartland **the Broken Hundreds**, after the shire districts of a fallen kingdom. A blight called **the Rootrot** grows up through the soil from pale, cold roots, and ten powers share, tax and fight over what the blight has not taken. This page is a reference to that setting: names, powers, geography, the Rootrot, the Order of the Ashen Bell, history and customs. It also shows where each piece of lore appears in the game's data and code, and which parts of the source pack disagree with each other.

> Sources: [Docs/Lore/Lore.md](https://github.com/Raio-Core/DA/blob/master/Docs/Lore/Lore.md) (240 lore pieces), [Docs/Lore/WorldPack.md](https://github.com/Raio-Core/DA/blob/master/Docs/Lore/WorldPack.md) (the full world pack, about 7,400 lines), the maps in [Docs/Lore/Maps](https://github.com/Raio-Core/DA/tree/master/Docs/Lore/Maps), [Content/DarkAge/Data/World.json](https://github.com/Raio-Core/DA/blob/master/Content/DarkAge/Data/World.json), and the files in [Data/World](https://github.com/Raio-Core/DA/tree/master/Data/World). Lore text is summarized here, not pasted. Read the pack for the full prose.

---

## Canon names

| Thing | Name | Notes |
|---|---|---|
| World (title name) | the Sundered Reach | The owner ruled on Dec 17 2026 that this is the primary name, "on maps, in law, and in this pack's headings" (top of WorldPack.md). |
| Byname | the Broken Hundreds | The settled heartland. The "hundreds" were the old order's shire districts. Older rolls in the pack use this as the world's name; read it as the Sundered Reach. |
| Continent | Vesterholm | The only continent people of the Reach know first hand. |
| Blight | the Rootrot | Pack placeholder name was "the Pall". |
| Ten powers | see below | Five "elder" powers and five "new" ones. |

`World.json` holds exactly these values: `WorldName` "the Sundered Reach", `WorldByname` "the Broken Hundreds", `Continent` "Vesterholm", `BlightName` "the Rootrot".

### How names reach the game

Faction and region **IDs never change**, so saves, the war map and standing keep working when a display name changes. Only display names come from data. `FDAWorldNames` (`Source/DASimulation/Public/World/DAWorldNames.h`) reads `Content/DarkAge/Data/World.json` once on first use and turns IDs into display text ("Region_GreatMarsh" becomes "the Great Marsh", "Faction_EmberCrown" becomes "the Hearthcrown"). An ID the file doesn't know is made readable instead ("Region_OldMill" becomes "Old Mill"). It is used by quests and dialogue (`DAQuestSubsystem.cpp`, `DADialogue.cpp`), war banners (`DAWarBanner.cpp`) and the Living Chronicle (`DAChronicle.cpp`).

Several faction IDs come from earlier placeholder names (`Faction_EmberCrown` for the Hearthcrown, `Faction_Wyrdkin` for the Barrow Clans, `Faction_GreyCloister` for the Order of the Ashen Bell, `Faction_SteppeHosts`, `Faction_FreeCompanies`). They were kept on purpose ([13-World-Content](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/13-World-Content.md)).

---

## The ten powers

### Summary table

| ID | Display name (`World.json`) | Adjective | Capital | Self-name in later lore | Kind of people | Home ground (pack) | Regions in `World.json` |
|---|---|---|---|---|---|---|---|
| `Faction_EmberCrown` | the Hearthcrown | Hearthcrown | Kingshearth | (same) | The crowned realm. Lowland lords under one king. | The Hearthlands: corn heartland, centre-west | 199 |
| `Faction_Wyrdkin` | the Barrow Clans | Barrow | Mound of the First Fire | (same) | Kin and clan first. They bury their dead in barrows and hold councils on them. | The Barrowdowns, north-east uplands | 199 |
| `Faction_GreyCloister` | the Order of the Ashen Bell | Ashen Bell | Bellhouse Prime | (same) | A religious order that tends the sick and fights the Rootrot with salt, spades and fire. | The Bellmarch, centre | 200 |
| `Faction_SteppeHosts` | the Saltgrass Hosts | Saltgrass | The Salt Lick Camps | (same) | Horse nomads of the open grass. | The Saltgrass Sea (steppe), east | 200 |
| `Faction_FreeCompanies` | the Coinsworn Companies | Coinsworn | Bondwick | (same) | Mercenary companies bound by sealed contracts. | The Coinroad, south-centre | 193 |
| `Faction_Netwardens` | the Netwardens | Netwarden | Mudhaven | the League of the Nine Ferries | River and coast fishers, ferrymen and traders. | The coast and the Longwater mouth, west | 98 |
| `Faction_IronholdClans` | the Ironhold Clans | Ironhold | Gatesharn | the Highdelve Folk | Mountain miners and smiths. | The Cairn Hills and Iron Peaks, north | 99 |
| `Faction_Rootwise` | the Rootwise | Rootwise | Stiltmere | the Reedwater Folk | Marsh dwellers who keep root-ledgers. | The Great Marsh (the Fenwick), west-centre | 100 |
| `Faction_LastWard` | the Last Ward | Last Ward | Whitewall | the Sealholders of Vessholde | The last remnant of the fallen old order: one walled city. | Whitewall enclave, centre | 100 |
| `Faction_Wellkeepers` | the Wellkeepers | Wellkeeper | Firstwell | the Sunroad Caravans | Southern caravan folk who hold the wells and the salt road. | The Red Waste and the Suthran Track, south | 100 |

The "Regions" column counts entries in `World.json` `Regions` that name that faction (1,488 settlement names in all, from the pack's 1,500 settlement rolls). Twelve more regions are land features with no faction: the Great Marsh, the Saltgrass Steppe, the Red Waste, the Rootwood, the Cairn Hills, the Iron Peaks, the Wolfback Hills, the River Longwater, the River Brant, the River Keld, Salt Creek and the Widow Sea.

The "self-names" come from lore pieces 201 to 240, where the five newer powers "also appear under their own self-names" (WorldPack.md, "Lore 201–240"). So [Lore.md](https://github.com/Raio-Core/DA/blob/master/Docs/Lore/Lore.md) talks about the League of the Nine Ferries, the Highdelve Folk, the Reedwater Folk, Vessholde and the Sunroad Caravans. These are the same powers as the Netwardens, Ironhold Clans, Rootwise, Last Ward and Wellkeepers.

### The five elder powers

**The Hearthcrown.** Holds the slow-river lowlands "by right of sword and seal". Every village owes a share of the harvest, able hands in time of war and lodging for riders. In return the crown keeps the roads, hangs thieves and judges disputes. The present king's grandfather broke the feuding lords and set "one law, one coin, and one measure of grain" (the Hearthcrown's Peace). The richest land, and the land the Rootrot hits hardest: rich, wet river bottoms. Its coin is the Hearthpenny. Its law is given at the Hundred Moots under a thorn tree.

**The Barrow Clans.** Keep to the high valleys and stony ground. Loyalty goes to kin, then clan, and only last to any king. Chiefs are chosen, and can be unmade, by heads of households. Wrongs are settled by blood-price where possible and by feud where not. Hospitality is law: a guest fed at the fire may not be harmed under that roof. Their poor, high, dry ground holds out against the Rootrot best. Oaths are sworn at the Nine Stones.

**The Order of the Ashen Bell.** Began as brethren who nursed the sick in the years of the great dying. Its members renounce land, marriage and personal gold. Its houses stand at crossroads and beside fouled wells. It answers to no crown or chief, so it is "trusted by all and resented by all in turn". When the Rootrot takes a village, the Order comes with salt, spades and fire, and stays to bury the dead. It keeps the reckoning of what cleansing costs, and the closely guarded maps of cleansed and relapsed ground. See [The Order of the Ashen Bell](#the-order-of-the-ashen-bell) below.

**The Saltgrass Hosts.** Horse people who own little they cannot carry and scorn walls. A word given at a shared fire binds unto death. Herds move with the grass each spring. Each autumn they come down to trade horses, hides and salt meat for grain, iron and cloth. They count value in mares and geldings (the "Saltgrass Hosts' Mare"), not coin. They are the Wellkeepers' hired outriders, so they have never raided the Wellkeepers.

**The Coinsworn Companies.** Fighting bands who sell their spears by the season under contracts sealed before witnesses. A company that breaks faith never finds work again. In hard winters they grow "lean and dangerous". The game keeps them **neutral by design** in faction wars: "mercenaries sell to whoever pays" (`Config/DefaultGame.ini`).

### The five newer powers

**The Netwardens (the League of the Nine Ferries).** Hold the lower river, its mouth and about forty miles of coast either side. They live by eel and herring, ferry tolls, salt pans and carrying trade. "All their law is spoken over a wet rope", so a bargain struck ashore can be denied. Nine ferry keepers founded the League with an oath: no ferry refuses the poor in flight, none carries soldiers to war without the League's leave, and every ferry answers any other's bell. They pay the Order in fish and silver for root-cutters, and grow rich ferrying Hearthcrown grain past drowned roads.

**The Ironhold Clans (the Highdelve Folk).** Hold the iron mountains at the northern edge. They dig bog iron and mountain ore and sell blades, mail, ploughshares and horseshoes to anyone who can pay. "An Ironhold hold has never been taken by storm." A smith's mark is a person's whole inheritance. Roots do not climb bare rock, so the Rootrot troubles them least in person and most in trade. They feud with the Barrow Clans over two stolen passes and an unpaid bride-price of swords.

**The Rootwise (the Reedwater Folk).** Live on stilts and mounds in the great marsh, "where no horse can reach and no army has ever burned". They live by wildfowl, fish, reed work and guiding. Every family keeps a root-ledger cut into bone, a tally of roots found, burned or left sleeping under the water. They say "the wet roots sing before they spread". The Order once called this heresy and now sends novices to learn from them.

**The Last Ward (the Sealholders of Vessholde).** All that remains of the old order: one walled city and the farmland within a day's ride. The old measures, courts and rolls are still kept, and a debt in the city rolls "can be collected in towns that have forgotten the city's name". Its great custom is the Reading of the fallen kings' names. It is the most frightened of the Rootrot, because its rolls record the blight's first coming. The Barrow Clans call it "a tomb that charges rent". The faction data names the city Whitewall. Lore pieces 201 to 240 call it Vessholde.

**The Wellkeepers (the Sunroad Caravans).** Cross the dry waste south of the Hundreds with salt, dried fruit, glass and iron. "Their whole law is water": shares in each well are inherited, fought over and married for, and a caravan's march order is set by seniority of share. Saltgrass outriders guard them. The Rootrot cannot grow where there is no water to carry it, though one fouled well cost them a season, and since then they carry Order-blessed ash in every water cart.

### Relations

From the profiles in WorldPack.md Part Five and the elder-power lore:

| Power | Notable ties and feuds |
|---|---|
| Hearthcrown | Feuds with the Barrow Clans. Claims the Last Ward's allegiance and is refused every year. Buys Rootwise knowledge at "prices the Crown calls theft and pays anyway". |
| Barrow Clans | Feud with the Hearthcrown, the Order of the Ashen Bell and the Ironhold Clans. Raid Netwarden winter stores. |
| Order of the Ashen Bell | Oldest ally of the Last Ward. Feud with the Barrow Clans. Paid by the Netwardens for root-cutters. |
| Saltgrass Hosts | Outriders for the Wellkeepers. Feud with the Coinsworn Companies. Feared by the Rootwise, whose marsh founders their horses. |
| Coinsworn Companies | Feud with the Hearthcrown and the Saltgrass Hosts. Hired by everyone, including the Last Ward "by the year". |
| Netwardens | Hated by the Rootwise for damming and netting the marsh edge. Hire the Coinsworn but "never trust twice". |
| Ironhold Clans | Sell to the Hearthcrown and the Coinsworn alike. Lend the Order "neither men nor money, only goods at full price". Trade with the Wellkeepers. |
| Rootwise | Hate the Netwardens, fear the Saltgrass Hosts, sell knowledge to the Hearthcrown. |
| Last Ward | Allied with the Order. Feuds with the Wellkeepers over tolls and measures. |
| Wellkeepers | Feud with the Last Ward. Trade with the Ironhold Clans. See the Barrow Clans "as weather: dangerous, seasonal, and not to be argued with". |

**In the game today.** The war map in `Config/DefaultGame.ini` (`[/Script/DALivelihoods.DALivelihoodSettings]`) is marked in a comment as a proposal until the owner settles the politics. It has three wars:

| Side A | Side B |
|---|---|
| `Faction_EmberCrown` (Hearthcrown) | `Faction_SteppeHosts` (Saltgrass Hosts) |
| `Faction_EmberCrown` (Hearthcrown) | `Faction_Wyrdkin` (Barrow Clans) |
| `Faction_GreyCloister` (Order of the Ashen Bell) | `Faction_Wyrdkin` (Barrow Clans) |

Any pair that names the Coinsworn Companies is ignored. The five newer powers have archetype presets and names, but no wars yet.

---

## Geography

### Scale and layout (lore)

The pack's world bible (WorldPack.md Part Seven) uses a 0 to 100 grid, x east and y south, with one unit about 6 miles. The full map is roughly 600 miles on each side, "a country a rider crosses in a month, an army in a season". The Reach is where the climate bands meet, so within a few days' ride you pass from mine to marsh, cornland to steppe, sea port to walled city.

| Climate band | Where | Life |
|---|---|---|
| Ice Band | Far north, past the Ironhold peaks | Sea ice. No permanent settlement known. |
| Cold Band | Ironhold valleys, Barrow uplands | Barley and oats, cattle and sheep. Snow for five months. |
| Corn Band | Hearthlands, Bellmarch, river valleys | Wheat, rye, barley, orchards. "Every war is fought over it." |
| Grass Band | Eastern steppe | No rain-fed crops. Wealth walks on four legs. |
| Dry Band | Southern waste | Wells are a fortune. Wellkeeper country. |

### Lands of the Reach (lore)

| Land | Grid (x, y) | Who | Character |
|---|---|---|---|
| The Cairn Hills and Iron Peaks | x 22–56, y 4–22 | Ironhold Clans | The northern wall. Mines, the Long Stair and the Howling Gap. Snow nine months of the year on the high tops. |
| The Wolfback Hills | x 58–78, y 12–30 | Barrow Clans border | A wooded ridge (the Wolfwood) between the Barrow uplands and the steppe. |
| The Barrowdowns | x 56–84, y 4–28 | Barrow Clans | Turf upland covered in burial mounds. Mound villages, no towns. |
| The Hearthlands | x 14–48, y 30–58 | Hearthcrown | The corn heartland, the densest settlement. Kingshearth near the centre. |
| The Bellmarch | x 42–64, y 34–58 | Order of the Ashen Bell | Good cornland cut by the burned belt of the Ashen Waste. Every village keeps a bell. |
| Whitewall and the Ward's farmland | Centred on (49, 52) | Last Ward | A circle barely twelve miles across. The smallest and richest territory. |
| The Great Marsh (the Fenwick) | x 8–30, y 44–64 | Rootwise | Reed, mere, causeway and stilt villages. The King's Causeway crosses it, and the Reedmere lies at its heart. |
| The Coast and the Longwater Mouth | x 2–16, y 36–72 | Netwardens | Eel beds, herring stations, salt pans. Port Anselm (Hearthcrown) at the north end, Mudhaven on piles at the river mouth. |
| The Saltgrass Sea | x 64–99, y 28–72 | Saltgrass Hosts | Open steppe. Distance is measured in wells. |
| The Coinroad Country | x 34–62, y 60–80 | Coinsworn Companies | Muster fields, pay towns and guarded crossings along the southern road. |
| The Rootwood | x 26–40, y 56–66 | (Hearthlands) | Straight trees and "undergrowth that grows wrong". The worst Rootrot growth. No village inside it has stood for twenty years. |
| The Red Waste | x 16–84, y 80–100 and beyond | Wellkeepers | Cracked pans and dead trees. The Suthran Track runs well to well. Nine more days south to the Salt Sea. |

**Rivers:** the River Longwater (Ironhold foothills, through the Hearthlands and the Great Marsh, to the Widow Sea, with Mudhaven at its mouth), the River Brant (a fast hill river that turns "a hundred mill wheels and drowns a dozen men a year"), the River Keld (Wolfback Hills into the steppe), and Salt Creek (seasonal).

**Seas:** the Widow Sea (west), the Coldwater (north), the Salt Sea (south, with Sahrem beyond it), and the Tide Flats at the Longwater mouth.

**Lands across the sea** (named only in sailors' talk): Isskar, the White Land (north-west), the Skerry Isles (west), Sahrem, the Sunlands (south), and Ossul, the Far Shore (east, past the steppe).

**Main roads:** the Salt Road (Port Anselm to Whitewall), the Coinroad (Whitewall to Firstwell), the Pilgrims' Way (Kingshearth to Bellhouse Prime and Last Bell), the Suthran Track (through the waste), the Drovers' Road (Last Barrow to Kingshearth), and the King's Causeway (across the Great Marsh). The pack gives full coordinates and a capital-to-capital travel table, for example Kingshearth to Bellhouse Prime in 5 mounted days and Bellhouse Prime to Whitewall in 2.

### The playable map: `Lvl_SunderedReach`

The game map is far smaller than the lore map. It is an 8 km square landscape (`WorldMin` (-400000, -400000) and `WorldMax` (400000, 400000) cm in `[/Script/DAUI.DAUISettings]`, `Config/DefaultGame.ini`). It was generated from data so no `.umap` merge is ever needed ([15-World-Terrain](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/15-World-Terrain.md)). The ground follows the lore maps: heartland, Great Marsh, Rootwood, Coinsworn Downs, Ashen Waste, Red Waste, and a west and south coast.

**Named lands** (`Data/World/sundered_reach_lands.json`, 13 entries, world cm, used by the editor scripts for planting, weather and mood):

| ID | Name | Biome | Climate | Centre (x, y) | Radii (x, y) |
|---|---|---|---|---|---|
| `Region_AshenWaste` | the Ashen Waste | rootrot | blight | 60000, 20000 | 45000, 45000 |
| `Region_RootwoodHeart` | the Rootwood Heart | rootrot | blight | -133000, -119000 | 26000, 23000 |
| `Region_GreatMarsh` | the Great Marsh | marsh | marsh | -238000, -42000 | 90000, 72000 |
| `Region_Rootwood` | the Rootwood | rootwood | wood | -139500, -112000 | 76000, 66000 |
| `Region_RedWaste` | the Red Waste | redwaste | dry | -10000, -315000 | 420000, 80000 |
| `Region_WidowCoast` | the Widow Coast | coast | coast | -325000, 30000 | 33000, 190000 |
| `Region_IronPeaks` | the Iron Peaks | mountain | mountain | -190000, 310000 | 230000, 100000 |
| `Region_CairnHills` | the Cairn Hills | mountain | mountain | 150000, 300000 | 170000, 90000 |
| `Region_WolfbackHills` | the Wolfback Hills | mountain | hills | 330000, 240000 | 90000, 80000 |
| `Region_CoinswornDowns` | the Coinsworn Downs | downs | heartland | -45000, -170000 | 125000, 76000 |
| `Region_LongwaterVale` | the Longwater Vale | heartland | heartland | -125000, 50000 | 150000, 120000 |
| `Region_BellwardMoor` | the Bellward Moor | moor | moor | 50000, 70000 | 100000, 120000 |
| `Region_SaltgrassSteppe` | the Saltgrass Steppe | steppe | steppe | 290000, -30000 | 190000, 230000 |

**Water** (`Data/World/sundered_reach_water.json`): the Widow Sea; four lakes (the Grey Mere, the Saltlick Springs, Heronstand Water, the Drowned Bell Pool); four rivers (the River Longwater, the River Brant, the Mere Water, Salt Creek); 39 salt-pan shapes; and five fords (three on the Longwater, one on the Brant, one on Salt Creek), each tied to the road that crosses it. The terrain doc notes that **river and lake water is not drawn yet**: the beds are cut but dry until a water piece reads this file.

**Resources** (`Data/World/sundered_reach_resources.json`, 14 deposits):

| Kind | Deposits (richness) |
|---|---|
| Salt | the Saltpan End pans (1.0), the Ferrywick pans (0.8), the Saltlick Springs (0.5) |
| Ore | the Gatesharn deeps (0.9), the Coldforge pits (0.7), the Bondwick bell-pits (0.5), the Red Bench diggings (0.6), the Hundred Step seam (0.5), the Mound levels (0.6) |
| Stone | the Whitewall quarry (0.8), the Barrowgate quarry (0.7), the Staithe cliffs (0.6) |
| Clay | the Eelford clay banks (0.8), the Reedhollow clay (0.6) |

### Settlements on the game map

`Data/World/sundered_reach_sites.json` (seed 17) holds **75 sites and 94 roads**. Their names, regions, factions and "known for" lines are in `Data/World/site_names.json`. The C++ that reads the sites:

- `UDAWorldPopulatorSubsystem` (DA module, server): when a level starts with no placed shrines, it reads the sites and places respawn shrines, crafting stations, gather nodes and enemy spawn regions.
- The minimap (`UDAUIMinimapSettings`, DAUI): settlement markers.
- `UDATownGrowthSubsystem` (DALivelihoods): founding towns.

`Config/DefaultGame.ini` stages `../Data/World` into packaged builds (`DirectoriesToAlwaysStageAsUFS`), because without it "a packaged Sundered Reach has no settlements or enemies".

| Kind | Count |
|---|---|
| city | 3 |
| town | 12 |
| hold | 4 |
| village | 26 |
| hamlet | 30 |
| **Total** | **75** |

| Power | Sites |
|---|---|
| Saltgrass Hosts | 39 |
| Barrow Clans | 7 |
| Hearthcrown | 7 |
| Coinsworn Companies | 5 |
| Order of the Ashen Bell | 4 |
| Netwardens | 4 |
| Wellkeepers | 3 |
| Rootwise | 2 |
| Last Ward | 2 |
| Ironhold Clans | 2 |

The Saltgrass Hosts' large share comes from the first generated map, which put a 48% basin in the east. The terrain pass added 31 settlements so every power has a home.

**Capitals and seats on the game map:**

| Site ID | Name | Kind | Power | Known for (from `site_names.json`) |
|---|---|---|---|---|
| `city_03` | Kingshearth | city | Hearthcrown | Seat of the Hearthcrown, between the river ford and the black oak hall. |
| `city_01` | The Salt Lick Camps | city | Saltgrass Hosts | The great gathering ground where the hosts trade horses and settle marriages. |
| `city_02` | Horsefair Hollow | city | Saltgrass Hosts | Becomes the largest horse market in the Hundreds each autumn. |
| `town_07` | Bellhouse Prime | town | Order of the Ashen Bell | Mother house of the Order. Its bells are rung each dusk toward the waste. |
| `town_08` | Bondwick | town | Coinsworn Companies | Where the Coinsworn sign, seal and settle every contract. |
| `town_09` | Mudhaven | town | Netwardens | Net lofts and tide stairs at the mouth of the Longwater. |
| `town_10` | Stiltmere | town | Rootwise | Built on stilts, "because the ground here belongs to the water". |
| `town_11` | Firstwell | town | Wellkeepers | The oldest well in the Red Waste, and the law that guards it. |
| `town_02`, `town_12` | Mound of the First Fire | town | Barrow Clans | The oldest barrow and the clans' first hearth. |
| `hold_03` | Whitewall | hold | Last Ward | "The last wall between the waste and the farms." |
| `hold_04` | Gatesharn | hold | Ironhold Clans | The Ironhold's gate, "shut every night since the order fell". |
| `town_06` | Lower Brant | town | Hearthcrown | A river port of barges, ropewalks and tar-smelling warehouses. **The starting town.** |

**Lower Brant, the starting town** ([16-Starting-Town](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/16-Starting-Town.md)): a palisaded village on a river island, with a stone watchtower, gates and timber bridges, a winding road, fields and forested mountains at dawn. It is built at 1.6 times the size of the reference picture so 100 new players fit, and the CHANGELOG records 120 player starts on the overlook. Its river surface is 1.5 m above sea level and drains through a lake into the River Longwater.

---

## The Rootrot

### What it is (lore)

The Rootrot "does not fall from the sky like a pestilence, nor ride in with strangers. It rises from below." Dig in a blighted field and you find pale roots as thick as a wrist, running deeper than a spade can follow, cold to the touch even in summer. Where they surface, grass yellows in rings, trees leaf black and drop early, and well water turns bitter. Old people say the roots were always there, asleep, and something in the fall of the old order woke them. The Order's records say only that "the ground remembers what men would rather forget".

**Signs.** Children learn them before letters: grass yellowing in a ring, a well turning bitter, birds silent over one field and not the next. A fouled well goes cloudy, then leaves grey scum, then tastes of iron and old ash. Beasts refuse it before people do.

**What it does.**

| Effect | Lore |
|---|---|
| Fields | Barley comes up grey. Orchards fruit black. |
| Wells | Can be cleansed with salt, vinegar and carted water if the root hasn't reached the spring. Otherwise the well is filled with stones and marked with a white cross. |
| Beasts | Cattle on yellowing grass go off their milk, then off their feet. The meat is grey-veined and bitter. |
| Stores | Grain looks fine but loses its strength. Bread rises flat and beer won't brew. Grain-wardens test the seed corn. |
| People | The **root-touched**: a pallor no sun cures, a cough, then fevers full of "green dark and growing". The Order teaches that it is a sickness of the body, not the soul. |

**Fighting it.** Fire is "the surest answer men have found, and the cruellest". A blighted field is cut bare, trenched round and burned to ash a spade's depth down, then left fallow a full year. Cleansed ground is ringed with salt lines and ash and watched like a border. Some ground relapses: low, wet ground worst, high dry stony ground best. That is why the Barrow Clans suffer least and the Hearthcrown's river bottoms most. **Root-cutters** are a trade: they travel behind the blight's edge, are paid well and fed apart, and "of every ten root-cutters, three will cough blood before their fortieth year".

**The Rootrot Line.** "Not a place but a moving edge, marked with white stones, beyond which no man ploughs and no bell is rung for the dead."

### Blighted zones (lore map)

| Zone | State | Where |
|---|---|---|
| The Rootwood Heart | SEVERE, lost | Inside the Rootwood. No village stands. |
| The Ashen Waste Edge, Bellmarch | ACTIVE, fought | The belt the Order burned and salted, with new growth pressing west. The Rootrot Line runs along its western edge. |
| The Wet Roots, Great Marsh | CREEPING, watched | Slow spread under marsh water, tracked mere by mere in the Rootwise ledgers. |

WorldPack.md Part Six lists 25 named blighted sites (for example the Hollow at Millbrook, the Black Orchard, the Bell That Rang Itself, the Granary at Standing Ford, Deep Shaft Number Nine).

### The Rootrot in the game

| Where | What |
|---|---|
| Map | `Region_AshenWaste` and `Region_RootwoodHeart` have biome `rootrot` and climate `blight` in `sundered_reach_lands.json`. |
| Look | `ADAMoodDirector` (DA module) blends the level's sun, fog, sky light and grade toward a `Rootrot` mood inside each `RootrotAreas` entry, fading over `FadeMetres`. It is cosmetic only, and each client works it out for itself. |
| Enemies (DAEncounters, faction `Rootrot`) | Beasts: Root-Fed Cur (`Enemy_Rootrot_Cur`, level 2), Grey-Veined Wolf (`_Wolf`, 3), Rootsick Boar (`_Boar`, 3), Black-Leaf Stag (`_Stag`, 4), Root-Gnawed Bear (`_Bear`, 7). Root-touched people: Root-Touched Wretch (`_Wretch`, 2), Root-Taken Husk (`_Husk`, 4). Roots: Severed Runner (`_Runner`, 3), Rejoined Root (`_Rejoined`, 6). Levels come from `DAEnemyLorePresets.cpp`. Spawn regions use the `Rootrot` starter table (`ADAEnemySpawnRegion`). |
| Bosses | **The Knot at the Graft-Stone** (`Boss_GraftKnot`, Rootrot, level 10): severed runs that have found each other again, "the size of a hall, and it is still growing". **The One the Hills Gave Back** (`Boss_HillReturned`, Rootrot, level 11, origin Barrow Clans): a chieftain driven into the winter hills by his own clan, given back in spring. |
| Items | `Item_PaleRoot`, `Item_GreySap`, `Item_BlightedMeat` (spoiled), `Item_BlightedHide`, `Item_RootWardensTally`, `Item_GraftingKnife`, `Item_RootHook`. Recipe `Recipe_TanBlightedHide` (3 grey-veined hides and 1 salt make 1 leather). Tag `Item.Material.Rootrot`. |
| Standing | Killing anything Rootrot-touched gives standing per enemy level with the Order of the Ashen Bell (0.15), the Rootwise (0.1) and the Wellkeepers (0.05). Bosses count 5 times over, capped at 15 per power per kill (`FDAKillStandingRules`). |
| Kill events | Carry `bRootrotTouched` and `OriginFaction`, so quests, rumours and standing can react. |

**Not simulated yet.** Rootrot spread. The world-content TDD says that, per the origin lore, it should follow old survey lines, road verges, field drains and well rings (a network, not a radius), be stopped by salt, and spread sideways when burned incompletely.

---

## The Order of the Ashen Bell

The Order is central to the setting, because it is the power that fights the Rootrot.

| Aspect | Lore |
|---|---|
| Name | They ring a bell muffled with ash for the Rootrot's dead (from the name proposals). Placeholder name: the Grey Cloister, which survives in the ID `Faction_GreyCloister`. |
| Vows | No land, no marriage, no personal gold. Prayer, labour and tending the afflicted. |
| Houses | At crossroads and beside fouled wells. The mother house is **Bellhouse Prime**. Lesser bell-houses in poor country keep "one bell, one garden and one graveyard". |
| Land | **The Bellmarch**, the Order's border shires, where every village keeps a bell to ring when the Rootrot is found. Cut by **the Ashen Waste**, burned and salted ground "where nothing has grown since". |
| Work | Salt, spades and fire. Keeps house books of the cost of cleansing in goods, labour and people, and the guarded maps of cleansed and relapsed ground. |
| Bodies within it | The Root-Cutters' Fellowship (licensed cutters on the Order's wage), the Bell-Founders, the Grave-Diggers' Sodality (who bury the root-touched when no kin will). |
| Laws and coin | Bell-Law: where a warning bell has rung, no one may be turned from shelter for one night. The Ashen Tithe: one cart in ten from Bellmarch farms. The Oath Before the Bell, "held the hardest oath in the Broken Hundreds to break". The Bell Token, a lead token paid to cutters and redeemable for grain at any bell-house. |
| Feasts | First Bell Day, Cutters' Rest, Bell-Founding Day, Ash Wednesday of the Fields. |
| Relations | Oldest ally of the Last Ward. Feuds with the Barrow Clans and the Hearthcrown. Learns from the Rootwise. |

**In the game.** Outlaw: *Ashen Zealot*. Deserter: *Fled Root-Cutter*. Boss: **The Pyre-Warden** (`Boss_PyreWarden`, level 9, origin the Order): "The Order burned the low fields standing, three weeks before harvest, and called it mercy. He never stopped." The Order takes the largest share of Rootrot kill standing (0.15 per level). It is at war with the Barrow Clans on the proposed war map. Buried bells (`ADABuriedBell`, `ADATreasureSite`) hold bell metal and are opened with a Mining check.

---

## History in brief

| Era or event | Summary (from Lore.md) |
|---|---|
| The old order | One king over the whole Reach, one law, one road tax. Drained marshes, raised dressed-stone bridges, set numbered milestones. Its clerks wrote everything down. |
| The fall | Rotted over three generations of weak heirs, unpaid soldiers and lords who kept their spears at home, "until one hard winter there was simply no one left whose word ran from the river to the hills". |
| After the fall | Bridges burned or rotted, so rivers became walls. The ferrymen made them roads again (the Nine Ferries). Vessholde/Whitewall shut its gates and never fell. |
| The first withering | A forty-household village on the lower river whose name is not written "lest the naming call the thing back". Its fields are still marked with salt lines the Order renews each year. |
| The Hearthcrown's Peace | The present king's grandfather broke the worst lords and set one law, one coin and one measure across the lowlands. |
| Great wars | War among all five elder powers at once has happened only twice, and "men still name those years the way they name great storms". |

**Calendar (lore):** the Last Ward's rolls count a year of **372 days**. Winters are long and dark, summers short and frantic.

---

## Customs, laws and coin (reference)

From WorldPack.md Part Six, abridged:

| Laws and oaths | Meaning |
|---|---|
| Guest-Right | A person who has eaten salt under a roof may not be harmed there, nor harm the host, for three nights. |
| Salt-Oath | Binding on traders, "for salt keeps and does not rot". |
| The Oath of the Nine Stones | The Barrow Clans' highest oath, sworn barefoot on barrow earth. |
| Well-Law | Water may be priced but never refused to someone dying of thirst. The price is settled after. |
| The Coinsworn Peace | Inside a truce market's stones, drawn steel costs the hand that drew it. |
| Barrow-Right | Digging in a barrow means outlawry among the Clans. |
| The Widow's Third | A widow keeps a third of her husband's goods and land for life. |
| Blood-Price | A set scale of payment for a slain person, to end a feud in law. |
| The Letter-Peace | A sworn letter carrier passes any border unsearched. |
| The Miners' Deep-Law | What is found below the water line belongs to the kindred in common. |

| Coin and measure | Used by |
|---|---|
| The Hearthpenny (small silver) | Hearthcrown markets, tolls, blood-price |
| The Old Ald (heavy gold, no longer struck) | Still honoured at full weight at Whitewall |
| The Bell Token (lead) | Order of the Ashen Bell |
| The Salt Cake | Coast, where coin is scarce |
| The Saltgrass Hosts' Mare | Value counted in horses |
| The Caravaneer's Knot | Wellkeepers' debts as knots in a cord |
| The Netwardens' Barge-Mark | Split tally stick |
| The Cairn Weight, the Bushel of the Hundred, the Last, an Ell of Cloth, a Day's Ploughing | Weights and measures |

In the game, every trade uses one coin (`FDACoinPurse`, `int64`). The lore coinages are flavour. Exploration finds "Old King's Silver", an item a merchant buys from its own purse ([16-Exploration](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/16-Exploration.md)).

**Festivals** include First Bell Day, the Salt Fair, Barrow-Lighting, the Saltgrass Gathering, Cutters' Rest, the Eel Feast, Low Water Market, the Whitewall Law-Day, Harvest Home, the Coinsworn Truce-Market and the Long Night Market.

**Guilds and brotherhoods** (30 in the pack) include the Root-Cutters' Fellowship, the Salters' Guild, the Longwater Bargemasters, the Cairn Miners' Kindred, the Carters' Brotherhood, the Widows' Fund, the Night Watch of Whitewall and the Oath-Witnesses.

---

## Town profiles

WorldPack.md Part Eight profiles 30 towns: each power's great place and two more. These are the source for town looks and NPC talk.

| Power | Great place | Others profiled |
|---|---|---|
| Hearthcrown | Kingshearth | Emberford, Port Anselm |
| Barrow Clans | Mound of the First Fire | Coldford, The Widow's Mound |
| Order of the Ashen Bell | Bellhouse Prime | Ashfield Hospice, Grange of Roots |
| Saltgrass Hosts | The Salt Lick Camps | Horsefair Hollow, Dustwell |
| Coinsworn Companies | Bondwick | Coinford, The Sealed Chest |
| Netwardens | Mudhaven | Eelford, Saltwrack |
| Ironhold Clans | Gatesharn | Deepdelve, Coldforge |
| Rootwise | Stiltmere | Reedhollow, Heronstand |
| Last Ward | Whitewall | Sealgate, Tollbridge End |
| Wellkeepers | Firstwell | Saltpan End, The Third Well |

Part Nine holds 19 map and scene generation prompts (world, continent, political, physical, the ten capitals, and scenes).

---

## Lore in the game's data

| File | Holds | Read by |
|---|---|---|
| `Content/DarkAge/Data/World.json` | World names, 10 factions (ID, name, adjective, capital, pack name), 1,500 regions | `FDAWorldNames` (DASimulation) |
| `Content/DarkAge/Data/Naming.json` | Personal names and surnames per power (from the pack's 9,000 personal names and 400 surnames) | `FDANpcNaming::LoadDataProfiles`, merged in `UDANpcSimulationSubsystem::Initialize`. Project Settings profiles win, and built-ins are the fallback. |
| `Content/DarkAge/Data/Items.json` | 596 world-content items | `UDAItemCatalogSubsystem` via `DAItemDataImport`, after assets and code presets (both win on the same ID) |
| `Content/DarkAge/Data/Rumours.json` | 330 tavern rumours (deduplicated) | `DAQuestPremises` (DAQuests) loads it. See the quest pages for how it is used. |
| `Content/DarkAge/Data/QuestPremises.json` | 275 quest premises (`FitsKind` Deliver 38, Hunt 43, None 194, per the world-content TDD) | `DAQuestPremises` (DAQuests) |
| `Content/DarkAge/Data/Discoveries.json` | 53 places, 8 collections | `UDADiscoverySubsystem` (DAExploration) |
| `Content/DarkAge/Data/CharacterCreation.json` | Five homelands, bodies, clothes, reserved names | `UDACharacterSubsystem` |
| `Content/DarkAge/Data/CreatureLooks.json`, `NpcLooks.json` | Bodies and outfits for creatures, enemies and NPCs per faction and role | `UDACreatureBodyComponent`, the NPC look rules |
| `Data/WorldPack/source/*.csv` | The pack as tables: `settlements.csv` (1,500), `lore.csv` (240), `items.csv` (600), `rumours.csv` (330), `quests.csv` (275), `personal_names.csv` (9,000), `surnames.csv` (400) | `python3 scripts/data/import_world_pack.py [--sites <sundered_reach_sites.json>]`, which writes the JSON above and `Docs/Lore/Lore.md`. It is deterministic: edit the CSVs and re-run rather than editing the outputs. |
| `Data/World/*.json` | Game-map sites, names, lands, water, resources, start-town exclusions | Server and client C++ (sites) and the editor scripts (`shape_world.py`, `place_settlements.py`, `dress_world.py`, `place_wildlife.py`, `place_chests_and_bells.py`) |

Every `DarkAge/Data` JSON is staged into packaged builds (`+DirectoriesToAlwaysStageAsUFS=(Path="DarkAge/Data")`).

**Outlaws and deserters per power** (code presets in `Source/DAEncounters/Private/Enemies/DAEnemyLorePresets.cpp`, faction `Bandits`, `OriginFaction` set):

| Power | Outlaw | Deserter |
|---|---|---|
| Hearthcrown | Hearthcrown Poacher | Hearthcrown Levy Deserter |
| Barrow Clans | Barrow Oathbreaker | Barrow Feud-Runner |
| Order of the Ashen Bell | Ashen Zealot | Fled Root-Cutter |
| Saltgrass Hosts | Saltgrass Guest-Breaker | Saltgrass Outrider |
| Coinsworn Companies | Unpaid Sellsword | Coinsworn Contract-Breaker |
| Netwardens | Netwarden Wrecker | Netwarden Toll-Guard Deserter |
| Ironhold Clans | Ironhold Claim-Jumper | Ironhold Gate-Warden Deserter |
| Rootwise | Rootwise Mire-Raider | Rootwise Sluice-Breaker |
| Last Ward | Ward Rolls-Thief | Last Ward Crossbow Deserter |
| Wellkeepers | Wellkeeper Dry-Road Raider | Wellkeeper Caravan Deserter |

Plus **The Seal-Eater** (`Boss_SealEater`, level 9, origin the Coinsworn Companies): "A Coinsworn captain who broke a sealed contract and, so the hiring fairs say, ate the seal rather than hand it back."

**Homelands at character creation** (`CharacterCreation.json`): Heartvale ("farmland and old market roads at the middle of the Reach"), Saltmarch (tidal flats, stilt houses, boatyards), Thornwold (deep forest "where the paths move"), Ashen Steppe (grey grass and herds), Hollow Crowns (bare peaks over older halls).

**Maps:** [World.svg](https://github.com/Raio-Core/DA/blob/master/Docs/Lore/Maps/World.svg), [Political.svg](https://github.com/Raio-Core/DA/blob/master/Docs/Lore/Maps/Political.svg) and [Physical.svg](https://github.com/Raio-Core/DA/blob/master/Docs/Lore/Maps/Physical.svg) in `Docs/Lore/Maps`.

---

## Tests

| Filter | Covers |
|---|---|
| `DA.Simulation.WorldNames` | `World.json` parsing and the readable-ID fallback |
| `DA.Simulation.WorldContent` | The imported world content |
| `DA.Simulation.Naming` | NPC naming profiles (title word "Barrow") |
| `DA.Gameplay.ItemData` | The 596 items from `Items.json` |
| `DA.Encounters.Lore` (8 tests) | Lore enemy IDs, an outlaw and a deserter for every power, the Rootrot is blighted, bosses have phases and trophies, loot names known items, spawn tables, the starter table picker, Rootrot items and recipe |
| `DA.Exploration.ShippedPlaces` | Shipped discovery places never contain finished weapons or armour |

Run with the filter `DA.` (with the dot). See [Build and Test Guide](Build-and-Test-Guide).

---

## Known gaps and contradictions

- **The Last Ward's city has two names.** The faction data, maps and most of the pack say Whitewall. Lore pieces 201 to 240 in `Lore.md` call it Vessholde. The pack explains this as a self-name. Its world-systems section also lists "The Ninth Bell" among the Last Ward's lesser places.
- **The Great Marsh is also called the Fenwick** in the world-systems rolls. The world bible says they are the same place.
- **Homelands don't match the land names.** Character-creation homelands (Heartvale, Saltmarch, Thornwold, Ashen Steppe, Hollow Crowns) are not names used in the lore pack or `World.json` (Hearthlands, the Coast, the Rootwood, the Saltgrass Steppe, the Iron Peaks).
- **Two calendars.** The lore year is 372 days. The game clock uses `DaysPerYear = 96` (`FDAWorldTimeRules`, `Source/DASimulation/Public/World/DAWorldTime.h`): four equal seasons of 24 days at 4:1 time.
- **Repeated site names.** `site_names.json` gives the same name to two sites three times: "Mound of the First Fire" (`town_02` and `town_12`), "Bittergrass Wells" (`hold_01` and `village_26`) and "The Last Water" (`town_03` and `hamlet_28`).
- **Site count.** `15-World-Terrain.md` says "74 in all". The sites file on master has 75 (the starting town `town_06` is also counted).
- **Map axes.** The map UI treats world +X as north and +Y as east (`DAUIMapLogic.h`, `DefaultGame.ini`). `shape_world.py` builds its data with x east and y north, and the lands file puts the Widow Coast at negative x and the Iron Peaks at large positive y. Check which axis is north before placing anything by hand from these files.
- **Water is not drawn.** River and lake beds are cut but dry.
- **The pack's own headings still say the Broken Hundreds** in many places. Read them as the Sundered Reach.
- Rootrot spread, relations for the five newer powers, and the meaning of most festivals and laws are lore only, with no code.

---

## Related pages

- [Vision and Design Pillars](Vision-and-Design-Pillars)
- [World Map and Terrain](World-Map-and-Terrain): how `Lvl_SunderedReach` is built from the data files
- [World Time and Weather](World-Time-and-Weather)
- [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns): Rootrot creatures, outlaws, deserters and the lore bosses
- [Barrow Dungeons and Treasure](Barrow-Dungeons-and-Treasure)
- [Exploration and Discoveries](Exploration-and-Discoveries)
- [Character Creation](Character-Creation): homelands
- [NPC Simulation](NPC-Simulation), [Living Towns](Living-Towns), [Living Chronicle](Living-Chronicle)
- [Quests](Quests): premises and rumours
- [Architecture and Modules](Architecture-and-Modules)
- [Server Persistence](Server-Persistence)
