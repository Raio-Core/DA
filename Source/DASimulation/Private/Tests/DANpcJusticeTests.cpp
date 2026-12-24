// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for how villagers take crimes: what story each crime becomes, picking a purse, and greetings that differ
// for thieves, killers and those who served time. No world needed.
// Run: Automation RunTests DA.Simulation.Justice
//
// Everything is qualified with DANpcJusticeTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcJustice.h"
#include "SimulationNpc/DANpcGreeting.h"

namespace DANpcJusticeTests
{
	constexpr EAutomationTestFlags JusticeTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FDAPersonRef Rogue = FDAPersonRef::FromPlayer(7);
	const FDAPersonRef SomeVillager = FDAPersonRef::FromNpc(FDANpcId(99));

	FDANpcMemory Heard(EDAFactKind Kind, const FDAPersonRef& Target, float Confidence = 1.f)
	{
		FDANpcMemory Memory;
		Memory.Fact.FactId = 1;
		Memory.Fact.Kind = Kind;
		Memory.Fact.Actor = Rogue;
		Memory.Fact.Target = Target;
		Memory.Confidence = Confidence;
		Memory.Salience = 1.f;
		return Memory;
	}

	FDANpcRecord VillagerWho(const TArray<FDANpcMemory>& Memories)
	{
		FDANpcRecord Npc;
		Npc.Id = FDANpcId(10);
		Npc.Memories = Memories;
		return Npc;
	}

