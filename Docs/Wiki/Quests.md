# Quests

The `DAQuests` module turns what the living NPC simulation actually needs into work for players. A hungry villager with nothing to eat asks for food, a frightened one asks for the roads to be cleared, someone who remembers (or has heard of) a robbery or killing asks for the culprits' kind to be hunted down, and a smith who has run out of ore posts a supply order on the job board. Nothing is picked from a static quest list, every reward comes out of the asking NPC's own purse (no coin is created), and everything an NPC says is a fixed template filled from simulation data. No language model is ever called.

The server decides everything. Clients only send quest IDs and get back a text view.

Module source: [Source/DAQuests](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests). Build rules: [DAQuests.Build.cs](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/DAQuests.Build.cs) (depends on `DAGameplay`, `DASimulation`, `DAEncounters` for kill events, and `DeveloperSettings`; `Json` and `JsonUtilities` privately). Status notes: [Source/DAQuests/HANDOFF.md](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/HANDOFF.md).

---

## How it plays

1. **NPCs ask.** Every 30 real seconds (`RefreshSeconds`) the server looks at every living NPC in every region. Each NPC who is not already waiting on a quest picks their single most pressing need (hunger, a grievance, feeling unsafe, or being out of a work input). If they can afford the reward from their own coin, that need becomes an offer on their home region's board. A board holds at most 6 offers (`MaxOffersPerRegion`), most pressing first.
2. **The player finds the work** in one of two ways:
   - **Job board.** When the world populator fills `Lvl_SunderedReach` (it does so when the level has no hand-placed respawn shrine), each city, hold, town and village gets an `ADAJobBoard` (a cube until it has a real mesh) with the town's region. Boards can also be placed by hand. Pressing E ("Read the job board") asks the server for that region's offers. The answer opens the **Job board** tab in the game window.
   - **Talking.** Pressing E on an NPC body (`ADASimulationNpc`) opens the talk window. The NPC greets, may accuse or thank the player, mentions a pressing need, tells a story or two from memory, and then asks for whatever they want done. Each quest line has an Accept button.
3. **Accepting.** The reward is taken out of the asking NPC's purse at once and held for the player (escrow). Delivery quests leave the board when taken (one delivery per need). Hunt quests stay on the board for other players too. A player can carry 5 quests at a time (`MaxActiveQuestsPerPlayer`).
4. **Doing it.**
   - **Deliver**: get the asked number of the item into your bags (buy, gather, craft or loot it).
   - **Hunt**: kill the listed kinds of enemy. Any player who contributed enough to a kill, and nearby partymates, gets credit. When the count is reached the quest becomes **Ready to turn in**.
5. **Turning in.** From the quest log (L) or from the giver's talk window, press **Turn in**. Delivery is all or nothing: the items leave your bag and go into the giver's bag in one step, then the coin lands in your wallet. Hunts are paid once ready.
6. **Endings without pay.** Abandoning gives the reserved coin back to the giver. If the giver dies, offers come down and unfinished quests end; the reserved coin is lost with them. If someone else feeds or supplies the giver first, the delivery quest ends. Quests that run out of time expire. None of these carries a penalty for the player.

```mermaid
flowchart LR
    Sim[NPC simulation<br/>needs, memories, inventory, coin] -->|every 30 s| Gen[FDAQuestGenerator]
    Gen -->|offers| Board[Region board<br/>max 6 offers]
    Board -->|RequestBoard| JB[Job board tab]
    Board -->|BuildDialogue| Talk[Talk window]
    JB -->|RequestAccept id| Acc[Accept<br/>escrow from NPC purse]
    Talk -->|RequestAccept id| Acc
    Acc --> Log[Player quest log]
    Kills[ADAEnemyCharacter<br/>OnEnemyKilledNative] -->|ApplyKill| Log
    Log -->|RequestTurnIn id| Pay[TurnIn<br/>items to giver, coin to wallet]
```

---

## Rules and numbers

All tuning is in **Project Settings > Game > DarkAge Quests** (`UDAQuestSettings`, [DAQuestSettings.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DAQuestSettings.h)), which holds an `FDAQuestRules` struct ([DAQuestRules.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DAQuestRules.h)) and the dialogue templates. Defaults below are the C++ defaults; `Config/DefaultGame.ini` does not override any of them on master.

### Subsystem settings (`UDAQuestSettings`)

| Setting | Default | Meaning |
| --- | --- | --- |
| `bQuestsEnabled` | `true` | Off: no boards, no refresh, no saving registered. Nothing is deleted. |
| `RefreshSeconds` | `30` s (min 1) | Real seconds between board refreshes and quest checks. |
| `bHostilesFromNearbySpawns` | `true` | Hunt targets come from nearby enemy spawn regions (see below). |
| `NearbyHostileRadiusCm` | `40000` cm (400 m) | A spawn region this close to the centre of a town's homes counts as nearby. |
| `MaxHuntKinds` | `4` | At most this many kinds of enemy named in one hunt quest. |
| `TurnInRadiusCm` | `0` cm | If above 0, the player must be this close to the giver's home to turn in. 0 = no check. |

### Board

