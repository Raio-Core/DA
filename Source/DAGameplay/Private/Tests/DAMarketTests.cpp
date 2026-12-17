// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for coin, escrow, matching, partial fills, cancels, collecting and request validation in the
// actor-free regional market. Traders are plain FDAInventory + FDACoinPurse pairs, exactly how the NPC
// simulation trades, so no world, actor or Asset Manager is needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Market", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Market;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Economy/DACoinPurse.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Market/DAMarketAccount.h"
#include "Market/DARegionalMarket.h"
#include "Math/RandomStream.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAMarketTests
{
	constexpr EAutomationTestFlags MarketTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Serves transient item definitions, standing in for UDAItemCatalogSubsystem. */
	class FMarketTestCatalog : public FDAItemCatalog
	{
	public:
		FMarketTestCatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DAMarketTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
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

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override
		{
			return nullptr;
		}

	private:
		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
	};

	const FName ItemGrain(TEXT("Item_Grain"));
	const FName ItemOre(TEXT("Item_IronOre"));
	const FName ItemSword(TEXT("Item_Sword"));
	const FName ItemMissing(TEXT("Item_DoesNotExist"));
	const FName TestRegion(TEXT("MarketRegion_Test"));

	/** A trader as the NPC simulation would hold one: plain data, no actor. */
	struct FTrader
	{
		FTrader(const FDAItemCatalog& InCatalog, FDATraderId InId, int64 Coins, int32 Slots = 10)
			: Catalog(InCatalog), Id(InId), Purse(Coins)
		{
			Inventory.Initialize(Slots);
		}

		FDAInventoryMarketAccount Account() { return FDAInventoryMarketAccount(Id, Inventory, Purse, Catalog); }

		const FDAItemCatalog& Catalog;
		FDATraderId Id;
		FDAInventory Inventory;
		FDACoinPurse Purse;
	};

	FMarketTestCatalog& MakeCatalog(FMarketTestCatalog& Catalog)
	{
		Catalog.AddItem(ItemGrain, 100);
		Catalog.AddItem(ItemOre, 50);
		Catalog.AddItem(ItemSword, 1);
		return Catalog;
	}

	/** No fees, so coin arithmetic in matching tests stays obvious. */
	FDAMarketTuning FreeTuning()
	{
		FDAMarketTuning Tuning;
		Tuning.ListingFeeBasisPoints = 0;
		Tuning.MinListingFee = 0;
		Tuning.SalesTaxBasisPoints = 0;
		return Tuning;
	}

	FDAMarketOrderRequest Order(FName ItemId, EDAMarketSide Side, int64 UnitPrice, int32 Quantity)
	{
		FDAMarketOrderRequest Request;
		Request.ItemId = ItemId;
		Request.Side = Side;
		Request.UnitPrice = UnitPrice;
		Request.Quantity = Quantity;
		return Request;
	}

	FDAMarketPlaceResult Place(FDARegionalMarket& Market, const FDAItemCatalog& Catalog, FTrader& Trader, const FDAMarketOrderRequest& Request, TArray<FDAMarketFill>* Fills = nullptr)
	{
		FDAInventoryMarketAccount Account = Trader.Account();
		return Market.PlaceOrder(Catalog, Account, Request, Fills);
	}

	FDAMarketCollectResult Collect(FDARegionalMarket& Market, FTrader& Trader)
	{
		FDAInventoryMarketAccount Account = Trader.Account();
		return Market.Collect(Account);
	}

	void ExpectMarketResult(FAutomationTestBase& Test, const TCHAR* What, EDAMarketResult Actual, EDAMarketResult Expected)
	{
		Test.TestEqual(What, UEnum::GetValueAsString(Actual), UEnum::GetValueAsString(Expected));
	}

	void ExpectInvariants(FAutomationTestBase& Test, const TCHAR* What, const FDARegionalMarket& Market)
	{
		FString Error;
		const bool bValid = Market.CheckInvariants(&Error);
		Test.TestTrue(*FString::Printf(TEXT("%s: market invariants (%s)"), What, *Error), bValid);
	}
}

