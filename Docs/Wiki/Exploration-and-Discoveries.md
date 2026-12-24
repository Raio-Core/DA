# Exploration and Discoveries

The Sundered Reach holds 53 hand-written places to find: lookouts, empty keeps, barrows, cairns, written records, buried bells, wonders and caches, gathered into eight collections. Walking near one marks it found; pressing E on its marker studies it for its lore and, sometimes, something small to take. Some places teach riddles with real directions and paces to hidden places; lookouts pin what is in view on the map; finishing a collection gives a title line and a keepsake. Every player gets a place's finds once, the first finder on the server is announced and remembered, and the server decides everything. The code is the `DAExploration` module (`Source/DAExploration`), with the journal, banner and map pins in `DAUI/Journal` and the map panel.

---

## How it plays

1. Walk within a place's find radius (45 m for open places, 25 m for hidden ones) and it is **found**: a banner, a pin on your map (M), a line in your journal. If nobody on this server has found it before, the banner says "you are the first to find it" and the whole server is told in chat.
2. A marker stands at each place once somebody comes within 300 m. Press E on it to **study** it ("Look out from", "Read", "Search", "Dig at" or "Study", by kind). You read its lore, and some places give a few items.
3. Buried places need a spade or a pickaxe, carried or wielded. Without one the banner says "You need something to dig with".
4. With full bags nothing changes ("Your bags are full"); the place stays unstudied and you can come back.
5. Some places teach a **riddle**: directions with a compass point and a number of paces from a landmark to a hidden place. The journal shows "A riddle". Come within 100 m of the place a riddle leads to and you are told "You are close".
6. A few hidden places mean nothing to anyone without their riddle; you can only find them once you hold it. Other hidden places can be stumbled on.
7. Study a **lookout** and every open place within 1.8 km that you have not found is pinned on your map, roughly (rounded to 100 m): "Something seen from a height". You still have to walk there.
8. Study every place of a **collection** and you get its title line in the banner ("You have earned the name ..."), its keepsake, and sometimes a last riddle.
9. Press K to open the journal: places by collection with "studied out of total", each page showing what you saw, its lore once studied, whether something is buried there, and who found it first.
10. No coin is ever made. Old King's Silver is an item a merchant buys from its own purse. No finished weapon or armour is ever found; crafters make those.

---

## Rules and numbers

### Knowledge states (`DADiscoveryState`, bits per player per place)

| Bit | Value | Meaning |
|---|---|---|
| `Lead` | 1 | You hold the riddle that leads here |
| `Hinted` | 2 | You saw it from a lookout: roughly where, not what |
| `Found` | 4 | You have stood there |
| `Studied` | 8 | You have read, searched or dug it; finds are given once, here |

