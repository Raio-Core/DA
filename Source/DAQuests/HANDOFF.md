# DAQuests status (unbuilt)

Done: quest types, tuning and pure rules, generator, `UDAQuestSubsystem` (server boards, accept with escrow, abandon, all-or-nothing
turn-in, wallet payout, kill credit from `ADAEnemyCharacter::OnEnemyKilledNative`), `UDAQuestComponent` (ID-only RPCs, owner-only
text view, `RequestTalk`), templated dialogue (`FDADialogueBuilder`, templates editable in Project Settings > Game > DarkAge Quests),
tests under `DA.Quests`. Registered in `DA.uproject` and all Target.cs files.

## First thing to do (needs `feature/npc-market-trading` on master)
Quest coin comes out of the asking NPC's own purse (`IDAQuestNpcPurse`): offered only if affordable, reserved when a player accepts,
returned if the quest is abandoned, fails or expires. NPC purses (`FDANpcRecord::Coins`) are on `feature/npc-market-trading`, not
master, so the adapter is not written. Until it is set (`UDAQuestSubsystem::SetPurse`), `FDAQuestNullPurse` makes every NPC broke
and NO quest is offered (a warning is logged at world start). Write a small adapter over the simulation's record access
(GetMutable NPC record: read `Coins`, subtract/add) and call SetPurse on world begin play.

Later: subsystem turn-in tests (needs a world fixture); escort quests (need NPC actors that walk a route; undesigned).
Known gaps: no giver-proximity check until NPC actors exist; players are not keyed by a persistent character ID; quests not persisted;
if a giver dies while a quest is open, the reserved coin is lost with them.