using namespace DAMarketTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACoinPurseTest, "DA.Gameplay.Market.Coin.PurseRules", MarketTestFlags)
bool FDACoinPurseTest::RunTest(const FString& Parameters)
{
	FDACoinPurse Purse(100);
	TestFalse(TEXT("Negative add"), Purse.Add(-1));
	TestFalse(TEXT("Negative remove"), Purse.Remove(-1));
	TestFalse(TEXT("Overdraw"), Purse.Remove(101));
	TestEqual(TEXT("Unchanged after bad calls"), Purse.GetCoins(), int64(100));
	TestTrue(TEXT("Remove"), Purse.Remove(40));
	TestEqual(TEXT("After remove"), Purse.GetCoins(), int64(60));
	TestFalse(TEXT("Past cap"), Purse.Add(FDACoinPurse::MaxCoins));
	TestEqual(TEXT("Unchanged after cap"), Purse.GetCoins(), int64(60));
	TestTrue(TEXT("Up to cap"), Purse.Add(Purse.GetRoom()));
	TestEqual(TEXT("At cap"), Purse.GetCoins(), FDACoinPurse::MaxCoins);
	TestEqual(TEXT("Constructor clamps"), FDACoinPurse(-5).GetCoins(), int64(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMarketEscrowSellTest, "DA.Gameplay.Market.Escrow.SellHoldsItemsAndFee", MarketTestFlags)
bool FDAMarketEscrowSellTest::RunTest(const FString& Parameters)
{
	FMarketTestCatalog Catalog;
	MakeCatalog(Catalog);
	FDAMarketTuning Tuning = FreeTuning();
	Tuning.ListingFeeBasisPoints = 100; // 1%
	FDARegionalMarket Market;
	Market.Initialize(TestRegion, Tuning);

	FTrader Seller(Catalog, FDATraderId::Npc(TEXT("Farmer")), 50);
	Seller.Inventory.AddItem(Catalog, ItemGrain, 40);

	const FDAMarketPlaceResult Result = Place(Market, Catalog, Seller, Order(ItemGrain, EDAMarketSide::Sell, 100, 30));
	ExpectMarketResult(*this, TEXT("Sell 30 grain at 100"), Result.Result, EDAMarketResult::Success);
	TestEqual(TEXT("Listing fee is 1% of 3000"), Result.ListingFee, int64(30));
	TestEqual(TEXT("Items left in bags"), Seller.Inventory.CountItem(ItemGrain), 10);
	TestEqual(TEXT("Coin left after fee"), Seller.Purse.GetCoins(), int64(20));
	TestEqual(TEXT("Market holds the items"), Market.GetEscrowedItems(ItemGrain), int64(30));
	TestEqual(TEXT("Fees collected"), Market.GetListingFeesCollected(), int64(30));
	TestEqual(TEXT("Resting"), Result.RestingQuantity, 30);
	TestTrue(TEXT("Order is on the book"), Market.FindOrder(Result.OrderId) != nullptr);
	ExpectInvariants(*this, TEXT("After sell"), Market);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMarketEscrowBuyTest, "DA.Gameplay.Market.Escrow.BuyHoldsCoinAndFee", MarketTestFlags)
bool FDAMarketEscrowBuyTest::RunTest(const FString& Parameters)
{
	FMarketTestCatalog Catalog;
	MakeCatalog(Catalog);
	FDAMarketTuning Tuning = FreeTuning();
	Tuning.MinListingFee = 5;
	FDARegionalMarket Market;
	Market.Initialize(TestRegion, Tuning);

	FTrader Buyer(Catalog, FDATraderId::Player(TEXT("Alice")), 1000);
	const FDAMarketPlaceResult Result = Place(Market, Catalog, Buyer, Order(ItemOre, EDAMarketSide::Buy, 20, 10));
	ExpectMarketResult(*this, TEXT("Buy 10 ore at 20"), Result.Result, EDAMarketResult::Success);
	TestEqual(TEXT("Minimum listing fee applies"), Result.ListingFee, int64(5));
	TestEqual(TEXT("Escrow 200 + fee 5 taken"), Buyer.Purse.GetCoins(), int64(795));
	TestEqual(TEXT("Market holds 200"), Market.GetEscrowedCoins(), int64(200));
	ExpectInvariants(*this, TEXT("After buy"), Market);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMarketEscrowAtomicTest, "DA.Gameplay.Market.Escrow.AllOrNothing", MarketTestFlags)
bool FDAMarketEscrowAtomicTest::RunTest(const FString& Parameters)
{
	FMarketTestCatalog Catalog;
	MakeCatalog(Catalog);
	FDAMarketTuning Tuning = FreeTuning();
	Tuning.ListingFeeBasisPoints = 1000; // 10%
	FDARegionalMarket Market;
	Market.Initialize(TestRegion, Tuning);

	// Has the items but not the listing fee: nothing may move.
	FTrader Seller(Catalog, FDATraderId::Npc(TEXT("Miner")), 9);
	Seller.Inventory.AddItem(Catalog, ItemOre, 10);
	const FDAInventory InventoryBefore = Seller.Inventory;
	FDAMarketPlaceResult Result = Place(Market, Catalog, Seller, Order(ItemOre, EDAMarketSide::Sell, 10, 10));
	ExpectMarketResult(*this, TEXT("Fee 10 > coin 9"), Result.Result, EDAMarketResult::NotEnoughCoins);
	TestTrue(TEXT("Items untouched"), Seller.Inventory.Slots == InventoryBefore.Slots);
	TestEqual(TEXT("Coin untouched"), Seller.Purse.GetCoins(), int64(9));

	// Has the coin but not enough items.
	Seller.Purse.Add(1000);
	Result = Place(Market, Catalog, Seller, Order(ItemOre, EDAMarketSide::Sell, 10, 11));
	ExpectMarketResult(*this, TEXT("Sell 11 of 10"), Result.Result, EDAMarketResult::NotEnoughItems);
	TestTrue(TEXT("Items untouched"), Seller.Inventory.Slots == InventoryBefore.Slots);
	TestEqual(TEXT("Coin untouched"), Seller.Purse.GetCoins(), int64(1009));

	// Buy that costs exactly one coin more than held.
	FTrader Buyer(Catalog, FDATraderId::Player(TEXT("Bob")), 109);
	Result = Place(Market, Catalog, Buyer, Order(ItemOre, EDAMarketSide::Buy, 10, 10)); // 100 + 10% fee = 110
	ExpectMarketResult(*this, TEXT("Buy costing 110 with 109"), Result.Result, EDAMarketResult::NotEnoughCoins);
	TestEqual(TEXT("Coin untouched"), Buyer.Purse.GetCoins(), int64(109));

	TestEqual(TEXT("No orders"), Market.NumOpenOrders(), 0);
	TestEqual(TEXT("No fees"), Market.GetListingFeesCollected(), int64(0));
	ExpectInvariants(*this, TEXT("After failures"), Market);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMarketPriceTimeTest, "DA.Gameplay.Market.Match.PriceThenTimePriority", MarketTestFlags)
bool FDAMarketPriceTimeTest::RunTest(const FString& Parameters)
{
	FMarketTestCatalog Catalog;
	MakeCatalog(Catalog);
	FDARegionalMarket Market;
	Market.Initialize(TestRegion, FreeTuning());

	FTrader A(Catalog, FDATraderId::Npc(TEXT("A")), 0);
	FTrader B(Catalog, FDATraderId::Npc(TEXT("B")), 0);
	FTrader C(Catalog, FDATraderId::Player(TEXT("C")), 0);
	A.Inventory.AddItem(Catalog, ItemGrain, 5);
	B.Inventory.AddItem(Catalog, ItemGrain, 5);
	C.Inventory.AddItem(Catalog, ItemGrain, 5);

	const int64 OrderA = Place(Market, Catalog, A, Order(ItemGrain, EDAMarketSide::Sell, 10, 5)).OrderId; // first at 10
	const int64 OrderB = Place(Market, Catalog, B, Order(ItemGrain, EDAMarketSide::Sell, 10, 5)).OrderId; // second at 10
	const int64 OrderC = Place(Market, Catalog, C, Order(ItemGrain, EDAMarketSide::Sell, 9, 5)).OrderId;  // best price, placed last

	FTrader Buyer(Catalog, FDATraderId::Player(TEXT("Buyer")), 1000);
	TArray<FDAMarketFill> Fills;
	const FDAMarketPlaceResult Result = Place(Market, Catalog, Buyer, Order(ItemGrain, EDAMarketSide::Buy, 10, 8), &Fills);
	ExpectMarketResult(*this, TEXT("Buy 8 at 10"), Result.Result, EDAMarketResult::Success);
	TestEqual(TEXT("Filled 8"), Result.FilledQuantity, 8);
	TestEqual(TEXT("Nothing rests"), Result.RestingQuantity, 0);
	TestEqual(TEXT("No resting order ID"), Result.OrderId, int64(0));

	if (TestEqual(TEXT("Two trades"), Fills.Num(), 2))
	{
		TestEqual(TEXT("Best price first: C"), Fills[0].SellOrderId, OrderC);
		TestEqual(TEXT("At the resting price 9"), Fills[0].UnitPrice, int64(9));
		TestEqual(TEXT("All of C"), Fills[0].Quantity, 5);
		TestEqual(TEXT("Then earliest at 10: A"), Fills[1].SellOrderId, OrderA);
		TestEqual(TEXT("Three from A"), Fills[1].Quantity, 3);
	}
	TestTrue(TEXT("C is gone"), Market.FindOrder(OrderC) == nullptr);
	TestEqual(TEXT("A has 2 left"), Market.FindOrder(OrderA) ? Market.FindOrder(OrderA)->Remaining : -1, 2);
	TestEqual(TEXT("B untouched"), Market.FindOrder(OrderB) ? Market.FindOrder(OrderB)->Remaining : -1, 5);

	// Buyer escrowed 80 at their limit, paid 45 + 30 = 75, so 5 comes back with the grain.
	const FDAMarketCollectResult Collected = Collect(Market, Buyer);
	ExpectMarketResult(*this, TEXT("Buyer collects"), Collected.Result, EDAMarketResult::Success);
	TestEqual(TEXT("Buyer has 8 grain"), Buyer.Inventory.CountItem(ItemGrain), 8);
	TestEqual(TEXT("Buyer refunded the price difference"), Buyer.Purse.GetCoins(), int64(1000 - 75));

	Collect(Market, A);
	Collect(Market, C);
	TestEqual(TEXT("A paid 30"), A.Purse.GetCoins(), int64(30));
	TestEqual(TEXT("C paid 45"), C.Purse.GetCoins(), int64(45));

	const FDAMarketItemSummary Summary = Market.GetItemSummary(ItemGrain, 5);
	TestEqual(TEXT("Last trade price"), Summary.LastTradePrice, int64(10));
	TestEqual(TEXT("Traded quantity"), Summary.TradedQuantity, int64(8));
	if (TestEqual(TEXT("One ask level"), Summary.Asks.Num(), 1))
	{
		TestEqual(TEXT("Level price"), Summary.Asks[0].UnitPrice, int64(10));
		TestEqual(TEXT("Level quantity"), Summary.Asks[0].Quantity, int64(7));
		TestEqual(TEXT("Level orders"), Summary.Asks[0].OrderCount, 2);
	}
	ExpectInvariants(*this, TEXT("After matching"), Market);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMarketPartialFillTest, "DA.Gameplay.Market.Match.PartialFillsAndRemainderRests", MarketTestFlags)
bool FDAMarketPartialFillTest::RunTest(const FString& Parameters)
{
	FMarketTestCatalog Catalog;
	MakeCatalog(Catalog);
	FDARegionalMarket Market;
	Market.Initialize(TestRegion, FreeTuning());

	FTrader Seller(Catalog, FDATraderId::Npc(TEXT("Smith")), 0);
	Seller.Inventory.AddItem(Catalog, ItemOre, 10);
	const int64 SellId = Place(Market, Catalog, Seller, Order(ItemOre, EDAMarketSide::Sell, 50, 10)).OrderId;

	FTrader Buyer(Catalog, FDATraderId::Player(TEXT("Carol")), 10000);
	FDAMarketPlaceResult Result = Place(Market, Catalog, Buyer, Order(ItemOre, EDAMarketSide::Buy, 50, 4));
	TestEqual(TEXT("First buy fills 4"), Result.FilledQuantity, 4);
	TestEqual(TEXT("Seller has 6 open"), Market.FindOrder(SellId) ? Market.FindOrder(SellId)->Remaining : -1, 6);

	// A bigger buy takes the rest and rests the remainder as a bid at its own limit.
	Result = Place(Market, Catalog, Buyer, Order(ItemOre, EDAMarketSide::Buy, 60, 10));
	TestEqual(TEXT("Second buy fills 6"), Result.FilledQuantity, 6);
	TestEqual(TEXT("Second buy rests 4"), Result.RestingQuantity, 4);
	TestTrue(TEXT("Seller order gone"), Market.FindOrder(SellId) == nullptr);
	const FDAMarketOrder* Bid = Market.FindOrder(Result.OrderId);
	if (TestNotNull(TEXT("Bid rests"), Bid))
	{
		TestEqual(TEXT("Bid at its limit"), Bid->UnitPrice, int64(60));
		TestEqual(TEXT("Bid remaining"), Bid->Remaining, 4);
		TestTrue(TEXT("Bid side"), Bid->Side == EDAMarketSide::Buy);
	}
	TestEqual(TEXT("Market holds 240 for the bid"), Market.GetEscrowedCoins(), int64(240));

	// Buyer paid 4x50 + 6x50, plus 240 still in escrow; the 6x10 over-escrow is refunded on collect.
	Collect(Market, Buyer);
	TestEqual(TEXT("Buyer has 10 ore"), Buyer.Inventory.CountItem(ItemOre), 10);
	TestEqual(TEXT("Buyer coin"), Buyer.Purse.GetCoins(), int64(10000 - 500 - 240));
	Collect(Market, Seller);
	TestEqual(TEXT("Seller paid 500"), Seller.Purse.GetCoins(), int64(500));
	ExpectInvariants(*this, TEXT("After partial fills"), Market);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMarketCancelTest, "DA.Gameplay.Market.Cancel.RefundsEscrow", MarketTestFlags)
bool FDAMarketCancelTest::RunTest(const FString& Parameters)
{
	FMarketTestCatalog Catalog;
	MakeCatalog(Catalog);
	FDAMarketTuning Tuning = FreeTuning();
	Tuning.ListingFeeBasisPoints = 100;
	FDARegionalMarket Market;
	Market.Initialize(TestRegion, Tuning);

	FTrader Seller(Catalog, FDATraderId::Npc(TEXT("Weaver")), 100);
	Seller.Inventory.AddItem(Catalog, ItemGrain, 20);
	FTrader Buyer(Catalog, FDATraderId::Player(TEXT("Dan")), 1000);

	const int64 SellId = Place(Market, Catalog, Seller, Order(ItemGrain, EDAMarketSide::Sell, 100, 20)).OrderId; // fee 20
	const int64 BuyId = Place(Market, Catalog, Buyer, Order(ItemGrain, EDAMarketSide::Buy, 50, 10)).OrderId;     // fee 5

	ExpectMarketResult(*this, TEXT("Someone else cancels"), Market.CancelOrder(Buyer.Id, SellId), EDAMarketResult::NotOrderOwner);
	ExpectMarketResult(*this, TEXT("Unknown order"), Market.CancelOrder(Seller.Id, 999999), EDAMarketResult::UnknownOrder);
	TestTrue(TEXT("Sell still open"), Market.FindOrder(SellId) != nullptr);

	ExpectMarketResult(*this, TEXT("Cancel sell"), Market.CancelOrder(Seller.Id, SellId), EDAMarketResult::Success);
	ExpectMarketResult(*this, TEXT("Cancel twice"), Market.CancelOrder(Seller.Id, SellId), EDAMarketResult::UnknownOrder);
	const FDAMarketClaims* SellerClaims = Market.FindClaims(Seller.Id);
	TestEqual(TEXT("Items wait as claims"), SellerClaims ? SellerClaims->CountItem(ItemGrain) : int64(-1), int64(20));
	Collect(Market, Seller);
	TestEqual(TEXT("Items back in bags"), Seller.Inventory.CountItem(ItemGrain), 20);
	TestEqual(TEXT("Listing fee is not refunded"), Seller.Purse.GetCoins(), int64(80));

	ExpectMarketResult(*this, TEXT("Cancel buy"), Market.CancelOrder(Buyer.Id, BuyId), EDAMarketResult::Success);
	Collect(Market, Buyer);
	TestEqual(TEXT("Escrow back, fee kept"), Buyer.Purse.GetCoins(), int64(995));

	TestEqual(TEXT("Book empty"), Market.NumOpenOrders(), 0);
	TestTrue(TEXT("Claims emptied"), Market.FindClaims(Seller.Id) == nullptr && Market.FindClaims(Buyer.Id) == nullptr);
	ExpectInvariants(*this, TEXT("After cancels"), Market);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMarketRejectTest, "DA.Gameplay.Market.Validation.RejectsBadRequests", MarketTestFlags)
bool FDAMarketRejectTest::RunTest(const FString& Parameters)
{
	FMarketTestCatalog Catalog;
	MakeCatalog(Catalog);
	FDAMarketTuning Tuning = FreeTuning();
	Tuning.MaxUnitPrice = 1000;
	Tuning.MaxOrderQuantity = 100;
	Tuning.MaxOrdersPerTrader = 2;
	FDARegionalMarket Market;
	Market.Initialize(TestRegion, Tuning);

	FTrader Trader(Catalog, FDATraderId::Player(TEXT("Eve")), 100000);
	Trader.Inventory.AddItem(Catalog, ItemGrain, 50);
	const FDAInventory InventoryBefore = Trader.Inventory;

	struct FCase
	{
		const TCHAR* What;
		FDAMarketOrderRequest Request;
		EDAMarketResult Expected;
	};
	const FCase Cases[] = {
		{ TEXT("Unknown item"), Order(ItemMissing, EDAMarketSide::Buy, 10, 1), EDAMarketResult::UnknownItem },
		{ TEXT("No item"), Order(NAME_None, EDAMarketSide::Buy, 10, 1), EDAMarketResult::UnknownItem },
		{ TEXT("Zero price"), Order(ItemGrain, EDAMarketSide::Buy, 0, 1), EDAMarketResult::InvalidPrice },
		{ TEXT("Negative price"), Order(ItemGrain, EDAMarketSide::Sell, -5, 1), EDAMarketResult::InvalidPrice },
		{ TEXT("Price over region cap"), Order(ItemGrain, EDAMarketSide::Buy, 1001, 1), EDAMarketResult::InvalidPrice },
		{ TEXT("Huge price"), Order(ItemGrain, EDAMarketSide::Buy, MAX_int64, 1), EDAMarketResult::InvalidPrice },
		{ TEXT("Zero quantity"), Order(ItemGrain, EDAMarketSide::Buy, 10, 0), EDAMarketResult::InvalidQuantity },
		{ TEXT("Negative quantity"), Order(ItemGrain, EDAMarketSide::Sell, 10, -3), EDAMarketResult::InvalidQuantity },
		{ TEXT("Quantity over region cap"), Order(ItemGrain, EDAMarketSide::Buy, 10, 101), EDAMarketResult::InvalidQuantity },
	};
	for (const FCase& Case : Cases)
	{
		ExpectMarketResult(*this, Case.What, Place(Market, Catalog, Trader, Case.Request).Result, Case.Expected);
	}

	// Garbage enum from the network.
	FDAMarketOrderRequest BadSide = Order(ItemGrain, EDAMarketSide::Buy, 10, 1);
	BadSide.Side = static_cast<EDAMarketSide>(7);
	ExpectMarketResult(*this, TEXT("Bad side"), Place(Market, Catalog, Trader, BadSide).Result, EDAMarketResult::InvalidQuantity);

	// No identity.
	FTrader Nobody(Catalog, FDATraderId(), 1000);
	ExpectMarketResult(*this, TEXT("Invalid trader"), Place(Market, Catalog, Nobody, Order(ItemGrain, EDAMarketSide::Buy, 10, 1)).Result, EDAMarketResult::InvalidTrader);

	TestTrue(TEXT("Inventory untouched"), Trader.Inventory.Slots == InventoryBefore.Slots);
	TestEqual(TEXT("Coin untouched"), Trader.Purse.GetCoins(), int64(100000));
	TestEqual(TEXT("No orders"), Market.NumOpenOrders(), 0);

	// Self-trade: a buy that would hit the trader's own ask.
	ExpectMarketResult(*this, TEXT("Own ask"), Place(Market, Catalog, Trader, Order(ItemGrain, EDAMarketSide::Sell, 20, 5)).Result, EDAMarketResult::Success);
	const int64 CoinBefore = Trader.Purse.GetCoins();
	ExpectMarketResult(*this, TEXT("Crossing own ask"), Place(Market, Catalog, Trader, Order(ItemGrain, EDAMarketSide::Buy, 25, 1)).Result, EDAMarketResult::SelfTrade);
	TestEqual(TEXT("Self-trade took nothing"), Trader.Purse.GetCoins(), CoinBefore);

	// Order limit: second order is fine, third is refused.
	ExpectMarketResult(*this, TEXT("Second order"), Place(Market, Catalog, Trader, Order(ItemGrain, EDAMarketSide::Buy, 5, 1)).Result, EDAMarketResult::Success);
	ExpectMarketResult(*this, TEXT("Third order"), Place(Market, Catalog, Trader, Order(ItemGrain, EDAMarketSide::Buy, 6, 1)).Result, EDAMarketResult::TooManyOrders);
	TestEqual(TEXT("Two orders"), Market.NumOrdersOf(Trader.Id), 2);
	ExpectInvariants(*this, TEXT("After rejections"), Market);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMarketFeesTest, "DA.Gameplay.Market.Fees.ListingFeeAndSalesTax", MarketTestFlags)
bool FDAMarketFeesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("1% of 3000"), FDARegionalMarket::BasisPointsOf(3000, 100), int64(30));
	TestEqual(TEXT("Rounds down"), FDARegionalMarket::BasisPointsOf(99, 100), int64(0));
	TestEqual(TEXT("Clamped to 100%"), FDARegionalMarket::BasisPointsOf(500, 20000), int64(500));
	TestEqual(TEXT("No overflow on huge values"), FDARegionalMarket::BasisPointsOf(MAX_int64, 10000), MAX_int64);
	TestEqual(TEXT("Negative value"), FDARegionalMarket::BasisPointsOf(-100, 100), int64(0));

	FMarketTestCatalog Catalog;
	MakeCatalog(Catalog);
	FDAMarketTuning Tuning = FreeTuning();
	Tuning.ListingFeeBasisPoints = 100; // 1%
	Tuning.SalesTaxBasisPoints = 500;   // 5%
	FDARegionalMarket Market;
	Market.Initialize(TestRegion, Tuning);

	FTrader Seller(Catalog, FDATraderId::Npc(TEXT("Baker")), 10);
	Seller.Inventory.AddItem(Catalog, ItemGrain, 10);
	FTrader Buyer(Catalog, FDATraderId::Player(TEXT("Finn")), 10000);

	Place(Market, Catalog, Seller, Order(ItemGrain, EDAMarketSide::Sell, 100, 10)); // fee 10
	const FDAMarketPlaceResult Result = Place(Market, Catalog, Buyer, Order(ItemGrain, EDAMarketSide::Buy, 100, 10));
	TestEqual(TEXT("Immediate fill pays no listing fee"), Result.ListingFee, int64(0));

	Collect(Market, Seller);
	TestEqual(TEXT("Seller gets 1000 less 5% tax"), Seller.Purse.GetCoins(), int64(950));
	TestEqual(TEXT("Tax collected"), Market.GetSalesTaxCollected(), int64(50));
	TestEqual(TEXT("Listing fee collected"), Market.GetListingFeesCollected(), int64(10));
	Collect(Market, Buyer);
	TestEqual(TEXT("Buyer paid 1000"), Buyer.Purse.GetCoins(), int64(9000));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMarketCollectTest, "DA.Gameplay.Market.Collect.LeavesWhatDoesNotFit", MarketTestFlags)