A place can be hinted and have a riddle at once. What your client is told (`FDADiscoveryLogic::MakeView`): nothing about places with no bits; the exact position once found (with the first finder's name); a position rounded to a 100 m grid (`PinGridCm` = 10,000) when only hinted; no position when all you have is a riddle.

### Place fields (`FDADiscoveryPlace`, field names match the JSON keys)

| Field | Default | Meaning |
|---|---|---|
| `Id` | | Stable; player saves store it. Never rename it |
| `Name` | | Free to change |
| `Kind` | `Wonder` | `Lookout`, `Keep`, `Barrow`, `Cairn`, `Record`, `Bell`, `Wonder`, `Cache` |
| `Set` | | The collection it counts towards |
| `X`, `Y`, `Z` | | World cm; Z is the planner's guess, the server finds the real ground |
| `FindMetres` | 45 | Come this close on the flat to find it |
| `Sight` | | What you see on arriving |
| `Lore` | | What you learn by studying it |
| `Riddle` | | Directions to a hidden place |
| `bHidden` | false | Never pinned by a lookout |
| `bNeedsLead` | false | Means nothing without its riddle |
| `bDig` | false | Needs a digging tool |
| `bBuilt` | false | The level already has something built here, so the marker is a small one |
| `RevealMetres` | 0 | Studying it pins every open place within this distance |
| `Finds` | | Items given once to each player who studies it |
| `Leads` | | Places whose riddles you learn by studying it |

A collection (`FDADiscoverySet`): `Id`, `Name`, `Text`, `Title`, `Rewards`, `Leads`.

### Exploration settings (Project Settings > Game > DarkAge Exploration, `UDAExplorationSettings`)

| Setting | Default | Meaning |
|---|---|---|
| `bEnabled` | true | |
| `ScanSeconds` | 1.0 s (0.25 minimum) | How often the server checks where everyone is |
| `WakeMetres` | 300 m | A place's marker is put up once somebody comes this close |
| `CloseMetres` | 100 m | Someone holding a riddle is told they are near within this; 0 = never |
| `DigTools` | `Item_IronShodSpade`, `Item_Pickaxe` | Any one, carried or wielded, is enough to dig |
| `bAnnounceFirstFinds` | true | Tell the whole server in chat when a place is found for the first time |
| `Looks` | one per kind (below) | Marker meshes |
| `BuiltLook` | engine cube (0.2, 0.5, 0.9) | Used where the level already has something built |
| `VisibleMetres` | 300 m | Markers further than this from a player are not sent to them |

Default marker looks (engine shapes, 100 cm across, pivot height = half the scaled height):

| Kind | Shape | Scale |
|---|---|---|
| Lookout | Cone | 1.2, 1.2, 2.2 |
| Keep | Cube | 1.4, 0.8, 1.8 |
| Barrow | Cube | 0.5, 1.2, 2.0 |
| Cairn | Cylinder | 0.9, 0.9, 1.8 |
| Record | Cube | 0.3, 0.9, 1.4 |
| Bell | Cone | 1.2, 1.2, 1.0 |
| Wonder | Cylinder | 0.7, 0.7, 2.4 |
| Cache | Cube | 0.9, 0.9, 0.6 |

Marker interaction: prompt range 350 cm on the client, 420 cm checked on the server (`ADADiscoverySite::GetInteractionRange`, `GetServerInteractRange`). Marker net cull distance is `VisibleMetres` (300 m).

### Journal settings (Project Settings > Game > DarkAge UI - Journal, `UDAUIJournalSettings`)

| Setting | Default |
|---|---|
| `JournalKey` | K |
| `BannerSeconds` | 5 s per discovery (1 to 15) |

### What ships (`Content/DarkAge/Data/Discoveries.json`, map `Lvl_SunderedReach`)

53 places: 11 Wonder, 9 Cairn, 7 Record, 6 Lookout, 6 Barrow, 6 Bell, 5 Keep, 3 Cache. 10 are hidden (find radius 25 m), 4 of those need their riddle, 8 must be dug, 6 are lookouts with a 1.8 km reveal, none are marked built.

| Collection | Name | Places | Title | Keepsake | Last riddle |
|---|---|---|---|---|---|
| `HighPlaces` | High Places | 6 | Far-Seer | `Item_HornPanedLantern` | |
| `EmptyKeeps` | The Empty Keeps | 5 | Lord of Nothing | `Item_GatewardensKey` | |
| `KingsRow` | The King's Row | 6 | Friend of the Dead | `Item_GraveWarmedCloakPin` | `Disc_BoarStandard` |
| `NineShards` | The Nine Shards | 9 | Horn-Gatherer | `Item_NinefoldHorn` | `Disc_TenthStone` |
| `ClerksPages` | What the Clerk Kept | 7 | Keeper of the Rolls | `Item_LastClerksSeal` | `Disc_FoundersReserve` |
| `BuriedBells` | Voices in the Ground | 6 | Bell-Finder | `Item_BronzeClapper` | |
| `Wonders` | Wonders and Warnings | 11 | Wayfarer | `Item_WayfarersStaff` | |
| `DeepFinds` | What Was Not Written | 3 | Reader of the Reach | none | |

Keepsake items are in `Content/DarkAge/Data/ItemsExploration.json` (9 items): Old King's Silver, Eleven Spoons, Standard-Keeper's Ring, Gatewarden's Key, Grave-Warmed Cloak Pin, The Ninefold Horn, The Last Clerk's Seal, Bronze Clapper, Wayfarer's Staff.

Every place (finds are item ID and count; "leads" are the riddles studying it teaches):

| ID | Name | Kind | Collection | Find radius (m) | Flags | Finds | Leads |
|---|---|---|---|---|---|---|---|
| Disc_CrowsSeat | The Crow's Seat | Lookout | HighPlaces | 45 | lookout 1800 m |  |  |
| Disc_WidowsWatch | Widow's Watch | Lookout | HighPlaces | 45 | lookout 1800 m |  | Disc_BellPatientMaud |
| Disc_BrokenBeacon | The Broken Beacon | Lookout | HighPlaces | 45 | lookout 1800 m | Item_IronIngot 2 |  |
| Disc_Saltsight | Saltsight | Lookout | HighPlaces | 45 | lookout 1800 m | Item_Salt 6 |  |
| Disc_ShepherdsChair | The Shepherd's Chair | Lookout | HighPlaces | 45 | lookout 1800 m |  | Disc_BellLittleHild |
| Disc_LastSentry | The Last Sentry | Lookout | HighPlaces | 45 | lookout 1800 m | Item_OldKingsSilver 2 |  |
| Disc_KeepUntoldSupper | The Keep of the Untold Supper | Keep | EmptyKeeps | 45 |  | Item_PewterSpoonSet 1, Item_OldKingsSilver 3 |  |
| Disc_KeepGreywell | Greywell Keep | Keep | EmptyKeeps | 45 |  |  | Disc_BellDrownedTenor |
| Disc_KeepStarveling | Starveling Hold | Keep | EmptyKeeps | 45 |  | Item_IronIngot 3 |  |
| Disc_KeepSwallowgate | Swallowgate | Keep | EmptyKeeps | 45 |  | Item_OldKingsSilver 2 |  |
| Disc_FordCastle | The Ford Castle | Keep | EmptyKeeps | 45 |  | Item_OldKingsSilver 4 |  |
| Disc_BarrowFounder | Barrow of the Founding King | Barrow | KingsRow | 45 |  |  |  |
| Disc_BarrowHorses | The Horse Barrow | Barrow | KingsRow | 45 |  | Item_OldKingsSilver 2 |  |
| Disc_BarrowTwoBrothers | Barrow of the Two Brothers | Barrow | KingsRow | 45 |  |  |  |
| Disc_BarrowQueenKeys | Barrow of the Queen Who Kept the Keys | Barrow | KingsRow | 45 |  | Item_OldKingsSilver 3 |  |
| Disc_BarrowUnnamed | The Unnamed Mound | Barrow | KingsRow | 45 |  |  | Disc_LastKingsGrave |
| Disc_LastKingsGrave | The Last King's Grave | Barrow | KingsRow | 25 | hidden, needs riddle | Item_OldKingsSilver 6 |  |
| Disc_ShardBrokenOar | The Cairn of the Broken Oar | Cairn | NineShards | 45 |  |  |  |
| Disc_ShardLongCairn | The Long Cairn | Cairn | NineShards | 45 |  |  |  |
| Disc_ShardRaven | The Cairn of the Raven | Cairn | NineShards | 45 |  |  |  |
| Disc_ShardOtter | The Cairn of the Otter | Cairn | NineShards | 45 |  | Item_CarvedPrayerBeads 1 |  |
| Disc_ShardOx | The Cairn of the Ox | Cairn | NineShards | 45 |  | Item_CookedMeat 3 |  |
| Disc_ShardThorn | The Cairn of the Thorn | Cairn | NineShards | 45 |  |  |  |
| Disc_ShardRook | The Cairn of the Rook | Cairn | NineShards | 45 |  |  |  |
| Disc_ShardHeather | The Cairn of the Heather | Cairn | NineShards | 45 |  | Item_Herbs 4 |  |
| Disc_ShardAsh | The Cairn of the Ash | Cairn | NineShards | 45 |  |  |  |
| Disc_PageWornMilestone | The Worn Milestone | Record | ClerksPages | 45 |  | Item_OldKingsSilver 1 |  |
| Disc_PageTollFloor | The Toll House Floor | Record | ClerksPages | 45 |  | Item_SealedWaxTablet 1 |  |
| Disc_PageJudgesBench | The Judge's Bench | Record | ClerksPages | 45 |  |  |  |
| Disc_PageCheeseHut | The Cheese-Wrapper's Hut | Record | ClerksPages | 45 |  | Item_Bread 2 |  |
| Disc_PageTallyStone | The Tally Stone | Record | ClerksPages | 45 |  |  |  |
| Disc_PageClerksLeanTo | The Clerk's Lean-to | Record | ClerksPages | 45 |  | Item_UndyedGreyClayLamp 1 |  |
| Disc_PageRobbedCrossroads | The Robbed Crossroads | Record | ClerksPages | 45 |  | Item_SealedWaxTablet 1 |  |
| Disc_BellPatientMaud | Patient Maud | Bell | BuriedBells | 25 | hidden, dig | Item_OldKingsSilver 3 |  |
| Disc_BellLittleHild | Little Hild | Bell | BuriedBells | 25 | hidden, dig | Item_StrungAmberBeads 1 |  |
| Disc_BellDrownedTenor | The Drowned Tenor | Bell | BuriedBells | 25 | hidden, dig | Item_OldKingsSilver 3 |  |
| Disc_BellSweetEbba | Sweet Ebba | Bell | BuriedBells | 25 | hidden, dig | Item_CarvedPrayerBeads 1, Item_OldKingsSilver 2 |  |
| Disc_BellLongOsric | Long Osric | Bell | BuriedBells | 25 | hidden, dig | Item_OldKingsSilver 3 |  |
| Disc_BellGreyTom | Grey Tom | Bell | BuriedBells | 25 | hidden, dig | Item_IronIngot 2 |  |
| Disc_StandingRing | The Ring on the Moor | Wonder | Wonders | 45 |  |  |  |
| Disc_SunkenChapel | The Sunken Chapel | Wonder | Wonders | 45 |  |  | Disc_BellSweetEbba |
| Disc_DugParish | The Parish That Was Dug Away | Wonder | Wonders | 45 |  |  | Disc_BellLongOsric |
| Disc_KingsBaths | The King's Baths | Wonder | Wonders | 45 |  |  |  |
| Disc_RootGarden | The Garden Behind Walls | Wonder | Wonders | 45 |  | Item_Salt 4 | Disc_BellGreyTom |
| Disc_SeedVault | The Ark of the Poor | Wonder | Wonders | 45 |  | Item_Grain 10 |  |
| Disc_MusterField | The Field of the Nine Days | Wonder | Wonders | 45 |  | Item_OldKingsSilver 2 |  |
| Disc_LostLegion | The Row of Tools | Wonder | Wonders | 45 |  | Item_Salt 5 |  |
| Disc_ReclaimedMill | The Watched Mill | Wonder | Wonders | 45 |  | Item_Grain 5 |  |
| Disc_BlackOakHall | The Black Oak Hall | Wonder | Wonders | 45 |  | Item_OldKingsSilver 1 |  |
| Disc_DiggersRest | The Diggers' Rest | Wonder | Wonders | 45 |  | Item_IronShodSpade 1, Item_Bread 2 |  |
| Disc_FoundersReserve | The Founder's Reserve | Cache | DeepFinds | 25 | hidden, needs riddle, dig | Item_IronIngot 8, Item_Salt 20, Item_OldKingsSilver 8 |  |
| Disc_BoarStandard | Where the Standard Fell | Cache | DeepFinds | 25 | hidden, needs riddle, dig | Item_StandardKeepersRing 1 |  |
| Disc_TenthStone | The Tenth Stone | Cache | DeepFinds | 25 | hidden, needs riddle | Item_OldKingsSilver 5 |  |

The `Lore`, `Sight` and `Riddle` text of every place is in the same file; riddles are filled in from the final positions by the planner, so they are always true.

---

## How it works

### Classes

| Class or struct | File (`Source/DAExploration`) | Role |
|---|---|---|
| `EDADiscoveryKind`, `DADiscoveryState`, `FDADiscoveryFind`, `FDADiscoveryPlace`, `FDADiscoverySet`, `FDADiscoveryFile`, `FDADiscoveryEntry`, `EDADiscoveryNotice` | `Public/Discovery/DADiscoveryTypes.h` | Data |
| `FDADiscoveryCatalog` | `Public/Discovery/DADiscoveryLogic.h` | Every place and collection with lookups; `Get()` reads `Content/DarkAge/Data/Discoveries.json` once; `ParseJson`, `Build`, `FindPlace`, `FindSet`, `MovePlace` |
| `FDADiscoveryRecord` | same | One player's state bits per place and the collections already rewarded |
| `FDADiscoveryLogic` | same | Pure rules: `FindInReach`, `NearestLead`, `Study`, `CountStudied`, `MakeView` |
| `FDAStudyOutcome`, `EDAStudyResult` | same | What studying would change |
| `UDADiscoverySubsystem` | `Public/Discovery/DADiscoverySubsystem.h` | The server side: scanning, markers, studying, saving |
| `UDADiscoveryComponent` | `Public/Discovery/DADiscoveryComponent.h` | One player's journal on `ADAPlayerState` |
| `ADADiscoverySite` | `Public/Discovery/DADiscoverySite.h` | The marker you press E on |
| `DADiscoveryPersistence` | `Public/Discovery/DADiscoveryPersistence.h` | Save sections |
| `UDAExplorationSettings`, `FDADiscoveryLook` | `Public/DAExplorationSettings.h` | Project settings |
| `UDAUIJournalSubsystem`, `UDAUIJournalWindow`, `UDAUIDiscoveryBanner`, `DAUIJournalLogic`, `UDAUIJournalSettings` | `Source/DAUI/Public/Journal` | Journal window, banner and settings |
| `UDAUIMapPanel` | `Source/DAUI` | Map pins |

### Loading the catalogue

`FDADiscoveryCatalog::Build` refuses the whole file (with a reason, leaving the catalogue empty) if a collection or place has no ID or a repeated ID, a find or reward has no item or a count outside 1..1000, a place is in an unknown collection, has no name, a find radius of 0 or less, or needs a riddle it does not have, a lead points at a place that does not exist, or a place needs a riddle that nothing teaches.

### The server (`UDADiscoverySubsystem`)

Created in game worlds that are not clients. At world begin play it copies the catalogue. If the level is not the catalogue's map (`Lvl_SunderedReach`), every planned place is moved far away, so only markers placed in that level by hand count. It registers saving (even when exploring is switched off, so switching it off for a while loses nobody's journal), then, if enabled and there are places, starts the scan timer and gives every player state a journal component (now and at each login).

