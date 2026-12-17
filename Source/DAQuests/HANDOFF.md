# DAQuests: work in progress, NOT registered in DA.uproject or any Target.cs, so it is not built yet

Done (unbuilt, untested): `DAQuestTypes.h` (FDAQuest, FDAQuestView, enums), `DAQuestRules.h/.cpp` (tuning plus pure progress, expiry
and reward logic), `DAQuestGenerator.h/.cpp` (offers from real NPC needs, grievances and rumours; deterministic).

Next, in order:
1. Tests for the generator and logic (build a fixture like `DASimulation/Private/Tests/DANpcSimTestData.h`; hungry NPC = archetype Hunger StartValue below ActBelow; grievance = `FDANpcSocialSystem::ReportIncident` with an unknown actor).
2. `DADialogue` (templates filled from NPC needs, memories, rumours; hedge by Source/Hops/Confidence; unknown details as "someone"/"somewhere"; accuse or thank the listener when the NPC believes they were actor). Plain C++, seeded with `FDASimRandom`, never an LLM.
3. `UDAQuestSettings` (UDeveloperSettings holding FDAQuestRules and templates), `UDAQuestComponent` (on player state, created on PostLogin; RPCs carry only IDs: board, accept, turn in, abandon, talk; owner-only replicated FDAQuestView list), `UDAQuestSubsystem` (server: refresh boards per region, bind `ADAEnemyCharacter::OnEnemyKilledNative` for Hunt credit, validate and pay).
4. Deliver turn-in must be all-or-nothing: copy player inventory, RemoveItem, check NPC `CanAddItem`, check wallet `GetPurse().GetRoom()`, then commit inventory, add to NPC inventory, `AddCoins`.
5. Then add "DAQuests" to DA.uproject and the Target.cs files. Escort quests are not designed yet (need NPC actors that walk a route).
Known gaps: no giver-proximity check until NPC proxy actors exist; player refs use the session PlayerId, not a persistent character ID; quests are not persisted.
