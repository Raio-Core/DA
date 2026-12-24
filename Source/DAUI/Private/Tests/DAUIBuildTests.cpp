// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the words and list steps of build mode. No world. Run: Automation RunTests DA.UI

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIBuildLogic.h"
#include "DAUIUserPrefs.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIBuildLogicTest, "DA.UI.Build.Logic", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDAUIBuildLogicTest::RunTest(const FString& Parameters)
{
	bool bAllWorded = true;
	for (uint8 Value = 1; Value < static_cast<uint8>(EDABuildResult::Count); ++Value)
	{
		bAllWorded &= !DAUIBuildLogic::Result(static_cast<EDABuildResult>(Value)).IsEmpty();
	}
	TestTrue(TEXT("Every refusal has words"), bAllWorded);
	TestTrue(TEXT("Success needs none"), DAUIBuildLogic::Result(EDABuildResult::Ok).IsEmpty());
	bool bAllNamed = true;
	for (uint8 Kind = 0; Kind < static_cast<uint8>(EDAPartKind::Count); ++Kind)
	{
		bAllNamed &= !DAUIBuildLogic::KindName(static_cast<EDAPartKind>(Kind)).IsEmpty();
	}
	TestTrue(TEXT("Every piece has a name"), bAllNamed);

	const auto Entry = [](EDAPartKind Kind, EDAPartMaterial Material) { FDAPaletteEntry Made; Made.Kind = Kind; Made.Material = Material; return Made; };
	const TArray<FDAPaletteEntry> Palette = {
		Entry(EDAPartKind::Wall, EDAPartMaterial::Timber), Entry(EDAPartKind::Roof, EDAPartMaterial::Timber),
		Entry(EDAPartKind::Wall, EDAPartMaterial::Stone), Entry(EDAPartKind::Roof, EDAPartMaterial::Thatch) };
	TestEqual(TEXT("Next kind, same material"), DAUIBuildLogic::StepKind(Palette, 0, 1), 1);
	TestEqual(TEXT("Backwards goes round"), DAUIBuildLogic::StepKind(Palette, 0, -1), 1);
	TestEqual(TEXT("A kind that lacks the material takes its first"), DAUIBuildLogic::StepKind(Palette, 2, 1), 1);
	TestEqual(TEXT("Next material"), DAUIBuildLogic::StepMaterial(Palette, 0), 2);
	TestEqual(TEXT("...and back"), DAUIBuildLogic::StepMaterial(Palette, 2), 0);
	TestEqual(TEXT("A lost choice starts over"), DAUIBuildLogic::StepKind(Palette, 99, 1), 0);
	TestEqual(TEXT("Nothing on offer"), DAUIBuildLogic::StepKind({}, 0, 1), static_cast<int32>(INDEX_NONE));

	FDAPlotView Plot;
	TestTrue(TEXT("No upkeep, no line"), DAUIBuildLogic::Upkeep(Plot, 25, 1000).IsEmpty());
	Plot.PaidUntil = 1000 + 5 * 86400;
	TestTrue(TEXT("Days left"), DAUIBuildLogic::Upkeep(Plot, 25, 1000).ToString().Contains(TEXT("5")));
	Plot.WeeksOwed = 3;
	TestTrue(TEXT("What is owed"), DAUIBuildLogic::Upkeep(Plot, 25, 1000).ToString().Contains(TEXT("6s 3d")));

	FDAPlotView Keep;
	Keep.TerritoryId = TEXT("Ashford");
	TestTrue(TEXT("A bare plot on claimed land has nothing to say"), DAUIBuildLogic::Keep(Keep, 0, 0, 1000).IsEmpty());
	TestTrue(TEXT("Health of the walls"), DAUIBuildLogic::Keep(Keep, 150, 777, 1000).ToString().Contains(TEXT("777")));
	Keep.ClaimBy = 1000 + 5 * 3600 - 60;
	TestTrue(TEXT("Time left to claim, rounded up"), DAUIBuildLogic::Keep(Keep, 0, 0, 1000).ToString().Contains(TEXT("5 hours")));

	TestEqual(TEXT("Build mode key"), UDAUIUserPrefs::DefaultHotkey(EDAUIHotkey::Build), EKeys::G);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
