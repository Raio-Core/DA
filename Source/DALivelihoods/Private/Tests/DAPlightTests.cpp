// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Village plight: curves, the day step for each cause, recovery, pleas, deeds and standing, gossip and saving. Pure: no world.
// Run: Automation RunTests DA.Livelihoods.Plight

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Plight/DAPlight.h"
#include "Plight/DAPlightPersistence.h"
#include "Tests/DALivelihoodTestCatalog.h"
#include "VillageHealth/DAVillageHealth.h"

namespace DAPlightTests
{
	constexpr double Day = 86400.0;

	/** A settled, fed, well-kept village of Living people: nothing wrong. */
	FDAPlightInputs Calm(int32 Living = 10)
	{
		FDAPlightInputs In;
		In.Health.Living = Living;
		In.Health.FedSum = static_cast<float>(Living);
		In.Health.Plots = 10;
		In.Health.PlotsInGrowth = 8;
		In.Levels = FDAVillageHealthMath::Compute(TEXT("Region_Test"), In.Health, FDAVillageHealthRules());
		In.Founded = Living;
		In.Homes = Living;
		In.Soldiers = FMath::Max(1, Living / 4);
		In.FoodHeld = Living * 10;
		In.SeasonIndex = 1;
		In.WeatherSeverity = 0.2f;
		In.IsolationKm = 0.3f;
		return In;
	}

	/** Everyone hungry and starving. */
	void Starve(FDAPlightInputs& In)
	{
		In.Health.Hungry = In.Health.Living;
		In.Health.Starving = In.Health.Living;
		In.Health.FedSum = 0.05f * In.Health.Living;
		In.FoodHeld = 0;
		In.Levels = FDAVillageHealthMath::Compute(TEXT("Region_Test"), In.Health, FDAVillageHealthRules());
	}

	FDAVillagePlight Found(const FDAPlightRules& Rules, FName Home = TEXT("Region_Test"))
	{
		FDAVillagePlight State;
		FDAPlightMath::Found(State, Home, TEXT("Faction_EmberCrown"), FVector::ZeroVector, 7, Rules);
		State.WorksCondition = 1.f;
		return State;
	}

