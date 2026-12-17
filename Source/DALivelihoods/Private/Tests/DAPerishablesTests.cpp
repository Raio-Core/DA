// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Meat spoiling on the world clock: ledger reconciliation (oldest eaten first) and the spoil pass.
// Run: Automation RunTests DA.Livelihoods.Perishables

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/DAInventory.h"
#include "Perishables/DAPerishables.h"
#include "Tests/DALivelihoodTestCatalog.h"

namespace DAPerishablesTests
{
	const FName RawMeat(TEXT("Item_RawMeat"));
	const FName Spoiled(TEXT("Item_SpoiledMeat"));
	const FName Salted(TEXT("Item_SaltedMeat"));
	const FName Log(TEXT("Item_Log"));
	const FName Herbs(TEXT("Item_Herbs"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPerishLedgerTest, "DA.Livelihoods.Perishables.LedgerEatsOldestFirst", DALivelihoodTests::Flags)
bool FDAPerishLedgerTest::RunTest(const FString& Parameters)
{
	using namespace DAPerishablesTests;
	FDAPerishableLedger Ledger;
	Ledger.Reconcile(RawMeat, 3, 0.0);   // 3 units at hour 0
	Ledger.Reconcile(RawMeat, 5, 10.0);  // 2 more at hour 10
	TestEqual(TEXT("Tracks all five"), Ledger.CountTracked(RawMeat), 5);

	Ledger.Reconcile(RawMeat, 4, 12.0);  // one eaten: from the hour-0 batch
	TestEqual(TEXT("Four left"), Ledger.CountTracked(RawMeat), 4);
	TestEqual(TEXT("Two old units expire at 24h"), Ledger.TakeExpired(RawMeat, 24.0, 24.0), 2);
	TestEqual(TEXT("The newer two are still fresh"), Ledger.CountTracked(RawMeat), 2);
	TestEqual(TEXT("Nothing more expires yet"), Ledger.TakeExpired(RawMeat, 30.0, 24.0), 0);
	TestEqual(TEXT("They go at 34h"), Ledger.TakeExpired(RawMeat, 34.0, 24.0), 2);

	Ledger.Reconcile(RawMeat, 2, 40.0);
	Ledger.Reconcile(RawMeat, 0, 41.0);
	TestEqual(TEXT("Sold everything: ledger empty"), Ledger.CountTracked(RawMeat), 0);
	TestTrue(TEXT("No spoil time without stock"), Ledger.HoursUntilNextSpoil(RawMeat, 41.0, 24.0) < 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPerishPassTest, "DA.Livelihoods.Perishables.MeatSpoilsSaltMeatKeeps", DALivelihoodTests::Flags)
bool FDAPerishPassTest::RunTest(const FString& Parameters)
{
	using namespace DAPerishablesTests;
	DALivelihoodTests::FPresetCatalog Catalog;
	FDAInventory Inventory;
	Inventory.Initialize(8);
	TestTrue(TEXT("Give raw meat"), Inventory.AddItem(Catalog, RawMeat, 4) == EDAInventoryResult::Success);
	TestTrue(TEXT("Give salt meat"), Inventory.AddItem(Catalog, Salted, 2) == EDAInventoryResult::Success);
	TestTrue(TEXT("Give logs"), Inventory.AddItem(Catalog, Log, 3) == EDAInventoryResult::Success);
	FDAPerishableLedger Ledger;

	FDASpoilResult Result = FDAPerishables::Process(Catalog, Inventory, Ledger, 100.0);
	TestFalse(TEXT("Nothing spoils on the first look"), Result.bChanged);

	Result = FDAPerishables::Process(Catalog, Inventory, Ledger, 100.0 + 23.0);
	TestFalse(TEXT("Still fresh at 23h"), Result.bChanged);

	Result = FDAPerishables::Process(Catalog, Inventory, Ledger, 100.0 + 24.0);
	TestTrue(TEXT("Raw meat turns at 24h"), Result.bChanged);
	TestEqual(TEXT("No raw meat left"), Inventory.CountItem(RawMeat), 0);
	TestEqual(TEXT("Four spoiled meat"), Inventory.CountItem(Spoiled), 4);
	TestEqual(TEXT("Salt meat keeps"), Inventory.CountItem(Salted), 2);
	TestEqual(TEXT("Logs never spoil"), Inventory.CountItem(Log), 3);

	// Herbs have no spoiled form: they wilt to nothing.
	TestTrue(TEXT("Give herbs"), Inventory.AddItem(Catalog, Herbs, 5) == EDAInventoryResult::Success);
	FDAPerishables::Process(Catalog, Inventory, Ledger, 200.0);
	FDAPerishables::Process(Catalog, Inventory, Ledger, 200.0 + 96.0);
	TestEqual(TEXT("Herbs wilt away"), Inventory.CountItem(Herbs), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPerishCookResetsTest, "DA.Livelihoods.Perishables.CookingBuysTime", DALivelihoodTests::Flags)
bool FDAPerishCookResetsTest::RunTest(const FString& Parameters)
{
	using namespace DAPerishablesTests;
	DALivelihoodTests::FPresetCatalog Catalog;
	FDAInventory Inventory;
	Inventory.Initialize(8);
	Inventory.AddItem(Catalog, RawMeat, 2);
	FDAPerishableLedger Ledger;
	FDAPerishables::Process(Catalog, Inventory, Ledger, 0.0);

	// Cook both at hour 20: roast meat is new, stamped at 20 and keeps 72h from then.
	const UDARecipeDefinition* Cook = Catalog.FindRecipeDefinition(TEXT("Recipe_CookMeat"));
	if (!TestNotNull(TEXT("Cooking recipe"), Cook))
	{
		return false;
	}
	TestTrue(TEXT("Cook one"), Inventory.Craft(Catalog, *Cook) == EDAInventoryResult::Success);
	TestTrue(TEXT("Cook two"), Inventory.Craft(Catalog, *Cook) == EDAInventoryResult::Success);
	FDAPerishables::Process(Catalog, Inventory, Ledger, 20.0);
	FDAPerishables::Process(Catalog, Inventory, Ledger, 30.0);
	TestEqual(TEXT("Roast meat fine past raw meat's 24h"), Inventory.CountItem(TEXT("Item_CookedMeat")), 2);
	FDAPerishables::Process(Catalog, Inventory, Ledger, 92.0);
	TestEqual(TEXT("Roast meat gone off at 72h after cooking"), Inventory.CountItem(TEXT("Item_CookedMeat")), 0);
	TestEqual(TEXT("...into spoiled meat"), Inventory.CountItem(Spoiled), 2);
	return true;
}

#endif
