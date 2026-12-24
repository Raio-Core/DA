# 12 · Livelihoods: weapons, hunting, jobs, hirelings, battles

Status: **UNBUILT**. Written in the cloud without an Unreal compiler; nothing here has been compiled or run.
Branch `feature/livelihoods`. Everything is server-authoritative C++; Blueprints and Project Settings only tune.

## What it adds

| Piece | Where | In one line |
|---|---|---|
| Weapons | `DAGameplay/Items/DAWeaponTypes`, `DAGA_MeleeAttack`, `DAExecCalc_Damage` | The wielded weapon's data sets reach, radius, hit delay, swing time, stamina and damage type; armour class scales damage by type. Bow shoots a server line trace and spends an arrow. |
| Item and recipe presets | `DAGameplay/Items/DAItemPresets` | Code items and recipes (meat, hides, ore, planks, ingots, arrows, every weapon, four armours). A real asset with the same ID wins. |
| Server interaction | `DAGameplay/Interaction/DAServerInteraction` | `IDAServerInteractable` + `UDAInteractionComponent` on the player state: the client asks, the server checks alive, range and rate. |
| Hunting | `DAEncounters/Enemies/DAAnimalBrain`, `DAHerdSubsystem`, presets | Deer, hare, boar, bear, wolf. Herds graze together, startle and flee as one, cornered animals fight. Corpses are butchered (E) into hides, meat, bone, sinew, antler; the killer gets first right for a while. |
| Spoilage | `DALivelihoods/Perishables` | Raw meat, cooked meat, salted meat, herbs go off on the world clock (world hours, 4:1 today). Spoiled meat replaces raw meat. |
| Gathering | `DALivelihoods/Gathering` | Trees, rock, iron veins, herb patches, salt deposits with charges that regrow in world hours; axe and pickaxe gate wood and ore. |
| Working NPCs | `DASimulation/DANpcArchetypePresets`, `DALivelihoods/Settlements` | Per-faction carpenter, smith, tanner, cook, soldier, labourer archetypes in code. `ADASettlement` founds a region with them if nobody lives there. |
| Job board | `DAQuests` work orders, `ADAJobBoard` | NPCs who are short of their trade's inputs post "Wanted: N x item" for coin from their own purse (no minted coin). The NPC purse adapter is now live, so all quests can be offered. |
| Hirelings | `DALivelihoods/Hire` | Hire any working NPC for 1–14 world days. Wage from calling and wealth; paid up front from the wallet into the NPC's purse. NPCs who remember you harming someone refuse. Labour piles up logs and stone each world day; soldiers can be hired as guards. |
| Battles | `DALivelihoods/Battles` | Each war front musters both factions' living soldiers at the defender's settlement on a world-time schedule. Players join a side at a war banner and bring their guards. The enemy's soldiers get bodies that fight only players on the other side; everyone else fights as seeded dice. The fallen die for good. Outcomes move standing and region influence. |
| Shops (unbuilt) | `DALivelihoods/Shops`, `UDANpcArchetype::Shop`, talk window | Carpenters, smiths, tanners and cooks keep shops. Talk to one (E) and a Trade section opens in the talk window: buy their surplus and sell them their inputs, one at a time. Prices start from each trade good's price (or the regional market's last trade, held inside the good's band), rise as their spare stock runs down and fall as they fill up. Coin and goods only move between player and NPC: nothing is minted. Open hours are world hours; NPCs who remember you harming someone refuse; friends get a discount. |

## Rules worth knowing

- **No client authority.** Every request carries an ID (actor, NPC, contract, battle side). Prices, yields, items and
  outcomes are computed on the server from server state.
- **No minted coin.** Quest rewards and work orders come out of the asking NPC's purse. Hireling wages go from the
  player into the NPC's purse. Battle soldiers carry no coin; a war pays standing and ground.
- **Raw materials come from the land**, never from an NPC's stock: gather nodes, butchery, a labourer's daily haul.
- **World time.** Spoilage, regrowth, hire durations and battle intervals are world hours, read through
  `DALivelihoodTime::GetWorldHours`, never baked. Muster and dice rounds are real seconds, because they pace play.
- **Gear defines role.** No classes; the weapon in the main hand decides the attack.

## Tuning (Project Settings → Game → DarkAge Livelihoods)

Perishables (on/off, check interval, NPC stock spoils), Hirelings (wages per calling, wealth premium, discount for
past kindness, grudge threshold, days, max hirelings, hire range, labour yield and pile cap), Battles (who is at war,
interval, first battle, soldiers per side, bodies per side, muster and round seconds, lethality, break share, soldier
and player strength, field radius, standing and influence changes, soldier and banner classes). Quest work orders
are under DarkAge Quests. Weapons, items, recipes and animals are data; presets only fill gaps.