Every `ScanSeconds`, for each player whose save has loaded (nothing is recorded for someone whose save is still loading, or failed to, since it would overwrite their journal) and who has a pawn:

1. Wakes markers for places within `WakeMetres` that have none.
2. Tells the player once when they come within `CloseMetres` of a place whose riddle they hold and have not found (`NearestLead`; `LastClose` keeps it to once).
3. Marks found every place in reach (`FindInReach`: not yet found, within `FindMetres` on the flat, and not needing a riddle the player lacks). The first finder of each place is recorded by the player's name at the time (at most 64 characters) and announced in chat if `bAnnounceFirstFinds`. The new journal view is pushed, and a `Found` or `FoundFirst` notice is sent per place.

Markers: `WakeSite` traces for terrain only (a tree or a roof above the spot is not where the marker goes), falls back to the planned height read from the heightmap, and spawns an `ADADiscoverySite`. A marker placed by hand in the level registers itself and decides where its place is; if it arrives after a spawned one, the spawned one is destroyed. Two hand-placed markers for one place log a warning.

Studying (`ServerStudy`, called from `ADADiscoverySite::ServerInteract` after the interaction system has checked the player is alive and beside the marker):

1. Refuses if exploring is off or the player's save is not ready (`IsPlayerReadyToTrade`).
2. `FDADiscoveryLogic::Study`: unknown place, already studied or missing riddle refuse (`NotAvailable` for the last two); no digging tool sends the `NeedsTool` notice.
3. On `Ok`: the record gains `Found | Studied`; finds are added; riddles in `Leads` are learned (unless already found); a lookout's `RevealMetres` adds `Hinted` to every place not hidden and not found within range; if every place of the collection is now studied and it was not paid before, the collection's rewards and leads are added and it is marked paid, so adding places to a collection later never pays it twice.
4. Items that are not known are skipped with a warning; the rest go in all or nothing. With no room, a `NoRoom` notice and nothing changes.
5. The record is kept and pushed, and notices go out: `Studied`, `Pinned` with the count, `SetDone` per collection, `Lead` per riddle.

