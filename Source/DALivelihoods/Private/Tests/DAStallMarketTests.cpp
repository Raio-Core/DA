// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Town market stalls: listing, buying, tax and treasury, limits, expiry, browsing, saving, and where stalls stand.
// Run: Automation RunTests DA.Livelihoods.Stalls

#if WITH_DEV_AUTOMATION_TESTS

#include "Crafting/DAQualityEffects.h"
#include "Economy/DACoinPurse.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemProvenance.h"
#include "Market/DAMarketAccount.h"
#include "Misc/AutomationTest.h"
#include "Persistence/DASaveCodec.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillPresets.h"
#include "Stalls/DAStallMarket.h"
#include "Stalls/DAStallSubsystem.h"
#include "Tests/DALivelihoodTestCatalog.h"
#include "Towns/DATownTreasury.h"

namespace DAStallMarketTests
{
	const FName Mill(TEXT("Region_Mill"));
	const FName Ford(TEXT("Region_Ford"));
	const FName Sword(TEXT("Item_Sword"));
	const FName Jerkin(TEXT("Item_LeatherJerkin"));
	const FName Roast(TEXT("Item_CookedMeat"));
	const FName Spoiled(TEXT("Item_SpoiledMeat"));

	/** Someone with bags and a purse. */
	struct FTrader
	{
		FTrader(const TCHAR* Name, const FDAItemCatalog& Catalog, int64 Coins, int32 NumSlots = 20)
			: Id(FDATraderId::Player(Name)), Purse(Coins), Account(Id, Bags, Purse, Catalog)
		{
			Bags.Initialize(NumSlots);
		}
		// Account points at Bags and Purse.
		FTrader(const FTrader&) = delete;
		FTrader& operator=(const FTrader&) = delete;

		FDATraderId Id;
		FDAInventory Bags;
		FDACoinPurse Purse;
		FDAInventoryMarketAccount Account;
	};

	struct FMarketDay
	{
		FMarketDay()
		{
			for (const FDASkillSpec& Spec : DASkillPresets::MakeAll())
			{
				Skills.Add(Spec);
			}
			Goods.Build(Catalog, DAItemPresets::GetRecipeIds(), &Skills);
		}

		EDAStallResult Post(FTrader& Seller, FName Town, FName ItemId, int32 Quantity, int64 UnitPrice, int32 Wear = 0, const FGuid& Copy = FGuid())
		{
			return Market.Post(Catalog, Goods, Rules, Treasury, Seller.Account, Seller.Id.Key.ToString(), Town, ItemId, Quantity, UnitPrice, Wear, LastId, LastFee, LastSink, Copy);
		}

		EDAStallResult Buy(FTrader& Buyer, FName Town, int64 ListingId, int32 Quantity)
		{
			return Market.Buy(Rules, Treasury, Buyer.Account, Town, ListingId, Quantity, LastSale);
		}

		EDAStallResult Collect(FTrader& Trader, FName Town)
		{
			return Market.Collect(Trader.Account, Town, LastCollected);
		}

		DALivelihoodTests::FPresetCatalog Catalog;
		FDASkillCatalog Skills;
		FDAStallGoods Goods;
		FDAStallRules Rules;
		FDATownTreasury Treasury;
		FDAStallMarket Market;
		int64 LastId = 0;
		int64 LastFee = 0;
		int64 LastSink = 0;
		FDAStallSale LastSale;
		FDAMarketCollectResult LastCollected;
	};

	/** Puts one crafted ItemId in Trader's bags and returns it as it lies there. */
	FDAInventorySlot GiveCrafted(FTrader& Trader, const FDAItemCatalog& Catalog, FName ItemId, EDACraftQualityTier Tier, int32 Wear = 0)
	{
		FDAInventorySlot Item(ItemId, 1, Wear);
		Item.Provenance = FDAItemProvenanceRules::MakeCraftStamp(TEXT("Edda"), TEXT("steam_1"), Mill, Tier, 1000);
		FDAProvenanceEvent Event;
		Event.Kind = EDAProvenanceEventKind::TakenFromFallen;
		Event.ActorName = TEXT("Wulf");
		Event.SubjectName = TEXT("Bram");
		FDAItemProvenanceRules::RecordEvent(Item.Provenance, Event);
		Trader.Bags.AddStack(Catalog, Item);
		return Item;
	}

	/** Trader holds exactly this crafted item: same mark, quality, history and wear. */
	bool Holds(const FTrader& Trader, const FDAInventorySlot& Item)
	{
		return Trader.Bags.Slots.Contains(Item);
	}