| Rule (`FDAQuestRules`) | Default | Meaning |
| --- | --- | --- |
| `MaxOffersPerRegion` | `6` | Offers kept on one region's board at a time. |
| `OfferLifetimeSimHours` | `48` | Sim hours an offer (and an accepted quest) lasts. 48 sim hours is 12 real hours at the 4:1 world clock. |
| `MaxActiveQuestsPerPlayer` | `5` | Quests one player may carry. |
| `MaxRewardCoins` | `500` | No single reward pays more than this, whatever the formula says. |

### Deliver quests from hunger

| Rule | Default | Meaning |
| --- | --- | --- |
| `HungerQuestBelow` | `0.5` | A Hunger need below this is pressing. The archetype's own `Hunger.ActBelow` is used if lower. |
| `MaxDeliverCount` | `5` | Most items one delivery asks for. |
| `RewardPerDeliveredItem` | `15` | Coin per item before the urgency bonus. |
| `UrgencyBonus` | `1.0` | Extra share of the base for a completely empty need, scaled by emptiness. |

An NPC asks only if their hunger is below the threshold **and** they hold none of the foods their archetype eats (`UDANpcArchetype::Consumables` with `Need == Hunger`). They ask for the first such food in the archetype's list.

- Count: `ceil((1 - Hunger) / max(0.05, Restore))`, clamped to 1..`MaxDeliverCount`.
- Reward (`FDAQuestLogic::DeliverReward`): `ceil(Count * RewardPerDeliveredItem * (1 + UrgencyBonus * (1 - Hunger)))`, capped at `MaxRewardCoins`.
- Priority: `1 + (Threshold - Hunger) / Threshold`, so 1 at the threshold and 2 at empty. Hunger outranks the other reasons at equal pressure.

Example with defaults: Hunger 0.2, a food that restores 0.3: count `ceil(0.8 / 0.3) = 3`, reward `ceil(3 * 15 * 1.8) = 81` coin.

### Deliver quests from work (job board supply orders)

| Rule | Default | Meaning |
| --- | --- | --- |
| `bWorkOrders` | `true` | Working NPCs who are out of an input post supply orders. |
| `WorkOrderBatches` | `2` | An order asks for enough for this many crafts of the stuck recipe. |
| `MaxWorkOrderCount` | `12` | Most units one order asks for. |
| `WorkDefaultUnitPrice` | `5` | Price per unit when the NPC's archetype does not trade the item. |
| `WorkPremiumPercent` | `25` % | What the NPC pays over its own price to have it brought. |
| `WorkPriority` | `0.6` | How pressing a work order is (fixed). |

An NPC with `WorkRecipes` who cannot craft **any** of them asks about their first well-formed recipe (their favourite): the first input where `Needed.Count * WorkOrderBatches - Have > 0`.

- Count: that shortfall, clamped to 1..`MaxWorkOrderCount`.
- Unit price: the NPC's own `TradePolicy.Goods` `BasePrice` for the item (min 1), else `WorkDefaultUnitPrice`.
- Reward (`FDAQuestLogic::WorkReward`): `Count * UnitPrice * (100 + WorkPremiumPercent) / 100` (integer), capped at `MaxRewardCoins`. An order whose reward comes to 0 is not posted.

### Hunt quests from safety and grievances

| Rule | Default | Meaning |
| --- | --- | --- |
| `SafetyQuestBelow` | `0.5` | An NPC whose Safety need is below this asks for the neighbourhood to be cleared. |
| `GrievanceMinConfidence` | `0.3` | A robbery, assault or killing counts only if the NPC is at least this sure of it. Rumour is often less sure. |
| `GrievanceMinSalience` | `0.25` | ...and it still matters to them at least this much. |
| `MinKills` | `2` | Fewest kills a hunt asks for. |
| `MaxKills` | `8` | Most kills a hunt asks for. |
| `RewardPerKill` | `25` | Coin per kill. |
| `RegionHostiles` | empty map | Enemy IDs a named region's hunts ask for, set by hand (`FDAQuestHostiles`). |
| `DefaultHostiles` | `Enemy_Bandit`, `Enemy_Wolf`, `Enemy_Skeleton`, `Enemy_Brute` | Fallback list for a region with no hand-set or nearby list. |
| `bHuntRequiresRegionMatch` | `false` | If true, a kill counts only when the enemy's spawn region name equals the quest's region. |

**Safety**: kills = `HuntKills(Rules, 1.0)` = `MinKills` (2 by default), reward 2 x 25 = 50 coin. Priority `(SafetyQuestBelow - Safety) / SafetyQuestBelow`, so 0..1.

**Grievance**: the NPC's best memory of kind `Killed`, `Assaulted` or `Robbed` that:
- meets the confidence and salience minimums;
- happened in their home region (the remembered region, or home if they forgot where). News from elsewhere does not make a local ask;
- does **not** have a known player culprit. A known player culprit is the bounty system's business, not a quest (see [Infamy and Bounties](Infamy-and-Bounties)).

The best memory is the one with the highest `Salience * Confidence` (ties: lowest fact ID). Severity is the remembered severity if the NPC knows it, otherwise 1.

