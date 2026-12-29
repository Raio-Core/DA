// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Renown as pure rules: attitudes, prices, titles, amnesty, hidden crimes and saving. No world, no actors.
// Run: Automation RunTests DA.Livelihoods.Renown

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/DataValidation.h"
#include "Renown/DARenownSettings.h"
#include "Renown/DARenownTypes.h"

namespace DARenownTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	const FName Hearth(TEXT("Faction_EmberCrown"));
	const FName Clans(TEXT("Faction_Wyrdkin"));
	const FName Player(TEXT("Steam_1"));

	FDAHiddenCrime Crime(int64 FactId, float Seconds)
	{
		FDAHiddenCrime C;
		C.Killer = Player;
		C.Faction = Hearth;
		C.Region = TEXT("Region_Test");
		C.FactId = FactId;
		C.KillerPersonId = 7;
		C.SecondsLeft = Seconds;
		return C;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDARenownReactionTest, "DA.Livelihoods.Renown.CutoffsAndPrices", DARenownTests::Flags)
bool FDARenownReactionTest::RunTest(const FString& Parameters)
{
	FDARenownReaction R;
	R.FriendlyAt = 25.f;
	R.HostileAt = -50.f;
	R.FriendlyDiscountPercent = 5;
	R.BestDiscountPercent = 15;
	R.WorstSurchargePercent = 25;
	TestTrue(TEXT("Nobody yet"), FDARenownLogic::GetAttitude(0.f, R) == EDARenownAttitude::Neutral);
	TestTrue(TEXT("Just short of friendly"), FDARenownLogic::GetAttitude(24.9f, R) == EDARenownAttitude::Neutral);
	TestTrue(TEXT("Friendly at the cutoff"), FDARenownLogic::GetAttitude(25.f, R) == EDARenownAttitude::Friendly);
	TestTrue(TEXT("Just short of hostile"), FDARenownLogic::GetAttitude(-49.9f, R) == EDARenownAttitude::Neutral);
	TestTrue(TEXT("Hostile at the cutoff"), FDARenownLogic::GetAttitude(-50.f, R) == EDARenownAttitude::Hostile);

	TestEqual(TEXT("A stranger pays the plain price"), FDARenownLogic::ShopPercent(0.f, R), 0);
	TestEqual(TEXT("Liked but no friend"), FDARenownLogic::ShopPercent(20.f, R), 0);
	TestEqual(TEXT("A new friend"), FDARenownLogic::ShopPercent(25.f, R), 5);
	TestEqual(TEXT("A champion"), FDARenownLogic::ShopPercent(100.f, R), 15);
	TestEqual(TEXT("Best discount already reached"), FDARenownLogic::ShopPercent(400.f, R), 15);
	TestEqual(TEXT("Halfway to hostile"), FDARenownLogic::ShopPercent(-20.f, R), -10);
	TestEqual(TEXT("Hostile"), FDARenownLogic::ShopPercent(-50.f, R), -25);
	TestEqual(TEXT("No worse than the worst"), FDARenownLogic::ShopPercent(-100.f, R), -25);

	// Cutoffs a designer set to 0 must not make strangers friends or enemies.
	R.FriendlyAt = 0.f;
	R.HostileAt = 0.f;
	TestTrue(TEXT("A stranger stays neutral"), FDARenownLogic::GetAttitude(0.f, R) == EDARenownAttitude::Neutral);
	TestEqual(TEXT("...at the plain price"), FDARenownLogic::ShopPercent(0.f, R), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDARenownNoCeilingTest, "DA.Livelihoods.Renown.NoCeiling", DARenownTests::Flags)
bool FDARenownNoCeilingTest::RunTest(const FString& Parameters)
{
	FDAEndlessScoreCurve C;
	C.FullGainUpTo = 100.f;
	C.HalfGainAfter = 100.f;
	TestEqual(TEXT("In full up to 100"), C.Apply(60.f, 40.f), 100.f, 0.001f);
	TestEqual(TEXT("150 points past 100 are worth 100"), C.Apply(100.f, 150.f), 200.f, 0.01f);
	TestEqual(TEXT("Across the line"), C.Apply(50.f, 200.f), 200.f, 0.01f);
	TestEqual(TEXT("The same downwards"), C.Apply(-50.f, -200.f), -200.f, 0.01f);
	TestEqual(TEXT("At 200 a point is worth about half"), C.Apply(200.f, 1.f), 200.5f, 0.01f);
	TestEqual(TEXT("Falling back counts in full"), C.Apply(200.f, -30.f), 170.f, 0.001f);
	TestEqual(TEXT("From one side to far on the other"), C.Apply(200.f, -450.f), -200.f, 0.01f);
	TestEqual(TEXT("No points, no change"), C.Apply(321.f, 0.f), 321.f);

	float Steps = 0.f;
	for (int32 I = 0; I < 250; ++I)
	{
		Steps = C.Apply(Steps, 1.f);
	}
	TestEqual(TEXT("Small steps end where one big one does"), Steps, 200.f, 0.05f);
	TestTrue(TEXT("Still rising far up"), C.Apply(5000.f, 4.f) > 5000.f);

	// Values a designer should not enter must still be safe.
	C.FullGainUpTo = -5.f;
	C.HalfGainAfter = 0.f;
	const float Odd = C.Apply(0.f, 10.f);
	TestTrue(TEXT("Bad tuning still gives a sane gain"), FMath::IsFinite(Odd) && Odd > 0.f && Odd <= 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDARenownTitleTest, "DA.Livelihoods.Renown.Titles", DARenownTests::Flags)
bool FDARenownTitleTest::RunTest(const FString& Parameters)
{
	using namespace DARenownTests;
	TArray<FDARenownTitle> Titles;
	Titles.Emplace(NAME_None, 30.f, FText::FromString(TEXT("Friend")));
	Titles.Emplace(NAME_None, 75.f, FText::FromString(TEXT("Champion")));
	Titles.Emplace(NAME_None, -50.f, FText::FromString(TEXT("Outlaw")));
	Titles.Emplace(Hearth, 75.f, FText::FromString(TEXT("Shield")));
	auto TitleAt = [&Titles](FName Faction, float Renown)
	{
		const FDARenownTitle* Title = FDARenownLogic::PickTitle(Titles, Faction, Renown);
		return Title ? Title->Title.ToString() : FString();
	};
	TestEqual(TEXT("Not known"), TitleAt(Hearth, 10.f), FString());
	TestEqual(TEXT("First gate"), TitleAt(Hearth, 30.f), FString(TEXT("Friend")));
	TestEqual(TEXT("A power's own title before the general one"), TitleAt(Hearth, 80.f), FString(TEXT("Shield")));
	TestEqual(TEXT("Other powers give the general one"), TitleAt(Clans, 80.f), FString(TEXT("Champion")));
	TestEqual(TEXT("A bad name"), TitleAt(Clans, -60.f), FString(TEXT("Outlaw")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDARenownAmnestyTest, "DA.Livelihoods.Renown.Amnesty", DARenownTests::Flags)
bool FDARenownAmnestyTest::RunTest(const FString& Parameters)
{
	FDAAmnestyRules A;
	A.BaseCoins = 50;
	A.CoinsPerRenownBelowZero = 4.f;
	A.CoinsPerInfamy = 1.f;
	A.ClearOfHostile = 10.f;
	TestEqual(TEXT("Nothing to forgive"), FDARenownLogic::AmnestyCost(20.f, 0.f, A), int64(0));
	TestEqual(TEXT("Renown only"), FDARenownLogic::AmnestyCost(-60.f, 0.f, A), int64(290));
	TestEqual(TEXT("Infamy only"), FDARenownLogic::AmnestyCost(20.f, 100.f, A), int64(150));
	TestEqual(TEXT("Both"), FDARenownLogic::AmnestyCost(-60.f, 100.f, A), int64(390));
	TestEqual(TEXT("A worse name than -100 costs more"), FDARenownLogic::AmnestyCost(-300.f, 0.f, A), int64(1250));

	const FDARenownReaction R;
	TestEqual(TEXT("From the bottom: clear of hostile"), FDARenownLogic::RenownAfterAmnesty(-100.f, 10.f, R, A), R.HostileAt + 10.f, 0.001f);
	TestEqual(TEXT("A small debt is lifted by the gain"), FDARenownLogic::RenownAfterAmnesty(-30.f, 10.f, R, A), -20.f, 0.001f);
	TestEqual(TEXT("Never past 0"), FDARenownLogic::RenownAfterAmnesty(-4.f, 10.f, R, A), 0.f, 0.001f);
	TestEqual(TEXT("A good name is not for sale"), FDARenownLogic::RenownAfterAmnesty(40.f, 10.f, R, A), 40.f, 0.001f);
	TestTrue(TEXT("Paying ends hostility"), FDARenownLogic::GetAttitude(FDARenownLogic::RenownAfterAmnesty(-100.f, 0.f, R, A), R) == EDARenownAttitude::Neutral);

	A.bEnabled = false;
	TestEqual(TEXT("Off: no price"), FDARenownLogic::AmnestyCost(-60.f, 100.f, A), int64(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDARenownHiddenCrimeTest, "DA.Livelihoods.Renown.HiddenCrimes", DARenownTests::Flags)
bool FDARenownHiddenCrimeTest::RunTest(const FString& Parameters)
{
	using namespace DARenownTests;
	FDARenownLedger Ledger;
	Ledger.AddHiddenCrime(Crime(1, 100.f), 10);
	Ledger.AddHiddenCrime(Crime(2, 20.f), 10);
	Ledger.AddHiddenCrime(Crime(3, 100.f), 10);

	TArray<FDAHiddenCrime> Known;
	Ledger.StepHiddenCrimes(30.f, [](const FDAHiddenCrime& C) { return C.FactId == 3; }, Known);
	TestTrue(TEXT("Word of one got out"), Known.Num() == 1 && Known[0].FactId == 3);
	TestTrue(TEXT("One went cold and one still waits"), Ledger.HiddenCrimes.Num() == 1 && Ledger.HiddenCrimes[0].FactId == 1);

	Known.Reset();
	Ledger.StepHiddenCrimes(1000.f, [](const FDAHiddenCrime&) { return false; }, Known);
	TestTrue(TEXT("Nobody ever told: nothing happens"), Known.IsEmpty() && Ledger.HiddenCrimes.IsEmpty());

	for (int64 Id = 1; Id <= 5; ++Id)
	{
		Ledger.AddHiddenCrime(Crime(Id, 100.f), 3);
	}
	TestTrue(TEXT("Capped, oldest dropped"), Ledger.HiddenCrimes.Num() == 3 && Ledger.HiddenCrimes[0].FactId == 3);

	Ledger.AddMorality(Player, -300.f);
	TestTrue(TEXT("Morality has no floor, only shrinking losses"), Ledger.GetMorality(Player) < -100.f && Ledger.GetMorality(Player) > -300.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDARenownSaveTest, "DA.Livelihoods.Renown.Saving", DARenownTests::Flags)
bool FDARenownSaveTest::RunTest(const FString& Parameters)
{
	using namespace DARenownTests;
	FDARenownLedger Ledger;
	Ledger.AddMorality(Player, -12.5f);
	Ledger.AddMorality(TEXT("Steam_2"), 40.f);
	Ledger.Morality.Add(TEXT("Steam_3"), 750.f);
	Ledger.AddHiddenCrime(Crime(9, 55.f), 10);
	TArray<uint8> Data;
	DARenownPersistence::Write(Ledger, Data);

	FDARenownLedger Loaded;
	Loaded.MoralityCurve.HalfGainAfter = 33.f;
	FString Error;
	TestTrue(TEXT("Reads back"), DARenownPersistence::Read(DARenownPersistence::SectionVersion, Data, Loaded, Error));
	TestEqual(TEXT("Morality"), Loaded.GetMorality(Player), -12.5f, 0.001f);
	TestEqual(TEXT("Everyone's"), Loaded.Morality.Num(), 3);
	TestEqual(TEXT("Past 100"), Loaded.GetMorality(TEXT("Steam_3")), 750.f, 0.001f);
	TestTrue(TEXT("The hidden crime"), Loaded.HiddenCrimes.Num() == 1 && Loaded.HiddenCrimes[0].FactId == 9
		&& Loaded.HiddenCrimes[0].Faction == Hearth && Loaded.HiddenCrimes[0].KillerPersonId == 7);
	TestEqual(TEXT("Loading keeps the tuning"), Loaded.MoralityCurve.HalfGainAfter, 33.f, 0.001f);
	TArray<uint8> Again;
	DARenownPersistence::Write(Loaded, Again);
	TestTrue(TEXT("Same bytes again"), Again == Data);

	FDARenownLedger Untouched;
	Untouched.AddMorality(Player, 5.f);
	TArray<uint8> Short = Data;
	Short.SetNum(Data.Num() - 3);
	TestFalse(TEXT("Cut short"), DARenownPersistence::Read(DARenownPersistence::SectionVersion, Short, Untouched, Error));
	TArray<uint8> Long = Data;
	Long.Add(0);
	TestFalse(TEXT("Extra bytes"), DARenownPersistence::Read(DARenownPersistence::SectionVersion, Long, Untouched, Error));
	TestFalse(TEXT("Unknown version"), DARenownPersistence::Read(DARenownPersistence::SectionVersion + 1, Data, Untouched, Error));
	TestEqual(TEXT("Nothing changed on failure"), Untouched.GetMorality(Player), 5.f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDARenownSettingsTest, "DA.Livelihoods.Renown.Defaults", DARenownTests::Flags)
bool FDARenownSettingsTest::RunTest(const FString& Parameters)
{
	const UDARenownSettings* Settings = GetDefault<UDARenownSettings>();
	const UEnum* Deeds = StaticEnum<EDARenownDeed>();
	for (int32 Index = 0; Index < Deeds->NumEnums() - 1; ++Index)
	{
		const EDARenownDeed Deed = static_cast<EDARenownDeed>(Deeds->GetValueByIndex(Index));
		TestTrue(*FString::Printf(TEXT("%s has a rule"), *Deeds->GetNameStringByIndex(Index)), Settings->Deeds.Contains(Deed));
	}
	TestTrue(TEXT("Hostile is below friendly"), Settings->DefaultReaction.HostileAt < Settings->DefaultReaction.FriendlyAt);
	TestTrue(TEXT("Unlisted powers use the default"), &Settings->GetReaction(TEXT("Faction_NoSuchPower")) == &Settings->DefaultReaction);
	return true;
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDARenownAssetCheckTest, "DA.Livelihoods.Renown.AssetCheck", DARenownTests::Flags)
bool FDARenownAssetCheckTest::RunTest(const FString& Parameters)
{
	auto Check = [](const UDARenownSettings* Asset)
	{
		FDataValidationContext Context;
		return Asset->IsDataValid(Context);
	};
	UDARenownSettings* Asset = NewObject<UDARenownSettings>();
	TestTrue(TEXT("A new asset is valid as it comes"), Check(Asset) == EDataValidationResult::Valid);

	FDARenownReaction& Own = Asset->FactionReactions.Add(DARenownTests::Clans);
	Own.HostileAt = 0.f;
	Own.FriendlyAt = 0.f;
	TestTrue(TEXT("Cutoffs that meet are refused"), Check(Asset) == EDataValidationResult::Invalid);

	Asset->FactionReactions.Reset();
	Asset->Titles.Emplace(DARenownTests::Clans, 0.f, FText::FromString(TEXT("Nobody")));
	TestTrue(TEXT("A title nobody can earn is refused"), Check(Asset) == EDataValidationResult::Invalid);
	return true;
}
#endif // WITH_EDITOR

#endif // WITH_DEV_AUTOMATION_TESTS
