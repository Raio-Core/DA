// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the first playable loop's server rules: merchant trades, restock and income, saving merchants, and
// the starter kit. Plain data only; no world.
// Run: Window > Test Automation, filter "DA.Gameplay.Loop", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Loop;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Economy/DACoinPurse.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Loop/DAStarterKit.h"
#include "Merchant/DAMerchantLogic.h"
#include "Merchant/DAMerchantPersistence.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DALoopTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	class FLoopCatalog : public FDAItemCatalog
	{
	public:
		FLoopCatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DALoopTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
		}

		void AddItem(FName ItemId, int32 MaxStack, float Weight = 0.f)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->MaxStack = MaxStack;
			Def->Weight = Weight;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override { return nullptr; }

	private:
		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
	};

	const FName Log(TEXT("Item_Log"));
	const FName Plank(TEXT("Item_Plank"));
	const FName Axe(TEXT("Item_Axe"));
	const FName Meat(TEXT("Item_CookedMeat"));
	const FName Unknown(TEXT("Item_NotReal"));

	/** Log (line 0) buys 2 sells 4, shelf 0/10; Axe (line 1) buys 20 sells 45, 2 on the shelf, restocks to 2. */
	TArray<FDAMerchantLine> MakeLines()
	{
		return {
			FDAMerchantLine(Log, 2, 4, 0, 10),
			FDAMerchantLine(Axe, 20, 45, 2, 6, 2, 0.5f),
		};
	}

	FDAMerchantPurseRules MakeRules(int64 StartingCoins = 100)
	{
		FDAMerchantPurseRules Rules;
		Rules.StartingCoins = StartingCoins;
		Rules.IncomePerWorldHour = 10.f;
		Rules.IncomeCap = 150;
		Rules.MaxUnitsPerTrade = 50;
		return Rules;
	}

	void MakeCatalog(FLoopCatalog& Catalog)
	{
		Catalog.AddItem(Log, 20, 4.f);
		Catalog.AddItem(Plank, 40);
		Catalog.AddItem(Axe, 1, 4.f);
		Catalog.AddItem(Meat, 20);
	}

	void ExpectResult(FAutomationTestBase& Test, const TCHAR* What, EDAMerchantResult Actual, EDAMerchantResult Expected)
	{
		Test.TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

	/** Coin in the world: player purse plus merchant purse. Trades must never change it. */
	int64 TotalCoin(const FDAMerchantState& Merchant, int64 PlayerCoins) { return Merchant.Coins + PlayerCoins; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoopMerchantSellTest, "DA.Gameplay.Loop.Merchant.PlayerSellsMovesItemsAndCoin", DALoopTests::TestFlags)
bool FDALoopMerchantSellTest::RunTest(const FString& Parameters)
{
	using namespace DALoopTests;
	FLoopCatalog Catalog;
	MakeCatalog(Catalog);
	const FDAMerchantPurseRules Rules = MakeRules();
	FDAMerchantState Merchant = FDAMerchantLogic::MakeInitial(MakeLines(), Rules);
	FDAInventory Bag;
	Bag.Initialize(4);
	Bag.AddItem(Catalog, Log, 7);
	int64 Coins = 5;
	const int64 Before = TotalCoin(Merchant, Coins);

	int64 Total = 0;
	ExpectResult(*this, TEXT("Sell 5 logs"), FDAMerchantLogic::PlayerSells(Catalog, Rules, Merchant, 0, 5, 2, Bag, Coins, FDACoinPurse::MaxCoins, Total), EDAMerchantResult::Ok);
	TestEqual(TEXT("Paid 10"), Total, static_cast<int64>(10));
	TestEqual(TEXT("Player coin"), Coins, static_cast<int64>(15));
	TestEqual(TEXT("Merchant coin"), Merchant.Coins, static_cast<int64>(90));
	TestEqual(TEXT("Logs left in bag"), Bag.CountItem(Log), 2);
	TestEqual(TEXT("Logs on the shelf"), Merchant.Lines[0].Stock, 5);
	TestEqual(TEXT("Coin conserved"), TotalCoin(Merchant, Coins), Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoopMerchantBuyTest, "DA.Gameplay.Loop.Merchant.PlayerBuysMovesItemsAndCoin", DALoopTests::TestFlags)
bool FDALoopMerchantBuyTest::RunTest(const FString& Parameters)
{
	using namespace DALoopTests;
	FLoopCatalog Catalog;
	MakeCatalog(Catalog);
	const FDAMerchantPurseRules Rules = MakeRules();
	FDAMerchantState Merchant = FDAMerchantLogic::MakeInitial(MakeLines(), Rules);
	FDAInventory Bag;
	Bag.Initialize(4);
	int64 Coins = 50;
	const int64 Before = TotalCoin(Merchant, Coins);

	int64 Total = 0;
	ExpectResult(*this, TEXT("Buy an axe"), FDAMerchantLogic::PlayerBuys(Catalog, Rules, Merchant, 1, 1, 45, Bag, Coins, Total), EDAMerchantResult::Ok);
	TestEqual(TEXT("Paid 45"), Total, static_cast<int64>(45));
	TestEqual(TEXT("Player coin"), Coins, static_cast<int64>(5));
	TestEqual(TEXT("Merchant coin"), Merchant.Coins, static_cast<int64>(145));
	TestEqual(TEXT("Axe in bag"), Bag.CountItem(Axe), 1);
	TestEqual(TEXT("Shelf"), Merchant.Lines[1].Stock, 1);
	TestEqual(TEXT("Coin conserved"), TotalCoin(Merchant, Coins), Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoopMerchantRefusalsTest, "DA.Gameplay.Loop.Merchant.RefusalsChangeNothing", DALoopTests::TestFlags)
bool FDALoopMerchantRefusalsTest::RunTest(const FString& Parameters)
{
	using namespace DALoopTests;
	FLoopCatalog Catalog;
	MakeCatalog(Catalog);
	const FDAMerchantPurseRules Rules = MakeRules(8);
	const FDAMerchantState Start = FDAMerchantLogic::MakeInitial(MakeLines(), Rules);
	FDAInventory StartBag;
	StartBag.Initialize(1);
	StartBag.AddItem(Catalog, Log, 20);

	struct FCase
	{
		const TCHAR* What;
		bool bBuy;
		int32 Line;
		int32 Count;
		int64 Price;
		int64 PlayerRoom;
		EDAMerchantResult Expected;
		int64 PlayerCoins = 40;
	};
	const FCase Cases[] = {
		{TEXT("Bad line"), false, 7, 1, 2, FDACoinPurse::MaxCoins, EDAMerchantResult::InvalidLine},
		{TEXT("Negative line"), true, -1, 1, 4, FDACoinPurse::MaxCoins, EDAMerchantResult::InvalidLine},
		{TEXT("Zero count"), false, 0, 0, 2, FDACoinPurse::MaxCoins, EDAMerchantResult::BadCount},
		{TEXT("Over the trade cap"), false, 0, 51, 2, FDACoinPurse::MaxCoins, EDAMerchantResult::BadCount},
		{TEXT("Stale sell price"), false, 0, 1, 3, FDACoinPurse::MaxCoins, EDAMerchantResult::PriceChanged},
		{TEXT("Stale buy price"), true, 1, 1, 44, FDACoinPurse::MaxCoins, EDAMerchantResult::PriceChanged},
		{TEXT("Purse too thin (5 logs = 10 > 8)"), false, 0, 5, 2, FDACoinPurse::MaxCoins, EDAMerchantResult::MerchantCannotAfford},
		{TEXT("Shelf full (11 > 10)"), false, 0, 11, 2, FDACoinPurse::MaxCoins, EDAMerchantResult::StockFull},
		{TEXT("Player purse full"), false, 0, 1, 2, 1, EDAMerchantResult::PurseFull},
		{TEXT("Not enough on the shelf"), true, 1, 3, 45, FDACoinPurse::MaxCoins, EDAMerchantResult::OutOfStock},
		{TEXT("Cannot afford"), true, 1, 1, 45, FDACoinPurse::MaxCoins, EDAMerchantResult::CannotAfford, 10},
		{TEXT("Bag full for the axe"), true, 1, 1, 45, FDACoinPurse::MaxCoins, EDAMerchantResult::NoRoom, 100},
	};
	for (const FCase& Case : Cases)
	{
		FDAMerchantState Merchant = Start;
		FDAInventory Bag = StartBag;
		int64 Coins = Case.PlayerCoins;
		const int64 CoinsBefore = Coins;
		int64 Total = -1;
		const EDAMerchantResult Result = Case.bBuy
			? FDAMerchantLogic::PlayerBuys(Catalog, Rules, Merchant, Case.Line, Case.Count, Case.Price, Bag, Coins, Total)
			: FDAMerchantLogic::PlayerSells(Catalog, Rules, Merchant, Case.Line, Case.Count, Case.Price, Bag, Coins, Case.PlayerRoom, Total);
		ExpectResult(*this, Case.What, Result, Case.Expected);
		TestEqual(*FString::Printf(TEXT("%s: no total"), Case.What), Total, static_cast<int64>(0));
		TestEqual(*FString::Printf(TEXT("%s: player coin unchanged"), Case.What), Coins, CoinsBefore);
		TestEqual(*FString::Printf(TEXT("%s: merchant coin unchanged"), Case.What), Merchant.Coins, Start.Coins);
		TestTrue(*FString::Printf(TEXT("%s: bag unchanged"), Case.What), Bag.Slots == StartBag.Slots);
		for (int32 Index = 0; Index < Start.Lines.Num(); ++Index)
		{
			TestEqual(*FString::Printf(TEXT("%s: shelf %d unchanged"), Case.What, Index), Merchant.Lines[Index].Stock, Start.Lines[Index].Stock);
		}
	}

	// Not wanted / not for sale.
	FDAMerchantState Merchant = Start;
	Merchant.Lines[0].BuyPrice = 0;
	Merchant.Lines[1].SellPrice = 0;
	FDAInventory Bag = StartBag;
	int64 Coins = 1000;
	int64 Total = 0;
	ExpectResult(*this, TEXT("Does not buy logs"), FDAMerchantLogic::PlayerSells(Catalog, Rules, Merchant, 0, 1, 0, Bag, Coins, FDACoinPurse::MaxCoins, Total), EDAMerchantResult::NotWanted);
	ExpectResult(*this, TEXT("Does not sell axes"), FDAMerchantLogic::PlayerBuys(Catalog, Rules, Merchant, 1, 1, 0, Bag, Coins, Total), EDAMerchantResult::NotForSale);

	// Selling what you do not carry.
	FDAInventory Empty;
	Empty.Initialize(2);
	Merchant = Start;
	ExpectResult(*this, TEXT("No logs to sell"), FDAMerchantLogic::PlayerSells(Catalog, Rules, Merchant, 0, 1, 2, Empty, Coins, FDACoinPurse::MaxCoins, Total), EDAMerchantResult::MissingItems);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoopMerchantNoPumpTest, "DA.Gameplay.Loop.Merchant.RoundTripAlwaysLosesCoin", DALoopTests::TestFlags)
bool FDALoopMerchantNoPumpTest::RunTest(const FString& Parameters)
{
	using namespace DALoopTests;
	FLoopCatalog Catalog;
	MakeCatalog(Catalog);
	const FDAMerchantPurseRules Rules = MakeRules(1000);
	FDAMerchantState Merchant = FDAMerchantLogic::MakeInitial(MakeLines(), Rules);
	FDAInventory Bag;
	Bag.Initialize(4);
	int64 Coins = 200;

	// Buy an axe and sell it straight back, ten times.
	for (int32 Round = 0; Round < 10; ++Round)
	{
		int64 Total = 0;
		const EDAMerchantResult Bought = FDAMerchantLogic::PlayerBuys(Catalog, Rules, Merchant, 1, 1, 45, Bag, Coins, Total);
		if (Bought != EDAMerchantResult::Ok)
		{
			break;
		}
		ExpectResult(*this, TEXT("Sell back"), FDAMerchantLogic::PlayerSells(Catalog, Rules, Merchant, 1, 1, 20, Bag, Coins, FDACoinPurse::MaxCoins, Total), EDAMerchantResult::Ok);
	}
	TestTrue(TEXT("The player ends poorer than they started"), Coins < 200);
	TestEqual(TEXT("Coin conserved"), Merchant.Coins + Coins, static_cast<int64>(1200));

	// And the rules refuse a list that would allow the opposite.
	TArray<FDAMerchantLine> Bad = MakeLines();
	Bad[0].BuyPrice = 4; // buys at what it sells for
	TestFalse(TEXT("Buy price at sell price is refused"), FDAMerchantLogic::Validate(Bad, Rules).IsEmpty());
	TestTrue(TEXT("The starter lines are fine"), FDAMerchantLogic::Validate(MakeLines(), Rules).IsEmpty());
	TArray<FDAMerchantLine> Repeated = MakeLines();
	Repeated.Add(FDAMerchantLine(Log, 1, 3, 0, 5));
	TestFalse(TEXT("A repeated item is refused"), FDAMerchantLogic::Validate(Repeated, Rules).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoopMerchantTimeTest, "DA.Gameplay.Loop.Merchant.RestockAndIncomeAreCapped", DALoopTests::TestFlags)
bool FDALoopMerchantTimeTest::RunTest(const FString& Parameters)
{
	using namespace DALoopTests;
	const FDAMerchantPurseRules Rules = MakeRules(100);
	FDAMerchantState Merchant = FDAMerchantLogic::MakeInitial(MakeLines(), Rules);
	Merchant.Lines[1].Stock = 0;

	FDAMerchantLogic::AdvanceTime(Merchant, Rules, 1.0);
	TestEqual(TEXT("Half an axe after an hour: none yet"), Merchant.Lines[1].Stock, 0);
	TestEqual(TEXT("Income after an hour"), Merchant.Coins, static_cast<int64>(110));
	FDAMerchantLogic::AdvanceTime(Merchant, Rules, 1.0);
	TestEqual(TEXT("One axe after two hours"), Merchant.Lines[1].Stock, 1);
	FDAMerchantLogic::AdvanceTime(Merchant, Rules, 20.0);
	TestEqual(TEXT("Restock stops at RestockTo"), Merchant.Lines[1].Stock, 2);
	TestEqual(TEXT("Income stops at the cap"), Merchant.Coins, static_cast<int64>(150));
	TestEqual(TEXT("Logs are never restocked"), Merchant.Lines[0].Stock, 0);

	FDAMerchantLogic::AdvanceTime(Merchant, Rules, -5.0);
	TestEqual(TEXT("Time going backwards changes nothing"), Merchant.Coins, static_cast<int64>(150));

	// A year away gives at most one day's worth.
	FDAMerchantState Fresh = FDAMerchantLogic::MakeInitial(MakeLines(), Rules);
	Fresh.Coins = 0;
	FDAMerchantPurseRules Rich = Rules;
	Rich.IncomeCap = 1000000;
	FDAMerchantLogic::AdvanceTime(Fresh, Rich, 24.0 * 365.0);
	TestEqual(TEXT("One day of income at most"), Fresh.Coins, static_cast<int64>(240));

	// Coin players paid in is kept above the cap.
	Merchant.Coins = 500;
	FDAMerchantLogic::AdvanceTime(Merchant, Rules, 1.0);
	TestEqual(TEXT("Above the cap: kept, no income"), Merchant.Coins, static_cast<int64>(500));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoopMerchantSaveTest, "DA.Gameplay.Loop.Merchant.SaveRoundTripAndRetune", DALoopTests::TestFlags)
bool FDALoopMerchantSaveTest::RunTest(const FString& Parameters)
{
	using namespace DALoopTests;
	const FDAMerchantPurseRules Rules = MakeRules(100);
	FDAMerchantState Saved = FDAMerchantLogic::MakeInitial(MakeLines(), Rules);
	Saved.Coins = 77;
	Saved.Lines[0].Stock = 9;
	Saved.Lines[1].Stock = 0;
	Saved.Lines[1].RestockProgress = 0.5;
	Saved.Lines.Add(FDAMerchantLine(Meat, 1, 3, 4, 10)); // later removed from the level's list

	TMap<FString, FDAMerchantState> Merchants;
	Merchants.Add(TEXT("/Game/Maps/Test.Test:PersistentLevel.Merchant_2"), Saved);
	Merchants.Add(TEXT("/Game/Maps/Test.Test:PersistentLevel.Merchant_1"), FDAMerchantLogic::MakeInitial(MakeLines(), Rules));
	TArray<uint8> Bytes;
	DAMerchantPersistence::Write(Merchants, Bytes);
	TArray<uint8> Again;
	DAMerchantPersistence::Write(Merchants, Again);
	TestTrue(TEXT("Same data, same bytes"), Bytes == Again);
	TMap<FString, FDAMerchantState> Reordered;
	Reordered.Add(TEXT("/Game/Maps/Test.Test:PersistentLevel.Merchant_1"), Merchants.FindChecked(TEXT("/Game/Maps/Test.Test:PersistentLevel.Merchant_1")));
	Reordered.Add(TEXT("/Game/Maps/Test.Test:PersistentLevel.Merchant_2"), Saved);
	TArray<uint8> ReorderedBytes;
	DAMerchantPersistence::Write(Reordered, ReorderedBytes);
	TestTrue(TEXT("Insertion order does not change the bytes"), Bytes == ReorderedBytes);

	TMap<FString, FDAMerchantState> Loaded;
	FString Error;
	TestTrue(TEXT("Reads back"), DAMerchantPersistence::Read(DAMerchantPersistence::SectionVersion, Bytes, Loaded, Error));
	TestEqual(TEXT("Two merchants"), Loaded.Num(), 2);
	const FDAMerchantState* Back = Loaded.Find(TEXT("/Game/Maps/Test.Test:PersistentLevel.Merchant_2"));
	if (!TestNotNull(TEXT("Merchant_2 back"), Back))
	{
		return false;
	}
	TestEqual(TEXT("Coins back"), Back->Coins, static_cast<int64>(77));
	TestEqual(TEXT("Lines back"), Back->Lines.Num(), 3);

	// The designer retuned prices and dropped meat; stock and purse come from the save, prices from the level.
	TArray<FDAMerchantLine> Retuned = MakeLines();
	Retuned[0].SellPrice = 5;
	Retuned.Add(FDAMerchantLine(Plank, 5, 9, 3, 40)); // new line keeps its configured stock
	FDAMerchantState Current = FDAMerchantLogic::MakeInitial(Retuned, Rules);
	int32 Dropped = 0;
	FDAMerchantLogic::ApplySaved(Current, *Back, Dropped);
	TestEqual(TEXT("Saved purse"), Current.Coins, static_cast<int64>(77));
	TestEqual(TEXT("Saved log stock"), Current.Lines[0].Stock, 9);
	TestEqual(TEXT("New price kept"), Current.Lines[0].SellPrice, static_cast<int64>(5));
	TestEqual(TEXT("Saved axe stock"), Current.Lines[1].Stock, 0);
	TestEqual(TEXT("New line keeps its starting stock"), Current.Lines[2].Stock, 3);
	TestEqual(TEXT("Meat dropped and counted"), Dropped, 4);

	// Damage is refused, never half-read.
	TMap<FString, FDAMerchantState> Out;
	TArray<uint8> Cut = Bytes;
	Cut.SetNum(Cut.Num() - 3);
	TestFalse(TEXT("Cut short"), DAMerchantPersistence::Read(DAMerchantPersistence::SectionVersion, Cut, Out, Error));
	TestEqual(TEXT("Nothing read from a cut file"), Out.Num(), 0);
	TArray<uint8> Long = Bytes;
	Long.Add(0);
	TestFalse(TEXT("Trailing byte"), DAMerchantPersistence::Read(DAMerchantPersistence::SectionVersion, Long, Out, Error));
	TestFalse(TEXT("Unknown version"), DAMerchantPersistence::Read(DAMerchantPersistence::SectionVersion + 1, Bytes, Out, Error));
	TArray<uint8> Huge;
	Huge.Append({0xFF, 0xFF, 0xFF, 0x7F});
	TestFalse(TEXT("Absurd count"), DAMerchantPersistence::Read(DAMerchantPersistence::SectionVersion, Huge, Out, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALoopStarterKitTest, "DA.Gameplay.Loop.StarterKit.AllOrNothing", DALoopTests::TestFlags)
bool FDALoopStarterKitTest::RunTest(const FString& Parameters)
{
	using namespace DALoopTests;
	FLoopCatalog Catalog;
	MakeCatalog(Catalog);
	const TArray<FDAItemAmount> Kit = {FDAItemAmount(Axe, 1), FDAItemAmount(Meat, 3), FDAItemAmount(Unknown, 2)};

	FDAInventory Bag;
	Bag.Initialize(4);
	int64 Coins = 0;
	TestEqual(TEXT("Kit fits"), static_cast<int32>(FDAStarterKit::Grant(Catalog, Kit, 20, Bag, Coins, FDACoinPurse::MaxCoins)), static_cast<int32>(EDAInventoryResult::Success));
	TestEqual(TEXT("Axe"), Bag.CountItem(Axe), 1);
	TestEqual(TEXT("Meat"), Bag.CountItem(Meat), 3);
	TestEqual(TEXT("Unknown item skipped"), Bag.CountItem(Unknown), 0);
	TestEqual(TEXT("Coin"), Coins, static_cast<int64>(20));

	// A full bag gets nothing, coin included.
	FDAInventory Full;
	Full.Initialize(1);
	Full.AddItem(Catalog, Log, 5);
	const FDAInventory FullBefore = Full;
	int64 FullCoins = 3;
	TestNotEqual(TEXT("Kit does not fit"), static_cast<int32>(FDAStarterKit::Grant(Catalog, Kit, 20, Full, FullCoins, FDACoinPurse::MaxCoins)), static_cast<int32>(EDAInventoryResult::Success));
	TestTrue(TEXT("Bag unchanged"), Full.Slots == FullBefore.Slots);
	TestEqual(TEXT("Coin unchanged"), FullCoins, static_cast<int64>(3));

	// Coin is clamped to the purse's room.
	FDAInventory Bag2;
	Bag2.Initialize(4);
	int64 Coins2 = 0;
	FDAStarterKit::Grant(Catalog, {}, 20, Bag2, Coins2, 7);
	TestEqual(TEXT("Clamped coin"), Coins2, static_cast<int64>(7));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