- Kills (`FDAQuestLogic::HuntKills`): `round(MinKills + Severity - 1)`, clamped to `MinKills..MaxKills`. Severity 3 gives 4 kills.
- Reward (`FDAQuestLogic::HuntReward`): `Kills * RewardPerKill`, capped at `MaxRewardCoins`.
- Priority: `Salience * Confidence * (1 + min(Severity, 3) / 3)`, so 0..2.
- The quest keeps `SourceFactId`, so dialogue can tie the ask to the same story.

### Choosing between needs

For each living NPC whose home is the board's region and who has no offer on any board and no quest in any player's log (`BusyGivers`), the generator tries, in this order: Hunger, Grievance, Safety, Work. A candidate whose reward the NPC cannot afford right now (`IDAQuestNpcPurse::GetCoins < RewardCoins`) is dropped. The highest priority wins; on a tie the earlier reason in that order wins. Hunt quests are skipped if the region's hostile list is empty.

Then all candidates for the region are sorted by priority (ties by NPC ID) and the top `Room = MaxOffersPerRegion - offers already on the board` are added. The generator is pure: same world, same offers. Quest IDs are assigned by the subsystem from a per-world counter and never reused.

### Hunt targets from nearby spawns (`DAQuestHostiles`)

When `bHostilesFromNearbySpawns` is on and the region has no hand-set `RegionHostiles` entry, `UDAQuestSubsystem::Refresh` builds the list from the world ([DAQuestHostiles.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DAQuestHostiles.h)):

1. Every `ADAEnemySpawnRegion` in the world with a non-empty enemy list is gathered (`GatherSpawnRegions`).
2. The town centre is the average `HomeLocation` of the region's living NPCs.
3. `DAQuestHostiles::Pick` keeps spawn regions whose `RegionName` equals the quest's region (always) or that lie within `NearbyHostileRadiusCm` of the centre (2D distance).
4. Named regions come first, then nearest, then by index, so the order never depends on the sort.
5. Each enemy ID is taken once, up to `MaxHuntKinds`, and only if `IsHuntableEnemy` accepts it: a known enemy definition that is not a boss (`UDABossDefinition`) and not a shy animal (animals count only with `EDAAnimalTemperament::Aggressive`).
6. If nothing fits, the configured hostiles (`DefaultHostiles`) are used.

So a village beside a Rootrot field asks for root-touched beasts, and a town by an outlaw camp asks for that power's outlaws (see the comment in the header and the CHANGELOG entry).

### Expiry and "still needed"

`UDAQuestSubsystem::IsStillNeeded` decides whether an offer stays up and whether an accepted quest carries on:

| Situation | Still needed? |
| --- | --- |
| No NPC simulation | No |
| Status `ReadyToTurnIn` | **Always yes**: finished work is owed, even if the giver has died. |
| Giver unknown or dead | No |
| Sim time past `ExpiresSimTime` | No |
| Hunt, giver alive, not expired | Yes |
| Work delivery | Only while the giver holds fewer than `ItemCount` of the item (the market or another player may have supplied them). |
| Hunger delivery | Only while the giver's Hunger is below `HungerQuestBelow`. |

On each refresh, offers that are no longer needed are removed, and each player's quests that are no longer needed are removed with a result sent to the client (`Expired` if past the time, otherwise `GiverUnavailable`) and their escrow refunded.

---

## How it works

### Classes and files

| Piece | File | Role |
| --- | --- | --- |
| `FDAQuest` | [DAQuestTypes.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DAQuestTypes.h) | One quest as the server holds it: ID, kind, reason, status, giver, region, item and count (Deliver), target enemy IDs, kills required and progress (Hunt), reward, source fact, priority, created and expiry sim times. Never replicated. |
| `FDAQuestView` | same | What a client may see: ID, kind, status, title, description, giver name, region, progress, required, reward, sim hours left. Text is built on the server. |
| `EDAQuestKind` | same | `Deliver`, `Hunt`. The comment notes Escort is not built. |
| `EDAQuestReason` | same | `Hunger`, `Safety`, `Grievance`, `Work`. |
| `EDAQuestStatus` | same | `Offered`, `Active`, `ReadyToTurnIn`, `Completed`, `Failed`, `Expired`. Only the first three are held: completed and failed quests are removed. |
| `EDAQuestResult` | same | The answer to every request (see table below). |
| `FDAQuestRules`, `FDAQuestLogic` | [DAQuestRules.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DAQuestRules.h) | Tuning and the pure rules: `IsExpired`, `ApplyKill`, `DeliverReward`, `HuntKills`, `HuntReward`, `WorkReward`. |
| `FDAQuestGenerator`, `FDAQuestGenInput` | [DAQuestGenerator.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DAQuestGenerator.h) | Pure offer generation from the simulation's records. Works the same in game and tests. |
| `UDAQuestSubsystem` | [DAQuestSubsystem.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DAQuestSubsystem.h) | Server-only world subsystem: boards, refresh timer, accept, turn in, abandon, kill credit, dialogue, views, saving. |
| `UDAQuestComponent` | [DAQuestComponent.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DAQuestComponent.h) | On each player state. Holds the server quests, replicates the owner-only text view, carries the ID-only RPCs. |
| `IDAQuestNpcPurse`, `FDAQuestSimPurse`, `FDAQuestNullPurse` | [DAQuestPurse.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DAQuestPurse.h) | Where reward coin comes from. |
| `DAQuestHostiles` | [DAQuestHostiles.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DAQuestHostiles.h) | Pure hunt-target picking from spawn regions. |
| `FDAQuestPremiseCatalog` | [DAQuestPremises.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DAQuestPremises.h) | Loads `QuestPremises.json` and `Rumours.json`. |
| `FDADialogueBuilder`, `FDADialogueTemplates`, `FDADialogueContext`, `FDADialogueResult` | [DADialogue.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DADialogue.h) | Templated dialogue. |
| `DAQuestPersistence` | [DAQuestPersistence.h](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DAQuestPersistence.h) | World and player save sections. |

