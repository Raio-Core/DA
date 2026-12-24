# NPC farms and animal pens

Server-side farming in `DALivelihoods/Farming` (unbuilt). NPCs sow, tend and harvest village fields and their own
household plots, and feed, collect from and slaughter chickens, pigs and goats. Everything is plain data stepped on the
world clock; no actor is spawned for crops or animals.

## How it works

- **Village fields** (`EDAFarmOwnership::Village`) are worked by the region's field workers: the new `Farmer` archetype
  role and `Labourer` by default (`FDAFarmRules::FieldWorkerRoles`). Settlements now start with two farmers.
- **Household plots and pens** (`Household`) bind to the nearest living NPC home within `OwnerSearchRadius` (30 m) and
  are worked by that household: the owner, spouse, parents and children. When the owner dies the site passes to a
  living spouse, then the eldest child, then a parent; with nobody left, the nearest home takes it on.
- **Crops** (`Crop_Wheat`, `Crop_Turnip`, `Crop_Cabbage`) are sown only in their sowing seasons, grow over sim hours,
  stand still in winter unless hardy (turnips), grow faster and yield more when tended, and rot if left ripe 3 sim days.
- **Workings** (`Working_IronSeam`, `Working_Woodlot`, `FDACropSpec::bWorkedYearRound`) are village plots that give ore
  and logs instead of food. `FDASettlementPlanner::PlanWorkings` gives a settlement with five or more field hands a seam
  (if it has a smith) and a woodlot (if it has a carpenter). They open in any season, need no tending, never rot, and are
  worked only by a hand carrying the `FDAWorkingSpec::RequiredTool` (labourers start with a pickaxe and an axe). The load
  depends on the worker's skill, tool condition, hunger and rest and the site's richness; the pace on season and weather;
  tool wear on skill and fatigue (see `FDAWorkingSpec`). Skills and tool condition are saved per NPC. Opening one scores
  below sowing a field, and a hand with an unsold load leaves them be.
- **Animals** eat feed points from the pen's trough. NPCs top the trough up from their own grain, turnips and cabbages.
  Grown, fed hens lay eggs and goats give milk into the pen; NPCs collect them. Unfed animals die after a few days.
  A fed, grown pair breeds while there is room. Pigs (and other animals without produce) are slaughtered when the
  household runs short of food or the pen is full; a breeding pair is always kept.
- **Jobs**: each living NPC that is not resting does at most one farm job per `SimHoursPerJob` (2 sim hours). A
  craftsman at the bench only leaves it to get food when hungry. Hunger raises the score of harvesting, collecting and
  slaughtering; household members prefer their own sites.
- **Food flow**: harvests, eggs, milk and meat go straight into the working NPC's inventory (or the household head's if
  full), as shared item definitions: `Item_Grain`, `Item_Turnip`, `Item_Cabbage`, `Item_Egg`, `Item_GoatMilk`,
  `Item_RawMeat`, `Item_Hide`. NPCs eat them through the normal archetype food list (bread, eggs, milk and vegetables
  were added), cooks bake `Recipe_BakeBread` (3 grain to 2 loaves), and market visits can sell the surplus.
- **Saving**: every plot and pen is the `DAFarms` world section. Sites are matched to placed markers by a stable key.

## Placing farms in a map

1. Place an `ADASettlement` for the village if there is not one already (its region is used by default).
2. Drag **DA Farm Plot** (`ADAFarmPlotMarker`) into the level for each field strip or cottage patch. Scale the box to the
   ground it covers. Set `Ownership` to `Village` for common fields or `Household` for a patch next to a house, and pick a
   `CropId`. `bStartSown` gives a fresh world a crop already a quarter grown.
3. Drag **DA Animal Pen** (`ADAAnimalPenMarker`) next to a house for a coop or sty. Set `StartingStock` (for example
   Chicken x4, or Pig x3), `Capacity`, and `Ownership` (`Household` by default).
4. For looks, make a Blueprint child of either marker and add fences, furrows, a coop mesh or crop meshes. Purchased
   pack meshes stay in `Content/ThirdParty` and out of git; commit only the Blueprint you place.
5. Region is optional on both markers; leave it empty to use the nearest settlement's.

Duplicating a marker in the editor gives the copy a new site key. Do not copy-paste a marker's `SiteGuid` by hand.

## Tuning

Project Settings > Game > **DarkAge Farming** (`UDAFarmSettings`): on/off, pass interval, the season used on maps
without a world environment actor, and every crop, animal, feed and job number in `FDAFarmRules`. Empty lists fall back
to the built-ins.

## Hooks for other systems

- `UDAFarmSubsystem::GetCurrentWorkSite(NpcId, Location)`: where an NPC is farming now, for NPC bodies' errands to walk to.
- `UDAFarmSubsystem::OnFarmEvent`: sowed, tended, harvested, fed, collected, slaughtered, born, died, rotted, owner changed.
- `GetPlot` / `GetPen` copy a site for UI, debug or visual crop stages (read `Growth` and `State`).

## Tests

`Automation RunTests DA.Simulation.Farming` (in `DALivelihoods/Private/Tests/DAFarmingTests.cpp`): field cycle and
yield into inventory, winter and neglect, household sharing and inheritance, hens fed and starved, grain to hens to
eggs to a meal, pig slaughter keeping a breeding pair, and the save section.