	/** Steps Days days; returns how many of them had a raid. */
	int32 Run(FDAVillagePlight& State, const FDAPlightInputs& In, const FDAPlightRules& Rules, int32 Days, int32* OutOutbreaks = nullptr)
	{
		int32 Raids = 0;
		for (int32 D = 0; D < Days; ++D)
		{
			const FDAPlightDayResult Result = FDAPlightMath::Step(State, In, Rules, 1.0, (State.Day + 1) * Day);
			Raids += Result.bRaid ? 1 : 0;
			if (OutOutbreaks)
			{
				*OutOutbreaks += Result.bOutbreak ? 1 : 0;
			}
		}
		return Raids;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightCurveTest, "DA.Livelihoods.Plight.CurvesAreSmoothAndClamped", DALivelihoodTests::Flags)
bool FDAPlightCurveTest::RunTest(const FString& Parameters)
{
	const FDAPlightCurve Rising(0.f, 1.f, 2.f, 6.f, EDAPlightEase::Smooth);
	TestEqual(TEXT("Below the start is the start"), Rising.Eval(-5.f), 2.f);
	TestEqual(TEXT("Past the end is the end"), Rising.Eval(5.f), 6.f);
	TestEqual(TEXT("An S-curve is half-way at the middle"), Rising.Eval(0.5f), 4.f, 1e-4f);
	float Last = Rising.Eval(0.f);
	bool bMonotonic = true;
	for (int32 Step = 1; Step <= 100; ++Step)
	{
		const float Value = Rising.Eval(Step / 100.f);
		bMonotonic &= Value >= Last;
		Last = Value;
	}
	TestTrue(TEXT("It never goes backwards"), bMonotonic);
	const FDAPlightCurve Falling(10.f, 0.f, 0.f, 1.f, EDAPlightEase::Linear);
	TestEqual(TEXT("A falling input works too"), Falling.Eval(2.5f), 0.75f, 1e-4f);
	TestTrue(TEXT("Ease in starts slow"), FDAPlightCurve(0.f, 1.f, 0.f, 1.f, EDAPlightEase::EaseIn).Eval(0.25f) < 0.25f);
	TestTrue(TEXT("Ease out starts fast"), FDAPlightCurve(0.f, 1.f, 0.f, 1.f, EDAPlightEase::EaseOut).Eval(0.25f) > 0.25f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightCalmTest, "DA.Livelihoods.Plight.AFedGuardedVillageStaysHealthy", DALivelihoodTests::Flags)
bool FDAPlightCalmTest::RunTest(const FString& Parameters)
{
	using namespace DAPlightTests;
	FDAPlightRules Rules;
	FDAVillagePlight State = Found(Rules);
	Run(State, Calm(), Rules, 60);
	TestFalse(TEXT("Never fell below healthy"), State.Episodes > 0);
	TestTrue(TEXT("Wellbeing stays high"), State.Wellbeing >= Rules.Wellbeing.HealthyAt);
	TArray<FDAPlightPlea> Pleas;
	FDAPlightMath::BuildPleas(State, 10, TEXT("Item_Bread"), Rules, [](FName) { return true; }, Pleas);
	TestTrue(TEXT("A healthy village asks for nothing"), Pleas.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightFamineTest, "DA.Livelihoods.Plight.FamineDipsAndFoodBringsItBack", DALivelihoodTests::Flags)
bool FDAPlightFamineTest::RunTest(const FString& Parameters)
{
	using namespace DAPlightTests;
	FDAPlightRules Rules;
	FDAVillagePlight State = Found(Rules);
	FDAPlightInputs Hungry = Calm();
	Starve(Hungry);
	Run(State, Hungry, Rules, 10);
	TestTrue(TEXT("Starving people put the village below healthy"), State.bDistressed);
	TestEqual(TEXT("Famine is the worst of it"), State.GetWorstCause(), EDAPlightCause::Famine);
	const float Lowest = State.Wellbeing;

	TArray<FDAPlightPlea> Pleas;
	FDAPlightMath::BuildPleas(State, 10, TEXT("Item_Bread"), Rules, [](FName) { return false; }, Pleas);
	if (TestTrue(TEXT("It asks for help"), !Pleas.IsEmpty()))
	{
		TestEqual(TEXT("A famine asks for food first"), Pleas[0].Cause, EDAPlightCause::Famine);
		TestEqual(TEXT("For what its people eat"), Pleas[0].ItemId, FName(TEXT("Item_Bread")));
		TestFalse(TEXT("Famine is a delivery"), Pleas[0].bHunt);
	}

	Run(State, Calm(), Rules, 40);
	TestTrue(TEXT("Fed again, it climbs back"), State.Wellbeing > Lowest);
	TestTrue(TEXT("And counts as recovered"), State.Recoveries >= 1 && !State.bDistressed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightScarTest, "DA.Livelihoods.Plight.HardTimesLeaveAVillageSlowToMend", DALivelihoodTests::Flags)
bool FDAPlightScarTest::RunTest(const FString& Parameters)
{
	using namespace DAPlightTests;
	FDAPlightRules Rules;
	FDAPlightInputs Hungry = Calm();
	Starve(Hungry);
	// One village starves for a short spell, the other for a long one; both are then fed for the same few days.
	FDAVillagePlight Short = Found(Rules);
	FDAVillagePlight Long = Found(Rules);
	Run(Short, Hungry, Rules, 6);
	Run(Long, Hungry, Rules, 30);
	TestTrue(TEXT("The long famine scars more"), Long.Scar > Short.Scar);
	const float ShortStart = Short.Wellbeing, LongStart = Long.Wellbeing;
	Run(Short, Calm(), Rules, 5);
	Run(Long, Calm(), Rules, 5);
	TestTrue(TEXT("The scarred village mends more slowly"), (Long.Wellbeing - LongStart) / FMath::Max(0.01f, 1.f - LongStart)
		< (Short.Wellbeing - ShortStart) / FMath::Max(0.01f, 1.f - ShortStart));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightSicknessTest, "DA.Livelihoods.Plight.SicknessStartsFromConditionsAndBurnsOut", DALivelihoodTests::Flags)
bool FDAPlightSicknessTest::RunTest(const FString& Parameters)
{
	using namespace DAPlightTests;
	FDAPlightRules Rules;
	// Crowded, hungry, winter, with fresh dead: ripe for it.
	FDAPlightInputs Ripe = Calm(20);
	Ripe.Homes = 7;
	Ripe.SeasonIndex = 3;
	Ripe.Health.DeadRecent = 3;
	Ripe.Health.Hungry = 12;
	Ripe.Health.FedSum = 8.f;
	Ripe.FoodHeld = 400;
	Ripe.Levels = FDAVillageHealthMath::Compute(TEXT("Region_Test"), Ripe.Health, FDAVillageHealthRules());
	FDAVillagePlight Sick = Found(Rules);
	int32 Outbreaks = 0;
	float Peak = 0.f;
	bool bShares = true;
	for (int32 D = 0; D < 120; ++D)
	{
		const FDAPlightDayResult Result = FDAPlightMath::Step(Sick, Ripe, Rules, 1.0, D * Day);
		Outbreaks += Result.bOutbreak ? 1 : 0;
		Peak = FMath::Max(Peak, Sick.SickShare);
		bShares &= Sick.SickShare >= 0.f && Sick.ImmuneShare >= 0.f && Sick.SickShare + Sick.ImmuneShare <= 1.0001f;
	}
	TestTrue(TEXT("A ripe village has an outbreak"), Outbreaks >= 1);
	TestTrue(TEXT("It spreads past the first cases"), Peak > Rules.Sickness.OutbreakSeedShare * 0.9f);
	TestTrue(TEXT("Sick and recovered never add to more than everyone"), bShares);

	// A roomy, fed village in summer: much less likely.
	FDAVillagePlight Calmer = Found(Rules, TEXT("Region_Other"));
	int32 CalmOutbreaks = 0;
	Run(Calmer, Calm(20), Rules, 120, &CalmOutbreaks);
	TestTrue(TEXT("A roomy fed village falls sick less often"), CalmOutbreaks <= Outbreaks);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightRaidTest, "DA.Livelihoods.Plight.RaidersPickLonelyUnguardedFullVillages", DALivelihoodTests::Flags)
bool FDAPlightRaidTest::RunTest(const FString& Parameters)
{
	using namespace DAPlightTests;
	FDAPlightRules Rules;
	FDAPlightInputs Lonely = Calm(10);
	Lonely.Soldiers = 0;
	Lonely.IsolationKm = 3.f;
	Lonely.FoodHeld = 200;
	Lonely.SeasonIndex = 2;
	FDAPlightInputs Guarded = Lonely;
	Guarded.Soldiers = 4;
	Guarded.IsolationKm = 0.3f;

	FDAVillagePlight Exposed = Found(Rules, TEXT("Region_A"));
	FDAVillagePlight Safe = Found(Rules, TEXT("Region_B"));
	const int32 ExposedRaids = Run(Exposed, Lonely, Rules, 150);
	const int32 SafeRaids = Run(Safe, Guarded, Rules, 150);
	TestTrue(*FString::Printf(TEXT("The lonely unguarded village is raided (%d)"), ExposedRaids), ExposedRaids >= 1);
	TestTrue(*FString::Printf(TEXT("More than the guarded one near a town (%d vs %d)"), ExposedRaids, SafeRaids), ExposedRaids > SafeRaids);

	// A raid takes food when the world feels plight, and none when it doesn't.
	FDAVillagePlight Hot = Found(Rules, TEXT("Region_A"));
	Hot.RaidHeat = 1.f;
	float Taken = 0.f;
	bool bRaided = false;
	for (int32 D = 0; D < 30 && !bRaided; ++D)
	{
		const FDAPlightDayResult Result = FDAPlightMath::Step(Hot, Lonely, Rules, 1.0, D * Day);
		bRaided = Result.bRaid;
		Taken = Result.FoodTakenShare;
	}
	TestTrue(TEXT("Full heat brings a raid soon"), bRaided);
	TestTrue(TEXT("And carries food off"), Taken > 0.f);
	TestTrue(TEXT("And leaves raider trouble"), Hot.GetPressure(EDAPlightCause::Raiders) > 0.3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightWorksTest, "DA.Livelihoods.Plight.WorksWearAndHandsMendThem", DALivelihoodTests::Flags)
bool FDAPlightWorksTest::RunTest(const FString& Parameters)
{
	using namespace DAPlightTests;
	FDAPlightRules Rules;
	FDAVillagePlight Worn = Found(Rules);
	Worn.WorksCondition = 0.3f;
	FDAPlightInputs Fine = Calm();
	Run(Worn, Fine, Rules, 30);
	TestTrue(TEXT("Free hands mend run-down works in fair weather"), Worn.WorksCondition > 0.3f);

	FDAVillagePlight Storm = Found(Rules);
	FDAPlightInputs Winter = Calm();
	Winter.SeasonIndex = 3;
	Winter.WeatherSeverity = 1.f;
	Starve(Winter);
	Run(Storm, Winter, Rules, 30);
	TestTrue(TEXT("Storms and hungry hands let them fall apart"), Storm.WorksCondition < 1.f);

	FDAVillagePlight Placed = Found(Rules);
	FDAPlightInputs WithWorks = Calm();
	WithWorks.PublicWorksCondition = 0.2f;
	Run(Placed, WithWorks, Rules, 1);
	TestEqual(TEXT("Placed public works are read as they stand"), Placed.WorksCondition, 0.2f, 1e-4f);
	TestTrue(TEXT("And ruined works press on the village"), Placed.GetPressure(EDAPlightCause::BrokenWorks) > 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightPleaTest, "DA.Livelihoods.Plight.PleasFollowTheCauseAndGrowWithIt", DALivelihoodTests::Flags)
bool FDAPlightPleaTest::RunTest(const FString& Parameters)
{
	using namespace DAPlightTests;
	FDAPlightRules Rules;
	auto Ask = [&Rules](EDAPlightCause Cause, float Pressure, float Wellbeing, TArray<FDAPlightPlea>& Out)
	{
		FDAVillagePlight State = Found(Rules);
		State.Pressure[static_cast<int32>(Cause)] = Pressure;
		State.Wellbeing = Wellbeing;
		State.bDistressed = Wellbeing < Rules.Wellbeing.HealthyAt;
		Out.Reset();
		FDAPlightMath::BuildPleas(State, 20, TEXT("Item_Bread"), Rules, [](FName) { return true; }, Out);
	};
	TArray<FDAPlightPlea> Mild, Bad;
	Ask(EDAPlightCause::Sickness, 0.4f, 0.6f, Mild);
	Ask(EDAPlightCause::Sickness, 0.95f, 0.15f, Bad);
	if (TestTrue(TEXT("Both ask"), !Mild.IsEmpty() && !Bad.IsEmpty()))
	{
		TestEqual(TEXT("Sickness asks for remedies"), Mild[0].ItemId, FName(TEXT("Item_HealingPoultice")));
		int32 MildTotal = 0, BadTotal = 0;
		for (const FDAPlightPlea& P : Mild) { MildTotal += P.Amount; }
		for (const FDAPlightPlea& P : Bad) { BadTotal += P.Amount; }
		TestEqual(TEXT("The parts add up to the need"), BadTotal, Bad[0].TotalNeed);
		TestTrue(TEXT("Worse asks for more"), BadTotal > MildTotal);
		TestTrue(TEXT("And gives less time"), Bad[0].DeadlineHours < Mild[0].DeadlineHours);
		TestTrue(TEXT("The worst is for trusted hands only"), Bad[0].bTrustedOnly && !Mild[0].bTrustedOnly);
		TestTrue(TEXT("A big need is split for several helpers"), Bad.Num() >= 1 && Bad[0].Parts == Bad.Num());
	}
	TArray<FDAPlightPlea> Raid;
	Ask(EDAPlightCause::Raiders, 0.7f, 0.4f, Raid);
	if (TestTrue(TEXT("Raiders ask"), !Raid.IsEmpty()))
	{
		TestTrue(TEXT("Raiders are hunted, not fed"), Raid[0].bHunt && Raid[0].EnemyIds.Contains(FName(TEXT("Enemy_Bandit"))));
	}
	TArray<FDAPlightPlea> Healthy;
	Ask(EDAPlightCause::Famine, 0.9f, 0.9f, Healthy);
	TestTrue(TEXT("Above healthy nobody begs, whatever one pressure says"), Healthy.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightReliefTest, "DA.Livelihoods.Plight.ReliefEasesTheCause", DALivelihoodTests::Flags)
bool FDAPlightReliefTest::RunTest(const FString& Parameters)
{
	using namespace DAPlightTests;
	FDAPlightRules Rules;
	FDAVillagePlight State = Found(Rules);
	State.SickShare = 0.3f;
	State.Pressure[static_cast<int32>(EDAPlightCause::Sickness)] = 0.8f;
	State.WorksCondition = 0.2f;
	State.RaidHeat = 0.9f;
	FDAPlightMath::ApplyRelief(State, EDAPlightCause::Sickness, 0.5f, Rules);
	FDAPlightMath::ApplyRelief(State, EDAPlightCause::BrokenWorks, 1.f, Rules);
	FDAPlightMath::ApplyRelief(State, EDAPlightCause::Raiders, 1.f, Rules);
	TestTrue(TEXT("Remedies cure some of the sick"), State.SickShare < 0.3f && State.ImmuneShare > 0.f);
	TestTrue(TEXT("Sickness eases"), State.GetPressure(EDAPlightCause::Sickness) < 0.8f);
	TestTrue(TEXT("Timber mends the works"), State.WorksCondition > 0.2f);
	TestTrue(TEXT("A cull cools the raiders"), State.RaidHeat < 0.9f);
	FDAVillagePlight Half = Found(Rules), Full = Found(Rules);
	Half.Pressure[0] = Full.Pressure[0] = 0.8f;
	FDAPlightMath::ApplyRelief(Half, EDAPlightCause::Famine, 0.25f, Rules);
	FDAPlightMath::ApplyRelief(Full, EDAPlightCause::Famine, 1.f, Rules);
	TestTrue(TEXT("Bringing more of the need relieves more"), Full.Pressure[0] < Half.Pressure[0]);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightDeedTest, "DA.Livelihoods.Plight.DeedsWeighByManyThings", DALivelihoodTests::Flags)
bool FDAPlightDeedTest::RunTest(const FString& Parameters)
{
	FDAPlightStandingRules Rules;
	auto Value = [&Rules](FDAPlightDeedContext C) { return FDAPlightMath::DeedStanding(C, Rules); };
	FDAPlightDeedContext Help;
	Help.Deed = EDAPlightDeed::Relieved;
	Help.Severity = 0.8f;
	Help.ShareMet = 1.f;
	Help.TimeLeftShare = 0.8f;
	const float Base = Value(Help);
	TestTrue(TEXT("Helping earns standing"), Base > 0.f);

	FDAPlightDeedContext Part = Help;
	Part.ShareMet = 0.25f;
	TestTrue(TEXT("Half-helping earns less, but something"), Value(Part) > 0.f && Value(Part) < Base);
	FDAPlightDeedContext Late = Help;
	Late.TimeLeftShare = 0.f;
	TestTrue(TEXT("Help at the last moment counts less"), Value(Late) < Base);
	FDAPlightDeedContext Paid = Help;
	Paid.PayRatio = 1.5f;
	TestTrue(TEXT("Help sold at full price counts less than help given"), Value(Paid) < Base);
	FDAPlightDeedContext Again = Help;
	Again.PriorHelps = 6;
	TestTrue(TEXT("Each new kindness to the same village counts a little less"), Value(Again) < Base && Value(Again) > 0.f);
	FDAPlightDeedContext Mild = Help;
	Mild.Severity = 0.2f;
	TestTrue(TEXT("Helping in a crisis counts more than in a pinch"), Value(Mild) < Base);

	FDAPlightDeedContext Walked;
	Walked.Deed = EDAPlightDeed::Ignored;
	Walked.Severity = 0.9f;
	Walked.PresenceHours = 0.5f;
	TestTrue(TEXT("Passing through is not walking past"), Value(Walked) > -0.25f);
	Walked.PresenceHours = 30.f;
	TestTrue(TEXT("Staying while they begged is"), Value(Walked) < -1.f);

	FDAPlightDeedContext Dropped;
	Dropped.Deed = EDAPlightDeed::Abandoned;
	Dropped.Severity = 0.9f;
	TestTrue(TEXT("Dropping a plea costs more than walking past it"), Value(Dropped) < Value(Walked));

	FDAPlightDeedContext Gouge;
	Gouge.Deed = EDAPlightDeed::Profiteered;
	Gouge.Severity = 0.9f;
	Gouge.Units = 5;
	Gouge.Markup = 1.1f;
	TestTrue(TEXT("A fair-ish price is no sin"), Value(Gouge) > -0.25f);
	Gouge.Markup = 2.f;
	const float TwoTimes = Value(Gouge);
	Gouge.Markup = 3.5f;
	TestTrue(TEXT("The bigger the markup, the worse"), Value(Gouge) < TwoTimes && TwoTimes < 0.f);
	Gouge.Units = 500;
	TestTrue(TEXT("One sale costs at most the cap"), Value(Gouge) >= Rules.MaxLossPerSale - 1e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightLedgerTest, "DA.Livelihoods.Plight.StandingFadesAndSetsTheWelcome", DALivelihoodTests::Flags)
bool FDAPlightLedgerTest::RunTest(const FString& Parameters)
{
	FDAPlightStandingRules Rules;
	FDAPlightStandingLedger Ledger;
	const FName Player(TEXT("Player_A")), Village(TEXT("Region_A")), Other(TEXT("Region_B")), Faction(TEXT("Faction_EmberCrown"));
	Ledger.Add(Player, Village, Faction, 40.f, Rules);
	TestEqual(TEXT("The village remembers it all"), Ledger.GetVillage(Player, Village), 40.f);
	TestEqual(TEXT("Its faction a share"), Ledger.GetFaction(Player, Faction), 40.f * Rules.FactionShare, 1e-3f);
	TestEqual(TEXT("They trust the player"), Ledger.GetWelcome(Player, Village, Faction, Rules), EDAPlightWelcome::Trusted);
	TestTrue(TEXT("A village of the same faction that never met them leans warm"), Ledger.GetCombined(Player, Other, Faction, Rules) > 0.f);
	Ledger.Fade(Rules.HalfLifeDays, Rules);
	TestEqual(TEXT("Half forgotten after the half-life"), Ledger.GetVillage(Player, Village), 20.f, 0.05f);
	Ledger.Add(Player, Village, Faction, -200.f, Rules);
	TestEqual(TEXT("Never past the floor"), Ledger.GetVillage(Player, Village), -100.f);
	TestEqual(TEXT("A hated player is shunned"), Ledger.GetWelcome(Player, Village, Faction, Rules), EDAPlightWelcome::Shunned);
	TestEqual(TEXT("Strangers are neutral"), Ledger.GetWelcome(TEXT("Player_B"), Village, Faction, Rules), EDAPlightWelcome::Neutral);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightGossipTest, "DA.Livelihoods.Plight.WordTravelsAndFades", DALivelihoodTests::Flags)
bool FDAPlightGossipTest::RunTest(const FString& Parameters)
{
	using namespace DAPlightTests;
	FDAPlightGossipRules Rules;
	TArray<FDAPlightPlace> Places;
	auto Place = [&Places](const TCHAR* Where, const TCHAR* Faction, double Km)
	{
		FDAPlightPlace& P = Places.AddDefaulted_GetRef();
		P.Region = Where;
		P.Faction = Faction;
		P.Centre = FVector(Km * 100000.0, 0.0, 0.0);
	};
	Place(TEXT("Home"), TEXT("F1"), 0.0);
	Place(TEXT("Near"), TEXT("F1"), 1.0);
	Place(TEXT("NearOther"), TEXT("F2"), 1.0);
	Place(TEXT("Far"), TEXT("F1"), 6.0);
	TArray<FDAPlightStory> Stories;
	FDAPlightStory& Story = Stories.AddDefaulted_GetRef();
	Story.Player = TEXT("Player_A");
	Story.OriginRegion = TEXT("Home");
	Story.OriginFaction = TEXT("F1");
	Story.Standing = 10.f;
	Story.Reached.Add(TEXT("Home"));

	TArray<FDAPlightEcho> Echoes;
	FDAPlightGossip::Advance(Stories, Places, 0.25 * Day, Rules, Echoes);
	TestTrue(TEXT("Nobody hears it before it could travel"), Echoes.IsEmpty());
	FDAPlightGossip::Advance(Stories, Places, 1.0 * Day, Rules, Echoes);
	float NearStrength = 0.f, OtherStrength = 0.f;
	for (const FDAPlightEcho& Echo : Echoes)
	{
		NearStrength = Echo.Region == TEXT("Near") ? Echo.Strength : NearStrength;
		OtherStrength = Echo.Region == TEXT("NearOther") ? Echo.Strength : OtherStrength;
		TestFalse(TEXT("The far village hasn't heard yet"), Echo.Region == TEXT("Far"));
	}
	TestTrue(TEXT("The near village hears it after a day"), NearStrength > 0.f);
	TestTrue(TEXT("Another faction's village hears it weaker"), OtherStrength < NearStrength);
	FDAPlightGossip::Advance(Stories, Places, 1.5 * Day, Rules, Echoes);
	TestTrue(TEXT("Nobody hears the same story twice"), !Echoes.ContainsByPredicate([](const FDAPlightEcho& E) { return E.Region == TEXT("Near"); }));
	FDAPlightGossip::Advance(Stories, Places, 5.0 * Day, Rules, Echoes);
	const FDAPlightEcho* Far = Echoes.FindByPredicate([](const FDAPlightEcho& E) { return E.Region == TEXT("Far"); });
	if (TestNotNull(TEXT("The far village hears it in the end"), Far))
	{
		TestTrue(TEXT("Weaker for the distance and the days"), Far->Strength < NearStrength);
	}
	FDAPlightGossip::Advance(Stories, Places, 6.0 * Day, Rules, Echoes);
	TestTrue(TEXT("Once everyone has heard, the story is done"), Stories.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightDeterminismTest, "DA.Livelihoods.Plight.SameWorldSameStory", DALivelihoodTests::Flags)
bool FDAPlightDeterminismTest::RunTest(const FString& Parameters)
{
	using namespace DAPlightTests;
	FDAPlightRules Rules;
	FDAPlightInputs In = Calm(14);
	In.Soldiers = 0;
	In.IsolationKm = 2.5f;
	In.SeasonIndex = 3;
	FDAVillagePlight A = Found(Rules), B = Found(Rules);
	Run(A, In, Rules, 90);
	Run(B, In, Rules, 90);
	bool bSame = A.Wellbeing == B.Wellbeing && A.SickShare == B.SickShare && A.RaidHeat == B.RaidHeat && A.Episodes == B.Episodes;
	for (int32 Index = 0; Index < DAPlightCauseCount; ++Index)
	{
		bSame &= A.Pressure[Index] == B.Pressure[Index];
	}
	TestTrue(TEXT("Two runs end the same"), bSame);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPlightSavingTest, "DA.Livelihoods.Plight.SavesAndRefusesDamage", DALivelihoodTests::Flags)
bool FDAPlightSavingTest::RunTest(const FString& Parameters)
{
	using namespace DAPlightTests;
	FDAPlightRules Rules;
	FDAPlightSaveState State;
	FDAVillagePlight& Plight = State.Plights.Add_GetRef(Found(Rules));
	FDAPlightInputs Hungry = Calm();
	Starve(Hungry);
	Run(Plight, Hungry, Rules, 8);
	State.Standing.Add(TEXT("Player_A"), TEXT("Region_Test"), TEXT("Faction_EmberCrown"), 12.f, Rules.Standing);
	State.Standing.NoteHelp(TEXT("Player_A"), TEXT("Region_Test"));
	FDAPlightStory& Story = State.Stories.AddDefaulted_GetRef();
	Story.FactId = 9;
	Story.Player = TEXT("Player_A");
	Story.Person = FDAPersonRef::FromPlayer(3);
	Story.OriginRegion = TEXT("Region_Test");
	Story.Deed = EDAPlightDeed::Relieved;
	Story.Standing = 12.f;
	Story.Severity = 0.5f;
	Story.Reached.Add(TEXT("Region_Test"));
	TArray<FDAPlightPlea> Pleas;
	FDAPlightMath::BuildPleas(Plight, 10, TEXT("Item_Bread"), Rules, [](FName) { return true; }, Pleas);
	if (!TestTrue(TEXT("The starving village has pleas to save"), !Pleas.IsEmpty()))
	{
		return false;
	}
	FDAPlightPleaRecord& Record = State.Pleas.AddDefaulted_GetRef();
	Record.QuestId = 41;
	Record.Plea = Pleas[0];
	Record.Giver = FDANpcId(5);
	Record.PostedSimTime = 10.0;
	Record.ExpiresSimTime = 1000.0;
	Record.TakenBy.Add(TEXT("Player_A"));
	FDAPlightPresence& Presence = State.Presence.AddDefaulted_GetRef();
	Presence.Region = TEXT("Region_Test");
	Presence.Player = TEXT("Player_B");
	Presence.Hours = 6.f;
	Presence.WorstSeverity = 0.6f;
	FDAPlightFairPrice& Price = State.FairPrices.AddDefaulted_GetRef();
	Price.Region = TEXT("Region_Test");
	Price.ItemId = TEXT("Item_Bread");
	Price.Price = 4.5;
	State.LastDaySimTime = 8 * Day;
	State.FoodCarriedOff = 17;

	TArray<uint8> Data;
	DAPlightPersistence::Write(State, Data);
	FDAPlightSaveState Loaded;
	FString Error;
	if (!TestTrue(*FString::Printf(TEXT("Reads back (%s)"), *Error), DAPlightPersistence::Read(DAPlightPersistence::SectionVersion, Data, Loaded, Error)))
	{
		return false;
	}
	TArray<uint8> Again;
	DAPlightPersistence::Write(Loaded, Again);
	TestTrue(TEXT("Writes the same bytes again"), Again == Data);
	TestEqual(TEXT("The settlement came back"), Loaded.Plights.Num(), 1);
	TestEqual(TEXT("Its wellbeing"), Loaded.Plights.Num() == 1 ? Loaded.Plights[0].Wellbeing : -1.f, Plight.Wellbeing);
	TestEqual(TEXT("Standing"), Loaded.Standing.GetVillage(TEXT("Player_A"), TEXT("Region_Test")), 12.f);
	TestEqual(TEXT("Helps"), Loaded.Standing.GetHelps(TEXT("Player_A"), TEXT("Region_Test")), 1);
	TestEqual(TEXT("The open plea"), Loaded.Pleas.Num() == 1 ? Loaded.Pleas[0].QuestId : int64(0), int64(41));
	TestEqual(TEXT("Food carried off"), Loaded.FoodCarriedOff, int64(17));

	FDAPlightSaveState Untouched;
	Untouched.FoodCarriedOff = 3;
	TArray<uint8> Cut = Data;
	Cut.SetNum(Data.Num() / 2);
	TestFalse(TEXT("A cut section is refused"), DAPlightPersistence::Read(DAPlightPersistence::SectionVersion, Cut, Untouched, Error));
	TestFalse(TEXT("Another version is refused"), DAPlightPersistence::Read(DAPlightPersistence::SectionVersion + 1, Data, Untouched, Error));
	TestEqual(TEXT("And leaves what it had"), Untouched.FoodCarriedOff, int64(3));
	FDAPlightSaveState Broken = State;
	Broken.Plights[0].Wellbeing = 3.f;
	TArray<uint8> Bad;
	DAPlightPersistence::Write(Broken, Bad);
	TestFalse(TEXT("A wellbeing out of range is refused"), DAPlightPersistence::Read(DAPlightPersistence::SectionVersion, Bad, Untouched, Error));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
