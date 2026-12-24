// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for picking purses as a contest of many factors: skills, approach, gear, light, weather, crowd, and the
// mark's watchfulness, state and beliefs. Pure rules with fixed rolls, so every result is repeatable. No world needed.
// Run: Automation RunTests DA.Simulation.Pickpocket
//
// Everything is qualified with DAPickpocketTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAPickpocket.h"
#include "Items/DAWeaponTypes.h"

#include <limits>

namespace DAPickpocketTests
{
	constexpr EAutomationTestFlags PickpocketTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** An ordinary try: a journeyman thief at arm's length beside an idle villager, at dusk, with a few people about. */
	FDAPickpocketContext Ordinary()
	{
		FDAPickpocketContext C;
		C.PickpocketLevel = 40;
		C.AcrobaticsLevel = 20;
		C.HagglingLevel = 10;
		C.FacingCos = 0.f;
		C.Distance = 70.f;
		C.Bystanders = 3;
		C.Light = 0.5f;
		C.Coins = 200;
		return C;
	}

	float Clean(const FDAPickpocketContext& C, const FDAPickpocketRules& R = FDAPickpocketRules())
	{
		return FDAPickpocket::Judge(C, R).CleanChance;
	}

	float Caught(const FDAPickpocketContext& C, const FDAPickpocketRules& R = FDAPickpocketRules())
	{
		return FDAPickpocket::Judge(C, R).CaughtChance;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPickpocketSkillTest, "DA.Simulation.Pickpocket.SkillTurnsTheOdds", DAPickpocketTests::PickpocketTestFlags)
bool FDAPickpocketSkillTest::RunTest(const FString& Parameters)
{
	FDAPickpocketContext Novice = DAPickpocketTests::Ordinary();
	Novice.PickpocketLevel = 1;
	FDAPickpocketContext Master = DAPickpocketTests::Ordinary();
	Master.PickpocketLevel = 100;
	const FDAPickpocketOdds N = FDAPickpocket::Judge(Novice, FDAPickpocketRules());
	const FDAPickpocketOdds M = FDAPickpocket::Judge(Master, FDAPickpocketRules());
	TestTrue(TEXT("A master lifts cleanly more often"), M.CleanChance > N.CleanChance + 0.3f);
	TestTrue(TEXT("A master is caught less"), M.CaughtChance < N.CaughtChance);
	TestTrue(TEXT("A master takes a bigger share"), M.Share > N.Share);
	TestTrue(TEXT("A master's hand holds more coins"), M.MaxCoins > N.MaxCoins);
	for (const FDAPickpocketOdds* Odds : {&N, &M})
	{
		TestTrue(TEXT("Chances add up to one"), FMath::IsNearlyEqual(Odds->CleanChance + Odds->CaughtChance + Odds->FumbleChance, 1.f, 1e-4f));
		TestTrue(TEXT("Never certain to get away"), Odds->CaughtChance >= FDAPickpocketRules().MinCaught - 1e-6f);
	}
	TestTrue(TEXT("Same mark, same challenge for anyone"), FMath::IsNearlyEqual(N.Challenge, M.Challenge, 0.01f));

	// Smooth: each level moves the odds a little, never a jump, and always the right way.
	float Previous = -1.f;
	float BiggestStep = 0.f;
	for (int32 Level = 1; Level <= 100; ++Level)
	{
		FDAPickpocketContext C = DAPickpocketTests::Ordinary();
		C.PickpocketLevel = Level;
		const float Chance = DAPickpocketTests::Clean(C);
		if (Previous >= 0.f)
		{
			TestTrue(FString::Printf(TEXT("Level %d is no worse than %d"), Level, Level - 1), Chance >= Previous);
			BiggestStep = FMath::Max(BiggestStep, Chance - Previous);
		}
		Previous = Chance;
	}
	TestTrue(TEXT("No level is a cliff"), BiggestStep < 0.03f);

	// Other skills help too: light feet, and patter when the mark is looking at you.
	FDAPickpocketContext Nimble = DAPickpocketTests::Ordinary();
	Nimble.AcrobaticsLevel = 100;
	TestTrue(TEXT("Acrobatics helps"), DAPickpocketTests::Clean(Nimble) > DAPickpocketTests::Clean(DAPickpocketTests::Ordinary()));
	FDAPickpocketContext FrontQuiet = DAPickpocketTests::Ordinary();
	FrontQuiet.FacingCos = 1.f;
	FrontQuiet.HagglingLevel = 1;
	FDAPickpocketContext FrontTalker = FrontQuiet;
	FrontTalker.HagglingLevel = 100;
	FDAPickpocketContext BehindTalker = FrontTalker;
	BehindTalker.FacingCos = -1.f;
	FDAPickpocketContext BehindQuiet = FrontQuiet;
	BehindQuiet.FacingCos = -1.f;
	TestTrue(TEXT("Patter helps face to face"), DAPickpocketTests::Clean(FrontTalker) > DAPickpocketTests::Clean(FrontQuiet));
	TestTrue(TEXT("Patter is no use from behind"), FMath::IsNearlyEqual(DAPickpocketTests::Clean(BehindTalker), DAPickpocketTests::Clean(BehindQuiet), 1e-5f));
	FDAPickpocketContext OldLag = DAPickpocketTests::Ordinary();
	OldLag.UnderworldStanding = 20.f;
	TestTrue(TEXT("Tricks learned from the underworld help"), DAPickpocketTests::Clean(OldLag) > DAPickpocketTests::Clean(DAPickpocketTests::Ordinary()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPickpocketSceneTest, "DA.Simulation.Pickpocket.ApproachGearAndSceneMatter", DAPickpocketTests::PickpocketTestFlags)
bool FDAPickpocketSceneTest::RunTest(const FString& Parameters)
{
	const FDAPickpocketContext Base = DAPickpocketTests::Ordinary();
	const float BaseClean = DAPickpocketTests::Clean(Base);
	const float BaseCaught = DAPickpocketTests::Caught(Base);

	auto Better = [this, BaseClean](const TCHAR* What, const FDAPickpocketContext& C) { TestTrue(What, DAPickpocketTests::Clean(C) > BaseClean); };
	auto Worse = [this, BaseCaught](const TCHAR* What, const FDAPickpocketContext& C) { TestTrue(What, DAPickpocketTests::Caught(C) > BaseCaught); };

	FDAPickpocketContext C = Base; C.FacingCos = -1.f; Better(TEXT("From behind"), C);
	C = Base; C.FacingCos = 1.f; Worse(TEXT("Face to face"), C);
	C = Base; C.Distance = 200.f; Worse(TEXT("A long reach"), C);
	C = Base; C.ThiefSpeed = 500.f; Worse(TEXT("Running up"), C);
	C = Base; C.MarkSpeed = 150.f; Better(TEXT("Jostling a walker"), C);
	C = Base; C.Bystanders = 15; Better(TEXT("A crowd to hide in"), C);
	C = Base; C.bMarketDay = true; Better(TEXT("Market day"), C);
	C = Base; C.Watchers = 2; Worse(TEXT("Soldiers watching"), C);
	C = Base; C.Light = 0.f; Better(TEXT("Darkness"), C);
	C = Base; C.Light = 1.f; Worse(TEXT("Broad daylight"), C);
	C = Base; C.Weather = EDAWeatherState::Fog; Better(TEXT("Fog"), C);
	C = Base; C.Weather = EDAWeatherState::Clear; C.NextWeather = EDAWeatherState::Storm; C.WeatherBlend = 0.5f; Better(TEXT("A storm rolling in"), C);
	C = Base; C.bWeaponOut = true; Worse(TEXT("A blade in hand"), C);
	C = Base; C.CarriedWeight = 120.f; Worse(TEXT("A heavy pack"), C);

	const FDAPickpocketRules Rules;
	const EDAArmourClass Plate[] = {EDAArmourClass::Plate, EDAArmourClass::Plate};
	const EDAArmourClass Mail[] = {EDAArmourClass::Mail};
	const EDAArmourClass Leather[] = {EDAArmourClass::Leather, EDAArmourClass::Cloth};
	const float PlateNoise = FDAPickpocket::GearNoise(MakeArrayView(Plate), Rules);
	const float MailNoise = FDAPickpocket::GearNoise(MakeArrayView(Mail), Rules);
	const float LeatherNoise = FDAPickpocket::GearNoise(MakeArrayView(Leather), Rules);
	TestEqual(TEXT("Nothing worn: silent"), FDAPickpocket::GearNoise(TConstArrayView<EDAArmourClass>(), Rules), 0.f);
	TestTrue(TEXT("Plate is louder than mail, mail than leather"), PlateNoise > MailNoise && MailNoise > LeatherNoise && LeatherNoise > 0.f);
	TestTrue(TEXT("Noise tops out"), PlateNoise <= 1.f);
	C = Base; C.GearNoise = PlateNoise; Worse(TEXT("Clanking plate"), C);

	// Light: day is bright, a moonless night outside town is dark, lamps and the moon help a little.
	TestEqual(TEXT("Full day"), FDAPickpocket::SceneLight(1.f, 0.f, -10.f, false, Rules), 1.f);
	TestEqual(TEXT("Moonless night in the wilds"), FDAPickpocket::SceneLight(0.f, 0.f, -10.f, false, Rules), 0.f);
	TestTrue(TEXT("Town lamps"), FMath::IsNearlyEqual(FDAPickpocket::SceneLight(0.f, 0.f, -10.f, true, Rules), Rules.TownNightLight));
	TestTrue(TEXT("A full moon high up"), FMath::IsNearlyEqual(FDAPickpocket::SceneLight(0.f, 1.f, 60.f, false, Rules), Rules.FullMoonLight));
	TestTrue(TEXT("A full moon below the horizon lights nothing"), FDAPickpocket::SceneLight(0.f, 1.f, -5.f, false, Rules) == 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPickpocketMarkTest, "DA.Simulation.Pickpocket.TheMarksStateAndBeliefsMatter", DAPickpocketTests::PickpocketTestFlags)
bool FDAPickpocketMarkTest::RunTest(const FString& Parameters)
{
	const FDAPickpocketContext Base = DAPickpocketTests::Ordinary();
	const float BaseClean = DAPickpocketTests::Clean(Base);

	auto Easier = [this, BaseClean](const TCHAR* What, const FDAPickpocketContext& C) { TestTrue(What, DAPickpocketTests::Clean(C) > BaseClean); };
	auto Harder = [this, BaseClean](const TCHAR* What, const FDAPickpocketContext& C) { TestTrue(What, DAPickpocketTests::Clean(C) < BaseClean); };

	FDAPickpocketContext C = Base; C.Vigilance = 0.8f; Harder(TEXT("A soldier"), C);
	C = Base; C.Vigilance = -0.3f; Easier(TEXT("A dreamy labourer"), C);
	C = Base; C.bShopkeeper = true; Harder(TEXT("A shopkeeper"), C);
	C = Base; C.Standing = EDANpcStanding::Master; Harder(TEXT("A master of their trade"), C);
	C = Base; C.Coins = 5000; Harder(TEXT("A fat purse is guarded"), C);
	C = Base; C.Action = EDANpcAction::Resting; Easier(TEXT("Dozing at home"), C);
	C = Base; C.Action = EDANpcAction::Working; Easier(TEXT("Busy at work"), C);
	C = Base; C.Needs.Rest = 0.f; Easier(TEXT("Worn out"), C);
	C = Base; C.Needs.Hunger = 0.f; Easier(TEXT("Thinking of food"), C);
	C = Base; C.Needs.Safety = 0.f; Harder(TEXT("Frightened and jumpy"), C);
	C = Base; C.bGrieving = true; Easier(TEXT("Grieving"), C);
	C = Base; C.Drunkenness = 1.f; Easier(TEXT("Drunk"), C);
	C = Base; C.bBelievesThief = true; Harder(TEXT("Knows you for a thief"), C);
	C = Base; C.bBelievesViolent = true; Harder(TEXT("Knows you for a brute"), C);
	C = Base; C.bBelievesServedTime = true; Harder(TEXT("Heard you were locked up"), C);
	C = Base; C.bHarmedSelfOrKin = true; Harder(TEXT("You hurt their family"), C);
	C = Base; C.OpinionScore = 2.f; Easier(TEXT("A friend lets their guard down"), C);
	C = Base; C.OpinionScore = -2.f; Harder(TEXT("Someone who dislikes you watches you"), C);
	C = Base; C.Infamy = EDAInfamyTier::Notorious; Harder(TEXT("A face from the posters"), C);
	C = Base; C.KnownThefts = 6; Harder(TEXT("A known record"), C);
	C = Base; C.MarkWariness = 1.f; Harder(TEXT("Tried a moment ago"), C);
	C = Base; C.ThiefHeat = 2.f; Harder(TEXT("The square is talking about you"), C);

	// A harder mark is a bigger challenge, so it teaches more.
	C = Base; C.Vigilance = 0.8f; C.bBelievesThief = true;
	TestTrue(TEXT("A hard mark is a bigger challenge"),
		FDAPickpocket::Judge(C, FDAPickpocketRules()).Challenge > FDAPickpocket::Judge(Base, FDAPickpocketRules()).Challenge);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPickpocketResolveTest, "DA.Simulation.Pickpocket.RollsResolveTheSameWayEveryTime", DAPickpocketTests::PickpocketTestFlags)
bool FDAPickpocketResolveTest::RunTest(const FString& Parameters)
{
	const FDAPickpocketRules Rules;
	FDAPickpocketContext C = DAPickpocketTests::Ordinary();
	const FDAPickpocketOdds Odds = FDAPickpocket::Judge(C, Rules);
	TestTrue(TEXT("This try can go any of three ways"), Odds.CleanChance > 0.f && Odds.FumbleChance > 0.f && Odds.CaughtChance > 0.f);

	const FDAPickpocketOutcome Low = FDAPickpocket::Resolve(C, 0.f, Rules);
	TestTrue(TEXT("Lowest roll: clean"), Low.Result == EDAPickpocketResult::Clean);
	TestTrue(TEXT("Takes coins, within the purse and the hand"), Low.Taken >= 1 && Low.Taken <= C.Coins && Low.Taken <= Odds.MaxCoins);
	TestEqual(TEXT("A clean lift teaches fully"), Low.LearnWeight, 1.f);
	TestEqual(TEXT("Same roll, same coins"), FDAPickpocket::Resolve(C, 0.f, Rules).Taken, Low.Taken);

	const FDAPickpocketOutcome Mid = FDAPickpocket::Resolve(C, Odds.CleanChance + Odds.FumbleChance * 0.5f, Rules);
	TestTrue(TEXT("Between the curves: a fumble, nothing taken"), Mid.Result == EDAPickpocketResult::Fumbled && Mid.Taken == 0);
	TestEqual(TEXT("A fumble teaches some"), Mid.LearnWeight, Rules.FumbleTeaches);

	const FDAPickpocketOutcome High = FDAPickpocket::Resolve(C, 1.f, Rules);
	TestTrue(TEXT("Highest roll: caught, nothing taken"), High.IsCaught() && High.Taken == 0);
	TestEqual(TEXT("Being caught teaches too"), High.LearnWeight, Rules.CaughtTeaches);
	TestTrue(TEXT("A broken roll counts as caught"), FDAPickpocket::Resolve(C, std::numeric_limits<float>::quiet_NaN(), Rules).IsCaught());

	FDAPickpocketContext Empty = C;
	Empty.Coins = 0;
	TestTrue(TEXT("Nothing to take: never a clean lift"), FDAPickpocket::Resolve(Empty, 0.f, Rules).Result != EDAPickpocketResult::Clean);

	FDAPickpocketContext Poor = C;
	Poor.Coins = 1;
	TestEqual(TEXT("One coin is one coin"), FDAPickpocket::Resolve(Poor, 0.f, Rules).Taken, static_cast<int64>(1));

	FDAPickpocketContext Rich = C;
	Rich.Coins = 100000;
	Rich.PickpocketLevel = 1;
	TestEqual(TEXT("A novice's hand holds only so much"), FDAPickpocket::Resolve(Rich, 0.f, Rules).Taken, static_cast<int64>(Rules.NoviceMaxCoins));

	// Tuning moves the odds without code: a steeper, stricter curve makes the same try riskier.
	FDAPickpocketRules Strict = Rules;
	Strict.CleanMidpoint = 2.f;
	Strict.CaughtMidpoint = 1.f;
	TestTrue(TEXT("Stricter curves, riskier try"), FDAPickpocket::Judge(C, Strict).CaughtChance > Odds.CaughtChance);
	FDAPickpocketRules Backwards = Rules;
	Backwards.CaughtMidpoint = 5.f;
	const FDAPickpocketOdds Fixed = FDAPickpocket::Judge(C, Backwards);
	TestTrue(TEXT("A caught midpoint above the clean one is kept below it"), Fixed.CleanChance + Fixed.CaughtChance <= 1.f + 1e-5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPickpocketWarinessTest, "DA.Simulation.Pickpocket.WarinessFadesWithTime", DAPickpocketTests::PickpocketTestFlags)
bool FDAPickpocketWarinessTest::RunTest(const FString& Parameters)
{
	const FDAPickpocketRules Rules;
	FDAPickpocketWariness Wary;
	Wary.Add(100.0, FDAPickpocket::WarinessFrom(EDAPickpocketResult::Caught, Rules), 300.f);
	TestTrue(TEXT("Fresh"), FMath::IsNearlyEqual(Wary.ValueAt(100.0, 300.f), 1.f));
	TestTrue(TEXT("Half after one half-life"), FMath::IsNearlyEqual(Wary.ValueAt(400.0, 300.f), 0.5f, 1e-4f));
	TestTrue(TEXT("Nearly gone in an hour"), Wary.ValueAt(3700.0, 300.f) < 0.01f);
	Wary.Add(400.0, 1.f, 300.f);
	TestTrue(TEXT("Tries stack"), FMath::IsNearlyEqual(Wary.ValueAt(400.0, 300.f), 1.5f, 1e-4f));
	TestTrue(TEXT("A caught hand leaves more wariness than a clean lift"),
		FDAPickpocket::WarinessFrom(EDAPickpocketResult::Caught, Rules) > FDAPickpocket::WarinessFrom(EDAPickpocketResult::Clean, Rules));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