Outside the module:

| Piece | Where | Role |
| --- | --- | --- |
| `ADAJobBoard` | [DALivelihoods/Settlements/DAJobBoard.h](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Settlements/DAJobBoard.h) | In-world board. `Region` (replicated) or, if None, the nearest `ADASettlement`'s region. Interacting calls `UDAQuestComponent::RequestBoard`. Replicated with `DORM_Initial`; uses the engine cube until a Blueprint sets a mesh. |
| `UDAWorldPopulatorSubsystem` | [DA/DAWorldPopulatorSubsystem.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DA/Private/DAWorldPopulatorSubsystem.cpp) | Places one job board per city, hold, town and village site on `Lvl_SunderedReach`, 250 cm off the site centre, with the settlement's region. |
| `UDAUIQuestPanel` | [DAUI/DAUIQuestPanel.h](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIQuestPanel.h) | Quest log tab, "Quests (L)". |
| `UDAUIJobBoardPanel` | [DAUI/DAUIJobBoardPanel.h](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIJobBoardPanel.h) | Job board tab; opens by itself when a board answer arrives. |
| `UDAUIDialogueWindow` | [DAUI/DAUIDialogueWindow.h](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIDialogueWindow.h) | Talk window: lines revealed one after another and coloured by topic, Accept per quest line, a turn-in list, hire and shop sections. |
| `DAUIQuestLogic` | [DAUI/DAUIQuestLogic.h](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIQuestLogic.h) | Pure UI words and decisions (status text, result sentences, progress, time left, log sort). |
| HUD tracker | [DAUI/DAUIHud.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Private/DAUIHud.cpp) | "Work in hand": up to 3 quests still in hand, sorted like the log; switch in Settings > Interface > Quest tracker. |

### Refresh, step by step (`UDAQuestSubsystem::Refresh`)

Runs on a looping timer every `RefreshSeconds`, only while the NPC simulation is running.