bool FDAMarketCollectTest::RunTest(const FString& Parameters)
{
	FMarketTestCatalog Catalog;
	MakeCatalog(Catalog);
	FDARegionalMarket Market;
	Market.Initialize(TestRegion, FreeTuning());

	FTrader Seller(Catalog, FDATraderId::Npc(TEXT("Armourer")), 0, 10);
	Seller.Inventory.AddItem(Catalog, ItemSword, 5);
	Place(Market, Catalog, Seller, Order(ItemSword, EDAMarketSide::Sell, 10, 5));

	// Two slots, and swords do not stack: only two can be collected.
	FTrader Buyer(Catalog, FDATraderId::Player(TEXT("Gwen")), 100, 2);
	Place(Market, Catalog, Buyer, Order(ItemSword, EDAMarketSide::Buy, 10, 5));

	FDAMarketCollectResult Result = Collect(Market, Buyer);
	ExpectMarketResult(*this, TEXT("Partial collect"), Result.Result, EDAMarketResult::Success);
	TestTrue(TEXT("Something left"), Result.bSomethingLeft);
	TestEqual(TEXT("Two swords in bags"), Buyer.Inventory.CountItem(ItemSword), 2);
	const FDAMarketClaims* Claims = Market.FindClaims(Buyer.Id);
	TestEqual(TEXT("Three still waiting"), Claims ? Claims->CountItem(ItemSword) : int64(-1), int64(3));

	Result = Collect(Market, Buyer);
	ExpectMarketResult(*this, TEXT("Full bags"), Result.Result, EDAMarketResult::NothingToCollect);

	Buyer.Inventory.RemoveItem(ItemSword, 2);
	Collect(Market, Buyer);
	Buyer.Inventory.RemoveItem(ItemSword, 2);
	Result = Collect(Market, Buyer);
	TestFalse(TEXT("All collected"), Result.bSomethingLeft);
	TestTrue(TEXT("Claims removed"), Market.FindClaims(Buyer.Id) == nullptr);

	FTrader Stranger(Catalog, FDATraderId::Npc(TEXT("Stranger")), 0);
	ExpectMarketResult(*this, TEXT("Nothing waiting"), Collect(Market, Stranger).Result, EDAMarketResult::NothingToCollect);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMarketConservationTest, "DA.Gameplay.Market.Fuzz.ConservesCoinAndItems", MarketTestFlags)
