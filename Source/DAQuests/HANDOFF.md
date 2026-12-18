# DAQuests status (unbuilt)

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

Later: subsystem turn-in tests (needs a world fixture); escort quests (need NPC actors that walk a route; undesigned).
Known gaps: no giver-proximity check until NPC actors exist; players are not keyed by a persistent character ID; quests not persisted;
if a giver dies while a quest is open, the reserved coin is lost with them.