The war map is data: `+FactionWars=(A=...,B=...)` lines under `[/Script/DALivelihoods.DALivelihoodSettings]` in
`Config/DefaultGame.ini` (also editable in Project Settings). The code declares no wars. The Coinsworn Companies are neutral
by design: mercenaries sell to whoever pays, so a pair naming them is ignored and they fight only as hirelings.

Proposals Raioix has not settled: the war map (Hearthcrown vs Saltgrass Hosts and the Barrow Clans, Order of the Ashen Bell vs the Barrow Clans) and
every number above.

## Shops

- Rules are pure functions in `FDAShopLogic` (tests: `DA.Livelihoods.Shop`); `UDAShopSubsystem` checks who, where and
  when (shops on, simulation running, NPC alive, in range of their body or home, open, no grudge) and commits wallet,
  bag and NPC together, undoing on a refusal. A shop sells only above `max(KeepStock, BuyUpTo)` and buys only up to
  `BuyUpTo`, so it never buys and sells the same good at once and a player can't drain it by trading back and forth.
- The client sends an item, a count and a price cap; the talk window caps each buy at the price it showed, so a price
  that moved is refused (`PriceChanged`), never charged.
- Settings (Project Settings → DarkAge Livelihoods → Shops): `bShopsEnabled`, `ShopRangeCm`, `bShopPricesFollowMarket`,
  `ShopRequestInterval`, `ShopLedgerLogMinutes` (coin in and out of NPC purses, logged).
- Shops keep no state of their own: stock and coin are the NPC's simulation record, saved with the world.
- Haggling (`UDAShopComponent::RequestHaggle`, a button in the Trade section): one d20 on the Haggling skill, with
  advantage when the NPC remembers a kindness. Won, that NPC's prices are better for that player for `BargainSeconds`;
  lost, they won't hear it again for `HaggleRetrySeconds`, or `HaggleInsultSeconds` after a natural 1. `FDAHaggleBook`
  keys this by the player's lasting person number, so logging out clears nothing (a server restart does). A haggled
  price never passes the reference price, so bargains can't be played against each other.
- `ADATavernDiceTable` (place it in a tavern): 2d6 against the nearest NPC of `HostRole`, else any neighbour, who can
  cover the stake above their `CoinReserve`. The coin moves between the two purses. `OnDiceRoundPlayed` fires on every
  machine for dice and sound. No map has a table placed yet.

## Fishing

`DALivelihoods/Fishing`: `FDAFishingLogic` (rules, pure functions) and `ADAFishingSpot` (the place). Hold a fishing rod
(`Item.Tool.Fishing`), use a spot to cast, wait for "A bite! Strike!", use it again. Striking early brings in an empty line;
striking late (`StrikeSeconds`, 2 s) loses the fish. Walking off or putting the rod away pulls the line in.

- **The server decides everything.** It rolls the wait, the bite and the fish; the client only says "use". Bites are timed on
  the server, so a slow connection eats into the two seconds.
- **The wait** is 6 to 20 s, shorter at dawn and dusk, in soft rain and with a well-made rod, longer in winter and thunder.
- **The fish** depends on the water (river, lake, sea), hour, season and Fishing level. Bream and eels need skill 20 and 25; the
  two prize fish, old pike (60) and king salmon (65), are trophies for selling. Eels move at night, salmon run in autumn.
- **Stock:** a spot holds `MaxFish` (12) and wins one back every `HoursPerFish` (1.5 world hours). A fished-out spot refuses the
  cast. Stock is not saved: a restart refills it.
- **Food:** fresh fish goes off within a day. Roast it, or smoke it with a log so it keeps for months.
- **On the map:** `scripts/editor/place_docks.py` builds the jetties and puts a spot at the end of each (labels `FI_`). Run it last.

Known gaps: no casting animation, line or float in the water, and no sea jetties yet.

## Living Chronicle (unbuilt)

`UDAChronicleSubsystem` (DASimulation) holds up to 256 deeds, saves them as the `DAChronicle` world section and hands
two of the most fitting ones to `BuildDialogue`, own region first. DASimulation can't see enemies, so
`UDAChronicleRecorder` (here) does the writing:

| Event | Story | Notes |
| --- | --- | --- |
| `ADAEnemyCharacter::OnEnemyKilledNative` | BossSlain | Only `UDABossDefinition` enemies with a player among the participants |
| `UDAInfamySubsystem::OnBountyClaimedNative` | BountyClaimed | Needs both players still connected, for their names |
| `UDAGuildSubsystem::OnTerritoryEventNative` | KeepClaimed, KeepFallen, WarWon | Claimed, siege won by attackers, siege won by defenders |

Place and faction come from the enemy's spawn region or the nearest settlement. Project Settings > Game > DarkAge
Chronicle has a switch per kind, the kinds kept longest (`MilestoneKinds`) and `RepeatQuietWorldHours`, which stops
farming one boss from pushing everyone else's stories out. `DA.Chronicle.Dump` lists the log. Not recorded yet:
masterworks, towns falling or being reclaimed, faction battles.

## Saving

