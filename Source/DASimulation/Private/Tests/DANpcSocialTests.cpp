// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for NPC memories, family links and rumour. No world needed, like the rest of DA.Simulation.
// Run: Window > Test Automation, filter "DA.Simulation", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Simulation;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcMemory.h"
#include "DANpcSimTestData.h"
#include "DANpcSocial.h"
#include "DASimRandom.h"

using namespace DANpcSimulationTests;

namespace DANpcSocialTests
{
	const FName RegionA(TEXT("Region_Heartland"));
	const FName RegionB(TEXT("Region_Borderland"));

	FDANpcId AddVillager(FDANpcSimulation& Sim, const FTestWorldData& Data, FName Region, const FVector& Home)
	{
		FDANpcSpawnParams Params = BakerParams();
		Params.HomeRegion = Region;
		Params.HomeLocation = Home;
		return Sim.AddNpc(Data.Context(), Params);
	}

	/** Default tuning with every random loss and distortion off, so a test can predict each copy exactly. */
	FDANpcSocialRules ExactRules()
	{
		FDANpcSocialRules Rules;
		Rules.Rumour.DropActorChance = 0.f;
		Rules.Rumour.DropTargetChance = 0.f;
		Rules.Rumour.DropRegionChance = 0.f;
		Rules.Rumour.DropLocationChance = 0.f;
		Rules.Rumour.DropSeverityChance = 0.f;
		Rules.Rumour.DistortionChance = 0.f;
		return Rules;
	}

	FDANpcMemory MakeMemory(int64 FactId, EDAMemorySource Source, float Salience, float Confidence = 1.f, int32 Hops = 0,
		FDANpcId ToldBy = FDANpcId(), double LearnedSimTime = 0.0)
	{
		FDANpcMemory Memory;
		Memory.Fact.FactId = FactId;
		Memory.Fact.Kind = EDAFactKind::Robbed;
		Memory.Fact.Actor = FDAPersonRef::FromPlayer(7);
		Memory.Source = Source;
		Memory.Salience = Salience;
		Memory.Confidence = Confidence;
		Memory.Hops = Hops;
		Memory.ToldBy = ToldBy;
		Memory.LearnedSimTime = LearnedSimTime;
		return Memory;
	}

	/** Steps the world and runs one gossip tick per sim hour. */
	void LiveHours(FDANpcSimulation& Sim, const FTestWorldData& Data, FDANpcSocialSystem& Social, const FDANpcSocialRules& Rules, int32 Hours)
	{
		for (int32 Index = 0; Index < Hours; ++Index)
		{
			Sim.Step(Data.Context(), Hour);
			Social.RunGossipTick(Sim, Rules, Hour);
		}
	}

	int32 CountKnowing(const FDANpcSimulation& Sim, int64 FactId, FName Region)
	{
		int32 Count = 0;
		for (const FDANpcRecord& Npc : Sim.GetNpcs())
		{
			Count += Npc.IsAlive() && Npc.HomeRegion == Region && FDANpcMemoryBank::FindFact(Npc.Memories, FactId) ? 1 : 0;
		}
		return Count;
	}
}

