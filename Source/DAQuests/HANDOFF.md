# DAQuests status (unbuilt)

Done: quest types, tuning and pure rules, generator (offers from real NPC hunger, safety and grievance memories/rumours),
`UDAQuestSubsystem` (server boards, accept, abandon, all-or-nothing turn-in, wallet payout, kill credit from `ADAEnemyCharacter::OnEnemyKilledNative`),
`UDAQuestComponent` (created on each player state at login; ID-only RPCs, owner-only text view), settings, tests under `DA.Quests`.
Registered in `DA.uproject` and all Target.cs files.

Next, in order:
1. Dialogue: `DADialogue` pure builder (templates filled from NPC needs, memories, rumours; hedge by Source/Hops/Confidence; unknown details become "someone"/"somewhere"; accuse or thank the listener when the NPC believes they were the actor). Seeded with `FDASimRandom`, never an LLM. Add a `RequestTalk(NpcId)` RPC on the component and reuse it for quest titles.
2. Tests for the subsystem turn-in (needs a world fixture) once the build thread has the module compiling.
3. Escort quests: need NPC actors that can walk a route; undesigned.
Known gaps: no giver-proximity check until NPC actors exist; players are not yet keyed by a persistent character ID; quests are not persisted; quest coin is a faucet (see MaxRewardCoins).
