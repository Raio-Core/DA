// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Chests and buried finds. Run: Automation RunTests DA.Gameplay.World.Treasure

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/DAItemDataImport.h"
#include "Loot/DABarrowChest.h"
#include "Math/RandomStream.h"
#include "World/DABuriedBell.h"
#include "World/DATreasureTypes.h"

namespace DATreasureTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATreasureContentsTest, "DA.Gameplay.World.Treasure.Contents", DATreasureTests::Flags)
bool FDATreasureContentsTest::RunTest(const FString& Parameters)
{
	const TArray<FDATreasureItem> Lines = {
		FDATreasureItem(TEXT("Item_CopperIngot"), 2, 4),
		FDATreasureItem(TEXT("Item_Never"), 1, 1, 0.f),
		FDATreasureItem(NAME_None, 1, 1),
	};
	for (int32 Seed = 0; Seed < 200; ++Seed)
	{
		FRandomStream Stream(Seed);
		const TArray<FDAItemAmount> Found = FDATreasureLogic::RollContents(Lines, Stream);
		if (!TestEqual(TEXT("Only the certain line"), Found.Num(), 1))
		{
			return false;
		}
		TestTrue(TEXT("Count inside its range"), Found[0].GetItemId() == FName(TEXT("Item_CopperIngot")) && Found[0].Count >= 2 && Found[0].Count <= 4);
		FRandomStream Again(Seed);
		TestEqual(TEXT("Same seed, same find"), FDATreasureLogic::RollContents(Lines, Again)[0].Count, Found[0].Count);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATreasureLedgerTest, "DA.Gameplay.World.Treasure.EmptiedSitesAreSaved", DATreasureTests::Flags)
bool FDATreasureLedgerTest::RunTest(const FString& Parameters)
{
	const FName Bell(TEXT("Treasure_Bell"));
	const FName Chest(TEXT("Treasure_Chest"));
	FDATreasureLedger Ledger;
	Ledger.MarkEmptied(Bell, FDATreasureLedger::Forever);
	Ledger.MarkEmptied(Chest, 2000);
	Ledger.MarkEmptied(NAME_None, FDATreasureLedger::Forever);
	TestEqual(TEXT("A site without an ID is not kept"), Ledger.Num(), 2);

	TArray<uint8> Bytes;
	Ledger.Write(Bytes);
	FDATreasureLedger Loaded;
	FString Error;
	if (!TestTrue(TEXT("Loads"), Loaded.Read(FDATreasureLedger::SectionVersion, Bytes, Error)))
	{
		return false;
	}
	int64 Until = 0;
	TestTrue(TEXT("A dug-up bell stays dug up after a restart"), Loaded.IsEmpty(Bell, 999999999, Until));
	TestEqual(TEXT("...for good"), Until, FDATreasureLedger::Forever);
	TestTrue(TEXT("The chest is still empty"), Loaded.IsEmpty(Chest, 1999, Until));
	TestEqual(TEXT("...until its time"), Until, int64(2000));
	TestFalse(TEXT("Then it is full again"), Loaded.IsEmpty(Chest, 2000, Until));
	TestFalse(TEXT("A site nobody touched is full"), Loaded.IsEmpty(TEXT("Treasure_Other"), 0, Until));

	Loaded.Prune(2000);
	TestEqual(TEXT("Refilled sites leave the save"), Loaded.Num(), 1);

	TestFalse(TEXT("Unknown version refused"), Loaded.Read(99, Bytes, Error));
	Bytes.SetNum(Bytes.Num() - 3);
	TestFalse(TEXT("Cut-off data refused"), Loaded.Read(FDATreasureLedger::SectionVersion, Bytes, Error));
	TestTrue(TEXT("...changing nothing"), Loaded.IsEmpty(Bell, 0, Until));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATreasureDefaultsTest, "DA.Gameplay.World.Treasure.DefaultsAreRealItems", DATreasureTests::Flags)
bool FDATreasureDefaultsTest::RunTest(const FString& Parameters)
{
	TMap<FName, FDAItemDataRow> Rows;
	for (const FDAItemDataRow& Row : DAItemDataImport::LoadProjectItems())
	{
		Rows.Add(Row.Id, Row);
	}
	for (const UClass* Class : {ADABarrowChest::StaticClass(), ADABuriedBell::StaticClass()})
	{
		const FArrayProperty* Property = FindFProperty<FArrayProperty>(Class, TEXT("Contents"));
		if (!TestNotNull(TEXT("Contents is a property designers can edit"), Property))
		{
			return false;
		}
		const TArray<FDATreasureItem>& Lines = *Property->ContainerPtrToValuePtr<TArray<FDATreasureItem>>(Class->GetDefaultObject());
		TestTrue(TEXT("Holds something"), !Lines.IsEmpty());
		for (const FDATreasureItem& Line : Lines)
		{
			const FDAItemDataRow* Row = Rows.Find(Line.ItemId);
			TestNotNull(*FString::Printf(TEXT("%s exists"), *Line.ItemId.ToString()), Row);
			TestTrue(*FString::Printf(TEXT("%s is not a weapon or armour"), *Line.ItemId.ToString()), Row && Row->EquipSlot.IsEmpty());
		}
	}
	return true;
}

#endif