1. Remove board offers that are no longer needed.
2. For every player state with a quest component, remove quests that are no longer needed (newest first), send `Expired` or `GiverUnavailable`, refund escrow, rebuild the view.
3. Collect every region that has a living NPC with a home region.
4. Collect busy givers (anyone with an offer on any board or a quest in any player's log).
5. If `bHostilesFromNearbySpawns`, gather spawn regions once.
6. For each region: work out hunt targets (unless hand-set), run the generator with `Room = MaxOffersPerRegion - Board.Num()`, the item catalog for work recipes and the current purse, then assign each new offer the next quest ID and mark its giver busy.

### Accept (`UDAQuestSubsystem::Accept`)

Checked in this order; anything but `Ok` changes nothing:

1. The player has a quest component, else `NoAuthority`.
2. The offer exists on a board and is still needed, else `UnknownQuest`.
3. The player does not already hold it, else `AlreadyTaken`.
4. The player holds fewer than `MaxActiveQuestsPerPlayer`, else `TooManyActive`.
5. If the reward is above 0, `Purse->TryTake(Giver, Reward)` succeeds, else `GiverUnavailable`.

Then a copy goes into the player's log as `Active` with progress 0. A Deliver offer is removed from its board; a Hunt offer stays. Because hunt offers stay, each player who accepts the same hunt reserves the reward again from the same giver; once the giver cannot afford it, further accepts get `GiverUnavailable`.

### Kill credit (`HandleEnemyKilled`)

Bound to `ADAEnemyCharacter::OnEnemyKilledNative`. The event's `Participants` are every player whose damage share was at least the enemy definition's `MinContributionShare` (default `0.1`), plus the killer, plus partymates nearby (`UDAPartySubsystem::AddSharedKillCredit`). For each participant, `FDAQuestLogic::ApplyKill` is applied to every quest they hold:

- only `Active` Hunt quests below `KillsRequired`;
- only if the enemy ID is in `TargetEnemyIds`;
- only if the region matches, when `bHuntRequiresRegionMatch` is on;
- progress rises by one and never passes `KillsRequired`; reaching it sets `ReadyToTurnIn`.

Kills in another world (several PIE worlds) are ignored.

### Turn in (`UDAQuestSubsystem::TurnIn`)

All checks first, then all changes:

1. Quest component present, else `NoAuthority`. Simulation running, else `NoSimulation`. Quest in the log, else `UnknownQuest`.
2. Not `ReadyToTurnIn` and expired: `Expired`. A finished quest is paid even if it would have lapsed meanwhile.
3. The player's wallet has room for the reward (`UDAWalletComponent::GetPurse().GetRoom()`), else `CannotPayReward`.
4. Not `ReadyToTurnIn` and the giver is dead or unknown: `GiverUnavailable`. (Refresh would also catch this; this covers the gap between refreshes.)
5. If `TurnInRadiusCm > 0` and the giver record exists: the player's pawn must be within that distance of the giver's `HomeLocation`, else `TooFarFromGiver`. No pawn counts as too far.
6. **Hunt**: must be `ReadyToTurnIn`, else `NotReady`.
7. **Deliver**: still needed (else `GiverUnavailable`); the player's bag, the giver's simulation inventory and the item catalog exist (else `GiverUnavailable`); the player has at least `ItemCount` (else `MissingItems`); the giver's bag can take them (`CanAddItem`, else `GiverUnavailable`). Then the items are removed from the player through `CommitServerInventory` and added to the giver. If the giver's bag refuses after the check (a bug), the items are given back and `GiverUnavailable` is returned.
8. Pay: `UDAWalletComponent::AddCoins(Reward)`. If the wallet refuses a checked payout (logged as an error), the escrow is refunded to the giver.
9. Remove the quest from the log and rebuild the view.

### Abandon

Refunds the escrow to the giver (if they are alive), removes the quest, rebuilds the view. Unknown ID returns `UnknownQuest`.

### Giver death

When a giver dies, their offers come down at the next refresh, and their players' unfinished quests end with `GiverUnavailable`. `RefundEscrow` cannot give coin to a dead NPC (`FDAQuestSimPurse::Give` returns false), so the reserved coin is logged as lost with them. A hunt that was already `ReadyToTurnIn` is still paid, because the coin was taken at accept. Test: `DA.Quests.Subsystem.GiverDeathEndsOnlyUnfinishedQuests`.

### The NPC purse (`IDAQuestNpcPurse`)

| Implementation | Used when | Behaviour |
| --- | --- | --- |
| `FDAQuestSimPurse` | A `UDANpcSimulationSubsystem` exists at begin play (the normal case). | Reads and changes `FDANpcRecord::Coins` through `GetMutableLivingNpc`. Dead or unknown NPCs hold 0 and take nothing. `TryTake` is all or nothing. `Give` refuses if it would pass `FDACoinPurse::MaxCoins`. |
| `FDAQuestNullPurse` | No simulation subsystem. | Every NPC is broke, so no quest is ever offered (a warning is logged). |

`UDAQuestSubsystem::SetPurse` lets tests install their own. NPCs get coin from their archetype presets (`DANpcArchetypePresets`), seeded by `ADASettlement`, and from the NPC economy (see [NPC Simulation](NPC-Simulation)).

### Request results (`EDAQuestResult`)

| Result | Meaning | Sentence shown (`DAUIQuestLogic::QuestResult`) |
| --- | --- | --- |
| `Ok` | Done. | "Done." |
| `UnknownQuest` | No such offer or quest, or no longer needed. | "That work is no longer on offer." |
| `AlreadyTaken` | This player already holds it. | "Someone has already taken that work." |
| `TooManyActive` | Log is full. | "You already carry as much work as you can. Finish or give up a task first." |
| `NotReady` | Hunt not finished. | "That task is not finished yet." |
| `MissingItems` | Not enough of the item. | "You do not have everything that was asked for." |
| `GiverUnavailable` | Giver dead, no longer needs it, cannot carry it, or cannot afford it. | "The one who asked can no longer take it." |
| `CannotPayReward` | Player's purse is full. | "Your purse cannot hold the reward." |
| `Expired` | Out of time. | "Too late: the work has expired." |
| `TooFrequent` | Rate limit. | "Slow down a moment." |
| `NoAuthority` | No quest component. | "That cannot be done here." |
| `NoSimulation` | Simulation not running. | "No one lives here to ask." |
| `TooFarFromGiver` | Turn-in radius check failed. | No sentence on master (see Known gaps). |

### Quest text

`UDAQuestSubsystem::MakeView` builds each view's title and description from the current simulation and fixed formats. Region names come from `FDAWorldNames` (`World.json`), item names from the item catalog, enemy names from `DAEnemyPresets`. The giver's name is their `DisplayName` or "A local". Each description starts with a premise sentence from `QuestPremises.json`, picked with the quest ID as the seed.

| Kind / reason | Title | Description |
| --- | --- | --- |
| Deliver / Work | `Wanted: {count} x {item}` | `{premise} {giver title or name} has run out and cannot work. Bring {count} x {item} to their door.` |
| Deliver / Hunger | `Food for {giver}` | `{premise} {giver} is hungry and has nothing to eat. Bring {count} x {item}.` |
| Hunt / Safety | `Make {place} safer` | `{premise} {giver} doesn't feel safe. Defeat {count} of: {enemies}.` |
| Hunt / Grievance | `Answer for the trouble near {place}` | `{premise} {giver} has been talking about robbers and killers nearby. Defeat {count} of: {enemies}.` |

### Quest premises and rumours (`FDAQuestPremiseCatalog`)

Loaded once, lazily, from the project content folder:

| File | Entries on master | Fields read |
| --- | --- | --- |
| `Content/DarkAge/Data/QuestPremises.json` | 275 | `Id`, `Text`, `FitsKind`, `FitsReason`. (Entries also carry `Factions`, which the parser does not read.) |
| `Content/DarkAge/Data/Rumours.json` | 330 | `Text`, `Factions` (list of faction IDs). |

Premise mix on master: 194 entries fit any kind and reason (`None`/`None`), 38 `Deliver`/`Hunger`, 33 `Hunt`/`Safety`, 10 `Hunt`/`Grievance`, none for `Work`.

`PickPremise(Kind, Reason, Seed)` prefers exact kind and reason matches, then entries whose kind and reason each match or are `None`, then any entry. `PickRumourForFaction(Faction, Seed)` prefers rumours tagged with the NPC's faction, else any rumour. Both pick with `Seed % count`, so the same quest always shows the same premise.

### Dialogue (`FDADialogueBuilder`)

Every line an NPC says is one of the templates in `FDADialogueTemplates` with `{Tokens}` filled from simulation data. Variety comes from real state and memories and from a seeded pick between a few wordings. The seed is the sim hour the player asks in, the NPC's ID and the listener's ID (`FDASimRandom`), so the words change each visit but are repeatable from the log.

`UDAQuestSubsystem::BuildDialogue` fills an `FDADialogueContext` with the simulation, the NPC, the listener's lasting person reference (`UDANpcSimulationSubsystem::GetPlayerPerson`, so NPCs remember a player across reconnects), the NPC's own offers on their home board, item and enemy name lookups, and up to 2 recent Living Chronicle stories for the NPC's region and faction (`UDAChronicleSubsystem::GetRecentStoriesForNpc`). It then sets `NpcTitle` from `GetNpcTitle`.

The builder adds, in order:

1. **Greeting** by time of day. Night is sim hour before 6 or from 21. (`GreetingDay`, `GreetingNight`, five wordings each.)
2. **Accusation and thanks** about the listener: the most salient memory (rank `Salience * (0.5 + 0.5 * Confidence)`) in which the NPC believes the listener did a bad thing (`Killed`, `Assaulted`, `Robbed`), and the most salient in which they helped someone (`Helped`). Uses `AccuseKilled`, `AccuseAssaulted`, `AccuseRobbed`, `ThanksHelped`.
3. **Need**: if the lowest of Hunger, Rest and Safety is below 0.4, a line from `Hungry`, `Afraid` or `Tired`.
4. **Memories**: up to `MaxMemoryLines` (2) not already spoken, best ranked first. Each is an intro by how they know it (`IntroWitnessed`, `IntroInvolved`, `IntroFamily`, `IntroToldBy` for a rumour straight from a known neighbour (1 hop or fewer), `IntroRumour` otherwise), a body by fact kind (`Killed`, `Assaulted`, `Robbed`, `Helped`, `Traded`, `Died`), then optional outros: `SeverityLow` (severity below 0.7) or `SeverityHigh` (above 2.5) for bad deeds whose severity they know, and `Unsure` for second-hand memories with confidence below 0.4. `{When}` comes from `DescribeWhen`: "just now" (under 1 hour), "earlier today" (under 12), "yesterday" (under 36), "N days ago", with "about" when the NPC's time uncertainty is over 6 hours and "some days back, I can't say when" when it is over 24 hours. `{Place}` is "here in {region}", "in {region}" or "somewhere".
5. **Filler when memories run short**: one recent Chronicle line, or failing that a world rumour from `Rumours.json` for the NPC's faction; and, if there is still room and the NPC has a region and faction, "In {region}, folk still look to {faction} when trouble rises on the road."
6. **Quest asks**: one line per offer from `AskDeliver` or `AskHunt`, with `{Count}`, `{Item}`, `{Enemies}`, `{Region}` and `{Reward}`. Each line's `FactId` is the quest's `SourceFactId`, and the quest ID is added to `OfferedQuestIds` in the same order, so the UI can put an Accept button on the right line (`DAUIQuestLogic::QuestIdsPerLine`).

Tokens supported: `{Actor}` `{Target}` `{Place}` `{When}` `{Teller}` `{Region}` `{Count}` `{Item}` `{Reward}` `{Enemies}`. Unknown tokens are left as written. People are "you" (the listener), the NPC's display name, "a local", "a traveller" (players without a name lookup) or "someone" (unknown).

All templates can be edited in **Project Settings > Game > DarkAge Quests > Dialogue**. Their C++ defaults are in [DADialogue.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Private/DADialogue.cpp).

On the client, the first-hour guide may insert one hint line after the greeting before the window shows it (see [First-Hour Guide](First-Hour-Guide)).

### Talking to NPC bodies

`ADASimulationNpc` (DASimulation) is the in-world stand-in for a simulated NPC. Interacting with it fires `ADASimulationNpc::OnTalkNative` on the server after the interaction channel has checked range and liveness. `UDAQuestSubsystem::HandleNpcTalk` answers by calling the player's `UDAQuestComponent::RequestTalk`, which builds the dialogue and sends it with `Client_ReceiveDialogue`. Bodies are on by default (Project Settings > DarkAge Simulation > NPC Bodies).

---

## Server authority and replication

- `UDAQuestSubsystem::ShouldCreateSubsystem` returns true only for game worlds that are not clients (dedicated, listen or standalone). Clients never hold boards or quest records.
- `UDAQuestComponent` is created on each `APlayerState` by the subsystem at login (`FGameModeEvents::OnGameModePostLoginEvent`), for players already present at begin play, and when a saved log is loaded. It is replicated.
- The real quests (`TArray<FDAQuest> Quests`) are **never replicated**. Only `ActiveView` (`TArray<FDAQuestView>`) replicates, `COND_OwnerOnly`, with `OnRep_ActiveView` broadcasting `OnQuestsChanged`. On a listen server, `SetView` broadcasts directly so the host's UI updates too.
- Client requests are ID only. A client cannot name an item, a count, a reward or a giver.

| Client call | Server RPC (Reliable) | Answer |
| --- | --- | --- |
| `RequestBoard(FName Region)` | `Server_RequestBoard` | `Client_ReceiveBoard(Region, Offers)` then `OnBoardReceived` |
| `RequestAccept(int64 QuestId)` | `Server_RequestAccept` | `Client_ReceiveResult` then `OnQuestResult` |
| `RequestTurnIn(int64 QuestId)` | `Server_RequestTurnIn` | same |
| `RequestAbandon(int64 QuestId)` | `Server_RequestAbandon` | same |
| `RequestTalk(FDANpcId Npc)` | `Server_RequestTalk` | `Client_ReceiveDialogue` then `OnDialogueReceived` |

- **Rate limit**: one request per 0.2 seconds per player (`MinRequestInterval` in [DAQuestComponent.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Private/DAQuestComponent.cpp)). Faster requests get `TooFrequent` (quest ID 0 for board and talk requests).
- Global events (`OnEnemyKilledNative`, `OnTalkNative`, post-login) are filtered to the subsystem's own world.

---

## Data assets, settings and content

| Where | What |
| --- | --- |
| Project Settings > Game > DarkAge Quests | `UDAQuestSettings`: `Rules` (`FDAQuestRules`), `Dialogue` (`FDADialogueTemplates`), `RefreshSeconds`, `bQuestsEnabled`, Hunt group (`bHostilesFromNearbySpawns`, `NearbyHostileRadiusCm`, `MaxHuntKinds`), `TurnInRadiusCm`. |
| `Content/DarkAge/Data/QuestPremises.json` | Premise sentences prefixed to quest descriptions. |
| `Content/DarkAge/Data/Rumours.json` | World rumours NPCs repeat when they have few memories of their own. |
| `Content/DarkAge/Data/World.json` | Region and faction display names used in quest text and dialogue (`FDAWorldNames`). |
| `UDANpcArchetype` (DASimulation) | `Hunger.ActBelow`, `Consumables` (what an NPC eats), `WorkRecipes`, `TradePolicy.Goods` (work order prices). |
| `UDAEnemyDefinition` (DAEncounters) | Enemy IDs, display names, `MinContributionShare`, animal temperament, boss class. |
| `ADAEnemySpawnRegion` | `RegionName` and the enemies it fields, for hunt targets. |

There are no quest data assets: quests come only from the simulation.

---

## Saving

Registered in `UDAQuestSubsystem::OnWorldBeginPlay` with `UDAPersistenceSubsystem` (see [Server Persistence](Server-Persistence)). If saving is not running, a warning says quest logs and boards will be lost on restart.

| Section | Kind | Version | Holds |
| --- | --- | --- | --- |
| `DAQuests` | World | 1 | `NextQuestId` and every offered quest on every board, grouped by region. |
| `DAQuestLog` | Player | 1 | The player's accepted quests (`Active` or `ReadyToTurnIn`), in the order taken. |

Each quest is written field by field (ID, kind, reason, status, giver, region, item, count, target IDs, kills required, progress, reward, source fact, priority, created and expiry times as raw double bits). Writing is deterministic.

Reading checks everything before applying anything and refuses: a different version (no migration exists), damaged headers or counts (caps: 100000 regions, 100000 quests per region, 100000 quests per player), enum values out of range, negative counts, progress outside 0..kills required, rewards outside 0..`FDACoinPurse::MaxCoins`, repeated quest IDs or IDs not below `NextQuestId` on a board, board quests that are not `Offered`, log quests that are neither `Active` nor `ReadyToTurnIn`, a player holding the same quest twice, and leftover or missing bytes.

On load, `NextQuestId` never goes backwards: the world value is the maximum of the saved counter and any ID already seen, and each loaded player quest pushes it past that quest's ID. Quests refer to NPCs and items by ID only, so their rules always come from the current assets.

The reserved reward is not saved separately: it lives in the quest's `RewardCoins` and has already left the NPC's saved coin.

---

## Console and admin commands

`DAQuests` registers no console commands of its own. `UDAQuestSubsystem::Refresh` is public and can be called from C++ for debugging. NPC memory and rumour commands that feed quests (`DA.Sim.Memories`, `DA.Sim.Beliefs`, `DA.Sim.Gossip`) belong to the simulation; see [NPC Simulation](NPC-Simulation) and [Admin Suite and Debugging](Admin-Suite-and-Debugging).

---

## Tests

Run with the filter `DA.Quests` (or `DA.` for everything). Test files are in [Source/DAQuests/Private/Tests](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Private/Tests).

| Test | Covers |
| --- | --- |
| `DA.Quests.Generator.HungryNpcAsksForFood` | Hunger with nothing to eat makes a Deliver offer. |
| `DA.Quests.Generator.UnsafeNpcAsksForHunt` | Low Safety makes a Hunt offer. |
| `DA.Quests.Generator.RumourDrivesHunt` | A grievance heard as rumour makes a Hunt offer. |
| `DA.Quests.Generator.MostPressingFirstAndBounded` | Priority order and the `Room` limit. |
| `DA.Quests.Generator.BrokeNpcDoesNotOffer` | An NPC who cannot afford the reward does not ask. |
| `DA.Quests.Logic.KillsRewardsExpiry` | `ApplyKill`, reward formulas, expiry. |
| `DA.Quests.Dialogue.TellsWhatHappened` | Memory lines. |
| `DA.Quests.Dialogue.AccusesTheCulprit` | Accusation of the listener. |
| `DA.Quests.Dialogue.NeedsAndOffers` | Need line and quest asks. |
| `DA.Quests.Premises.LoadsWorldData` | The shipped premise and rumour files parse. |
| `DA.Quests.Work.IdleSmithAsksForOre` | A smith without ore posts a supply order. |
| `DA.Quests.Work.SuppliedOrIdleNpcsDoNotAsk` | No order when the NPC can work or has no work recipes. |
| `DA.Quests.Work.RewardIsCapped` | `MaxRewardCoins` cap on work orders. |
| `DA.Quests.Hostiles.NearestFirstNamedAlways` | Named spawn regions first, then nearest, `MaxHuntKinds`. |
| `DA.Quests.Hostiles.BossesAndShyAnimalsAreNotHunts` | The huntable filter. |
| `DA.Quests.Saving.BoardsRoundTrip` | World section round trip. |
| `DA.Quests.Saving.PlayerLogRoundTrip` | Player section round trip. |
| `DA.Quests.Saving.RefusesDamagedData` | Damaged data is refused without change. |
| `DA.Quests.Saving.BoardsSurviveRestart` | A real checkpoint and reload. |
| `DA.Quests.Subsystem.GiverDeathEndsOnlyUnfinishedQuests` | Giver death rules. |

No automation test on master covers `DAUIQuestLogic` (the UI words for quests) directly.

---

## Known gaps and open work

- **Escort quests are not on master.** `EDAQuestKind` has only `Deliver` and `Hunt`; the header notes Escort needs NPCs that can walk a route, and `HANDOFF.md` lists escort quests as undesigned "later" work. There is no escort groundwork in master's code.
- `TurnInRadiusCm` is 0 by default, so there is no distance check at turn-in unless it is set.
- `TooFarFromGiver` has no sentence in `DAUIQuestLogic::QuestResult`, so the UI shows an empty message for it.
- `RequestBoard` and `RequestTalk` RPCs do not check that the player is near a board or the NPC. The in-world paths (`ADAJobBoard`, `ADASimulationNpc` interaction) are range-checked by the interaction channel, but a client could ask for any region's board or talk to any NPC ID directly. Accept and turn-in are still fully checked.
- Players are not keyed by a persistent character ID for quests (`HANDOFF.md`).
- A listen-server host logs in before saved sections are registered (registration is at begin play here), so the host's quest log is kept in the save but not applied (`HANDOFF.md`).
- Hunt offers stay on the board after being accepted, so several players can take the same hunt; each acceptance reserves the full reward from the same giver.
- `MaxRewardCoins`'s comment still says quest coin "is created from nothing"; since the purse adapter, rewards come from NPC coin.
- Premise sentences are chosen by kind and reason only. There are no `Work` premises, so supply orders use generic premises, and a premise's story need not match the actual objective.
- `bHuntRequiresRegionMatch` is off until spawn regions and NPC regions share names.
- More subsystem turn-in tests are listed as later work (`FTestWorld` in `DAQuestPersistenceTests.cpp` is the fixture).

---

## Related pages

- [NPC Simulation](NPC-Simulation): needs, memories, rumour, NPC coin and inventories that quests read.
- [Regional Markets](Regional-Markets-and-Coin): wallets and coin purses that pay rewards.
- [Infamy and Bounties](Infamy-and-Bounties): what happens when the culprit is a known player.
- [First-Hour Guide](First-Hour-Guide): the "Take a job" step and talk-window hints.
- [First Playable Loop](First-Playable-Loop): where quests fit in a new player's first session.
- [Server Persistence](Server-Persistence): the checkpoint that holds `DAQuests` and `DAQuestLog`.
- [Architecture and Modules](Architecture-and-Modules)
- [Roadmap and Open Pull Requests](Roadmap-and-Open-Pull-Requests)
