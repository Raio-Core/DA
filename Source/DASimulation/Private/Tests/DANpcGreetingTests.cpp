// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for how an NPC body greets a player: opinion from memories, grief, mood, infamy, cooldowns. No world needed.
// Run: Automation RunTests DA.Simulation.NpcBody.Greeting

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SimulationNpc/DANpcGreeting.h"

namespace DANpcGreetingTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr double Hour = 3600.0;
	constexpr int64 PlayerNumber = 42;

	FDANpcRecord MakeNpc()
	{
		FDANpcRecord Npc;
		Npc.Id = FDANpcId(10);
		Npc.Family.Spouse = FDANpcId(11);
		Npc.Family.Children.Add(FDANpcId(12));
		return Npc;
	}

	FDANpcMemory MakeMemory(EDAFactKind Kind, const FDAPersonRef& Actor, const FDAPersonRef& Target, float Confidence = 1.f, float Salience = 1.f)
	{
		FDANpcMemory Memory;
		Memory.Fact.FactId = 1;
		Memory.Fact.Kind = Kind;
		Memory.Fact.Actor = Actor;
		Memory.Fact.Target = Target;
		Memory.Confidence = Confidence;
		Memory.Salience = Salience;
		return Memory;
	}

	const FDAPersonRef Player = FDAPersonRef::FromPlayer(PlayerNumber);
	const FDAPersonRef Stranger = FDAPersonRef::FromNpc(FDANpcId(99));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcGreetingOpinionTest, "DA.Simulation.NpcBody.Greeting.OpinionFromMemories", DANpcGreetingTests::TestFlags)