`ServerReveal(Player, PlaceIds)` marks places found without finds and without taking first finds (for admins and tests).

### The client

`UDADiscoveryComponent` has nothing a client can call. Its `Entries` (`FDADiscoveryEntry`: ID, state bits, location as allowed, first finder) replicate to the owning client only (`COND_OwnerOnly`), and notices arrive through `Client_Notice` (reliable). `OnJournalChanged` and `OnNotice` are Blueprint-assignable.

The journal (K) is built by `DAUIJournalLogic::MakeSections`: one section per collection headed "<name>  <studied>/<total>", rows such as "<name> (not studied)", "A riddle" or "Something seen from a height". `MakePage` shows the sight, the lore once studied, "Something is buried here. Bring a spade or a pickaxe." or a reminder to look closely, and "First found by <name>." Banner titles include "<name>: you are the first to find it", "A riddle, for your journal", "You can see a long way from here" with the number of places marked, "You are close", "You need something to dig with", "Your bags are full" and "<collection>: complete" with "You have earned the name <title>." Each banner stays `BannerSeconds`.

The map panel draws a pin for every entry with a position inside the map: "+" for found places (tooltip: the place name), "?" for places seen from a lookout ("Something you saw from a lookout"), dimmed once studied.

Clients read `Discoveries.json` too, for names and text (it ships with the game).

