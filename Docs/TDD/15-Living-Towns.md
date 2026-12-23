# Living Towns

Towns should rise and fall with the people and resources they really have. This is built in stages; this page covers what
exists. Code: `Source/DALivelihoods/{Public,Private}/Towns/`.

## Stage 1: the town ledger

| Piece | What it does |
|---|---|
| `FDATownLand` | What the ground around gives: soil, room for fields, woodland, stone, ore, salt, water, roads. Set on each `ADASettlement` |
| `FDATownCensus` | One count of one town: people by trade, idle, starving, days of food in packs, coin, building goods, fields, animals, deaths |
| `FDATownLedger` | Pure rules: founding, the daily count, averages, mood. No engine objects |
| `FDATownCensusTaker` | Counts all towns in one pass over the live NPC, field and pen records. Reads only |
| `UDATownSubsystem` | Server only. Counts at `CountHour` (noon) each world day, saves section `DATowns`, fires `OnTownsCounted` |
| `UDATownSettings` | Project Settings > Game > DarkAge Towns: every number |

**The ledger never creates or moves anything.** Every figure is counted from real records; there are no estimates.

**Averages.** Decisions should use `FDATownState::Averages` (7 days by default), so one bad day does not turn a town over.
The first days are a plain average. A day missed because the server was down is not made up.

**Mood.** Empty (nobody), Failing (over 40% starving, or over 5% killed a day), Strained (under 3 days of food, over 10%
starving, or over 1% killed a day), Thriving (12 days of food or more and almost nobody starving), otherwise Steady.

**Founded once.** `ADASettlement::SeedIfEmpty` used to refill any region with no living NPC, so a town that died came back at
the next restart. Now it founds a region only if the ledger does not know it as founded and no record, living or dead,
calls it home. `bRefillEmptyTowns` restores the old behaviour for test worlds, and `da refound <region>` settles one again.

**Not counted:** food and goods listed on the market, and crops standing in the field.

### Land survey

`scripts/editor/survey_land.py` reads the terrain heightmap and the site plan and writes
`Data/World/sundered_reach_land.json`. `place_settlements.py` copies it onto the settlement actors (packaged builds do not
ship `Data/World`), so that script must be re-run in the editor before `da town` shows any land.

Named salt pans, ore hills and quarries come from `Data/World/sundered_reach_resources.json` when that file exists; its shape is
in the script's header. The rest is read from the shape of the ground, not from painted materials. As the sites stand, none is near enough to the sea to
make salt, 24 of 43 have no ore ground within 600 m, and most have no open water within 800 m.

### Admin

`da towns [filter]` lists every town as it is now. `da town <region>` shows one in full, with averages and land.
`da refound <region>` is for development builds only.

Each settlement has a treasury, filled by market stall tax (`UDATownSubsystem::GetTreasury`, `17-Market-Stalls.md`).
Nothing spends it yet.

## Visible growth

After each daily count every town may put up, board up or lose buildings. `UDATownGrowthSubsystem` asks
`UDAStructureSubsystem` (see `15-Building.md`) for them, which keeps, saves and shows them. It has no save of its own.

| Rule | Default |
|---|---|
| Buildings a town needs | Its houses at founding, times average people over founding people |
| A thriving town builds beyond that | 50% more |
| Boards up its own houses | When it has more than the thriving number plus one spare, outermost first |
| Boarded up to ruin | 20 world days (5 real days) |
| Crews | 3 carpenters or labourers per site; fewer are slower, none means no building |
| Time to build | 4 world days with a full crew |

At most one building is started, reoccupied or boarded up per town per day. A failing town builds nothing. Days and crews set
the fastest pace; the town's store of logs, planks and stone can hold it back.

**The store.** `FDATownState::Store`, saved in `DATowns` (version 2; older saves load with empty stores). For now only builders
put goods in, by gathering, and only buildings take them out. Later stages should fill and spend this same store. What gets
built, for whom and every switch: "NPC building" in `15-Building.md`.

**The placed houses stay as they are.** Houses in the level are map art, so they count but are never boarded up or lost,
even when everyone dies. `FoundingBuildings` on the settlement says how many there are; 0 means one per founder.

**Where it builds.** Plots are a loose grid around the town's heart, facing inwards. Before staking one out the server checks
that the ground is level (`MaxPlotSlope`), that nothing solid stands there, and that it is clear of fields, the market, roads
and other structures. Roads are taken as straight lines from the site plan, which packaged builds do not have, and rivers and
lakes are not checked. If only part of a town is loaded, as in the editor away from the player, houses not loaded yet
cannot be seen by the check. A dedicated server loads the whole map.

`da growtown <region> <days> [thriving | steady | failing | empty]` (development builds) runs many days at once to look at it.

### Not here yet

Which upgrade suits which town is a separate function (site, census, rules in; ranked choices out) that reads this ledger.
Gathering beyond what builders bring to the store, town purses, moving, births and ruins are later stages.