	/** The greeting a rested, fed villager with these memories gives (no infamy, a roll that never nods). */
	EDANpcGreeting GreetingFrom(const TArray<FDANpcMemory>& Memories, EDAInfamyTier Infamy = EDAInfamyTier::Clean)
	{
		const FDANpcGreetingTuning Tuning;
		FDANpcGreetingContext Context;
		Context.Opinion = FDANpcGreetingRules::OpinionOf(VillagerWho(Memories), Rogue, Tuning);
		Context.Infamy = Infamy;
		return FDANpcGreetingRules::ChooseKind(Context, Tuning, 0.99f);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcJusticeStoriesTest, "DA.Simulation.Justice.CrimesBecomeTheirOwnStories", DANpcJusticeTests::JusticeTestFlags)
bool FDANpcJusticeStoriesTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Murder is a killing"), FDANpcJustice::FactKindFor(EDACrimeKind::Murder) == EDAFactKind::Killed);
	TestTrue(TEXT("Assault is an attack"), FDANpcJustice::FactKindFor(EDACrimeKind::Assault) == EDAFactKind::Assaulted);
	TestTrue(TEXT("Theft is a robbery"), FDANpcJustice::FactKindFor(EDACrimeKind::Theft) == EDAFactKind::Robbed);
	TestTrue(TEXT("Trespass leaves no story"), FDANpcJustice::FactKindFor(EDACrimeKind::Trespass) == EDAFactKind::None);
	TestTrue(TEXT("Jail is news"), FDANpcJustice::FactKindForSentence(EDASentenceKind::Jail) == EDAFactKind::Jailed);
	TestTrue(TEXT("Prison is other news"), FDANpcJustice::FactKindForSentence(EDASentenceKind::Prison) == EDAFactKind::Imprisoned);
	TestTrue(TEXT("Hindered is nobody's business"), FDANpcJustice::FactKindForSentence(EDASentenceKind::Hindered) == EDAFactKind::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcJusticePickpocketTest, "DA.Simulation.Justice.PickpocketTakesAShareOrGetsCaught", DANpcJusticeTests::JusticeTestFlags)
bool FDANpcJusticePickpocketTest::RunTest(const FString& Parameters)
{
	const FDAPickpocketRules Rules;
	const FDAPickpocketOutcome Clean = FDANpcJustice::Pickpocket(100, 0.9f, Rules);
	TestFalse(TEXT("High roll: unnoticed"), Clean.bNoticed);
	TestEqual(TEXT("A quarter of 100"), Clean.Taken, static_cast<int64>(25));
	TestEqual(TEXT("Capped at 40"), FDANpcJustice::Pickpocket(1000, 0.9f, Rules).Taken, static_cast<int64>(40));
	TestEqual(TEXT("At least one coin"), FDANpcJustice::Pickpocket(2, 0.9f, Rules).Taken, static_cast<int64>(1));
	const FDAPickpocketOutcome Caught = FDANpcJustice::Pickpocket(100, 0.1f, Rules);
	TestTrue(TEXT("Low roll: caught, nothing taken"), Caught.bNoticed && Caught.Taken == 0);
	const FDAPickpocketOutcome Empty = FDANpcJustice::Pickpocket(0, 0.9f, Rules);
	TestTrue(TEXT("Empty purse: nothing, and nobody notices"), !Empty.bNoticed && Empty.Taken == 0);
	FDAPickpocketRules Off;
	Off.bEnabled = false;
	TestEqual(TEXT("Off: nothing"), FDANpcJustice::Pickpocket(100, 0.9f, Off).Taken, static_cast<int64>(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcJusticeGreetingTest, "DA.Simulation.Justice.ThievesAreWatchedKillersShunned", DANpcJusticeTests::JusticeTestFlags)
bool FDANpcJusticeGreetingTest::RunTest(const FString& Parameters)
{
	const FDANpcGreetingTuning Tuning;
	TestTrue(TEXT("Heard of a theft: watchful"),
		DANpcJusticeTests::GreetingFrom({DANpcJusticeTests::Heard(EDAFactKind::Robbed, DANpcJusticeTests::SomeVillager, 0.5f)}) == EDANpcGreeting::Watchful);
	TestTrue(TEXT("Sure of a theft: still watchful, not warned off"),
		DANpcJusticeTests::GreetingFrom({DANpcJusticeTests::Heard(EDAFactKind::Robbed, DANpcJusticeTests::SomeVillager)}) == EDANpcGreeting::Watchful);
	TestTrue(TEXT("Heard of an attack: wary"),
		DANpcJusticeTests::GreetingFrom({DANpcJusticeTests::Heard(EDAFactKind::Assaulted, DANpcJusticeTests::SomeVillager, 0.5f)}) == EDANpcGreeting::Wary);
	TestTrue(TEXT("Heard of a killing: shunned"),
		DANpcJusticeTests::GreetingFrom({DANpcJusticeTests::Heard(EDAFactKind::Killed, DANpcJusticeTests::SomeVillager, 0.4f)}) == EDANpcGreeting::Shunning);
	TestTrue(TEXT("Heard they did time: released"),
		DANpcJusticeTests::GreetingFrom({DANpcJusticeTests::Heard(EDAFactKind::Jailed, FDAPersonRef())}) == EDANpcGreeting::Released);
	TestTrue(TEXT("Wanted thief: wary, the law outranks the gossip"),
		DANpcJusticeTests::GreetingFrom({DANpcJusticeTests::Heard(EDAFactKind::Robbed, DANpcJusticeTests::SomeVillager, 0.5f)}, EDAInfamyTier::Wanted)
			== EDANpcGreeting::Wary);

	const FDANpcPlayerOpinion KillerOpinion = FDANpcGreetingRules::OpinionOf(
		DANpcJusticeTests::VillagerWho({DANpcJusticeTests::Heard(EDAFactKind::Killed, DANpcJusticeTests::SomeVillager)}), DANpcJusticeTests::Rogue, Tuning);
	TestTrue(TEXT("Believes a killer"), KillerOpinion.bBelievesKiller && !KillerOpinion.bBelievesThief);
	TestTrue(TEXT("Won't talk to a killer"), FDANpcGreetingRules::RefusesToTalk(KillerOpinion, Tuning));
	const FDANpcPlayerOpinion Doubt = FDANpcGreetingRules::OpinionOf(
		DANpcJusticeTests::VillagerWho({DANpcJusticeTests::Heard(EDAFactKind::Killed, DANpcJusticeTests::SomeVillager, 0.1f)}), DANpcJusticeTests::Rogue, Tuning);
	TestFalse(TEXT("A rumour too faint to believe changes nothing"), Doubt.bBelievesKiller || FDANpcGreetingRules::RefusesToTalk(Doubt, Tuning));
	FDANpcGreetingTuning Forgiving;
	Forgiving.bShunKillers = false;
	TestFalse(TEXT("Shunning off: they talk"), FDANpcGreetingRules::RefusesToTalk(KillerOpinion, Forgiving));
	TestEqual(TEXT("Watchful speaks"), FDANpcGreetingRules::NumLines(EDANpcGreeting::Watchful), 3);
	TestEqual(TEXT("Shunning speaks"), FDANpcGreetingRules::NumLines(EDANpcGreeting::Shunning), 3);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