### The planner (`scripts/data/plan_discoveries.py`)

Plain Python 3. It reads the hand-written `Data/World/discoveries_source.json`, puts each place on the real terrain and writes `Content/DarkAge/Data/Discoveries.json`. Same input, same output.

| Constant | Value | Meaning |
|---|---|---|
| `SEED` | 53 | |
| `PACE` | 75 cm | One pace in riddles |
| `SITE_CLEAR` | 30,000 cm | From a settlement centre |
| `SPACING` | 32,000 cm | Between two open places |
| `MARGIN` | 14 quads | Kept free at the map edge |

- `Ground` in the source says what the planner looks for: `high`, `rise`, `low`, `ridge` (a row), `clan` (near Barrow Clans land), `road`, `start` (near the largest city), `hidden` (150 to 400 m from the place named in `By`). The shipped source has 10 hidden, 9 clan, 8 high, 7 low, 7 road, 6 rise, 5 ridge and 1 start.
- `{paces}`, `{dir}` (one of 16 compass points) and `{anchor}` in a `Riddle` are filled in from the real positions. +X is north and +Y is east, as on the in-game map.
- Find radius: 25 m for hidden places; otherwise 45 m, or the radius of a built landmark (45 to 120 m).
- Optional inputs, used when present: `Data/World/sundered_reach_landmarks.json` (a place somebody has built goes exactly there), `Data/World/sundered_reach_water.json` (nothing in or beside water), `Data/World/start_town_exclusions.json` (circles nothing is placed in). It needs `Saved/Terrain/sundered_reach.r16` (from `shape_world.py`).
- It checks the same rules the game does, plus: every find and reward must be an item in `Items.json`, `ItemsExploration.json` or the code presets; none may be finished gear (an equip slot, an `Item.Gear` tag, or a gear or ammo preset): "finished weapons and armour are only ever made by crafters"; every hidden place must be led to by some riddle.
- `--check` writes nothing and fails if the written file is out of date or breaks a rule.

