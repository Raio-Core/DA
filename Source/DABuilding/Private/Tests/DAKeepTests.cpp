// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// What the clock does to guild Keeps. No world. Run: Automation RunTests DA.Building

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAKeepSubsystem.h"
#include "DAStructureSettings.h"
#include "Territory/DAKeepTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABuildingKeepClockTest, "DA.Building.KeepClock", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDABuildingKeepClockTest::RunTest(const FString& Parameters)
{
	const FDAGuildId Ours(12);
	const FDAGuildId Theirs(7);
	const FDAGuildId Nobody;
	constexpr int64 Now = 1800000000;
	FDAKeepRules Rules;
	Rules.HoursToClaim = 48.0;

	FDAStructureView View;
	View.Request.Purpose = TEXT("Keep");
	View.Request.OwnerKind = EDAStructureOwnerKind::Guild;
	View.Request.OwnerKey = Ours.ToString();
	View.Request.TerritoryId = TEXT("Ashford");
	View.State = EDAStructureState::Standing;
	const auto Step = [&](const FDAGuildId& LandOwner) { return static_cast<int32>(UDAKeepSubsystem::GetNextStep(View, LandOwner, Now, Rules)); };
	const auto Is = [](EDAKeepStep Value) { return static_cast<int32>(Value); };

	TestTrue(TEXT("Owner"), UDAKeepSubsystem::IsOwnedBy(View, Ours) && !UDAKeepSubsystem::IsOwnedBy(View, Theirs) && !UDAKeepSubsystem::IsOwnedBy(View, Nobody));
	TestEqual(TEXT("Claimed: nothing to do"), Step(Ours), Is(EDAKeepStep::None));
	TestEqual(TEXT("The Keep follows the region"), Step(Theirs), Is(EDAKeepStep::HandOver));
	TestEqual(TEXT("Unclaimed land starts the clock"), Step(Nobody), Is(EDAKeepStep::StartClock));
	View.UpkeepPaidUntil = Now + 1;
	TestEqual(TEXT("Still time"), Step(Nobody), Is(EDAKeepStep::None));
	TestEqual(TEXT("Claiming stops the clock"), Step(Ours), Is(EDAKeepStep::StopClock));
	View.UpkeepPaidUntil = Now;
	TestEqual(TEXT("Too late"), Step(Nobody), Is(EDAKeepStep::Fall));
	Rules.HoursToClaim = 0.0;
	TestEqual(TEXT("No limit set"), Step(Nobody), Is(EDAKeepStep::StopClock));

	View.State = EDAStructureState::Ruined;
	TestEqual(TEXT("An old ruin goes"), Step(Ours), Is(EDAKeepStep::Clear));
	View.UpkeepPaidUntil = Now + 1;
	TestEqual(TEXT("A new one stays a while"), Step(Theirs), Is(EDAKeepStep::None));
	View.UpkeepPaidUntil = 0;
	TestEqual(TEXT("...and gets a deadline"), Step(Nobody), Is(EDAKeepStep::StartClock));

	// The project's own settings.
	const UDAStructureSettings* Settings = GetDefault<UDAStructureSettings>();
	const FDAPlotKind* Kind = Settings->Players.Plots.FindByPredicate([](const FDAPlotKind& Entry) { return Entry.bGuildKeep; });
	if (TestNotNull(TEXT("A Keep can be staked"), Kind))
	{
		View.Request.Purpose = Kind->Purpose;
		TestTrue(TEXT("Known as a Keep"), UDAKeepSubsystem::IsKeep(View));
		TestTrue(TEXT("Allowed where guilds claim"), Kind->bAllowOnGuildLand && !Settings->Players.HasUpkeep(*Kind));
		TestTrue(TEXT("Big enough to claim with"), FDAKeepRules::Get().FindTier(Settings->Limits.GetMaxParts(Kind->Purpose)) != nullptr);
		View.Request.OwnerKind = EDAStructureOwnerKind::Town;
		TestFalse(TEXT("A town's keep is not a guild's"), UDAKeepSubsystem::IsKeep(View));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