using namespace DANpcSocialTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcMemoryFadeTest, "DA.Simulation.Memory.FadesOverSimTime", TestFlags)
bool FDANpcMemoryFadeTest::RunTest(const FString& Parameters)
{
	FDANpcMemoryRules Rules;
	Rules.FirstHandHalfLifeSimHours = 10.f;
	Rules.RumourHalfLifeSimHours = 5.f;
	Rules.ForgetBelowSalience = 0.1f;

	TArray<FDANpcMemory> Memories;
	Memories.Add(MakeMemory(1, EDAMemorySource::Witnessed, 0.8f));
	Memories.Add(MakeMemory(2, EDAMemorySource::Rumour, 0.8f, 0.5f, 1));

	TestEqual(TEXT("Nothing forgotten yet"), FDANpcMemoryBank::Fade(Memories, Rules, 10.0 * Hour), 0);
	TestEqual(TEXT("First-hand halves in its half-life"), Memories[0].Salience, 0.4f, 1.e-4f);
	TestEqual(TEXT("Rumour fades twice as fast"), Memories[1].Salience, 0.2f, 1.e-4f);
	TestEqual(TEXT("Confidence doesn't fade with time"), Memories[1].Confidence, 0.5f);

	TestEqual(TEXT("Rumour drops below the threshold and is forgotten"), FDANpcMemoryBank::Fade(Memories, Rules, 10.0 * Hour), 1);
	TestEqual(TEXT("One memory left"), Memories.Num(), 1);
	TestEqual(TEXT("It is the first-hand one"), Memories.Num() > 0 ? Memories[0].Fact.FactId : int64(0), int64(1));
	TestEqual(TEXT("At 0.2 after two half-lives"), Memories.Num() > 0 ? Memories[0].Salience : 0.f, 0.2f, 1.e-4f);

	// Half-life 0 means it never fades; bad time does nothing.
	Rules.FirstHandHalfLifeSimHours = 0.f;
	FDANpcMemoryBank::Fade(Memories, Rules, 1000.0 * Hour);
	FDANpcMemoryBank::Fade(Memories, Rules, -5.0);
	TestEqual(TEXT("Half-life 0 never fades"), Memories.Num() > 0 ? Memories[0].Salience : 0.f, 0.2f, 1.e-4f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcMemoryEvictionTest, "DA.Simulation.Memory.EvictsLeastSalientWhenFull", TestFlags)
bool FDANpcMemoryEvictionTest::RunTest(const FString& Parameters)
{
	FDANpcMemoryRules Rules;
	Rules.Capacity = 3;
	Rules.ForgetBelowSalience = 0.05f;

	TArray<FDANpcMemory> Memories;
	TestTrue(TEXT("Room: added"), FDANpcMemoryBank::Remember(Memories, MakeMemory(1, EDAMemorySource::Witnessed, 0.5f), Rules) == EDARememberResult::Added);
	FDANpcMemoryBank::Remember(Memories, MakeMemory(2, EDAMemorySource::Witnessed, 0.3f, 1.f, 0, FDANpcId(), 10.0), Rules);
	FDANpcMemoryBank::Remember(Memories, MakeMemory(3, EDAMemorySource::Witnessed, 0.3f, 1.f, 0, FDANpcId(), 5.0), Rules);
	TestEqual(TEXT("Full"), Memories.Num(), 3);

	TestTrue(TEXT("Weaker than everything held: ignored"),
		FDANpcMemoryBank::Remember(Memories, MakeMemory(4, EDAMemorySource::Witnessed, 0.2f), Rules) == EDARememberResult::Ignored);
	TestNull(TEXT("Fact 4 not stored"), FDANpcMemoryBank::FindFact(Memories, 4));

	TestTrue(TEXT("Stronger: replaces the least salient"),
		FDANpcMemoryBank::Remember(Memories, MakeMemory(5, EDAMemorySource::Witnessed, 0.4f), Rules) == EDARememberResult::AddedByEviction);
	TestEqual(TEXT("Never more than capacity"), Memories.Num(), 3);
	TestNull(TEXT("Tie on salience: the older memory (fact 3) went"), FDANpcMemoryBank::FindFact(Memories, 3));
	TestNotNull(TEXT("Fact 2 kept"), FDANpcMemoryBank::FindFact(Memories, 2));
	TestNotNull(TEXT("Fact 5 stored"), FDANpcMemoryBank::FindFact(Memories, 5));

	TestTrue(TEXT("Too faint to remember at all"),
		FDANpcMemoryBank::Remember(Memories, MakeMemory(6, EDAMemorySource::Witnessed, 0.01f), Rules) == EDARememberResult::Ignored);

	// Capacity lowered in settings: the list shrinks to fit, weakest first.
	Rules.Capacity = 2;
	FDANpcMemoryBank::Remember(Memories, MakeMemory(7, EDAMemorySource::Witnessed, 0.9f), Rules);
	TestEqual(TEXT("Trimmed to the new capacity"), Memories.Num(), 2);
	TestNotNull(TEXT("Strongest old memory kept"), FDANpcMemoryBank::FindFact(Memories, 1));
	TestNotNull(TEXT("New strong memory kept"), FDANpcMemoryBank::FindFact(Memories, 7));

	Rules.Capacity = 0;
	TestTrue(TEXT("Capacity 0 remembers nothing"),
		FDANpcMemoryBank::Remember(Memories, MakeMemory(8, EDAMemorySource::Witnessed, 1.f), Rules) == EDARememberResult::Ignored);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcMemoryMergeTest, "DA.Simulation.Memory.SameStoryMergesNotDuplicates", TestFlags)
bool FDANpcMemoryMergeTest::RunTest(const FString& Parameters)
{
	FDANpcMemoryRules Rules; // MaxRumourConfidence 0.9, CorroborationBonus 0.25, RepeatReinforce 0.1
	TArray<FDANpcMemory> Memories;

	// First-hand beats rumour.
	FDANpcMemoryBank::Remember(Memories, MakeMemory(1, EDAMemorySource::Witnessed, 0.5f), Rules);
	TestTrue(TEXT("Hearing what you saw is not news"),
		FDANpcMemoryBank::Remember(Memories, MakeMemory(1, EDAMemorySource::Rumour, 0.9f, 0.8f, 1, FDANpcId(10)), Rules) == EDARememberResult::Ignored);
	TestEqual(TEXT("Still one memory of fact 1"), Memories.Num(), 1);
	TestTrue(TEXT("Still first-hand"), Memories[0].IsFirstHand());

	// Rumours corroborate when a different teller is at least as close to the event.
	FDANpcMemoryBank::Remember(Memories, MakeMemory(2, EDAMemorySource::Rumour, 0.4f, 0.6f, 1, FDANpcId(10)), Rules);
	TestTrue(TEXT("Second teller, same distance: reinforced"),
		FDANpcMemoryBank::Remember(Memories, MakeMemory(2, EDAMemorySource::Rumour, 0.4f, 0.6f, 1, FDANpcId(11)), Rules) == EDARememberResult::Reinforced);
	const FDANpcMemory* Two = FDANpcMemoryBank::FindFact(Memories, 2);
	if (!TestNotNull(TEXT("Fact 2 known"), Two))
	{
		return false;
	}
	TestEqual(TEXT("No duplicate"), Memories.Num(), 2);
	TestEqual(TEXT("Confidence 0.6 + 0.25 x 0.6"), Two->Confidence, 0.75f, 1.e-4f);
	TestEqual(TEXT("Salience reinforced"), Two->Salience, 0.5f, 1.e-4f);

	// The teller it is credited to again, or a copy that came the long way round, adds nothing.
	FDANpcMemoryBank::Remember(Memories, MakeMemory(2, EDAMemorySource::Rumour, 0.3f, 0.6f, 1, FDANpcId(10)), Rules);
	FDANpcMemoryBank::Remember(Memories, MakeMemory(2, EDAMemorySource::Rumour, 0.3f, 0.7f, 3, FDANpcId(12)), Rules);
	Two = FDANpcMemoryBank::FindFact(Memories, 2);
	TestEqual(TEXT("Loops don't inflate confidence"), Two->Confidence, 0.75f, 1.e-4f);
	TestEqual(TEXT("Loops don't inflate salience"), Two->Salience, 0.5f, 1.e-4f);

	// However many people repeat it, a rumour never reaches certainty.
	for (int64 Teller = 20; Teller < 40; ++Teller)
	{
		FDANpcMemoryBank::Remember(Memories, MakeMemory(2, EDAMemorySource::Rumour, 0.4f, 0.6f, 1, FDANpcId(Teller)), Rules);
	}
	Two = FDANpcMemoryBank::FindFact(Memories, 2);
	TestEqual(TEXT("Capped at MaxRumourConfidence"), Two->Confidence, 0.9f, 1.e-4f);
	TestTrue(TEXT("Salience capped at 1"), Two->Salience <= 1.f);

	// Seeing it yourself replaces the rumour.
	TestTrue(TEXT("First-hand replaces rumour"),
		FDANpcMemoryBank::Remember(Memories, MakeMemory(2, EDAMemorySource::Witnessed, 0.8f), Rules) == EDARememberResult::Updated);
	Two = FDANpcMemoryBank::FindFact(Memories, 2);
	TestTrue(TEXT("Now first-hand and certain"), Two->IsFirstHand() && Two->Confidence == 1.f && Two->Hops == 0);

	// Two first-hand views combine: grief without the killer, then a witness memory with the killer.
	FDANpcMemory Grief = MakeMemory(3, EDAMemorySource::Family, 1.f);
	Grief.bKnowsActor = false;
	Grief.Fact.Actor = FDAPersonRef();
	FDANpcMemoryBank::Remember(Memories, Grief, Rules);
	TestTrue(TEXT("Witnessing adds the detail grief lacked"),
		FDANpcMemoryBank::Remember(Memories, MakeMemory(3, EDAMemorySource::Witnessed, 0.8f), Rules) == EDARememberResult::Updated);
	const FDANpcMemory* Three = FDANpcMemoryBank::FindFact(Memories, 3);
	TestTrue(TEXT("Knows who did it now"), Three && Three->BelievesActor(FDAPersonRef::FromPlayer(7)));
	TestTrue(TEXT("Keeps the stronger salience"), Three && Three->Salience == 1.f);
	TestEqual(TEXT("Three facts, three memories"), Memories.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcWitnessTest, "DA.Simulation.Memory.WitnessesRememberIncidents", TestFlags)
bool FDANpcWitnessTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddBaker(Data);
	FDANpcSimulation Sim;
	FDANpcSocialSystem Social;
	FDANpcSocialRules Rules = ExactRules();
	Rules.WitnessRadiusCm = 3000.f;

	const FDANpcId Near1 = AddVillager(Sim, Data, RegionA, FVector(0.0, 0.0, 0.0));
	const FDANpcId Near2 = AddVillager(Sim, Data, RegionA, FVector(1000.0, 0.0, 0.0));
	const FDANpcId Far = AddVillager(Sim, Data, RegionA, FVector(10000.0, 0.0, 0.0));
	const FDANpcId Elsewhere = AddVillager(Sim, Data, RegionB, FVector(0.0, 0.0, 0.0));
	const FDANpcId DeadNear = AddVillager(Sim, Data, RegionA, FVector(500.0, 0.0, 0.0));
	const FDANpcId Victim = AddVillager(Sim, Data, RegionA, FVector(8000.0, 0.0, 0.0));
	Sim.KillNpc(DeadNear, EDANpcDeathCause::Killed);
	const FDANpcRecord DeadAtDeath = *Sim.FindNpc(DeadNear);

	FDANpcFact Fact;
	Fact.Kind = EDAFactKind::Robbed;
	Fact.Actor = FDAPersonRef::FromPlayer(7);
	Fact.Target = FDAPersonRef::FromNpc(Victim);
	Fact.Region = RegionA;
	Fact.Location = FVector::ZeroVector;
	Fact.Severity = 2.f;
	const int64 FactId = Social.ReportIncident(Sim, Rules, Fact);
	TestEqual(TEXT("First fact gets ID 1"), FactId, int64(1));

	const FDANpcMemory* Seen = FDANpcMemoryBank::FindFact(Sim.FindNpc(Near1)->Memories, FactId);
	if (!TestNotNull(TEXT("Nearest neighbour saw it"), Seen))
	{
		return false;
	}
	TestTrue(TEXT("Witnessed, first-hand, certain"), Seen->Source == EDAMemorySource::Witnessed && Seen->Hops == 0 && Seen->Confidence == 1.f);
	TestEqual(TEXT("Witness salience"), Seen->Salience, Rules.Memory.WitnessSalience);
	TestTrue(TEXT("Knows who did it and to whom"), Seen->BelievesActor(Fact.Actor) && Seen->BelievesTarget(Fact.Target));
	TestEqual(TEXT("Full detail: severity"), Seen->Fact.Severity, 2.f);
	TestNotNull(TEXT("Second neighbour in range saw it"), FDANpcMemoryBank::FindFact(Sim.FindNpc(Near2)->Memories, FactId));
	TestNull(TEXT("Out of range: didn't see it"), FDANpcMemoryBank::FindFact(Sim.FindNpc(Far)->Memories, FactId));
	TestNull(TEXT("Other region: didn't see it"), FDANpcMemoryBank::FindFact(Sim.FindNpc(Elsewhere)->Memories, FactId));
	TestTrue(TEXT("The dead see nothing"), SameRecord(*Sim.FindNpc(DeadNear), DeadAtDeath));

	const FDANpcMemory* Robbed = FDANpcMemoryBank::FindFact(Sim.FindNpc(Victim)->Memories, FactId);
	TestTrue(TEXT("The victim remembers it as involved, out of range or not"), Robbed && Robbed->Source == EDAMemorySource::Involved
		&& Robbed->Salience == Rules.Memory.InvolvedSalience);

	// Witness cap: nearest first.
	Rules.MaxWitnessesPerIncident = 1;
	const int64 Second = Social.ReportIncident(Sim, Rules, Fact);
	TestNotNull(TEXT("Cap 1: nearest saw it"), FDANpcMemoryBank::FindFact(Sim.FindNpc(Near1)->Memories, Second));
	TestNull(TEXT("Cap 1: next nearest did not"), FDANpcMemoryBank::FindFact(Sim.FindNpc(Near2)->Memories, Second));

	FDANpcFact Nothing;
	TestEqual(TEXT("A fact with no kind is refused"), Social.ReportIncident(Sim, Rules, Nothing), int64(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcFamilyLinksTest, "DA.Simulation.Family.LinksAreTwoWay", TestFlags)
bool FDANpcFamilyLinksTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddBaker(Data);
	FDANpcSimulation Sim;
	const FDANpcId Mum = AddVillager(Sim, Data, RegionA, FVector::ZeroVector);
	const FDANpcId Dad = AddVillager(Sim, Data, RegionA, FVector::ZeroVector);
	const FDANpcId Kid1 = AddVillager(Sim, Data, RegionA, FVector::ZeroVector);
	const FDANpcId Kid2 = AddVillager(Sim, Data, RegionA, FVector::ZeroVector);
	const FDANpcId Stranger = AddVillager(Sim, Data, RegionA, FVector::ZeroVector);
	const FDANpcId Gran = AddVillager(Sim, Data, RegionA, FVector::ZeroVector);

	TestTrue(TEXT("Mum -> Kid1"), Sim.LinkParentChild(Mum, Kid1));
	TestTrue(TEXT("Dad -> Kid1"), Sim.LinkParentChild(Dad, Kid1));
	TestFalse(TEXT("No third parent"), Sim.LinkParentChild(Gran, Kid1));
	TestTrue(TEXT("Mum -> Kid2"), Sim.LinkParentChild(Mum, Kid2));
	TestTrue(TEXT("Kid sees parent"), Sim.GetKinship(Kid1, Mum) == EDAKinship::Parent);
	TestTrue(TEXT("Parent sees child"), Sim.GetKinship(Mum, Kid1) == EDAKinship::Child);
	TestTrue(TEXT("Shared parent makes siblings"), Sim.GetKinship(Kid1, Kid2) == EDAKinship::Sibling && Sim.GetKinship(Kid2, Kid1) == EDAKinship::Sibling);
	TestTrue(TEXT("Not Kid2's father"), Sim.GetKinship(Kid2, Dad) == EDAKinship::None);

	TestTrue(TEXT("Mum and Dad marry"), Sim.LinkSpouses(Mum, Dad));
	TestTrue(TEXT("Spouses both ways"), Sim.GetKinship(Mum, Dad) == EDAKinship::Spouse && Sim.GetKinship(Dad, Mum) == EDAKinship::Spouse);
	TestFalse(TEXT("No second living spouse"), Sim.LinkSpouses(Mum, Stranger));
	TestFalse(TEXT("No marrying a sibling"), Sim.LinkSpouses(Kid1, Kid2));
	TestFalse(TEXT("No marrying yourself"), Sim.LinkSpouses(Gran, Gran));
	TestFalse(TEXT("No marrying your child"), Sim.LinkSpouses(Mum, Kid1));
	TestFalse(TEXT("Already linked"), Sim.LinkParentChild(Kid1, Mum));

	TestTrue(TEXT("Gran -> Mum"), Sim.LinkParentChild(Gran, Mum));
	TestFalse(TEXT("No loops of ancestry"), Sim.LinkParentChild(Kid1, Gran));

	TestTrue(TEXT("Explicit siblings"), Sim.LinkSiblings(Stranger, Kid1));
	TestTrue(TEXT("Explicit siblings both ways"), Sim.GetKinship(Kid1, Stranger) == EDAKinship::Sibling);
	TestFalse(TEXT("Not twice"), Sim.LinkSiblings(Kid1, Stranger));
	TestFalse(TEXT("Not with yourself"), Sim.LinkSiblings(Kid1, Kid1));
	TestFalse(TEXT("Not with an unknown NPC"), Sim.LinkSiblings(Kid1, FDANpcId(999)));

	TArray<FDANpcId> Relatives;
	Sim.GatherRelatives(Kid1, Relatives);
	TArray<FDANpcId> Expected = { Mum, Dad, Kid2, Stranger };
	Expected.Sort();
	TestTrue(TEXT("Relatives: parents, siblings by blood and by link, sorted, no repeats"), Relatives == Expected);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcFamilyDeathTest, "DA.Simulation.Family.LinksSurviveDeath", TestFlags)
bool FDANpcFamilyDeathTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddBaker(Data);
	FDANpcSimulation Sim;
	FDANpcSocialSystem Social;
	const FDANpcSocialRules Rules = ExactRules();

	const FVector FamilyHome(0.0, 0.0, 0.0);
	const FVector Field(20000.0, 0.0, 0.0);
	const FDANpcId Mum = AddVillager(Sim, Data, RegionA, FamilyHome);
	const FDANpcId Dad = AddVillager(Sim, Data, RegionA, FamilyHome);
	const FDANpcId Kid = AddVillager(Sim, Data, RegionA, FamilyHome);
	const FDANpcId Farmhand = AddVillager(Sim, Data, RegionA, Field + FVector(500.0, 0.0, 0.0));
	const FDANpcId Stranger = AddVillager(Sim, Data, RegionB, Field);
	const FDANpcId Uncle = AddVillager(Sim, Data, RegionA, FamilyHome);
	Sim.LinkSpouses(Mum, Dad);
	Sim.LinkParentChild(Mum, Kid);
	Sim.LinkParentChild(Dad, Kid);
	Sim.LinkSiblings(Dad, Uncle);
	Sim.KillNpc(Uncle, EDANpcDeathCause::Starvation); // died earlier
	const FDANpcRecord UncleAtDeath = *Sim.FindNpc(Uncle);
	const FDANpcFamily DadFamily = Sim.FindNpc(Dad)->Family;

	// Player 42 kills Dad out in the field, away from home.
	const FDAPersonRef Killer = FDAPersonRef::FromPlayer(42);
	TArray<FDANpcEvent> Events;
	TestTrue(TEXT("Killed"), Sim.KillNpc(Dad, EDANpcDeathCause::Killed, &Events, Killer, &Field));
	Social.HandleEvents(Sim, Rules, Events);
	const FDANpcRecord DadAtDeath = *Sim.FindNpc(Dad);

	TestTrue(TEXT("Died event carries the killer and place"), Events.Num() == 1 && Events[0].Instigator == Killer && Events[0].Location == Field);
	TestTrue(TEXT("The dead keep their family links"), Sim.FindNpc(Dad)->Family == DadFamily);
	TestTrue(TEXT("Still the widow's spouse"), Sim.GetKinship(Mum, Dad) == EDAKinship::Spouse);
	TestTrue(TEXT("Still the child's parent"), Sim.GetKinship(Kid, Dad) == EDAKinship::Parent);

	for (const FDANpcId Relative : { Mum, Kid })
	{
		const FDANpcRecord* Record = Sim.FindNpc(Relative);
		const FDANpcMemory* Grief = Record && Record->Memories.Num() > 0 ? &Record->Memories[0] : nullptr;
		if (!TestNotNull(TEXT("Relative remembers the death"), Grief))
		{
			return false;
		}
		TestTrue(TEXT("Remembers a killing of Dad"), Grief->Fact.Kind == EDAFactKind::Killed && Grief->BelievesTarget(FDAPersonRef::FromNpc(Dad)));
		TestTrue(TEXT("From family, first-hand, at full salience"), Grief->Source == EDAMemorySource::Family && Grief->Salience == Rules.Memory.FamilyDeathSalience);
		TestFalse(TEXT("Wasn't there: doesn't know who"), Grief->BelievesActor(Killer) || Grief->bKnowsActor);
	}
	TestTrue(TEXT("A relative who died earlier learns nothing"), SameRecord(*Sim.FindNpc(Uncle), UncleAtDeath));
	TestTrue(TEXT("Still the dead uncle's brother"), Sim.GetKinship(Dad, Uncle) == EDAKinship::Sibling);
	const FDANpcMemory* Seen = Sim.FindNpc(Farmhand)->Memories.Num() > 0 ? &Sim.FindNpc(Farmhand)->Memories[0] : nullptr;
	TestTrue(TEXT("The farmhand saw who did it"), Seen && Seen->Source == EDAMemorySource::Witnessed && Seen->BelievesActor(Killer));
	TestEqual(TEXT("Another region knows nothing"), Sim.FindNpc(Stranger)->Memories.Num(), 0);

	// Life goes on, the dead stay family.
	TestTrue(TEXT("The widow can remarry"), Sim.LinkSpouses(Mum, Farmhand));
	TestTrue(TEXT("Dad becomes a former spouse"), Sim.FindNpc(Mum)->Family.FormerSpouses.Contains(Dad) && Sim.GetKinship(Mum, Dad) == EDAKinship::FormerSpouse);
	TArray<FDANpcId> Relatives;
	Sim.GatherRelatives(Mum, Relatives);
	TestTrue(TEXT("Still counted as family"), Relatives.Contains(Dad));
	TestFalse(TEXT("No marrying the dead"), Sim.LinkSpouses(Kid, Dad));

	LiveHours(Sim, Data, Social, Rules, 24);
	TestTrue(TEXT("The dead learn nothing and change nothing"), SameRecord(*Sim.FindNpc(Dad), DadAtDeath));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcRumourFidelityTest, "DA.Simulation.Rumour.FidelityDropsEachHop", TestFlags)
bool FDANpcRumourFidelityTest::RunTest(const FString& Parameters)
{
	FDANpcSocialRules Rules = ExactRules();
	Rules.Rumour.LocationBlurPerHopCm = 1000.f;
	Rules.Rumour.TimeBlurPerHopSimHours = 2.f;
	const double Now = 100.0 * Hour;

	FDANpcMemory Original;
	Original.Fact.FactId = 1;
	Original.Fact.Kind = EDAFactKind::Killed;
	Original.Fact.Actor = FDAPersonRef::FromPlayer(42);
	Original.Fact.Target = FDAPersonRef::FromNpc(FDANpcId(5));
	Original.Fact.Region = RegionA;
	Original.Fact.Location = FVector(0.0, 0.0, 0.0);
	Original.Fact.SimTime = 50.0 * Hour;
	Original.Fact.Severity = 1.f;

	// Detail loss off: each hop keeps who, what and where, but confidence, salience and precision fall.
	FDANpcMemory Previous = Original;
	for (int32 Hop = 1; Hop <= 5; ++Hop)
	{
		FDASimRandom Random(FDASimRandom::Seed(1, Hop));
		const FDANpcMemory Copy = FDANpcMemoryBank::Retell(Previous, FDANpcId(100 + Hop), Now, Rules, Random);
		TestEqual(TEXT("One more hop"), Copy.Hops, Hop);
		TestTrue(TEXT("A rumour, from the teller"), Copy.Source == EDAMemorySource::Rumour && Copy.ToldBy == FDANpcId(100 + Hop));
		TestEqual(TEXT("Confidence x0.8 per hop"), Copy.Confidence, FMath::Pow(0.8f, static_cast<float>(Hop)), 1.e-4f);
		TestEqual(TEXT("Salience x0.85 per hop"), Copy.Salience, FMath::Pow(0.85f, static_cast<float>(Hop)), 1.e-4f);
		TestTrue(TEXT("Strictly less sure than the teller"), Copy.Confidence < Previous.Confidence);
		TestEqual(TEXT("Time doubt grows by the blur each hop"), Copy.TimeUncertaintySeconds, Hop * 2.0 * Hour);
		TestTrue(TEXT("Location drifts at most the blur per hop"), FMath::Abs(Copy.Fact.Location.X) <= Hop * 1000.0 && FMath::Abs(Copy.Fact.Location.Y) <= Hop * 1000.0);
		TestTrue(TEXT("Time drifts at most the blur per hop"), FMath::Abs(Copy.Fact.SimTime - Original.Fact.SimTime) <= Hop * 2.0 * Hour);
		TestTrue(TEXT("Who and what kept"), Copy.BelievesActor(Original.Fact.Actor) && Copy.BelievesTarget(Original.Fact.Target) && Copy.Fact.Kind == EDAFactKind::Killed);
		TestEqual(TEXT("Same story identity"), Copy.Fact.FactId, int64(1));
		TestTrue(TEXT("Retell timer set"), Copy.NextRetellSimTime == Now + Rules.Rumour.RetellCooldownSimHours * Hour);
		Previous = Copy;
	}
	TestTrue(TEXT("Five hops in, the story has moved"), Previous.Fact.Location != Original.Fact.Location);

	// Same seed, same copy.
	FDASimRandom SeedA(FDASimRandom::Seed(9, 9));
	FDASimRandom SeedB(FDASimRandom::Seed(9, 9));
	TestTrue(TEXT("Deterministic"), FDANpcMemoryBank::Retell(Original, FDANpcId(1), Now, Rules, SeedA) == FDANpcMemoryBank::Retell(Original, FDANpcId(1), Now, Rules, SeedB));

	// Every detail lost.
	FDANpcSocialRules Forgetful = Rules;
	Forgetful.Rumour.DropActorChance = Forgetful.Rumour.DropTargetChance = Forgetful.Rumour.DropRegionChance = 1.f;
	Forgetful.Rumour.DropLocationChance = Forgetful.Rumour.DropSeverityChance = 1.f;
	FDASimRandom Random(3);
	const FDANpcMemory Garbled = FDANpcMemoryBank::Retell(Original, FDANpcId(1), Now, Forgetful, Random);
	TestTrue(TEXT("Who did it is forgotten and cleared"), !Garbled.bKnowsActor && !Garbled.Fact.Actor.IsValid() && !Garbled.BelievesActor(Original.Fact.Actor));
	TestTrue(TEXT("To whom, forgotten"), !Garbled.bKnowsTarget && !Garbled.Fact.Target.IsValid());
	TestTrue(TEXT("Where, forgotten"), !Garbled.bKnowsRegion && Garbled.Fact.Region.IsNone() && !Garbled.bKnowsLocation);
	TestTrue(TEXT("How bad, forgotten"), !Garbled.bKnowsSeverity && Garbled.Fact.Severity == 0.f);
	TestTrue(TEXT("What happened survives"), Garbled.Fact.Kind == EDAFactKind::Killed);
	FDASimRandom Again(4);
	const FDANpcMemory Regained = FDANpcMemoryBank::Retell(Garbled, FDANpcId(2), Now, Rules, Again);
	TestFalse(TEXT("A lost detail never comes back on that copy"), Regained.bKnowsActor || Regained.bKnowsLocation);

	// Distortion escalates what happened, never who did it.
	FDANpcSocialRules Liar = Rules;
	Liar.Rumour.DistortionChance = 1.f;
	FDANpcMemory Assault = Original;
	Assault.Fact.Kind = EDAFactKind::Assaulted;
	FDASimRandom R1(5);
	const FDANpcMemory Worse = FDANpcMemoryBank::Retell(Assault, FDANpcId(1), Now, Liar, R1);
	TestTrue(TEXT("An assault becomes a killing"), Worse.Fact.Kind == EDAFactKind::Killed && Worse.bDistorted);
	TestTrue(TEXT("Same culprit"), Worse.BelievesActor(Original.Fact.Actor));
	FDANpcMemory Theft = Original;
	Theft.Fact.Kind = EDAFactKind::Robbed;
	FDASimRandom R2(6);
	TestTrue(TEXT("A robbery becomes an assault"), FDANpcMemoryBank::Retell(Theft, FDANpcId(1), Now, Liar, R2).Fact.Kind == EDAFactKind::Assaulted);
	FDASimRandom R3(7);
	FDASimRandom R3Plain(7);
	const FDANpcMemory Bigger = FDANpcMemoryBank::Retell(Original, FDANpcId(1), Now, Liar, R3);
	const FDANpcMemory Plain = FDANpcMemoryBank::Retell(Original, FDANpcId(1), Now, Rules, R3Plain);
	TestTrue(TEXT("A killing can't escalate: it grows in the telling instead"), Bigger.Fact.Kind == EDAFactKind::Killed && Bigger.bDistorted && Bigger.Fact.Severity > Plain.Fact.Severity);
	TestFalse(TEXT("No distortion flag without distortion"), Plain.bDistorted);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcRumourSpreadTest, "DA.Simulation.Rumour.SpreadsWithinRegionLosingDetail", TestFlags)
bool FDANpcRumourSpreadTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddBaker(Data);
	FDANpcSimulation Sim;
	FDANpcSocialSystem Social;
	FDANpcSocialRules Rules; // default, lossy, seeded
	Rules.WitnessRadiusCm = 100.f;

	TArray<FDANpcId> Heartland;
	for (int32 Index = 0; Index < 12; ++Index)
	{
		Heartland.Add(AddVillager(Sim, Data, RegionA, FVector(Index * 5000.0, 0.0, 0.0)));
	}
	for (int32 Index = 0; Index < 5; ++Index)
	{
		AddVillager(Sim, Data, RegionB, FVector(Index * 5000.0, 0.0, 0.0));
	}

	FDANpcFact Fact;
	Fact.Kind = EDAFactKind::Robbed;
	Fact.Actor = FDAPersonRef::FromPlayer(9);
	Fact.Region = RegionA;
	Fact.Location = FVector::ZeroVector; // only the first villager lives here
	const int64 FactId = Social.ReportIncident(Sim, Rules, Fact);
	TestEqual(TEXT("One witness"), CountKnowing(Sim, FactId, RegionA), 1);

	LiveHours(Sim, Data, Social, Rules, 48);

	TestTrue(TEXT("The story spread through the region"), CountKnowing(Sim, FactId, RegionA) > 3);
	TestEqual(TEXT("It never left the region"), CountKnowing(Sim, FactId, RegionB), 0);

	int32 FarHops = 0;
	for (const FDANpcRecord& Npc : Sim.GetNpcs())
	{
		const FDANpcMemory* Memory = FDANpcMemoryBank::FindFact(Npc.Memories, FactId);
		if (!Memory || Memory->IsFirstHand())
		{
			continue;
		}
		TestTrue(TEXT("Rumours are at least one hop out"), Memory->Hops >= 1);
		TestTrue(TEXT("Rumours are never certain"), Memory->Confidence <= Rules.Memory.MaxRumourConfidence);
		TestEqual(TEXT("Time doubt matches the hops travelled"), Memory->TimeUncertaintySeconds, Memory->Hops * Rules.Rumour.TimeBlurPerHopSimHours * Hour);
		FarHops = FMath::Max(FarHops, Memory->Hops);
	}
	TestTrue(TEXT("Some heard it second- or third-hand"), FarHops >= 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcRumourDeadTest, "DA.Simulation.Rumour.DeadNpcsDoNotSpread", TestFlags)
bool FDANpcRumourDeadTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddBaker(Data);
	FDANpcSimulation Sim;
	FDANpcSocialSystem Social;
	FDANpcSocialRules Rules = ExactRules();
	Rules.WitnessRadiusCm = 100.f;

	const FDANpcId Witness = AddVillager(Sim, Data, RegionA, FVector::ZeroVector);
	for (int32 Index = 1; Index <= 5; ++Index)
	{
		AddVillager(Sim, Data, RegionA, FVector(Index * 5000.0, 0.0, 0.0));
	}

	FDANpcFact Fact;
	Fact.Kind = EDAFactKind::Assaulted;
	Fact.Actor = FDAPersonRef::FromPlayer(3);
	Fact.Region = RegionA;
	const int64 FactId = Social.ReportIncident(Sim, Rules, Fact);
	TestEqual(TEXT("Only the witness knows"), CountKnowing(Sim, FactId, RegionA), 1);

	// The only witness dies before telling anyone.
	Sim.KillNpc(Witness, EDANpcDeathCause::Killed);
	const FDANpcRecord AtDeath = *Sim.FindNpc(Witness);
	TestNotNull(TEXT("The dead keep their memories"), FDANpcMemoryBank::FindFact(AtDeath.Memories, FactId));

	int32 Conversations = 0;
	for (int32 Elapsed = 0; Elapsed < 48; ++Elapsed)
	{
		LiveHours(Sim, Data, Social, Rules, 1);
		Conversations += Social.GetLastTickStats().Conversations;
	}
	TestTrue(TEXT("The living kept talking"), Conversations > 0);
	TestEqual(TEXT("Nobody living ever heard it"), CountKnowing(Sim, FactId, RegionA), 0);
	TestTrue(TEXT("The dead witness neither told, heard nor forgot anything"), SameRecord(*Sim.FindNpc(Witness), AtDeath));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcRumourBudgetTest, "DA.Simulation.Rumour.BudgetIsBounded", TestFlags)
bool FDANpcRumourBudgetTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddBaker(Data);
	FDANpcSimulation Sim;
	FDANpcSocialSystem Social;
	FDANpcSocialRules Rules = ExactRules();
	Rules.WitnessRadiusCm = 1.f;
	Rules.Rumour.MaxConversationsPerTick = 7;
	Rules.Rumour.ConversationsPerNpc = 1;
	Rules.Rumour.FamilyConversationChance = 0.f;

	// 100 villagers, each the only witness of its own story.
	TArray<int64> Facts;
	for (int32 Index = 0; Index < 100; ++Index)
	{
		const FVector Home(Index * 1000.0, 0.0, 0.0);
		AddVillager(Sim, Data, RegionA, Home);
		FDANpcFact Fact;
		Fact.Kind = EDAFactKind::Helped;
		Fact.Actor = FDAPersonRef::FromPlayer(Index + 1);
		Fact.Region = RegionA;
		Fact.Location = Home;
		Facts.Add(Social.ReportIncident(Sim, Rules, Fact));
	}

	auto CountSpread = [&Sim, &Facts]()
	{
		int32 Spread = 0;
		for (const int64 FactId : Facts)
		{
			Spread += CountKnowing(Sim, FactId, RegionA) > 1 ? 1 : 0;
		}
		return Spread;
	};

	LiveHours(Sim, Data, Social, Rules, 1);
	TestEqual(TEXT("Capped at 7 conversations"), Social.GetLastTickStats().Conversations, 7);
	TestTrue(TEXT("At most stories-per-conversation each"), Social.GetLastTickStats().StoriesTold <= 7 * Rules.Rumour.StoriesPerConversation);
	TestEqual(TEXT("Exactly the 7 speakers' stories moved"), CountSpread(), 7);

	// NPCs take turns: after enough ticks every villager has had a turn to speak.
	LiveHours(Sim, Data, Social, Rules, 14);
	TestEqual(TEXT("Still capped every tick"), Social.GetLastTickStats().Conversations, 7);
	TestEqual(TEXT("105 conversations in turn order reached all 100 speakers"), CountSpread(), 100);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcRumourCooldownTest, "DA.Simulation.Rumour.RetellWaitsForCooldown", TestFlags)
bool FDANpcRumourCooldownTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddBaker(Data);
	FDANpcSimulation Sim;
	FDANpcSocialSystem Social;
	FDANpcSocialRules Rules = ExactRules();
	Rules.WitnessRadiusCm = 100.f;
	Rules.Rumour.RetellCooldownSimHours = 6.f;

	const FDANpcId Teller = AddVillager(Sim, Data, RegionA, FVector::ZeroVector);
	const FDANpcId Listener = AddVillager(Sim, Data, RegionA, FVector(5000.0, 0.0, 0.0));
	FDANpcFact Fact;
	Fact.Kind = EDAFactKind::Robbed;
	Fact.Actor = FDAPersonRef::FromPlayer(5);
	Fact.Region = RegionA;
	const int64 FactId = Social.ReportIncident(Sim, Rules, Fact);

	TArray<int32> StoriesPerHour;
	for (int32 Elapsed = 0; Elapsed < 7; ++Elapsed)
	{
		LiveHours(Sim, Data, Social, Rules, 1);
		StoriesPerHour.Add(Social.GetLastTickStats().StoriesTold);
	}
	TestNotNull(TEXT("The teller saw it"), FDANpcMemoryBank::FindFact(Sim.FindNpc(Teller)->Memories, FactId));
	TestNotNull(TEXT("The listener heard it"), FDANpcMemoryBank::FindFact(Sim.FindNpc(Listener)->Memories, FactId));
	// Hour 1: the teller tells it, the listener's fresh copy is on cooldown. Hours 2-6: nobody may retell. Hour 7: both may.
	TestTrue(TEXT("Told once, then quiet until the cooldown ends"), StoriesPerHour == TArray<int32>({ 1, 0, 0, 0, 0, 0, 2 }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcRumourDeterminismTest, "DA.Simulation.Rumour.SameSeedSameRumours", TestFlags)
bool FDANpcRumourDeterminismTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddBaker(Data);

	auto Run = [&Data](int64 Seed, FDANpcSimulation& Sim)
	{
		FDANpcSocialSystem Social;
		FDANpcSocialRules Rules;
		Rules.Seed = Seed;
		for (int32 Index = 0; Index < 30; ++Index)
		{
			AddVillager(Sim, Data, Index % 3 == 0 ? RegionB : RegionA, FVector((Index % 10) * 2000.0, (Index / 10) * 2000.0, 0.0));
		}
		Sim.LinkSpouses(FDANpcId(2), FDANpcId(3));
		Sim.LinkParentChild(FDANpcId(2), FDANpcId(5));
		TArray<FDANpcEvent> Events;
		Sim.KillNpc(FDANpcId(3), EDANpcDeathCause::Killed, &Events, FDAPersonRef::FromPlayer(1), nullptr);
		Social.HandleEvents(Sim, Rules, Events);
		FDANpcFact Fact;
		Fact.Kind = EDAFactKind::Assaulted;
		Fact.Actor = FDAPersonRef::FromPlayer(2);
		Fact.Region = RegionA;
		Social.ReportIncident(Sim, Rules, Fact);
		LiveHours(Sim, Data, Social, Rules, 72);
	};

	FDANpcSimulation A;
	FDANpcSimulation B;
	FDANpcSimulation C;
	Run(1234, A);
	Run(1234, B);
	Run(9876, C);

	bool bSame = A.NumNpcs() == B.NumNpcs();
	bool bDiffers = false;
	int32 Memories = 0;
	for (int32 Index = 0; Index < A.NumNpcs(); ++Index)
	{
		bSame = bSame && SameRecord(A.GetNpcs()[Index], B.GetNpcs()[Index]);
		bDiffers = bDiffers || !(A.GetNpcs()[Index].Memories == C.GetNpcs()[Index].Memories);
		Memories += A.GetNpcs()[Index].Memories.Num();
	}
	TestTrue(TEXT("Rumours actually spread"), Memories > 10);
	TestTrue(TEXT("Same seed, same world: identical records and memories"), bSame);
	TestTrue(TEXT("Another seed tells it differently"), bDiffers);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcBeliefQueryTest, "DA.Simulation.Rumour.RegionBeliefsAboutAPlayer", TestFlags)
bool FDANpcBeliefQueryTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddBaker(Data);
	FDANpcSimulation Sim;
	FDANpcSocialSystem Social;
	FDANpcSocialRules Rules = ExactRules();
	Rules.WitnessRadiusCm = 1500.f;
	Rules.Rumour.FamilyConversationChance = 0.f;

	TArray<FDANpcId> Heartland;
	for (int32 Index = 0; Index < 10; ++Index)
	{
		Heartland.Add(AddVillager(Sim, Data, RegionA, FVector(Index * 1000.0, 0.0, 0.0)));
	}
	for (int32 Index = 0; Index < 10; ++Index)
	{
		AddVillager(Sim, Data, RegionB, FVector(Index * 1000.0, 0.0, 0.0));
	}

	// Player 77 kills villager 0 at home: villagers 1 (1000 cm) witnesses, 2 (2000 cm) is out of range.
	const FDAPersonRef Murderer = FDAPersonRef::FromPlayer(77);
	const FDAPersonRef Innocent = FDAPersonRef::FromPlayer(88);
	TArray<FDANpcEvent> Events;
	Sim.KillNpc(Heartland[0], EDANpcDeathCause::Killed, &Events, Murderer, nullptr);
	Social.HandleEvents(Sim, Rules, Events);

	FDAPersonBeliefs Beliefs;
	FDANpcSocialSystem::QueryBeliefs(Sim, RegionA, Murderer, EDABeliefRole::AsActor, 0.f, Beliefs);
	TestEqual(TEXT("Nine living villagers"), Beliefs.LivingNpcs, 9);
	TestEqual(TEXT("At first only the witness knows"), Beliefs.Believers, 1);

	LiveHours(Sim, Data, Social, Rules, 24);

	FDANpcSocialSystem::QueryBeliefs(Sim, RegionA, Murderer, EDABeliefRole::AsActor, 0.f, Beliefs);
	TestTrue(TEXT("Word got round"), Beliefs.Believers > 1);
	if (TestTrue(TEXT("One story"), Beliefs.Facts.Num() == 1))
	{
		const FDABelievedFact& Story = Beliefs.Facts[0];
		TestTrue(TEXT("Believed to be a killing"), Story.Kind == EDAFactKind::Killed);
		TestEqual(TEXT("Believers add up"), Story.Believers, Beliefs.Believers);
		TestEqual(TEXT("One saw it"), Story.FirstHandBelievers, 1);
		TestTrue(TEXT("Mean confidence below certainty"), Story.MeanConfidence < 1.f && Story.MaxConfidence == 1.f);
	}
	TestEqual(TEXT("Counted as a believed killing"), Beliefs.CountFacts(EDAFactKind::Killed, 0.f, 2), 1);
	TestEqual(TEXT("No robberies believed"), Beliefs.CountFacts(EDAFactKind::Robbed), 0);
	TestTrue(TEXT("Share believing is a fraction of the living"), Beliefs.GetShareBelieving() > 0.f && Beliefs.GetShareBelieving() <= 1.f);

	FDANpcSocialSystem::QueryBeliefs(Sim, RegionA, Murderer, EDABeliefRole::AsActor, 0.95f, Beliefs);
	TestEqual(TEXT("High confidence: only the eyewitness"), Beliefs.Believers, 1);

	FDANpcSocialSystem::QueryBeliefs(Sim, RegionB, Murderer, EDABeliefRole::AsActor, 0.f, Beliefs);
	TestTrue(TEXT("Another region hasn't heard"), Beliefs.Believers == 0 && Beliefs.LivingNpcs == 10);
	FDANpcSocialSystem::QueryBeliefs(Sim, RegionA, Innocent, EDABeliefRole::Either, 0.f, Beliefs);
	TestEqual(TEXT("Nothing believed about an innocent player"), Beliefs.Believers, 0);
	FDANpcSocialSystem::QueryBeliefs(Sim, RegionA, Murderer, EDABeliefRole::AsTarget, 0.f, Beliefs);
	TestEqual(TEXT("Nobody thinks the murderer was the victim"), Beliefs.Believers, 0);
	FDANpcSocialSystem::QueryBeliefs(Sim, RegionA, FDAPersonRef(), EDABeliefRole::Either, 0.f, Beliefs);
	TestEqual(TEXT("No person, no beliefs"), Beliefs.Believers, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcCountBelieversOfFactTest, "DA.Simulation.Memory.CountsBelieversOfOneKilling", TestFlags)
bool FDANpcCountBelieversOfFactTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddBaker(Data);
	FDANpcSimulation Sim;
	FDANpcSocialSystem Social;
	FDANpcSocialRules Rules = ExactRules();
	Rules.WitnessRadiusCm = 3000.f;

	AddVillager(Sim, Data, RegionA, FVector(0.0, 0.0, 0.0));
	AddVillager(Sim, Data, RegionA, FVector(1000.0, 0.0, 0.0));
	AddVillager(Sim, Data, RegionA, FVector(50000.0, 0.0, 0.0));
	AddVillager(Sim, Data, RegionB, FVector(0.0, 0.0, 0.0));

	const FDAPersonRef Killer = FDAPersonRef::FromPlayer(7);
	FDANpcFact Fact;
	Fact.Kind = EDAFactKind::Killed;
	Fact.Actor = Killer;
	Fact.Target = FDAPersonRef::FromPlayer(8);
	Fact.Region = RegionA;
	Fact.Location = FVector::ZeroVector;
	const int64 FactId = Social.ReportIncident(Sim, Rules, Fact);

	TestEqual(TEXT("Two witnesses in range believe it"), FDANpcSocialSystem::CountBelieversOfFact(Sim, RegionA, Killer, FactId, EDAFactKind::Killed, 0.25f), 2);
	TestEqual(TEXT("Not as another kind"), FDANpcSocialSystem::CountBelieversOfFact(Sim, RegionA, Killer, FactId, EDAFactKind::Assaulted, 0.f), 0);
	TestEqual(TEXT("Not someone else's deed"), FDANpcSocialSystem::CountBelieversOfFact(Sim, RegionA, FDAPersonRef::FromPlayer(9), FactId,
		EDAFactKind::Killed, 0.f), 0);
	TestEqual(TEXT("Not in another region"), FDANpcSocialSystem::CountBelieversOfFact(Sim, RegionB, Killer, FactId, EDAFactKind::Killed, 0.f), 0);
	TestEqual(TEXT("Not another fact"), FDANpcSocialSystem::CountBelieversOfFact(Sim, RegionA, Killer, FactId + 1, EDAFactKind::Killed, 0.f), 0);
	TestEqual(TEXT("Fact 0 counts nobody"), FDANpcSocialSystem::CountBelieversOfFact(Sim, RegionA, Killer, 0, EDAFactKind::Killed, 0.f), 0);
	TestEqual(TEXT("Above every memory's confidence: nobody"), FDANpcSocialSystem::CountBelieversOfFact(Sim, RegionA, Killer, FactId,
		EDAFactKind::Killed, 1.01f), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