Run it after the terrain, the settlements, the water, the landmarks or the source file change.

---

## Server authority and replication

- Everything is decided from the pawn position the server simulates. The only client input is "I use this marker", through `UDAInteractionComponent`, with the server's own range check (420 cm).
- Finds and the save bit change together; with full bags nothing changes.
- A client is sent only what its player knows: exact positions once found, rounded to 100 m from a lookout, none for a riddle. Other players' journals are never sent.
- Markers replicate (`SiteId` with `OnRep_SiteId`, so clients apply the look) within `VisibleMetres`.

---

## Data assets, settings and content

| To change | Edit |
|---|---|
| Places, lore, finds, collections | `Data/World/discoveries_source.json`, then run the planner |
| Where places stand | `python3 scripts/data/plan_discoveries.py` (`--check` to verify) |
| Keepsake items | `Content/DarkAge/Data/ItemsExploration.json` |
| Distances, digging tools, marker meshes | Project Settings > Game > DarkAge Exploration |
| Journal key and banner time | Project Settings > Game > DarkAge UI - Journal |
| One place by hand | Put an `ADADiscoverySite` (or a Blueprint of it) in the level and pick its `SiteId`; it wins over the plan. `bKeepOwnMesh` keeps its own mesh instead of the settings look; `OnSiteReady(Kind)` is a Blueprint event for effects |

