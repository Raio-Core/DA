// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Standing from kills outside battles. Run: Automation RunTests DA.Livelihoods.KillStanding

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Battles/DABattleTypes.h"
#include "Battles/DAKillStanding.h"

namespace DAKillStandingTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	const FName Hearth(TEXT("Faction_EmberCrown"));
	const FName Order(TEXT("Faction_GreyCloister"));
	const FName Rootwise(TEXT("Faction_Rootwise"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAKillStandingTest, "DA.Livelihoods.KillStanding.WhoCaresAndHowMuch", DAKillStandingTests::Flags)
bool FDAKillStandingTest::RunTest(const FString& Parameters)
{
	using namespace DAKillStandingTests;
	const FDAKillStandingRules Rules;
	TMap<FName, float> D;

	FDAKillStandingRules::Compute(Rules, Hearth, false, 3, false, D);
	TestEqual(TEXT("Outlaw counts with his own power only"), D.Num(), 1);
	TestEqual(TEXT("Level 3 at 0.2 a level"), D.FindRef(Hearth), 0.6f, 0.001f);

	TMap<FName, float> Deserter;
	FDAKillStandingRules::Compute(Rules, Hearth, false, 4, false, Deserter);
	TestTrue(TEXT("A higher-level deserter counts for more"), Deserter.FindRef(Hearth) > D.FindRef(Hearth));

	FDAKillStandingRules::Compute(Rules, NAME_None, false, 2, false, D);
	TestTrue(TEXT("A common bandit belongs to no power"), D.IsEmpty());

	FDAKillStandingRules::Compute(Rules, NAME_None, true, 2, false, D);
	TestTrue(TEXT("Rootrot counts with the Order"), D.FindRef(Order) > 0.f);
	TestTrue(TEXT("...and the Rootwise"), D.FindRef(Rootwise) > 0.f);
	TestFalse(TEXT("...not with the Hearthcrown"), D.Contains(Hearth));

	TMap<FName, float> Boss;
	FDAKillStandingRules::Compute(Rules, TEXT("Faction_Wyrdkin"), true, 11, true, Boss);
	TestTrue(TEXT("A root-taken chieftain counts with his clan and the Order"), Boss.Contains(TEXT("Faction_Wyrdkin")) && Boss.Contains(Order));
	for (const TPair<FName, float>& Pair : Boss)
	{
		TestTrue(TEXT("Capped per kill"), Pair.Value <= Rules.MaxPerKill + KINDA_SMALL_NUMBER);
	}

	FDAKillStandingRules Off;
	Off.bEnabled = false;
	FDAKillStandingRules::Compute(Off, Hearth, true, 5, true, D);
	TestTrue(TEXT("Off gives nothing"), D.IsEmpty());

	// Through the shared ledger, standing never stops, but counts for less past 100.
	FDAFactionLedger Ledger;
	int32 Kills = 0;
	while (Kills * Rules.MaxPerKill < 300.f)
	{
		Ledger.AddStanding(TEXT("Steam_1"), Order, Rules.MaxPerKill);
		++Kills;
	}
	const float Reached = Ledger.GetStanding(TEXT("Steam_1"), Order);
	TestTrue(TEXT("Past 100"), Reached > 100.f);
	TestTrue(TEXT("...with shrinking gains"), Reached < Kills * Rules.MaxPerKill);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACrimeStandingTest, "DA.Livelihoods.KillStanding.CrimesCostStandingAndTimeWinsSomeBack", DAKillStandingTests::Flags)
bool FDACrimeStandingTest::RunTest(const FString& Parameters)
{
	const FDACrimeStandingRules Rules;
	const FName CrownFaction(TEXT("Faction_EmberCrown"));
	TestEqual(TEXT("Theft (3) out of town"), FDACrimeStandingRules::ForCrime(Rules, CrownFaction, 3, false), -3.f, 0.001f);
	TestEqual(TEXT("Murder (8) in town"), FDACrimeStandingRules::ForCrime(Rules, CrownFaction, 8, true), -12.f, 0.001f);
	TestEqual(TEXT("Capped"), FDACrimeStandingRules::ForCrime(Rules, CrownFaction, 10, true), -Rules.MaxLossPerCrime, 0.001f);
	TestEqual(TEXT("No one's land: no one to lose standing with"), FDACrimeStandingRules::ForCrime(Rules, NAME_None, 8, true), 0.f, 0.001f);
	TestEqual(TEXT("Serving time for murder wins some back"), FDACrimeStandingRules::ForServedSentence(Rules, CrownFaction, 8), 4.f, 0.001f);
	FDACrimeStandingRules Off;
	Off.bEnabled = false;
	TestEqual(TEXT("Off"), FDACrimeStandingRules::ForCrime(Off, CrownFaction, 8, true), 0.f, 0.001f);
	return true;
}

#endif