Everything below rides the existing server checkpoint (`UDAPersistenceSubsystem`), with the same rules as every other
system: players are keyed by their online ID, and players with only a per-session ID are never saved.

| Section | Kind | Holds |
|---|---|---|
| `DAHireContracts` | world | every contract (employer key, NPC, task, wage, days, times, labour owed) and the next contract ID |
| `DAFactions` | world | standing per player per faction, influence per region per faction, next battle per war front |
| `DANpcPerishables` | world | NPC stock spoil ledgers |
| `DAPerishables` | player | the player's spoil ledger, in their file next to the inventory it describes |

All times are on the world clock, which is saved too, so food keeps ageing and contracts keep running across a
restart. A battle in progress is not saved: a restart ends it with no result and its soldiers are home, alive. Each
section's codec is deterministic, checks every value, and refuses a bad section without touching live state (the
checkpoint then keeps the bad section unchanged, as for every other system). Hire contracts and battle sides are
keyed by the same stable player key as saving and the market (`DALivelihoodKeys::PlayerKey`).

NPC memory knows a player by a lasting person number from `UDANpcSimulationSubsystem::GetPlayerPerson`, tied to that
same online-ID key and saved as world section `DAPlayerPersons` beside the NPC records (which hold the memories). So an
NPC who saw someone rob or kill remembers them after a reconnect or restart, and refuses to work for them. Quests,
hire and battle kills all use it; nothing should build a player `FDAPersonRef` from `GetPlayerId` any more.

## Known gaps

- A battle in progress is lost on restart (see Saving).
- **Hirelings have no body.** Deals are struck within `HireRangeCm` of the NPC's home; a guard only counts in battles.
- **Only the enemy side gets bodies.** A player's own side fights as dice; friendly soldiers never stand next to them.
- **Dice deaths of bodied soldiers** only happen when no unbodied soldier is left on that side; the body is removed.
- **Pre-activation stamina check** uses the ability's default cost (10) before the weapon cost is set at commit.
- **The plain C++ enemy, banner and job board have no mesh.** The banner has a capsule that blocks Visibility so E works;
  the job board needs a mesh before it can be traced. Corpses must block Visibility for the butcher prompt.
- Battle soldiers from a hostile faction can be hit by players on their own side; there is no friendly-fire rule yet.
- Faction display names do not exist; banners show the ID without the `Faction_` prefix.
- Nav mesh is still missing; animals and soldiers need one to move.

## What the build thread must verify

1. Compile `DAEditor`, `DA` (Development) and the server target. New module `DALivelihoods` is registered in
   `DA.uproject` and every `Target.cs`.
2. Run automation tests: `DA.Gameplay.Weapons`, `DA.Gameplay.ItemPresets`, `DA.Encounters` (animals and the new
   `Enemy_Soldier` preset), `DA.Quests` (including `DA.Quests.Work`), `DA.Livelihoods` (Perishables, Gathering,
   Settlements, Hire, Battles, Saving) and `DA.Simulation.PlayerPersons`. The full existing suite must still pass.
3. PIE, dedicated server + 2 clients, on a map with a nav mesh:
   - Equip each preset weapon; swing cost, reach and damage change; the bow spends `Item_Arrow` and hits at range.
   - Place an `ADAEnemySpawnRegion` with the hunting-grounds table. Deer flee in herds, boar turn when hit, wolves
     attack. Kill one, press E on the corpse: hides, meat and bone go to the bag; raw meat turns to spoiled meat after
     24 world hours (6 real hours at 4:1; lower `SpoilsAfterWorldHours` on a test copy to watch it).
   - Place gather nodes (Tree, Rock, IronVein). Wood needs an axe, ore a pickaxe; charges run out and regrow.
   - Place two `ADASettlement`s with warring factions (e.g. `Faction_EmberCrown` and `Faction_SteppeHosts`, different
     `Region`s) and an `ADAJobBoard`. After a few seconds the log shows each founded; the board lists work orders once
     a smith or tanner runs short.
   - Hire a labourer at their home (Blueprint or console: `UDAHireComponent::RequestHire`); coin leaves the wallet,
     logs and stone are collectable after a world day.
   - `DA.Battle.Muster Faction_SteppeHosts Faction_EmberCrown` on the server: two banners appear; press E on one, the
     other side's soldiers spawn and attack only you. The other client, who did not join, is ignored. Kill some; the
     log shows the battle end, and `GetStanding` / `GetPressure` change.
4. Saving, with saving on and a player who has an online ID: hire a labourer, win a battle, carry raw meat; stop and
   restart the server. The contract (and its labour pile), the standing and the meat's age all come back; the log shows
   "Hire: restored N contract(s)" and no "could not be applied" error for the four livelihood sections or
   `DAPlayerPersons`. Kill an NPC in front of witnesses, reconnect, then restart: the witnesses still refuse to be
   hired by that player. Also check the
   spoil ledger is still there when a player's logout capture runs (it is dropped from memory on the next pass).