bool FDANpcGreetingOpinionTest::RunTest(const FString& Parameters)
{
	using namespace DANpcGreetingTests;
	const FDANpcGreetingTuning Tuning;

	FDANpcRecord Npc = MakeNpc();
	FDANpcPlayerOpinion None = FDANpcGreetingRules::OpinionOf(Npc, Player, Tuning);
	TestEqual(TEXT("No memories: no view"), None.Score, 0.f);
	TestFalse(TEXT("No memories: unknown"), None.bKnown);

	// Robbed a stranger (heard it, half sure, still matters a lot): -1 x 0.5 x 1.
	Npc.Memories.Add(MakeMemory(EDAFactKind::Robbed, Player, Stranger, 0.5f, 1.f));
	FDANpcPlayerOpinion Thief = FDANpcGreetingRules::OpinionOf(Npc, Player, Tuning);
	TestEqual(TEXT("Robbed a stranger"), Thief.Score, -0.5f, 0.001f);
	TestTrue(TEXT("Known"), Thief.bKnown);
	TestFalse(TEXT("Not close to home"), Thief.bHarmedSelfOrKin);

	// Assaulted the NPC's child: -1.5 x 1 x 1 x KinMultiplier 1.5 = -2.25.
	Npc.Memories.Add(MakeMemory(EDAFactKind::Assaulted, Player, FDAPersonRef::FromNpc(FDANpcId(12))));
	FDANpcPlayerOpinion Brute = FDANpcGreetingRules::OpinionOf(Npc, Player, Tuning);
	TestEqual(TEXT("Hurt my child counts 1.5x"), Brute.Score, -0.5f - 2.25f, 0.001f);
	TestTrue(TEXT("Harmed kin"), Brute.bHarmedSelfOrKin);

	// Someone else did something: ignored. A rumour too faint to believe: ignored (but the name is known).
	FDANpcRecord Other = MakeNpc();
	Other.Memories.Add(MakeMemory(EDAFactKind::Killed, Stranger, FDAPersonRef::FromNpc(FDANpcId(11))));
	TestEqual(TEXT("Someone else's deed"), FDANpcGreetingRules::OpinionOf(Other, Player, Tuning).Score, 0.f);
	Other.Memories.Add(MakeMemory(EDAFactKind::Killed, Player, FDAPersonRef::FromNpc(FDANpcId(11)), 0.1f));
	const FDANpcPlayerOpinion Faint = FDANpcGreetingRules::OpinionOf(Other, Player, Tuning);
	TestEqual(TEXT("Below MinConfidence: no weight"), Faint.Score, 0.f);
	TestTrue(TEXT("Below MinConfidence: still heard of them"), Faint.bKnown);
	TestFalse(TEXT("Below MinConfidence: not believed to have harmed kin"), Faint.bHarmedSelfOrKin);

	// A memory that lost who did it doesn't count against the player.
	FDANpcRecord Garbled = MakeNpc();
	FDANpcMemory Lost = MakeMemory(EDAFactKind::Killed, Player, Stranger);
	Lost.bKnowsActor = false;
	Garbled.Memories.Add(Lost);
	TestEqual(TEXT("Unknown actor: no blame"), FDANpcGreetingRules::OpinionOf(Garbled, Player, Tuning).Score, 0.f);

	// Helped the NPC itself: 1 x SelfMultiplier 2; and two fair trades.
	FDANpcRecord Friend = MakeNpc();
	Friend.Memories.Add(MakeMemory(EDAFactKind::Helped, Player, FDAPersonRef::FromNpc(FDANpcId(10))));
	Friend.Memories.Add(MakeMemory(EDAFactKind::Traded, Player, FDAPersonRef::FromNpc(FDANpcId(10)), 1.f, 0.5f));
	const FDANpcPlayerOpinion Kind = FDANpcGreetingRules::OpinionOf(Friend, Player, Tuning);
	TestEqual(TEXT("Helped me 2x, traded 0.3 x 0.5 x 2"), Kind.Score, 2.f + 0.3f, 0.001f);
	TestFalse(TEXT("Help is not harm"), Kind.bHarmedSelfOrKin);

	// Another player's deeds don't stick to this one; NPC refs are never "the player".
	TestEqual(TEXT("Different player"), FDANpcGreetingRules::OpinionOf(Npc, FDAPersonRef::FromPlayer(7), Tuning).Score, 0.f);
	TestEqual(TEXT("Not a player"), FDANpcGreetingRules::OpinionOf(Npc, Stranger, Tuning).Score, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcGreetingGriefTest, "DA.Simulation.NpcBody.Greeting.Grief", DANpcGreetingTests::TestFlags)
bool FDANpcGreetingGriefTest::RunTest(const FString& Parameters)
{
	using namespace DANpcGreetingTests;
	FDANpcGreetingTuning Tuning;
	Tuning.GriefSimHours = 72.f;
	Tuning.GriefMinSalience = 0.3f;

	FDANpcRecord Npc = MakeNpc();
	TestFalse(TEXT("No memories: not grieving"), FDANpcGreetingRules::IsGrieving(Npc, 100.0 * Hour, Tuning));

	FDANpcMemory Death = MakeMemory(EDAFactKind::Died, FDAPersonRef(), FDAPersonRef::FromNpc(FDANpcId(11)));
	Death.Source = EDAMemorySource::Family;
	Death.LearnedSimTime = 50.0 * Hour;
	Npc.Memories.Add(Death);
	TestTrue(TEXT("Spouse died a day ago"), FDANpcGreetingRules::IsGrieving(Npc, 74.0 * Hour, Tuning));
	TestFalse(TEXT("Over three days ago"), FDANpcGreetingRules::IsGrieving(Npc, 123.0 * Hour, Tuning));
	Npc.Memories[0].Salience = 0.2f;
	TestFalse(TEXT("No longer matters much"), FDANpcGreetingRules::IsGrieving(Npc, 74.0 * Hour, Tuning));

	// A Family memory is a relative's death even if the details faded (who died lost).
	FDANpcRecord Faded = MakeNpc();
	FDANpcMemory Vague = Death;
	Vague.bKnowsTarget = false;
	Faded.Memories.Add(Vague);
	TestTrue(TEXT("Family death, details lost: still grieving"), FDANpcGreetingRules::IsGrieving(Faded, 74.0 * Hour, Tuning));

	// Saw a relative killed (first hand, not the Family source): still grief. A stranger's death: not.
	FDANpcRecord Witness = MakeNpc();
	FDANpcMemory Killing = MakeMemory(EDAFactKind::Killed, Player, FDAPersonRef::FromNpc(FDANpcId(12)));
	Killing.Source = EDAMemorySource::Witnessed;
	Killing.LearnedSimTime = 10.0 * Hour;
	Witness.Memories.Add(Killing);
	TestTrue(TEXT("Saw my child killed"), FDANpcGreetingRules::IsGrieving(Witness, 20.0 * Hour, Tuning));
	Witness.Memories[0].Fact.Target = Stranger;
	TestFalse(TEXT("A stranger's death"), FDANpcGreetingRules::IsGrieving(Witness, 20.0 * Hour, Tuning));

	// A robbery of a relative is no death.
	FDANpcRecord Robbed = MakeNpc();
	FDANpcMemory Theft = MakeMemory(EDAFactKind::Robbed, Player, FDAPersonRef::FromNpc(FDANpcId(11)));
	Theft.LearnedSimTime = 10.0 * Hour;
	Robbed.Memories.Add(Theft);
	TestFalse(TEXT("Robbery is not grief"), FDANpcGreetingRules::IsGrieving(Robbed, 20.0 * Hour, Tuning));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcGreetingPriorityTest, "DA.Simulation.NpcBody.Greeting.ChoosesByPriority", DANpcGreetingTests::TestFlags)
bool FDANpcGreetingPriorityTest::RunTest(const FString& Parameters)
{
	const FDANpcGreetingTuning Tuning;
	auto Kind = [&Tuning](const FDANpcGreetingContext& Context, float NodRoll = 0.9f) { return FDANpcGreetingRules::ChooseKind(Context, Tuning, NodRoll); };

	FDANpcGreetingContext Neutral;
	TestTrue(TEXT("Stranger, roll above NodOnlyChance: hello"), Kind(Neutral, 0.9f) == EDANpcGreeting::Friendly);
	TestTrue(TEXT("Stranger, roll below NodOnlyChance: nod"), Kind(Neutral, 0.1f) == EDANpcGreeting::Nod);

	FDANpcGreetingContext Liked;
	Liked.Opinion.Score = 0.5f;
	TestTrue(TEXT("Liked: warm"), Kind(Liked) == EDANpcGreeting::Warm);
	Liked.Opinion.Score = 2.f;
	TestTrue(TEXT("Owed: grateful"), Kind(Liked) == EDANpcGreeting::Grateful);

	FDANpcGreetingContext Hungry;
	Hungry.Needs.Hunger = 0.1f;
	TestTrue(TEXT("Hungry"), Kind(Hungry) == EDANpcGreeting::Hungry);
	Hungry.Opinion.Score = 0.5f;
	TestTrue(TEXT("Hunger over warmth"), Kind(Hungry) == EDANpcGreeting::Hungry);
	Hungry.Opinion.Score = 2.f;
	TestTrue(TEXT("Gratitude over hunger"), Kind(Hungry) == EDANpcGreeting::Grateful);

	FDANpcGreetingContext Tired;
	Tired.Needs.Rest = 0.1f;
	TestTrue(TEXT("Tired"), Kind(Tired) == EDANpcGreeting::Weary);
	FDANpcGreetingContext Resting;
	Resting.Action = EDANpcAction::Resting;
	TestTrue(TEXT("Resting counts as tired"), Kind(Resting) == EDANpcGreeting::Weary);
	Tired.Needs.Hunger = 0.1f;
	TestTrue(TEXT("Hunger over tiredness"), Kind(Tired) == EDANpcGreeting::Hungry);

	FDANpcGreetingContext Mourning;
	Mourning.bGrieving = true;
	Mourning.Needs.Hunger = 0.1f;
	Mourning.Opinion.Score = 2.f;
	TestTrue(TEXT("Grief over gratitude and hunger"), Kind(Mourning) == EDANpcGreeting::Grieving);

	FDANpcGreetingContext Wanted;
	Wanted.Infamy = EDAInfamyTier::Wanted;
	Wanted.bGrieving = true;
	TestTrue(TEXT("Wanted: wary, even in grief"), Kind(Wanted) == EDANpcGreeting::Wary);
	Wanted.Infamy = EDAInfamyTier::Notorious;
	TestTrue(TEXT("Notorious: fearful"), Kind(Wanted) == EDANpcGreeting::Fearful);
	Wanted.Infamy = EDAInfamyTier::Infamous;
	Wanted.Opinion.Score = 3.f;
	TestTrue(TEXT("Infamous: fearful even if they helped"), Kind(Wanted) == EDANpcGreeting::Fearful);

	FDANpcGreetingContext Disliked;
	Disliked.Opinion.Score = -0.5f;
	TestTrue(TEXT("Disliked: wary"), Kind(Disliked) == EDANpcGreeting::Wary);

	FDANpcGreetingContext Enemy;
	Enemy.Opinion.Score = -2.f;
	Enemy.Infamy = EDAInfamyTier::Infamous;
	TestTrue(TEXT("Hurt us: hostile, over infamy"), Kind(Enemy) == EDANpcGreeting::Hostile);
	Enemy.Needs.Safety = 0.1f;
	TestTrue(TEXT("Hurt us, but I feel unsafe: fearful"), Kind(Enemy) == EDANpcGreeting::Fearful);

	// Harmed kin but only mildly believed: past WaryBelow is enough for hostility, above it is not.
	FDANpcGreetingContext Grudge;
	Grudge.Opinion.bHarmedSelfOrKin = true;
	Grudge.Opinion.Score = -0.5f;
	TestTrue(TEXT("Harmed kin, mild: hostile"), Kind(Grudge) == EDANpcGreeting::Hostile);
	Grudge.Opinion.Score = 1.f;
	TestTrue(TEXT("Harmed kin but made up for it: warm"), Kind(Grudge) == EDANpcGreeting::Warm);

	// Tuning moves the infamy line.
	FDANpcGreetingTuning Lenient = Tuning;
	Lenient.WaryFromTier = EDAInfamyTier::Notorious;
	Lenient.FearfulFromTier = EDAInfamyTier::Infamous;
	FDANpcGreetingContext Wanted2;
	Wanted2.Infamy = EDAInfamyTier::Wanted;
	TestTrue(TEXT("Lenient: wanted is fine"), FDANpcGreetingRules::ChooseKind(Wanted2, Lenient, 0.9f) == EDANpcGreeting::Friendly);
	Wanted2.Infamy = EDAInfamyTier::Notorious;
	TestTrue(TEXT("Lenient: notorious is wary"), FDANpcGreetingRules::ChooseKind(Wanted2, Lenient, 0.9f) == EDANpcGreeting::Wary);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcGreetingLinesTest, "DA.Simulation.NpcBody.Greeting.LinesAndSeeds", DANpcGreetingTests::TestFlags)
bool FDANpcGreetingLinesTest::RunTest(const FString& Parameters)
{
	const FDANpcGreetingTuning Tuning;
	TestEqual(TEXT("None says nothing"), FDANpcGreetingRules::NumLines(EDANpcGreeting::None), 0);
	TestEqual(TEXT("Nod says nothing"), FDANpcGreetingRules::NumLines(EDANpcGreeting::Nod), 0);
	TestTrue(TEXT("Hostile speaks"), FDANpcGreetingRules::IsSpoken(EDANpcGreeting::Hostile));

	// Same seed, same choice; lines always in range; every line gets used across seeds.
	FDANpcGreetingContext Hungry;
	Hungry.Needs.Hunger = 0.f;
	bool bStable = true;
	bool bInRange = true;
	bool bSeen[3] = { false, false, false };
	for (uint32 Seed = 0; Seed < 300; ++Seed)
	{
		const FDANpcGreetingChoice A = FDANpcGreetingRules::Choose(Hungry, Tuning, Seed);
		const FDANpcGreetingChoice B = FDANpcGreetingRules::Choose(Hungry, Tuning, Seed);
		bStable &= A.Kind == B.Kind && A.Line == B.Line;
		bInRange &= A.Kind == EDANpcGreeting::Hungry && A.Line < 3;
		if (A.Line < 3)
		{
			bSeen[A.Line] = true;
		}
	}
	TestTrue(TEXT("Deterministic"), bStable);
	TestTrue(TEXT("Line in range"), bInRange);
	TestTrue(TEXT("All three lines used"), bSeen[0] && bSeen[1] && bSeen[2]);

	// Strangers: some nods, mostly hellos, close to NodOnlyChance.
	const FDANpcGreetingContext Stranger;
	int32 Nods = 0;
	bool bNodSilent = true;
	for (uint32 Seed = 0; Seed < 2000; ++Seed)
	{
		const FDANpcGreetingChoice Choice = FDANpcGreetingRules::Choose(Stranger, Tuning, FDANpcGreetingRules::MakeSeed(10, 42, Seed));
		if (Choice.Kind == EDANpcGreeting::Nod)
		{
			++Nods;
			bNodSilent &= Choice.Line == 0;
		}
	}
	TestTrue(TEXT("About NodOnlyChance of strangers only nod"), Nods > 2000 * (Tuning.NodOnlyChance - 0.07f) && Nods < 2000 * (Tuning.NodOnlyChance + 0.07f));
	TestTrue(TEXT("A nod has line 0"), bNodSilent);

	TestTrue(TEXT("Seeds differ by NPC"), FDANpcGreetingRules::MakeSeed(10, 42, 0) != FDANpcGreetingRules::MakeSeed(11, 42, 0));
	TestTrue(TEXT("Seeds differ by player"), FDANpcGreetingRules::MakeSeed(10, 42, 0) != FDANpcGreetingRules::MakeSeed(10, 43, 0));
	TestTrue(TEXT("Seeds differ by count"), FDANpcGreetingRules::MakeSeed(10, 42, 0) != FDANpcGreetingRules::MakeSeed(10, 42, 1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcGreetingCooldownTest, "DA.Simulation.NpcBody.Greeting.Cooldowns", DANpcGreetingTests::TestFlags)
bool FDANpcGreetingCooldownTest::RunTest(const FString& Parameters)
{
	FDANpcGreetingTuning Tuning;
	Tuning.NpcCooldownSeconds = 15.f;
	Tuning.PerPlayerCooldownSeconds = 120.f;
	Tuning.RememberedPlayers = 3;

	FDANpcGreetCooldowns Cooldowns;
	TestTrue(TEXT("Fresh: may greet"), Cooldowns.CanGreet(1, 0.0));
	Cooldowns.Note(1, 0.0, true, Tuning);
	TestFalse(TEXT("Just greeted someone: wait"), Cooldowns.CanGreet(2, 10.0));
	TestTrue(TEXT("Someone else after the NPC cooldown"), Cooldowns.CanGreet(2, 15.0));
	TestFalse(TEXT("Same player before their cooldown"), Cooldowns.CanGreet(1, 119.0));
	TestTrue(TEXT("Same player after it"), Cooldowns.CanGreet(1, 120.0));

	// Deciding not to greet: no NPC-wide wait, but that player isn't rolled for again.
	FDANpcGreetCooldowns Skipped;
	Skipped.Note(5, 0.0, false, Tuning);
	TestTrue(TEXT("Skip: others right away"), Skipped.CanGreet(6, 1.0));
	TestFalse(TEXT("Skip: not this player"), Skipped.CanGreet(5, 1.0));

	// Remembers only the newest few; noting someone again moves them to the back and doesn't duplicate.
	FDANpcGreetCooldowns Busy;
	Busy.Note(1, 0.0, false, Tuning);
	Busy.Note(2, 1.0, false, Tuning);
	Busy.Note(3, 2.0, false, Tuning);
	Busy.Note(1, 3.0, false, Tuning);
	TestEqual(TEXT("No duplicates"), Busy.Recent.Num(), 3);
	Busy.Note(4, 4.0, false, Tuning);
	TestEqual(TEXT("Capped"), Busy.Recent.Num(), 3);
	TestTrue(TEXT("Oldest (2) forgotten"), Busy.CanGreet(2, 5.0));
	TestFalse(TEXT("Re-noted 1 still remembered"), Busy.CanGreet(1, 5.0));
	TestFalse(TEXT("3 remembered"), Busy.CanGreet(3, 5.0));
	TestFalse(TEXT("4 remembered"), Busy.CanGreet(4, 5.0));

	// Expired entries are dropped when anyone new is noted.
	FDANpcGreetCooldowns Old;
	Old.Note(1, 0.0, false, Tuning);
	Old.Note(2, 500.0, false, Tuning);
	TestEqual(TEXT("Expired entry dropped"), Old.Recent.Num(), 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