bool FDAMarketConservationTest::RunTest(const FString& Parameters)
{
	FMarketTestCatalog Catalog;
	MakeCatalog(Catalog);
	FDAMarketTuning Tuning;
	Tuning.ListingFeeBasisPoints = 150;
	Tuning.MinListingFee = 1;
	Tuning.SalesTaxBasisPoints = 300;
	Tuning.MaxOrdersPerTrader = 8;
	FDARegionalMarket Market;
	Market.Initialize(TestRegion, Tuning);

	const FName ItemIds[] = { ItemGrain, ItemOre };
	TArray<TUniquePtr<FTrader>> Traders;
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const FName Key(*FString::Printf(TEXT("Trader%d"), Index));
		const FDATraderId Id = (Index % 2 == 0) ? FDATraderId::Npc(Key) : FDATraderId::Player(Key);
		TUniquePtr<FTrader>& Trader = Traders.Add_GetRef(MakeUnique<FTrader>(Catalog, Id, 50000, 20));
		Trader->Inventory.AddItem(Catalog, ItemGrain, 300);
		Trader->Inventory.AddItem(Catalog, ItemOre, 200);
	}

	auto TotalCoins = [&]()
	{
		int64 Total = Market.GetEscrowedCoins() + Market.GetListingFeesCollected() + Market.GetSalesTaxCollected();
		for (const TUniquePtr<FTrader>& Trader : Traders)
		{
			Total += Trader->Purse.GetCoins();
			if (const FDAMarketClaims* Claims = Market.FindClaims(Trader->Id))
			{
				Total += Claims->Coins;
			}
		}
		return Total;
	};
	auto TotalItems = [&](FName ItemId)
	{
		int64 Total = Market.GetEscrowedItems(ItemId);
		for (const TUniquePtr<FTrader>& Trader : Traders)
		{
			Total += Trader->Inventory.CountItem(ItemId);
			if (const FDAMarketClaims* Claims = Market.FindClaims(Trader->Id))
			{
				Total += Claims->CountItem(ItemId);
			}
		}
		return Total;
	};

	const int64 CoinsStart = TotalCoins();
	const int64 GrainStart = TotalItems(ItemGrain);
	const int64 OreStart = TotalItems(ItemOre);

	FRandomStream Random(1337);
	int32 Trades = 0;
	for (int32 Step = 0; Step < 2000; ++Step)
	{
		FTrader& Trader = *Traders[Random.RandRange(0, Traders.Num() - 1)];
		const int32 Action = Random.RandRange(0, 9);
		if (Action < 7)
		{
			const FDAMarketOrderRequest Request = Order(ItemIds[Random.RandRange(0, 1)],
				Random.RandRange(0, 1) == 0 ? EDAMarketSide::Buy : EDAMarketSide::Sell,
				Random.RandRange(8, 14), Random.RandRange(1, 40));
			TArray<FDAMarketFill> Fills;
			Place(Market, Catalog, Trader, Request, &Fills);
			Trades += Fills.Num();
		}
		else if (Action < 9)
		{
			const TArray<FDAMarketOrder> Owned = Market.GetOrdersOf(Trader.Id);
			if (Owned.Num() > 0)
			{
				Market.CancelOrder(Trader.Id, Owned[Random.RandRange(0, Owned.Num() - 1)].OrderId);
			}
		}
		else
		{
			Collect(Market, Trader);
		}

		if (Step % 100 == 0)
		{
			FString Error;
			const bool bValid = Market.CheckInvariants(&Error);
			if (!TestTrue(*FString::Printf(TEXT("Invariants at step %d: %s"), Step, *Error), bValid))
			{
				return true;
			}
		}
	}

	TestTrue(TEXT("Some trades happened"), Trades > 0);
	TestEqual(TEXT("Coin conserved"), TotalCoins(), CoinsStart);
	TestEqual(TEXT("Grain conserved"), TotalItems(ItemGrain), GrainStart);
	TestEqual(TEXT("Ore conserved"), TotalItems(ItemOre), OreStart);

	// Unwind: cancel and collect everything; all coin is back with traders except fees and tax.
	for (TUniquePtr<FTrader>& Trader : Traders)
	{
		for (const FDAMarketOrder& Owned : Market.GetOrdersOf(Trader->Id))
		{
			Market.CancelOrder(Trader->Id, Owned.OrderId);
		}
		Collect(Market, *Trader);
	}
	TestEqual(TEXT("Book empty"), Market.NumOpenOrders(), 0);
	TestEqual(TEXT("Coin conserved after unwind"), TotalCoins(), CoinsStart);
	TestEqual(TEXT("Grain conserved after unwind"), TotalItems(ItemGrain), GrainStart);
	ExpectInvariants(*this, TEXT("After unwind"), Market);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