	void ExpectResult(FAutomationTestBase& Test, const TCHAR* What, EDAStallResult Actual, EDAStallResult Expected)
	{
		Test.TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStallPostTest, "DA.Livelihoods.Stalls.Post", DALivelihoodTests::Flags)

bool FDAStallPostTest::RunTest(const FString& Parameters)
{
	using namespace DAStallMarketTests;
	FMarketDay Day;
	FTrader Smith(TEXT("Smith"), Day.Catalog, 100);
	Smith.Bags.AddItem(Day.Catalog, Sword, 3);
	Smith.Bags.AddItem(Day.Catalog, TEXT("Item_RawMeat"), 5);

	ExpectResult(*this, TEXT("Unknown item"), Day.Post(Smith, Mill, TEXT("Item_Nonsense"), 1, 10), EDAStallResult::UnknownItem);
	ExpectResult(*this, TEXT("Raw goods are refused"), Day.Post(Smith, Mill, TEXT("Item_RawMeat"), 1, 10), EDAStallResult::NotCrafted);
	ExpectResult(*this, TEXT("No price"), Day.Post(Smith, Mill, Sword, 1, 0), EDAStallResult::BadPrice);
	ExpectResult(*this, TEXT("Price over the limit"), Day.Post(Smith, Mill, Sword, 1, Day.Rules.MaxUnitPrice + 1), EDAStallResult::BadPrice);
	ExpectResult(*this, TEXT("Negative count"), Day.Post(Smith, Mill, Sword, -1, 10), EDAStallResult::BadQuantity);
	ExpectResult(*this, TEXT("Count over the limit"), Day.Post(Smith, Mill, Sword, Day.Rules.MaxQuantity + 1, 10), EDAStallResult::BadQuantity);
	ExpectResult(*this, TEXT("More than held"), Day.Post(Smith, Mill, Sword, 4, 10), EDAStallResult::NotEnoughItems);
	ExpectResult(*this, TEXT("Fee too dear"), Day.Post(Smith, Mill, Sword, 3, 10000), EDAStallResult::CannotAfford);
	TestEqual(TEXT("Refusals take no goods"), Smith.Bags.CountItem(Sword), 3);
	TestEqual(TEXT("Refusals take no coin"), Smith.Purse.GetCoins(), 100LL);
	TestEqual(TEXT("Refusals list nothing"), Day.Market.NumListings(), 0);

	// 1% of 3 x 1000.
	ExpectResult(*this, TEXT("Listed"), Day.Post(Smith, Mill, Sword, 3, 1000), EDAStallResult::Ok);
	TestEqual(TEXT("Fee"), Day.LastFee, 30LL);
	TestEqual(TEXT("Fee paid"), Smith.Purse.GetCoins(), 70LL);
	TestEqual(TEXT("Fee went to the town"), Day.Treasury.GetCoins(Mill), 30LL);
	TestEqual(TEXT("Nothing left the game"), Day.LastSink, 0LL);
	TestEqual(TEXT("Goods left the bags"), Smith.Bags.CountItem(Sword), 0);
	TestEqual(TEXT("Goods are in the stall"), Day.Market.CountGoods(Sword), 3LL);

	Day.Rules.bListingFeesToTreasury = false;
	Day.Rules.bCraftedGoodsOnly = false;
	ExpectResult(*this, TEXT("Raw goods when allowed"), Day.Post(Smith, Mill, TEXT("Item_RawMeat"), 1, 10), EDAStallResult::Ok);
	TestEqual(TEXT("Smallest fee"), Day.LastFee, 1LL);
	TestEqual(TEXT("Fee left the game"), Day.LastSink, 1LL);
	Day.Rules.bAllowPerishables = false;
	ExpectResult(*this, TEXT("Food when not allowed"), Day.Post(Smith, Mill, TEXT("Item_RawMeat"), 1, 10), EDAStallResult::PerishableRefused);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStallBuyTest, "DA.Livelihoods.Stalls.BuyPaysTaxToTown", DALivelihoodTests::Flags)

bool FDAStallBuyTest::RunTest(const FString& Parameters)
{
	using namespace DAStallMarketTests;
	FMarketDay Day;
	FTrader Smith(TEXT("Smith"), Day.Catalog, 1000);
	FTrader Buyer(TEXT("Buyer"), Day.Catalog, 5000);
	FTrader Poor(TEXT("Poor"), Day.Catalog, 10);
	FTrader Laden(TEXT("Laden"), Day.Catalog, 5000, 1);
	Laden.Bags.AddItem(Day.Catalog, Jerkin, 1);
	Smith.Bags.AddItem(Day.Catalog, Sword, 3);
	ExpectResult(*this, TEXT("Listed"), Day.Post(Smith, Mill, Sword, 3, 1000), EDAStallResult::Ok);
	const int64 Id = Day.LastId;

	ExpectResult(*this, TEXT("From another town"), Day.Buy(Buyer, Ford, Id, 1), EDAStallResult::WrongTown);
	ExpectResult(*this, TEXT("Own goods"), Day.Buy(Smith, Mill, Id, 1), EDAStallResult::OwnListing);
	ExpectResult(*this, TEXT("None"), Day.Buy(Buyer, Mill, Id, 0), EDAStallResult::BadQuantity);
	ExpectResult(*this, TEXT("Too many"), Day.Buy(Buyer, Mill, Id, 4), EDAStallResult::NotThatMany);
	ExpectResult(*this, TEXT("No coin"), Day.Buy(Poor, Mill, Id, 1), EDAStallResult::CannotAfford);
	ExpectResult(*this, TEXT("Full bags"), Day.Buy(Laden, Mill, Id, 1), EDAStallResult::NoRoom);
	ExpectResult(*this, TEXT("Unknown listing"), Day.Buy(Buyer, Mill, Id + 1, 1), EDAStallResult::UnknownListing);
	TestEqual(TEXT("Refusals cost nothing"), Laden.Purse.GetCoins(), 5000LL);

	const int64 CoinBefore = Smith.Purse.GetCoins() + Buyer.Purse.GetCoins() + Day.Treasury.GetTotal() + Day.Market.GetWaitingCoins();
	ExpectResult(*this, TEXT("Bought two"), Day.Buy(Buyer, Mill, Id, 2), EDAStallResult::Ok);
	TestEqual(TEXT("Price"), Day.LastSale.Price, 2000LL);
	TestEqual(TEXT("Tax at 5%"), Day.LastSale.Tax, 100LL);
	TestEqual(TEXT("Takings wait"), Day.Market.GetWaitingCoins(), 1900LL);
	TestEqual(TEXT("Town has the fee and the tax"), Day.Treasury.GetCoins(Mill), 130LL);
	TestEqual(TEXT("Buyer has the goods"), Buyer.Bags.CountItem(Sword), 2);
	TestFalse(TEXT("One left"), Day.LastSale.bSoldOut);

	Day.Rules.Towns.AddDefaulted_GetRef().Town = Mill;
	Day.Rules.Towns[0].SalesTaxPercent = 0.f;
	ExpectResult(*this, TEXT("Bought the last"), Day.Buy(Buyer, Mill, Id, 1), EDAStallResult::Ok);
	TestTrue(TEXT("Sold out"), Day.LastSale.bSoldOut);
	TestEqual(TEXT("Untaxed town"), Day.LastSale.Tax, 0LL);
	TestEqual(TEXT("Listing gone"), Day.Market.NumListings(), 0);

	ExpectResult(*this, TEXT("Nothing waits in another town"), Day.Collect(Smith, Ford), EDAStallResult::NothingToCollect);
	ExpectResult(*this, TEXT("Collected"), Day.Collect(Smith, Mill), EDAStallResult::Ok);
	TestEqual(TEXT("Takings"), Day.LastCollected.CoinsCollected, 2900LL);
	ExpectResult(*this, TEXT("Only once"), Day.Collect(Smith, Mill), EDAStallResult::NothingToCollect);
	TestEqual(TEXT("No coin made or lost"), Smith.Purse.GetCoins() + Buyer.Purse.GetCoins() + Day.Treasury.GetTotal() + Day.Market.GetWaitingCoins(), CoinBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStallLimitsTest, "DA.Livelihoods.Stalls.Limits", DALivelihoodTests::Flags)

bool FDAStallLimitsTest::RunTest(const FString& Parameters)
{
	using namespace DAStallMarketTests;
	FMarketDay Day;
	Day.Rules.StallsPerTown = 2;
	Day.Rules.SellersPerStall = 1;
	Day.Rules.MaxListingsPerPlayer = 2;
	FTrader First(TEXT("First"), Day.Catalog, 100);
	FTrader Second(TEXT("Second"), Day.Catalog, 100);
	FTrader Third(TEXT("Third"), Day.Catalog, 100);
	for (FTrader* Trader : {&First, &Second, &Third})
	{
		Trader->Bags.AddItem(Day.Catalog, Sword, 5);
	}

	ExpectResult(*this, TEXT("First"), Day.Post(First, Mill, Sword, 1, 10), EDAStallResult::Ok);
	const int32 FirstStall = Day.Market.Find(Day.LastId)->Stall;
	ExpectResult(*this, TEXT("First again"), Day.Post(First, Mill, Sword, 1, 10), EDAStallResult::Ok);
	const int64 Again = Day.LastId;
	TestEqual(TEXT("Keeps to one stall"), Day.Market.Find(Again)->Stall, FirstStall);
	ExpectResult(*this, TEXT("Limit counts every town"), Day.Post(First, Ford, Sword, 1, 10), EDAStallResult::TooManyListings);
	ExpectResult(*this, TEXT("Second"), Day.Post(Second, Mill, Sword, 1, 10), EDAStallResult::Ok);
	TestNotEqual(TEXT("Has their own stall"), Day.Market.Find(Day.LastId)->Stall, FirstStall);
	ExpectResult(*this, TEXT("No stall for a third"), Day.Post(Third, Mill, Sword, 1, 10), EDAStallResult::NoStallFree);
	ExpectResult(*this, TEXT("Room in another town"), Day.Post(Third, Ford, Sword, 1, 10), EDAStallResult::Ok);
	TestEqual(TEXT("Sellers in Mill"), Day.Market.NumSellers(Mill), 2);
	TestEqual(TEXT("A name for each stall"), Day.Market.GetKeepers(Mill).Num(), 2);

	FDAStallTownRule Shut;
	Shut.Town = Ford;
	Shut.Stalls = 0;
	Day.Rules.Towns.Add(Shut);
	ExpectResult(*this, TEXT("A town with no stalls"), Day.Post(Third, Ford, Sword, 1, 10), EDAStallResult::Ok);
	ExpectResult(*this, TEXT("takes nobody new"), Day.Post(Second, Ford, Sword, 1, 10), EDAStallResult::NoStallFree);

	FDAStallListing Taken;
	ExpectResult(*this, TEXT("Not theirs to take down"), Day.Market.Cancel(Second.Id, Again, Taken), EDAStallResult::NotYours);
	ExpectResult(*this, TEXT("Taken down"), Day.Market.Cancel(First.Id, Again, Taken), EDAStallResult::Ok);
	ExpectResult(*this, TEXT("Only once"), Day.Market.Cancel(First.Id, Again, Taken), EDAStallResult::UnknownListing);
	TestEqual(TEXT("Goods wait at the stall, not in the bags"), First.Bags.CountItem(Sword), 3);
	ExpectResult(*this, TEXT("Collected"), Day.Collect(First, Mill), EDAStallResult::Ok);
	TestEqual(TEXT("Goods back"), First.Bags.CountItem(Sword), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStallExpiryTest, "DA.Livelihoods.Stalls.ExpiryAndPartialCollect", DALivelihoodTests::Flags)

bool FDAStallExpiryTest::RunTest(const FString& Parameters)
{
	using namespace DAStallMarketTests;
	FMarketDay Day;
	FTrader Seller(TEXT("Seller"), Day.Catalog, 100, 3);
	Seller.Bags.AddItem(Day.Catalog, Sword, 2);
	Seller.Bags.AddItem(Day.Catalog, Roast, 4);
	ExpectResult(*this, TEXT("Swords"), Day.Post(Seller, Mill, Sword, 2, 10), EDAStallResult::Ok);
	ExpectResult(*this, TEXT("Food"), Day.Post(Seller, Mill, Roast, 4, 10), EDAStallResult::Ok);
	const FDAStallListing* Food = Day.Market.Find(Day.LastId);
	TestTrue(TEXT("Food is up only as long as it keeps"), Food && Food->bSpoilsAtEnd && Food->HoursLeft < Day.Rules.ListingWorldHours);

	TestEqual(TEXT("Time standing still ends nothing"), Day.Market.AdvanceTime(Day.Catalog, 0.0).Num(), 0);
	TestEqual(TEXT("nor does time going back"), Day.Market.AdvanceTime(Day.Catalog, -500.0).Num(), 0);
	TestEqual(TEXT("Food ends first"), Day.Market.AdvanceTime(Day.Catalog, 100.0).Num(), 1);
	TestEqual(TEXT("It has gone off"), Day.Market.CountGoods(Spoiled), 4LL);
	TestEqual(TEXT("No fresh food left"), Day.Market.CountGoods(Roast), 0LL);
	TestEqual(TEXT("Swords end"), Day.Market.AdvanceTime(Day.Catalog, 100.0).Num(), 1);
	TestEqual(TEXT("Swords wait"), Day.Market.CountGoods(Sword), 2LL);

	// One slot free: swords don't stack, so something must stay behind.
	Seller.Bags.AddItem(Day.Catalog, Jerkin, 2);
	ExpectResult(*this, TEXT("Some fits"), Day.Collect(Seller, Mill), EDAStallResult::Ok);
	TestTrue(TEXT("Something stays"), Day.LastCollected.bSomethingLeft);
	ExpectResult(*this, TEXT("Nothing more fits"), Day.Collect(Seller, Mill), EDAStallResult::NoRoom);
	TestEqual(TEXT("No swords made or lost"), static_cast<int64>(Seller.Bags.CountItem(Sword)) + Day.Market.CountGoods(Sword), 2LL);
	Seller.Bags.RemoveItem(Jerkin, 2);
	ExpectResult(*this, TEXT("The rest later"), Day.Collect(Seller, Mill), EDAStallResult::Ok);
	TestFalse(TEXT("Nothing stays"), Day.LastCollected.bSomethingLeft);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStallBrowseTest, "DA.Livelihoods.Stalls.Browse", DALivelihoodTests::Flags)

bool FDAStallBrowseTest::RunTest(const FString& Parameters)
{
	using namespace DAStallMarketTests;
	FMarketDay Day;
	FTrader Smith(TEXT("Smith"), Day.Catalog, 1000);
	FTrader Tanner(TEXT("Tanner"), Day.Catalog, 1000);
	Smith.Bags.AddItem(Day.Catalog, Sword, 3);
	Tanner.Bags.AddItem(Day.Catalog, Jerkin, 1);
	Day.Post(Smith, Mill, Sword, 1, 300);
	Day.Post(Smith, Mill, Sword, 1, 100);
	Day.Post(Smith, Ford, Sword, 1, 200);
	Day.Post(Tanner, Mill, Jerkin, 1, 50);

	FDAStallQuery Query;
	FDAStallPage Page = Day.Market.Browse(Day.Catalog, Day.Goods, Query, Tanner.Id, 10);
	TestEqual(TEXT("Everything"), Page.Total, 4);
	TestEqual(TEXT("Both towns"), Page.Towns.Num(), 2);
	if (TestEqual(TEXT("Rows"), Page.Rows.Num(), 4))
	{
		TestTrue(TEXT("Cheapest first"), Page.Rows[0].UnitPrice == 50 && Page.Rows[1].UnitPrice == 100 && Page.Rows[2].UnitPrice == 200 && Page.Rows[3].UnitPrice == 300);
		TestTrue(TEXT("Only the tanner's is theirs"), Page.Rows[0].bMine && !Page.Rows[1].bMine);
	}
	Query.Town = Mill;
	TestEqual(TEXT("One town"), Day.Market.Browse(Day.Catalog, Day.Goods, Query, Tanner.Id, 10).Total, 3);
	Query.Category = EDAStallCategory::Armour;
	TestEqual(TEXT("Armour there"), Day.Market.Browse(Day.Catalog, Day.Goods, Query, Tanner.Id, 10).Total, 1);
	Query = FDAStallQuery();
	Query.SkillId = TEXT("Skill_Smithing");
	TestEqual(TEXT("Smithing"), Day.Market.Browse(Day.Catalog, Day.Goods, Query, Tanner.Id, 10).Total, 3);
	Query.SkillId = TEXT("Skill_Leatherworking");
	TestEqual(TEXT("Leatherworking"), Day.Market.Browse(Day.Catalog, Day.Goods, Query, Tanner.Id, 10).Total, 1);

	Query = FDAStallQuery();
	Query.Sort = EDAStallSort::Dearest;
	Query.Offset = 3;
	Page = Day.Market.Browse(Day.Catalog, Day.Goods, Query, Tanner.Id, 3);
	TestTrue(TEXT("Second page"), Page.Query.Offset == 3 && Page.Rows.Num() == 1 && Page.Rows[0].UnitPrice == 50);
	Query.Offset = 1000;
	TestEqual(TEXT("Past the end shows the last page"), Day.Market.Browse(Day.Catalog, Day.Goods, Query, Tanner.Id, 3).Query.Offset, 3);
	Query.Offset = -5;
	TestEqual(TEXT("Before the start shows the first"), Day.Market.Browse(Day.Catalog, Day.Goods, Query, Tanner.Id, 3).Query.Offset, 0);

	const FDAStallOwnerView Own = Day.Market.GetOwnerView(Day.Rules, Smith.Id, Mill);
	TestEqual(TEXT("Own listings in every town"), Own.Listings.Num(), 3);
	TestEqual(TEXT("Sellers here"), Own.Sellers, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStallSaveTest, "DA.Livelihoods.Stalls.SaveRoundTrip", DALivelihoodTests::Flags)

bool FDAStallSaveTest::RunTest(const FString& Parameters)
{
	using namespace DAStallMarketTests;
	FMarketDay Day;
	FTrader Smith(TEXT("Smith"), Day.Catalog, 1000);
	FTrader Buyer(TEXT("Buyer"), Day.Catalog, 5000);
	FTrader Guest(*FDATraderId::SessionFallback(7).Key.ToString(), Day.Catalog, 1000);
	Smith.Bags.AddItem(Day.Catalog, Sword, 4);
	Guest.Bags.AddItem(Day.Catalog, Sword, 1);
	Day.Post(Smith, Mill, Sword, 3, 100);
	const int64 Kept = Day.LastId;
	Day.Post(Smith, Ford, Sword, 1, 100);
	const int64 Down = Day.LastId;
	Day.Post(Guest, Mill, Sword, 1, 100);
	const int64 GuestListing = Day.LastId;
	Day.Buy(Buyer, Mill, Kept, 1);
	FDAStallListing Taken;
	Day.Market.Cancel(Smith.Id, Down, Taken);
	Day.Market.AdvanceTime(Day.Catalog, 10.5);

	TArray<uint8> Data;
	Day.Market.Write(Data);
	FDAStallMarket Loaded;
	FString Error;
	if (!TestTrue(TEXT("Reads back"), Loaded.Read(FDAStallMarket::SectionVersion, Data, Error)))
	{
		AddError(Error);
		return false;
	}
	const FDAStallListing* Before = Day.Market.Find(Kept);
	const FDAStallListing* After = Loaded.Find(Kept);
	TestTrue(TEXT("Listing kept as it was"), Before && After && After->Quantity == 2 && After->UnitPrice == 100 && After->Seller == Smith.Id
		&& After->HoursLeft == Before->HoursLeft && After->Town == Mill && After->SellerName == Before->SellerName);
	TestNull(TEXT("A session-only player's goods are not saved"), Loaded.Find(GuestListing));
	TestEqual(TEXT("Takings kept"), Loaded.GetWaitingCoins(), 95LL);
	const FDAMarketClaims* Waiting = Loaded.FindWaiting(Smith.Id, Ford);
	TestTrue(TEXT("Goods taken down kept"), Waiting && Waiting->CountItem(Sword) == 1);
	TArray<uint8> Again;
	Loaded.Write(Again);
	TestTrue(TEXT("Saves the same again"), Again == Data);

	// Every way of cutting it short must be refused and leave the market alone.
	int32 Accepted = 0;
	for (int32 Length = 0; Length < Data.Num(); ++Length)
	{
		const TArray<uint8> Cut(Data.GetData(), Length);
		Accepted += Loaded.Read(FDAStallMarket::SectionVersion, Cut, Error) ? 1 : 0;
	}
	TestEqual(TEXT("Cut saves refused"), Accepted, 0);
	TArray<uint8> Longer = Data;
	Longer.Add(0);
	TestFalse(TEXT("Extra bytes refused"), Loaded.Read(FDAStallMarket::SectionVersion, Longer, Error));
	TestFalse(TEXT("Unknown version refused"), Loaded.Read(FDAStallMarket::SectionVersion + 1, Data, Error));
	TestNotNull(TEXT("Market unchanged by bad saves"), Loaded.Find(Kept));

	// IDs are never used twice, so an old screen can't buy something else.
	FDAStallMarket& Market = Loaded;
	int64 NewId = 0;
	int64 Fee = 0;
	int64 Sink = 0;
	Market.Post(Day.Catalog, Day.Goods, Day.Rules, Day.Treasury, Buyer.Account, TEXT("Buyer"), Mill, Sword, 1, 100, 0, NewId, Fee, Sink);
	TestTrue(TEXT("New IDs go on from the old"), NewId > GuestListing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStallWearTest, "DA.Livelihoods.Stalls.WornGearStaysWorn", DALivelihoodTests::Flags)

bool FDAStallWearTest::RunTest(const FString& Parameters)
{
	using namespace DAStallMarketTests;
	FMarketDay Day;
	FTrader Smith(TEXT("Smith"), Day.Catalog, 1000);
	FTrader Buyer(TEXT("Buyer"), Day.Catalog, 5000);
	Smith.Bags.AddItem(Day.Catalog, Sword, 1);
	Smith.Bags.AddItem(Day.Catalog, Sword, 2, 30);
	Smith.Bags.AddItem(Day.Catalog, Sword, 1, 60);

	ExpectResult(*this, TEXT("No more than are worn like that"), Day.Post(Smith, Mill, Sword, 3, 100, 30), EDAStallResult::NotEnoughItems);
	ExpectResult(*this, TEXT("No wear nobody has"), Day.Post(Smith, Mill, Sword, 1, 100, 31), EDAStallResult::NotEnoughItems);
	ExpectResult(*this, TEXT("No negative wear"), Day.Post(Smith, Mill, Sword, 1, 100, -1), EDAStallResult::NotEnoughItems);
	TestEqual(TEXT("Refusals take no goods"), Smith.Bags.CountItem(Sword), 4);
	TestEqual(TEXT("Refusals take no coin"), Smith.Purse.GetCoins(), 1000LL);

	ExpectResult(*this, TEXT("Worn swords listed"), Day.Post(Smith, Mill, Sword, 2, 100, 30), EDAStallResult::Ok);
	const int64 Worn = Day.LastId;
	TestEqual(TEXT("The new one stays in the bags"), Smith.Bags.CountUnwornItem(Sword), 1);
	TestEqual(TEXT("and so does the more worn one"), Smith.Bags.CountWornItem(Sword, 60), 1);
	const FDAStallPage Page = Day.Market.Browse(Day.Catalog, Day.Goods, FDAStallQuery(), Buyer.Id, 10);
	TestTrue(TEXT("Buyers see the wear"), Page.Rows.Num() == 1 && Page.Rows[0].Wear == 30);

	ExpectResult(*this, TEXT("One bought"), Day.Buy(Buyer, Mill, Worn, 1), EDAStallResult::Ok);
	TestEqual(TEXT("The buyer gets it as worn as it was"), Buyer.Bags.CountWornItem(Sword, 30), 1);

	// Taken down and run out, with different wear, waiting in the same town.
	FDAStallListing Taken;
	ExpectResult(*this, TEXT("Taken down"), Day.Market.Cancel(Smith.Id, Worn, Taken), EDAStallResult::Ok);
	ExpectResult(*this, TEXT("The other listed"), Day.Post(Smith, Mill, Sword, 1, 100, 60), EDAStallResult::Ok);
	TestEqual(TEXT("It runs out"), Day.Market.AdvanceTime(Day.Catalog, 1000.0).Num(), 1);

	// Through a save on the way.
	TArray<uint8> Data;
	Day.Market.Write(Data);
	FString Error;
	TestTrue(TEXT("Reads back"), Day.Market.Read(FDAStallMarket::SectionVersion, Data, Error));
	ExpectResult(*this, TEXT("Collected"), Day.Collect(Smith, Mill), EDAStallResult::Ok);
	TestEqual(TEXT("Still only one as new"), Smith.Bags.CountUnwornItem(Sword), 1);
	TestEqual(TEXT("Taken down as worn as it was"), Smith.Bags.CountWornItem(Sword, 30), 1);
	TestEqual(TEXT("Ran out as worn as it was"), Smith.Bags.CountWornItem(Sword, 60), 1);

	// A designer can keep worn gear off the stalls.
	const int32 Full = Day.Catalog.FindItemDefinition(Sword)->MaxDurability;
	Smith.Bags.AddItem(Day.Catalog, Sword, 1, Full);
	Day.Rules.MinConditionPercent = 100.f;
	ExpectResult(*this, TEXT("Only as new: worn"), Day.Post(Smith, Mill, Sword, 1, 100, 30), EDAStallResult::TooWorn);
	ExpectResult(*this, TEXT("Only as new: new"), Day.Post(Smith, Mill, Sword, 1, 100), EDAStallResult::Ok);
	Day.Rules.MinConditionPercent = 1.f;
	ExpectResult(*this, TEXT("Not broken: broken"), Day.Post(Smith, Mill, Sword, 1, 100, Full), EDAStallResult::TooWorn);
	ExpectResult(*this, TEXT("Not broken: worn"), Day.Post(Smith, Mill, Sword, 1, 100, 30), EDAStallResult::Ok);
	Day.Rules.MinConditionPercent = 0.f;
	ExpectResult(*this, TEXT("Anything: broken"), Day.Post(Smith, Mill, Sword, 1, 100, Full), EDAStallResult::Ok);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStallMarksTest, "DA.Livelihoods.Stalls.CraftedGearKeepsItsMark", DALivelihoodTests::Flags)

bool FDAStallMarksTest::RunTest(const FString& Parameters)
{
	using namespace DAStallMarketTests;
	FMarketDay Day;
	FTrader Smith(TEXT("Smith"), Day.Catalog, 1000);
	FTrader Buyer(TEXT("Buyer"), Day.Catalog, 5000);
	const FDAInventorySlot Master = GiveCrafted(Smith, Day.Catalog, Sword, EDACraftQualityTier::Masterwork, 30);
	const FDAInventorySlot Fine = GiveCrafted(Smith, Day.Catalog, Sword, EDACraftQualityTier::Fine);
	const FDAInventorySlot Crude = GiveCrafted(Smith, Day.Catalog, Sword, EDACraftQualityTier::Crude);
	Smith.Bags.AddItem(Day.Catalog, Sword, 1);

	// Plain listings leave crafted copies alone, and a copy has to be the seller's.
	ExpectResult(*this, TEXT("Only one plain sword"), Day.Post(Smith, Mill, Sword, 2, 100), EDAStallResult::NotEnoughItems);
	ExpectResult(*this, TEXT("No plain sword worn like the masterwork"), Day.Post(Smith, Mill, Sword, 1, 100, 30), EDAStallResult::NotEnoughItems);
	ExpectResult(*this, TEXT("A copy is one item"), Day.Post(Smith, Mill, Sword, 2, 100, 0, Fine.Provenance.InstanceId), EDAStallResult::BadQuantity);
	ExpectResult(*this, TEXT("A copy nobody holds"), Day.Post(Smith, Mill, Sword, 1, 100, 0, FGuid::NewGuid()), EDAStallResult::NotEnoughItems);
	ExpectResult(*this, TEXT("Someone else's copy"), Day.Post(Buyer, Mill, Sword, 1, 100, 0, Fine.Provenance.InstanceId), EDAStallResult::NotEnoughItems);
	TestEqual(TEXT("Refusals take no goods"), Smith.Bags.CountItem(Sword), 4);
	TestEqual(TEXT("Refusals take no coin"), Smith.Purse.GetCoins(), 1000LL);
	ExpectResult(*this, TEXT("The plain one listed"), Day.Post(Smith, Mill, Sword, 1, 500), EDAStallResult::Ok);
	TestTrue(TEXT("Every crafted one stays"), Holds(Smith, Master) && Holds(Smith, Fine) && Holds(Smith, Crude));

	// Sold: the buyer sees what it is, and gets that very item. Its wear is read from the item, not from the request.
	ExpectResult(*this, TEXT("Masterwork listed"), Day.Post(Smith, Mill, Sword, 1, 100, 0, Master.Provenance.InstanceId), EDAStallResult::Ok);
	const int64 MasterId = Day.LastId;
	TestFalse(TEXT("It left the bags"), Holds(Smith, Master));
	const FDAStallPage Page = Day.Market.Browse(Day.Catalog, Day.Goods, FDAStallQuery(), Buyer.Id, 10);
	if (TestEqual(TEXT("Two for sale"), Page.Rows.Num(), 2))
	{
		const FDAStallRow& Row = Page.Rows[0];
		TestTrue(TEXT("Buyers see maker, quality and wear"), Row.Mark.MakerName == TEXT("Edda") && Row.Mark.bRated
			&& Row.Mark.Quality == EDACraftQualityTier::Masterwork && Row.Wear == 30);
		TestTrue(TEXT("but not the maker's account"), Row.Mark.MakerKey.IsEmpty());
		TestFalse(TEXT("The plain one has no mark"), Page.Rows[1].Mark.IsSet());
	}
	ExpectResult(*this, TEXT("Masterwork bought"), Day.Buy(Buyer, Mill, MasterId, 1), EDAStallResult::Ok);
	TestTrue(TEXT("The very same item"), Holds(Buyer, Master));

	// Taken down and run out, through a save while listed and another while waiting.
	ExpectResult(*this, TEXT("Fine one listed"), Day.Post(Smith, Mill, Sword, 1, 100, 0, Fine.Provenance.InstanceId), EDAStallResult::Ok);
	const int64 FineId = Day.LastId;
	ExpectResult(*this, TEXT("Crude one listed"), Day.Post(Smith, Mill, Sword, 1, 100, 0, Crude.Provenance.InstanceId), EDAStallResult::Ok);
	FString Error;
	auto SaveAndLoad = [this, &Day, &Error]()
	{
		TArray<uint8> Data;
		Day.Market.Write(Data);
		int32 Accepted = 0;
		for (int32 Length = 0; Length < Data.Num(); ++Length)
		{
			FDAStallMarket Scratch;
			Accepted += Scratch.Read(FDAStallMarket::SectionVersion, TArray<uint8>(Data.GetData(), Length), Error) ? 1 : 0;
		}
		TestEqual(TEXT("Cut saves refused"), Accepted, 0);
		FDAStallMarket Loaded;
		TestTrue(TEXT("Reads back"), Loaded.Read(FDAStallMarket::SectionVersion, Data, Error));
		Day.Market = MoveTemp(Loaded);
	};
	SaveAndLoad();
	FDAStallListing Taken;
	ExpectResult(*this, TEXT("Taken down"), Day.Market.Cancel(Smith.Id, FineId, Taken), EDAStallResult::Ok);
	TestEqual(TEXT("The others run out"), Day.Market.AdvanceTime(Day.Catalog, 1000.0).Num(), 2);
	SaveAndLoad();
	TestEqual(TEXT("All three wait"), Day.Market.CountGoods(Sword), 3LL);

	// Room for one at a time: nothing may lose its mark by waiting longer.
	Smith.Bags.Initialize(1);
	ExpectResult(*this, TEXT("One fits"), Day.Collect(Smith, Mill), EDAStallResult::Ok);
	TestTrue(TEXT("The rest waits"), Day.LastCollected.bSomethingLeft && Day.Market.CountGoods(Sword) == 2);
	const FDAInventorySlot First = Smith.Bags.Slots[0];
	Smith.Bags.Initialize(3);
	Smith.Bags.AddStack(Day.Catalog, First);
	ExpectResult(*this, TEXT("The rest fits"), Day.Collect(Smith, Mill), EDAStallResult::Ok);
	TestTrue(TEXT("Both crafted ones came back as they were"), Holds(Smith, Fine) && Holds(Smith, Crude));
	TestEqual(TEXT("and one plain one"), Smith.Bags.CountWornItem(Sword, 0), 1);

	// Quality changes how much durability is full, so also how worn an item counts as.
	const UDAItemDefinition* Item = Day.Catalog.FindItemDefinition(Sword);
	const int32 Full = FDAQualityEffects::Get().MaxDurability(Item->MaxDurability, Master.Provenance);
	TestEqual(TEXT("Worn right through"), FDAStallGoods::GetConditionPercent(*Item, Full, Master.Provenance), 0.f);
	TestEqual(TEXT("As new"), FDAStallGoods::GetConditionPercent(*Item, 0, Master.Provenance), 100.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStallVersion2SaveTest, "DA.Livelihoods.Stalls.ReadsSavesFromBeforeMarks", DALivelihoodTests::Flags)

bool FDAStallVersion2SaveTest::RunTest(const FString& Parameters)
{
	using namespace DAStallMarketTests;
	const FDATraderId Smith = FDATraderId::Player(TEXT("Smith"));
	// Version 2, byte for byte: one worn listing, then one worn sword waiting.
	FDASaveWriter W;
	W.WriteI64(8);
	W.WriteI32(1);
	W.WriteI64(7);
	W.WriteName(Mill);
	W.WriteU8(static_cast<uint8>(Smith.Kind));
	W.WriteName(Smith.Key);
	W.WriteString(TEXT("Smith"));
	W.WriteI32(0);
	W.WriteName(Sword);
	W.WriteI32(2);
	W.WriteI32(30);
	W.WriteI64(100);
	W.WriteU64(0x4024000000000000ULL); // 10.0 hours.
	W.WriteBool(false);
	W.WriteI32(1);
	W.WriteName(Mill);
	W.WriteU8(static_cast<uint8>(Smith.Kind));
	W.WriteName(Smith.Key);
	W.WriteI64(50);
	W.WriteI32(1);
	W.WriteName(Sword);
	W.WriteI64(1);
	W.WriteI32(60);

	FDAStallMarket Market;
	FString Error;
	if (!TestTrue(TEXT("A version 2 save reads"), Market.Read(2, W.GetBuffer(), Error)))
	{
		AddError(Error);
		return false;
	}
	const FDAStallListing* Listing = Market.Find(7);
	TestTrue(TEXT("Its listing is kept, unmarked"), Listing && Listing->Quantity == 2 && Listing->Wear == 30 && Listing->UnitPrice == 100
		&& Listing->HoursLeft == 10.0 && !Listing->Mark.IsSet());
	const FDAMarketClaims* Waiting = Market.FindWaiting(Smith, Mill);
	TestTrue(TEXT("So are its waiting goods"), Waiting && Waiting->Coins == 50 && Waiting->Items.Num() == 1 && Waiting->Items[0].Count == 1
		&& Waiting->Items[0].Wear == 60 && Waiting->Items[0].Marks.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStallOldSaveTest, "DA.Livelihoods.Stalls.ReadsSavesFromBeforeWear", DALivelihoodTests::Flags)

bool FDAStallOldSaveTest::RunTest(const FString& Parameters)
{
	using namespace DAStallMarketTests;
	const FDATraderId Smith = FDATraderId::Player(TEXT("Smith"));
	auto WriteSmith = [&Smith](FDASaveWriter& W)
	{
		W.WriteU8(static_cast<uint8>(Smith.Kind));
		W.WriteName(Smith.Key);
	};
	// Version 1, byte for byte: one listing, then one sword waiting.
	FDASaveWriter W;
	W.WriteI64(8);
	W.WriteI32(1);
	W.WriteI64(7);
	W.WriteName(Mill);
	WriteSmith(W);
	W.WriteString(TEXT("Smith"));
	W.WriteI32(0);
	W.WriteName(Sword);
	W.WriteI32(2);
	W.WriteI64(100);
	W.WriteU64(0x4024000000000000ULL); // 10.0 hours.
	W.WriteBool(false);
	W.WriteI32(1);
	W.WriteName(Mill);
	WriteSmith(W);
	W.WriteI64(50);
	W.WriteI32(1);
	W.WriteName(Sword);
	W.WriteI64(1);

	FDAStallMarket Market;
	FString Error;
	if (!TestTrue(TEXT("An older save reads"), Market.Read(1, W.GetBuffer(), Error)))
	{
		AddError(Error);
		return false;
	}
	const FDAStallListing* Listing = Market.Find(7);
	TestTrue(TEXT("Its listing is as new"), Listing && Listing->Quantity == 2 && Listing->Wear == 0 && Listing->UnitPrice == 100 && Listing->HoursLeft == 10.0);
	const FDAMarketClaims* Waiting = Market.FindWaiting(Smith, Mill);
	TestTrue(TEXT("So are its waiting goods"), Waiting && Waiting->Coins == 50 && Waiting->Items.Num() == 1 && Waiting->Items[0].Count == 1 && Waiting->Items[0].Wear == 0);
	TestFalse(TEXT("There is no version 0"), Market.Read(0, W.GetBuffer(), Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATownTreasuryTest, "DA.Livelihoods.Stalls.Treasury", DALivelihoodTests::Flags)

bool FDATownTreasuryTest::RunTest(const FString& Parameters)
{
	using namespace DAStallMarketTests;
	FDATownTreasury Treasury;
	TestEqual(TEXT("Paid in"), Treasury.Deposit(Mill, 100), 100LL);
	TestEqual(TEXT("No town, no coin"), Treasury.Deposit(NAME_None, 100), 0LL);
	TestEqual(TEXT("Nothing negative"), Treasury.Deposit(Mill, -5), 0LL);
	TestFalse(TEXT("Can't overspend"), Treasury.Withdraw(Mill, 101));
	TestFalse(TEXT("Can't spend another town's coin"), Treasury.Withdraw(Ford, 1));
	TestTrue(TEXT("Spends"), Treasury.Withdraw(Mill, 40));
	TestEqual(TEXT("A full purse takes only what fits"), Treasury.Deposit(Ford, FDACoinPurse::MaxCoins) + Treasury.Deposit(Ford, 5), FDACoinPurse::MaxCoins);

	TArray<uint8> Data;
	Treasury.Write(Data);
	FDATownTreasury Loaded;
	FString Error;
	TestTrue(TEXT("Reads back"), Loaded.Read(FDATownTreasury::SectionVersion, Data, Error));
	TestEqual(TEXT("Same coin"), Loaded.GetCoins(Mill), 60LL);
	Data.Pop();
	TestFalse(TEXT("Cut save refused"), Loaded.Read(FDATownTreasury::SectionVersion, Data, Error));
	TestEqual(TEXT("and changes nothing"), Loaded.GetCoins(Mill), 60LL);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStallPlannerTest, "DA.Livelihoods.Stalls.Planner", DALivelihoodTests::Flags)

bool FDAStallPlannerTest::RunTest(const FString& Parameters)
{
	const FVector Centre(1000.0, -2000.0, 50.0);
	const TArray<FTransform> Spots = FDAStallPlanner::PlanSpots(Centre, 700.f, 450.f, 40);
	TestEqual(TEXT("Enough spots"), Spots.Num(), 40);
	double Closest = TNumericLimits<double>::Max();
	bool bAllFaceIn = true;
	for (int32 A = 0; A < Spots.Num(); ++A)
	{
		const FVector ToCentre = (Centre - Spots[A].GetLocation()).GetSafeNormal();
		bAllFaceIn &= FVector::DotProduct(Spots[A].GetUnitAxis(EAxis::X), ToCentre) > 0.99;
		for (int32 B = A + 1; B < Spots.Num(); ++B)
		{
			Closest = FMath::Min(Closest, FVector::Dist(Spots[A].GetLocation(), Spots[B].GetLocation()));
		}
	}
	TestTrue(TEXT("Every stall faces the square"), bAllFaceIn);
	// A straight line between neighbours is a little shorter than the arc.
	TestTrue(TEXT("Nobody stands on another"), Closest > 380.0);
	TestEqual(TEXT("None asked for"), FDAStallPlanner::PlanSpots(Centre, 700.f, 450.f, 0).Num(), 0);
	return true;
}

#endif
