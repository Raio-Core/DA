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

Later: more subsystem turn-in tests (`FTestWorld` in DAQuestPersistenceTests.cpp is the fixture); more escort content (see below).
Known gaps: the turn-in distance check (`TurnInRadiusCm`) is off by default; players are not keyed by a persistent character ID;
a listen-server host logs in before saved sections are registered, so their quest log is kept in the save but not applied.

## Escort quests (runtime on feature/escort-runtime, unbuilt)
How one goes: an NPC offers it (`TryEscort` in the generator), the player accepts it from the talk window or the job board, talks to
the NPC again to set off, leads the way, and is paid at the door.

- **Start:** `HandleNpcTalk` calls `UDAQuestSubsystem::StartEscort`. Interacting with the body is already range-checked on the server, so
  there is no client RPC for it. One escort per player, within `EscortStartRadiusCm`.
- **Step timer:** runs `StepEscorts` every `EscortStepSeconds` while anyone is walking. `FDAEscortLogic::Step` decides; the body follows
  the player's trail, waits past the leash, and stops following after `EscortGiveUpSeconds` (the quest stays; talk to them again).
  The player's view is rebuilt only when the stage or the 5% progress step changes.
- **Arrival:** `CompleteEscort` pays through `TurnIn` from the reserved reward. With a full purse the quest waits in the log as
  ReadyToTurnIn. Refuge moves the NPC's home and region; a visitor stands at the door for `VisitStaySeconds`.
- **Giving up:** `EscortAbandonPenaltyPercent` of the reward goes from the player to the NPC once they have set off.
- **Ends quietly:** giver dead, expired (not while walking, `bUnderwayNeverExpires`), the player logs out (the quest is saved, the walk is not).
- **UI:** `UDAUIEscortMarker` (HUD, top centre: arrow, next step, distance), tracker, quest log, toasts. Words in `DAUIQuestLogic`.
- **Settings:** Project Settings > DarkAge Quests > Rules > Escort (switch, payout multipliers, penalty, timer, distances, speeds) and
  DarkAge UI > HUD > Escort.
- **Save format 3** adds whether the escort has set off. Versions 1 and 2 still load.

No settlement gives its founders family links, so nobody in the game world has kin in another region yet. Until something creates them,
`bVisitsWithoutKin` lets NPCs visit someone of their own faction in the nearest other region. Refuge needs real kin, so it won't appear.

Gaps: the arrow points straight at the destination, not along the road; enemies are not sent after the traveller; a visitor walks home on
their own once nobody is near (their body is respawned at home); the escort has no marker on the map or minimap.
Tests: `DA.Quests.Escort.*`, `DA.Quests.Saving.EscortsAndVersionOne`, `DA.UI.Escort.*`.

## Offer sources (village plight)
`IDAQuestOfferSource` (`DAQuestOfferSource.h`) lets another system put quests on the boards: `UDAQuestSubsystem::AddOfferSource`.
After its own generator, `Refresh` asks each source for offers in the room left on a region's board; `IsStillNeeded` defers to the
source for its quests (after the dead-giver and expiry checks); `Accept` asks `CanAccept` (a refusal such as `NotTrusted` leaves
the offer up for others); accept, abandon, expiry and turn-in are reported back with `EDAQuestEnd`. Rewards, escrow, the log,
turn-in and saving are unchanged. Village plight (`DALivelihoods/Plight`) is the first source, with `EDAQuestReason::Plight`;
the quest save section is v4 for it (layout unchanged). See `Docs/TDD/28-Village-Plight.md`.