`Content/DarkAge/Data` is staged in packaged builds (`DirectoriesToAlwaysStageAsUFS`).

---

## Saving

| Section | Kind | Version | Layout |
|---|---|---|---|
| `DADiscoveries` | Player section | 1 | u32 count, then per place: name ID, u8 state bits; u32 count, then per rewarded collection: name ID |
| `DAFirstFinders` | World section | 1 | u32 count, then per place: name ID, string player name |

Reading refuses another version, damaged bytes, bad values or duplicates, with a reason, and changes nothing. More than 4,096 entries in one list (`MaxEntries`) is damaged data; names are at most 64 characters (`MaxNameLength`). Places a later version removed are kept in the record, in case they come back.

---

## Console and admin commands

| Command | Aliases | Arguments | Minimum role | What it does |
|---|---|---|---|---|
| `da discoveries` | `places` | none | GameMaster | Lists every place by collection, with who found it first |
| `da discover` | | `<place \| all>` | GameMaster, in game | Marks places found in your own journal. Gives no finds and takes no first finds |
| `da gotosite` | | `<place>` | GameMaster, in game | Takes you to a place (wakes its marker first) |

---

## Tests

Filter `DA.` (with the dot).

| Test | Covers |
|---|---|
| `DA.Exploration.Find` | `FindInReach` and riddles needed |
| `DA.Exploration.Study` | Studying, tools, leads, lookouts, collections paid once |
| `DA.Exploration.View` | What a client may see |
| `DA.Exploration.Catalog` | Catalogue validation |
| `DA.Exploration.Save` | The two save sections |
| `DA.Exploration.ShippedPlaces` | The real `Discoveries.json`: valid, no coin, no finished gear |
| `DA.UI.Journal.Sections` | Journal sections |
| `DA.UI.Journal.Page` | Journal pages |

---

## Known gaps and open work

- Markers are plain engine shapes until the map work dresses them.
- `Discoveries.json` ships with the client, so somebody who unpacks the game can read the hidden places. Moving hidden rows to the server only is a later step if it matters.
- Titles are shown in the banner only; there is no title system to wear them yet.
- No `sundered_reach_landmarks.json` exists yet, so no place is marked built.
- `Bell` and `Barrow` places are separate from the buried-bell and barrow-chest actors (see [Barrow Dungeons and Treasure](Barrow-Dungeons-and-Treasure)).

---

## Related pages

- [World Map and Terrain](World-Map-and-Terrain)
- [Barrow Dungeons and Treasure](Barrow-Dungeons-and-Treasure)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Server Persistence](Server-Persistence)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- [UI, HUD and Minimap](UI-HUD-and-Minimap): the map screen
- [World and Lore](World-and-Lore)
- [Editor Scripts and Tools](Editor-Scripts-and-Tools)

Source files and docs:
- https://github.com/Raio-Core/DA/blob/master/Source/DAExploration/Public/Discovery/DADiscoveryTypes.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAExploration/Public/Discovery/DADiscoveryLogic.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAExploration/Public/Discovery/DADiscoverySubsystem.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAExploration/Public/Discovery/DADiscoveryComponent.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAExploration/Public/Discovery/DADiscoverySite.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAExploration/Public/Discovery/DADiscoveryPersistence.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAExploration/Public/DAExplorationSettings.h
- https://github.com/Raio-Core/DA/blob/master/scripts/data/plan_discoveries.py
- https://github.com/Raio-Core/DA/blob/master/Data/World/discoveries_source.json
- https://github.com/Raio-Core/DA/blob/master/Docs/TDD/16-Exploration.md
