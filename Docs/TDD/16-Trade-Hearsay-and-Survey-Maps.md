# Trade Hearsay and Survey Maps

[TDD Overview](00-Overview.md) | [Regional Markets](08-Regional-Markets.md)

Information as a physical, stale commodity. Markets stay local (no remote trading); what travels is word of
prices, and maps of the land, both dated and both going stale. Server-authoritative; nothing here is replicated.
Players hear it as chat lines. Module `DALivelihoods`, folder `Information/`.

## Trade hearsay

| Type | What it is |
|------|------------|
| `FDAMarketSnapshot` | A few prices from one market and the world hour they were true (last trade, else asking, else offered). Rotates through items. |
| `FDATradeRoute` | A road between two market regions with travel time in world hours. |
| `FDATradeHearsayNetwork` | Plain C++. Packets on the road, and per region the newest word of each item in each other region. |
| `UDAInformationSubsystem` | Server world subsystem: snapshots, travellers, delivery, saving. |
| `ADAHearsayTeller` | A tavern-keeper or caravan camp. Interact to hear up to `LinesPerTelling` prices this town has heard. |
| `UDAInformationSettings` | Project Settings > Game > DarkAge Information. |

- Every `SnapshotIntervalWorldHours` (6) each market's snapshot is sent down each road out of its region. It
  arrives `TravelWorldHours` later (first telling, exact price).
- A town that learns something newer passes it on after `RelayDelayWorldHours` (2), up to `MaxHops` (3) tellings.
  Each retelling drifts the price by up to `BlurBasisPointsPerHop` (4%) and rounds it the way people say it.
  Blur is a hash of (seed, source, item, time, telling), so the same world tells the same story.
- Newer word replaces older; old word arriving late is ignored. Forgotten after `ForgetAfterWorldHours` (14 days).
- Roads: set `Routes`, or leave empty and `bAutoRoutes` links each region to its `AutoRouteNeighbours` nearest
  (by `ADAMarketRegionVolume` positions) at `WordSpeedKmPerWorldHour` (4).
- Players carry word: stepping into a market region brings what the last market looked like when they left it
  (first-hand, then it spreads).
- Lines read like "2 days back, Iron Ingot fetched 19 coin at Coldford, or so I was told."

## Survey maps

| Type | What it is |
|------|------------|
| `FDASurveyMapLibrary` | Plain C++. Draws maps from the world, reads them, keeps who holds which contents. |
| `ADASurveyCairn` | A vantage point. With a blank sheet: draw a map of what is within `Radius`. Without: read the maps you carry. |
| `ADASurveyLandmark` | Fords, Rootrot outbreaks, camp spots, springs. Server switches them on and off. |
| Items | `Item_SurveySheet` (Workbench, `Recipe_SurveySheet`: 1 Leather + 1 Wild Herbs -> 2 sheets), `Item_SurveyMap`. |
| Skill | `Skill_Cartography`: trained by ruling sheets and by each survey. Sets marks (3 to 12) and position error (60 m to 6 m). |

- Marks come from server truth at the moment of drawing: iron veins, salt and herb nodes with charges left, and
  active landmarks. Spent or cleared things are not marked; later changes are not shown.
- Reading gives each mark's direction and distance from the cairn and how likely it still holds, from its age
  alone: `0.5 ^ (age / half-life)`, half-lives per kind (Rootrot 2 days, herbs 3, ore 6, ford 45).
- Inventory slots carry no per-item data, so contents are kept per holder and matched to the count of
  `Item_SurveyMap` in their bags every pass. Contents that leave a holder wait in a loose pool by region for
  `LooseHoldWorldHours` (7 days); the next map that turns up in someone's bags in that region takes them. So
  looting, the region's market and hand-overs keep a map's contents. Two maps moving in one region at once can
  swap; a map with no contents to find reads blank. Players whose saved bags are still loading are skipped.

## Saving

World sections `DATradeHearsay` (boards, news on the road) and `DASurveyLoose` (loose pool, next map ID);
player section `DASurveyMaps`. All registered by the subsystem. Reads are all or nothing.

## Open questions

- Per-item instance data in `FDAInventory` would remove the loose-pool approximation (and serve maker's marks).
- Reading maps away from a cairn needs a bag action or a UI page.
- Should a teller charge (buy a drink) for news?
