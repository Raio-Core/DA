// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#if WITH_DEV_AUTOMATION_TESTS

#include "DAWorldStreamingLibrary.h"
#include "DAWorldStreamingSettings.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASceneryCellTest, "DA.World.Streaming.Cells", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDASceneryCellTest::RunTest(const FString& Parameters)
{
	constexpr double Size = 51200.0;

	TestEqual(TEXT("Just east and north of the origin"), FDASceneryCells::CellAt(FVector(1.0, 1.0, 0.0), Size), FIntPoint(0, 0));
	TestEqual(TEXT("Just west of the origin is another chunk"), FDASceneryCells::CellAt(FVector(-1.0, 1.0, 0.0), Size), FIntPoint(-1, 0));
	TestEqual(TEXT("An edge belongs to the chunk it starts"), FDASceneryCells::CellAt(FVector(Size, -Size, 0.0), Size), FIntPoint(1, -1));

	for (const FIntPoint Cell : { FIntPoint(0, 0), FIntPoint(-8, 7), FIntPoint(3, -4) })
	{
		TestEqual(TEXT("A chunk's centre lies in the chunk"), FDASceneryCells::CellAt(FDASceneryCells::CellCenter(Cell, Size), Size), Cell);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASceneryLabelTest, "DA.World.Streaming.Labels", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDASceneryLabelTest::RunTest(const FString& Parameters)
{
	const FString Whole = TEXT("SR_dress_trees");
	const FString Chunk = FDASceneryCells::CellLabel(Whole, FIntPoint(-3, 4));

	TestEqual(TEXT("Chunk label"), Chunk, FString(TEXT("SR_dress_trees_cell_-3_4")));
	TestTrue(TEXT("A chunk is known by its label"), FDASceneryCells::IsCellLabel(Chunk));
	TestFalse(TEXT("Whole scenery is not a chunk"), FDASceneryCells::IsCellLabel(Whole));
	TestEqual(TEXT("Chunk part removed"), FDASceneryCells::BaseLabel(Chunk), Whole);
	TestEqual(TEXT("Nothing to remove"), FDASceneryCells::BaseLabel(Whole), Whole);

	TestTrue(TEXT("Group of a chunk"), FDASceneryCells::IsInAnyGroup(Chunk, { TEXT("rocks"), TEXT("trees") }));
	TestFalse(TEXT("Another group"), FDASceneryCells::IsInAnyGroup(Chunk, { TEXT("rocks") }));
	TestFalse(TEXT("Wall tips are not the wall"), FDASceneryCells::IsInAnyGroup(TEXT("ST_wall_tips"), { TEXT("wall") }));
	TestFalse(TEXT("An empty group matches nothing"), FDASceneryCells::IsInAnyGroup(Chunk, { FName() }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldStreamingSettingsTest, "DA.World.Streaming.Settings", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAWorldStreamingSettingsTest::RunTest(const FString& Parameters)
{
	UDAWorldStreamingSettings* Settings = NewObject<UDAWorldStreamingSettings>();

	// Set here rather than read from the project, so that designers can change theirs without breaking the test.
	FDADistantSceneryLayer Buildings;
	Buildings.Name = TEXT("Buildings");
	Buildings.Groups = { TEXT("houses") };
	Settings->DistantLayers = { Buildings };
	Settings->AlwaysLoadedGroups = { TEXT("water") };

	const FDADistantSceneryLayer* Found = Settings->FindDistantLayer(TEXT("ST_houses_cell_1_1"));
	TestTrue(TEXT("Houses have a distant layer"), Found && Found->Name == TEXT("Buildings"));
	TestNull(TEXT("Grass has none"), Settings->FindDistantLayer(TEXT("SR_dress_grass_cell_1_1")));
	TestTrue(TEXT("Water stays loaded"), Settings->IsAlwaysLoaded(TEXT("ST_water")));
	TestFalse(TEXT("Houses do not"), Settings->IsAlwaysLoaded(TEXT("ST_houses")));
	return true;
}

#endif
