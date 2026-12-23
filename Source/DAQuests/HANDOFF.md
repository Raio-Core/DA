# DAQuests status

Done: quest types, tuning and pure rules, generator, `UDAQuestSubsystem` (server boards, accept with escrow, abandon, all-or-nothing
turn-in, wallet payout, kill credit from `ADAEnemyCharacter::OnEnemyKilledNative`), `UDAQuestComponent` (ID-only RPCs, owner-only
text view, `RequestTalk`), templated dialogue (`FDADialogueBuilder`, templates editable in Project Settings > Game > DarkAge Quests),
tests under `DA.Quests`. Registered in `DA.uproject` and all Target.cs files.

## NPC purse (done on feature/livelihoods)
`FDAQuestSimPurse` (DAQuestPurse.cpp) implements `IDAQuestNpcPurse` over `UDANpcSimulationSubsystem::GetMutableLivingNpc`, and
`UDAQuestSubsystem::OnWorldBeginPlay` installs it whenever a simulation exists, so quests are offered as soon as NPCs with coin
live in a region. Preset archetypes (`DANpcArchetypePresets`) start with coin; `ADASettlement` (DALivelihoods) seeds them.

## Work orders (job board)
`EDAQuestReason::Work`: a working NPC who cannot craft any of its work recipes posts a Deliver order for the first missing input
of its favourite recipe, paid at its own trade price plus `WorkPremiumPercent`. `ADAJobBoard` (DALivelihoods) is the in-world
board: interacting asks for the region's board through `UDAQuestComponent::RequestBoard`. Tests: `DA.Quests.Work.*`.

## Saving
`DAQuestPersistence`: world section `DAQuests` (boards and the next quest ID) and player section `DAQuestLog` (accepted quests),
registered in `UDAQuestSubsystem::OnWorldBeginPlay`. Tests: `DA.Quests.Saving.*`, including a real checkpoint and reload.

## Giver death
When a giver dies, their offers come down and their unfinished accepted quests end as `GiverUnavailable`; that reserved coin is lost
with them. A finished hunt is still paid, because the reward was taken from the giver when the player accepted.
Test: `DA.Quests.Subsystem.GiverDeathEndsOnlyUnfinishedQuests`.

## Talking to NPC bodies
`ADASimulationNpc` (DASimulation) is the stand-in actor; interacting fires `OnTalkNative`, which this module answers with dialogue.
Bodies are on by default (Project Settings > DarkAge Simulation > NPC Bodies); see `DASimulationNpcProxySubsystem.h`.

Later: more subsystem turn-in tests (`FTestWorld` in DAQuestPersistenceTests.cpp is the fixture); escort quests (undesigned).
Known gaps: the turn-in distance check (`TurnInRadiusCm`) is off by default; players are not keyed by a persistent character ID;
a listen-server host logs in before saved sections are registered, so their quest log is kept in the save but not applied.

## Escort quests (WIP, branch feature/escort-quests, paused Dec 20 2026 to save usage)
Done, unbuilt: quest kind `Escort`, reasons `Kin`/`Refuge`, escort results, destination fields on `FDAQuest` and the view,
escort rules (`bEscorts` is **off** until the runtime below lands), `FDAQuestLogic::EscortReward`, `FDAEscortLogic`
(DAEscort.h: trail following, leash, give-up, arrival), generator `TryEscort` (nearest living relative in another region,
via `GatherRelatives`), save format v2 (escort fields; v1 sections still load), and `ADASimulationNpc::SetEscortedBy` /
`EscortWalkTo` / `EscortStand` (errands pause while escorted, resume after).
Left:
- `UDAQuestSubsystem`: escort leaves the board on accept like a delivery; `StartEscort` (talk to the giver's body within
  `EscortStartRadiusCm`, one escort per player); a timer every `EscortStepSeconds` runs `FDAEscortLogic::Step` and drives
  the body; `CompleteEscort` on arrival (Refuge moves the NPC's home to `DestinationLocation`/`DestinationRegion` and raises
  Safety to `RefugeArrivalSafety`, then pays through `TurnIn`, which must treat Escort like Hunt and skip the turn-in radius);
  stop and release the body on abandon, fail, expiry or player loss; `IsStillNeeded` also needs the destination NPC alive.
- The body caches `HomeLocation`: refresh it from the record when an escort ends (refugees).
- `MakeView` titles/descriptions for escorts (`DestinationLocation`, `bEscortUnderway`), dialogue templates
  `AskEscortVisit`/`AskEscortRefuge`, `UDAQuestComponent::RequestStartEscort`, result texts in `DAUIQuestLogic.cpp`.
- Tests exist for the logic, reward, generator and saving (`DA.Quests.Escort.*`, `DA.Quests.Saving.EscortsAndVersionOne`). Add runtime
  tests with the subsystem work, then make `bEscorts` editable and turn it on.
