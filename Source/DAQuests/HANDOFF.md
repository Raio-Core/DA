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
Bodies are off until `SimulationNpcClass` is set in `DefaultGame.ini` (see `DASimulationNpcProxySubsystem.h`).

Later: more subsystem turn-in tests (`FTestWorld` in DAQuestPersistenceTests.cpp is the fixture); escort quests (undesigned).
Known gaps: the turn-in distance check (`TurnInRadiusCm`) is off by default; players are not keyed by a persistent character ID;
a listen-server host logs in before saved sections are registered, so their quest log is kept in the save but not applied.

## Shopkeepers and escorts (WIP, branch feature/shopkeepers-escorts, paused Dec 18 2026)
Done, unbuilt: `FDANpcShopPolicy` on archetypes (presets: carpenter, smith, tanner, cook keep shops), `FDAShopLogic`
(pure pricing and trades), `UDAShopSubsystem` + `UDAShopComponent` (DALivelihoods/Shops), shop settings in
UDALivelihoodSettings, shopkeeper prompt and walking (`SetMoveTarget`) on ADASimulationNpc. Escort: quest kind/reasons,
quest fields, rules, `FDAEscortLogic` (trail following, leash, give-up, arrival), generator `TryEscort`, `EscortReward`.
Left: escort runtime in UDAQuestSubsystem (start on talk, timer step, arrival payout, refuge relocation, stop on
abandon), MakeView/dialogue text for escorts, persistence v2 (new fields + Kind/Reason range check), tests for shops and
escorts, then turn `bEscorts` back on. Nothing has been compiled.
