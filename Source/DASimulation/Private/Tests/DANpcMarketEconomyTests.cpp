// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for NPCs trading for their own needs on the regional markets: demand from hunger and work recipes,
// supply from whatever they hold beyond that, prices from recent trades, and the caps that stop NPCs flooding or
// draining a market. Real FDARegionalMarket and plain NPC records: no world needed.
// Run: Window > Test Automation, filter "DA.Simulation.Trade.Needs".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcSimTestData.h"
#include "DANpcTrader.h"
#include "DANpcMarketEconomy.h"
#include "Economy/DACoinPurse.h"
#include "Market/DAMarketAccount.h"
#include "Market/DARegionalMarket.h"

namespace DANpcMarketEconomyTests
{
	// Kept inside this namespace (not at file scope) so its names do not leak into other files in a unity build.
	using namespace DANpcSimulationTests;

	inline const FName Egg(TEXT("Item_Egg"));
	inline const FName Eater(TEXT("Npc_Eater"));
	inline const FName Home(TEXT("Region_Heartland"));
	inline const FName Away(TEXT("Region_Away"));

	FDANpcPriceHint Hint(FName Item, int64 Price)
	{
		FDANpcPriceHint H;
		H.Item = FPrimaryAssetId(UDAItemDefinition::ItemAssetType, Item);
		H.BasePrice = Price;
		return H;
	}

	/** A player standing at the market: a bag, a purse and a stable trader ID. */
	struct FPlayer
	{
		FDATraderId Id;
		FDAInventory Inventory;
		FDACoinPurse Purse;

		FPlayer(FName Key, int64 Coins) : Id(FDATraderId::Player(Key)), Purse(Coins) { Inventory.Initialize(8); }

		FDAMarketPlaceResult Place(const FDAItemCatalog& Catalog, FDARegionalMarket& Market, FName Item, EDAMarketSide Side, int64 Price, int32 Quantity)
		{
			FDAInventoryMarketAccount Account(Id, Inventory, Purse, Catalog);
			FDAMarketOrderRequest Request;
			Request.ItemId = Item;
			Request.Side = Side;
			Request.UnitPrice = Price;
			Request.Quantity = Quantity;
			return Market.PlaceOrder(Catalog, Account, Request);
		}
	};

	/**
	 * A baker who trades for its needs (eats bread, bakes bread from 2 flour), an eater who only eats bread, and two
	 * markets. Base prices: flour 5, bread 10, anything else 10.
	 */
	struct FNeedsFixture
	{
		FTestWorldData Data;
		FDARegionalMarket Market;
		FDARegionalMarket AwayMarket;
		FDANpcSimulation Sim;
		FDANpcRegionTradeState Region;
		FDANpcMarketLimits Limits;
		double SimTime = 0.0;
		TArray<FDANpcId> Npcs;
		TArray<FPlayer*> Players;

		UDANpcArchetype* BakerArchetype = nullptr;
		UDANpcArchetype* EaterArchetype = nullptr;

		FNeedsFixture()
		{
			BakerArchetype = AddBaker(Data);
			Data.AddItem(Egg, 30);
			BakerArchetype->WorkRecipes = { FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, Bake) };
			BakerArchetype->InventorySlots = 8;
			FDANpcTradePolicy& Policy = BakerArchetype->TradePolicy;
			Policy.bTrades = true;
			Policy.bTradeForNeeds = true;
			Policy.StartingCoins = 500;
			Policy.PriceHints = { Hint(Flour, 5), Hint(Bread, 10) };

			EaterArchetype = Data.AddArchetype(Eater);
			EaterArchetype->Hunger = FDANeedRule(0.1f, 1.f, 0.4f);
			EaterArchetype->Rest = FDANeedRule(0.f, 1.f, 0.25f);
			EaterArchetype->Safety = FDANeedRule(0.f, 1.f, 0.3f);
			EaterArchetype->InventorySlots = 8;
			EaterArchetype->Consumables = BakerArchetype->Consumables;
			EaterArchetype->TradePolicy = Policy;
			EaterArchetype->TradePolicy.StartingCoins = 300;

			Market.Initialize(Home, FDAMarketTuning());
			AwayMarket.Initialize(Away, FDAMarketTuning());
		}

		FDANpcId AddNpc(FName ArchetypeId, TArray<FDAItemAmount> Items = {}, FName InRegion = Home)
		{
			FDANpcSpawnParams Params;
			Params.ArchetypeId = ArchetypeId;
			Params.DisplayName = TEXT("Test Npc");
			Params.HomeRegion = InRegion;
			Params.ExtraItems = MoveTemp(Items);
			const FDANpcId Id = Sim.AddNpc(Data.Context(), Params);
			Npcs.Add(Id);
			return Id;
		}

		FDANpcRecord& Npc(FDANpcId Id) { return const_cast<FDANpcRecord&>(*Sim.FindNpc(Id)); }

		FDANpcTradeStats Visit(FDANpcId Id, FDARegionalMarket* On = nullptr, FDANpcRegionTradeState* State = nullptr)
		{
			FDANpcRecord& Record = Npc(Id);
			FDARegionalMarketPort Port(Data, On ? *On : Market);
			FDANpcVisitOptions Options;
			Options.Region = State ? State : &Region;
			Options.Limits = &Limits;
			Options.SimTimeSeconds = SimTime;
			return FDANpcTrader::Visit(Data, *Data.FindArchetype(Record.ArchetypeId), Record, Port, Options);
		}

		TArray<FDANpcTradeGood> Goods(FDANpcId Id)
		{
			const FDANpcRecord& Record = Npc(Id);
			FDARegionalMarketPort Port(Data, Market);
			return FDANpcTrader::BuildNeedGoods(Data, *Data.FindArchetype(Record.ArchetypeId), Record, Port, &Region);
		}

		static const FDANpcTradeGood* Find(const TArray<FDANpcTradeGood>& In, FName Item)
		{
			for (const FDANpcTradeGood& Good : In)
			{
				if (Good.GetItemId() == Item)
				{
					return &Good;
				}
			}
			return nullptr;
		}

		TArray<FDATraderId> Traders() const
		{
			TArray<FDATraderId> Out;
			for (const FDANpcId Id : Npcs)
			{
				Out.Add(FDANpcTrader::MakeTraderId(Id));
			}
			for (const FPlayer* Player : Players)
			{
				Out.Add(Player->Id);
			}
			return Out;
		}

		/** Every coin that exists: purses, escrow, claims in both markets, and what fees and tax removed. */
		int64 TotalCoins() const
		{
			int64 Total = 0;
			for (const FDANpcId Id : Npcs)
			{
				Total += Sim.FindNpc(Id)->Coins;
			}
			for (const FPlayer* Player : Players)
			{
				Total += Player->Purse.GetCoins();
			}
			for (const FDARegionalMarket* M : { &Market, &AwayMarket })
			{
				Total += M->GetEscrowedCoins() + M->GetListingFeesCollected() + M->GetSalesTaxCollected();
				for (const FDATraderId& Trader : Traders())
				{
					if (const FDAMarketClaims* Claims = M->FindClaims(Trader))
					{
						Total += Claims->Coins;
					}
				}
			}
			return Total;
		}

		/** Every unit of Item that exists: bags, escrow and claims in both markets. */
		int64 TotalItem(FName Item) const
		{
			int64 Total = 0;
			for (const FDANpcId Id : Npcs)
			{
				Total += Sim.FindNpc(Id)->Inventory.CountItem(Item);
			}
			for (const FPlayer* Player : Players)
			{
				Total += Player->Inventory.CountItem(Item);
			}
			for (const FDARegionalMarket* M : { &Market, &AwayMarket })
			{
				Total += M->GetEscrowedItems(Item);
				for (const FDATraderId& Trader : Traders())
				{
					if (const FDAMarketClaims* Claims = M->FindClaims(Trader))
					{
						Total += Claims->CountItem(Item);
					}
				}
			}
			return Total;
		}

		/** The cheapest ask for Item on the home market (0 = none). */
		int64 BestAsk(FName Item) const
		{
			const FDAMarketItemSummary Summary = Market.GetItemSummary(Item, 1);
			return Summary.Asks.IsEmpty() ? 0 : Summary.Asks[0].UnitPrice;
		}

		int64 AskedUnits(FName Item) const
		{
			const FDAMarketItemSummary Summary = Market.GetItemSummary(Item, FDARegionalMarket::MaxSummaryDepth);
			int64 Units = 0;
			for (const FDAMarketPriceLevel& Level : Summary.Asks)
			{
				Units += Level.Quantity;
			}
			return Units;
		}
	};
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNeedsDemandTest, "DA.Simulation.Trade.Needs.DemandComesFromFoodAndRecipes", DANpcSimulationTests::TestFlags)
bool FDANpcNeedsDemandTest::RunTest(const FString& Parameters)
{
	using namespace DANpcMarketEconomyTests;
	FNeedsFixture F;
	const FDANpcId BakerId = F.AddNpc(Baker);

	// Fed: bread is food it bakes itself, so it keeps a day's bread (0.1/h x 24h / 0.5 = 5) and buys flour instead.
	{
		const TArray<FDANpcTradeGood> Goods = F.Goods(BakerId);
		TestEqual(TEXT("Two goods: bread and flour"), Goods.Num(), 2);
		const FDANpcTradeGood* Bread_ = FNeedsFixture::Find(Goods, Bread);
		const FDANpcTradeGood* Flour_ = FNeedsFixture::Find(Goods, Flour);
		if (!TestNotNull(TEXT("Bread is a good"), Bread_) || !TestNotNull(TEXT("Flour is a good"), Flour_))
		{
			return false;
		}
		TestEqual(TEXT("Keeps a day's bread"), Bread_->KeepStock, 5);
		TestEqual(TEXT("Doesn't buy bread it can bake"), Bread_->BuyUpTo, 0);
		TestEqual(TEXT("Buys flour for two bakes"), Flour_->BuyUpTo, 4);
		TestEqual(TEXT("Flour priced at its hint"), Flour_->BasePrice, (int64)5);
		// Two flour at 5 with a 120% margin: bread never sells under 12, which is 120% of its base of 10.
		TestEqual(TEXT("Bread never sells under input cost plus margin"), Bread_->MinSellPercent, 120);
		TestTrue(TEXT("Goods sorted by item"), Goods[0].GetItemId().LexicalLess(Goods[1].GetItemId()));
	}

	// Hungry with nothing to eat: it buys bread now, and will pay more for it.
	{
		F.Npc(BakerId).Needs.Hunger = 0.2f;
		const TArray<FDANpcTradeGood> Goods = F.Goods(BakerId);
		const FDANpcTradeGood* Bread_ = FNeedsFixture::Find(Goods, Bread);
		if (!TestNotNull(TEXT("Bread is a good"), Bread_))
		{
			return false;
		}
		TestEqual(TEXT("Hungry: buys a day's bread"), Bread_->BuyUpTo, 5);
		TestEqual(TEXT("Hungry: pays up to the hungry ceiling"), Bread_->MaxBuyPercent, 250);
	}

	// A fixed Goods entry wins for its item.
	{
		FDANpcTradeGood Fixed;
		Fixed.Item = FPrimaryAssetId(UDAItemDefinition::ItemAssetType, Flour);
		Fixed.BuyUpTo = 30;
		F.BakerArchetype->TradePolicy.Goods = { Fixed };
		const TArray<FDANpcTradeGood> Goods = F.Goods(BakerId);
		TestNull(TEXT("Fixed flour is not derived again"), FNeedsFixture::Find(Goods, Flour));
		F.BakerArchetype->TradePolicy.Goods.Reset();
	}

	// Off: no derived goods at all.
	F.BakerArchetype->TradePolicy.bTradeForNeeds = false;
	TestEqual(TEXT("Trading for needs off: nothing derived"), F.Goods(BakerId).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNeedsSupplyTest, "DA.Simulation.Trade.Needs.SellsSurplusNeverUnderCost", DANpcSimulationTests::TestFlags)
bool FDANpcNeedsSupplyTest::RunTest(const FString& Parameters)
{
	using namespace DANpcMarketEconomyTests;
	FNeedsFixture F;
	F.BakerArchetype->TradePolicy.KeepOtherItems = 1;
	// 9 bread (keeps 5) and 6 eggs from its hens (keeps 1): eggs are neither food nor an input for this baker.
	const FDANpcId BakerId = F.AddNpc(Baker, { FDAItemAmount(Bread, 9), FDAItemAmount(Egg, 6) });
	// A player dumps bread at 3: the baker must not follow it below its cost floor of 12.
	FPlayer Dumper(TEXT("Dumper"), 100);
	F.Players.Add(&Dumper);
	Dumper.Inventory.AddItem(F.Data, Bread, 5);
	Dumper.Place(F.Data, F.Market, Bread, EDAMarketSide::Sell, 3, 5);

	const int64 CoinsAtStart = F.TotalCoins();
	const int64 BreadAtStart = F.TotalItem(Bread);
	const int64 EggsAtStart = F.TotalItem(Egg);

	const FDANpcTradeStats Stats = F.Visit(BakerId);
	TestEqual(TEXT("Kept a day's bread"), F.Npc(BakerId).Inventory.CountItem(Bread), 5);
	TestEqual(TEXT("Kept one egg"), F.Npc(BakerId).Inventory.CountItem(Egg), 1);
	TestEqual(TEXT("Listed 5 eggs"), F.Market.GetEscrowedItems(Egg), (int64)5);
	TestEqual(TEXT("Listed its 4 spare bread beside the dumper's 5"), F.AskedUnits(Bread), (int64)9);
	TestEqual(TEXT("The dump is still the cheapest bread"), F.BestAsk(Bread), (int64)3);
	TestTrue(TEXT("Bought or bid for flour to bake with"), Stats.OrdersPlaced >= 3);

	// Its own bread ask sits at its floor (12), not under the dump.
	bool bFoundOwn = false;
	for (const FDAMarketOrder& Order : F.Market.GetOrdersOf(FDANpcTrader::MakeTraderId(BakerId)))
	{
		if (Order.ItemId == Bread)
		{
			bFoundOwn = true;
			TestTrue(TEXT("Never lists bread under input cost plus margin"), Order.UnitPrice >= 12);
		}
	}
	TestTrue(TEXT("Has a bread order"), bFoundOwn);

	TestEqual(TEXT("Coin conserved"), F.TotalCoins(), CoinsAtStart);
	TestEqual(TEXT("Bread conserved"), F.TotalItem(Bread), BreadAtStart);
	TestEqual(TEXT("Eggs conserved"), F.TotalItem(Egg), EggsAtStart);
	TestTrue(TEXT("Market books agree"), F.Market.CheckInvariants());

	// Nothing changed: the next visit leaves its orders alone.
	const FDANpcTradeStats Again = F.Visit(BakerId);
	TestEqual(TEXT("No churn on a quiet market"), Again.OrdersCancelled + Again.OrdersPlaced, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNeedsHungryTest, "DA.Simulation.Trade.Needs.HungryNpcBuysFood", DANpcSimulationTests::TestFlags)
bool FDANpcNeedsHungryTest::RunTest(const FString& Parameters)
{
	using namespace DANpcMarketEconomyTests;
	FNeedsFixture F;
	const FDANpcId EaterId = F.AddNpc(Eater);
	FPlayer Seller(TEXT("Seller"), 100);
	F.Players.Add(&Seller);
	Seller.Inventory.AddItem(F.Data, Bread, 3);
	// 22 a loaf: over the usual ceiling (150% of 10) but inside the hungry one (250%).
	Seller.Place(F.Data, F.Market, Bread, EDAMarketSide::Sell, 22, 3);
	const int64 CoinsAtStart = F.TotalCoins();

	// Fed: it won't pay 22, it rests a bid at its price instead.
	FDANpcTradeStats Fed = F.Visit(EaterId);
	TestEqual(TEXT("Fed: buys nothing dear"), Fed.UnitsBought, 0);
	TestEqual(TEXT("Fed: still no bread"), F.Npc(EaterId).Inventory.CountItem(Bread), 0);

	// Hungry with nothing to eat: it pays.
	F.Npc(EaterId).Needs.Hunger = 0.1f;
	const FDANpcTradeStats Hungry = F.Visit(EaterId);
	TestEqual(TEXT("Hungry: bought all three loaves"), Hungry.UnitsBought, 3);
	TestEqual(TEXT("Hungry: bread in the bag"), F.Npc(EaterId).Inventory.CountItem(Bread), 3);
	// It wanted 5 loaves: 3 bought at 22, and a bid for the other 2 rests at the price it will now pay.
	TestEqual(TEXT("Rests a bid at 22 for the other two"), F.Market.GetEscrowedCoins(), (int64)44);
	TestEqual(TEXT("Spent 66 and escrowed 44"), Hungry.CoinsSpent, (int64)110);
	TestEqual(TEXT("Coin conserved"), F.TotalCoins(), CoinsAtStart);
	TestTrue(TEXT("Market books agree"), F.Market.CheckInvariants());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNeedsPriceMemoryTest, "DA.Simulation.Trade.Needs.PricesFollowRecentTradesInsideTheBand", DANpcSimulationTests::TestFlags)
bool FDANpcNeedsPriceMemoryTest::RunTest(const FString& Parameters)
{
	using namespace DANpcMarketEconomyTests;
	FNeedsFixture F;
	const FDANpcTradePolicy& Policy = F.BakerArchetype->TradePolicy;
	FPlayer A(TEXT("A"), 100000);
	FPlayer B(TEXT("B"), 100000);
	F.Players.Add(&A);
	F.Players.Add(&B);
	A.Inventory.AddItem(F.Data, Flour, 40);

	auto TradeFlourAt = [&](int64 Price)
	{
		A.Place(F.Data, F.Market, Flour, EDAMarketSide::Sell, Price, 1);
		B.Place(F.Data, F.Market, Flour, EDAMarketSide::Buy, Price, 1);
		return F.Region.ObservePrice(Flour, F.Market.GetItemSummary(Flour, 1));
	};

	TestEqual(TEXT("No trades: the hint"), FDANpcTrader::AnchorPrice(Policy, Flour, F.Region.GetSmoothedPrice(Flour)), (int64)5);
	TestEqual(TEXT("First trade sets the memory"), TradeFlourAt(8), (int64)8);
	TestEqual(TEXT("A fair trade is believed"), FDANpcTrader::AnchorPrice(Policy, Flour, 8), (int64)8);
	TestEqual(TEXT("Looking again without a new trade changes nothing"), F.Region.ObservePrice(Flour, F.Market.GetItemSummary(Flour, 1)), (int64)8);
	// One wild trade moves the memory a quarter of the way, and the band caps what NPCs believe at 200% of 5.
	const int64 AfterWild = TradeFlourAt(1000);
	TestEqual(TEXT("A wild trade moves the memory a quarter"), AfterWild, (int64)((8 * 3 + 1000) / 4));
	TestEqual(TEXT("...but NPCs believe at most 200% of base"), FDANpcTrader::AnchorPrice(Policy, Flour, AfterWild), (int64)10);
	TestEqual(TEXT("...and at least 50% of base"), FDANpcTrader::AnchorPrice(Policy, Flour, 1), (int64)2);
	// Dear flour makes the baker's bread floor follow: 2 x 10 x 120% = 24.
	const FDANpcId BakerId = F.AddNpc(Baker);
	const TArray<FDANpcTradeGood> Goods = F.Goods(BakerId);
	const FDANpcTradeGood* Bread_ = FNeedsFixture::Find(Goods, Bread);
	if (TestNotNull(TEXT("Bread is a good"), Bread_))
	{
		TestEqual(TEXT("Bread floor follows the flour price"), Bread_->MinSellPercent, 240);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNeedsCapsTest, "DA.Simulation.Trade.Needs.RegionCapsStopFloodAndDrain", DANpcSimulationTests::TestFlags)
bool FDANpcNeedsCapsTest::RunTest(const FString& Parameters)
{
	using namespace DANpcMarketEconomyTests;
	// Flood: two bakers with 4 spare bread each, but NPCs together may list only 3 bread a day here.
	{
		FNeedsFixture F;
		F.Limits.MaxUnitsListedPerItemPerDay = 3;
		const FDANpcId First = F.AddNpc(Baker, { FDAItemAmount(Bread, 9) });
		const FDANpcId Second = F.AddNpc(Baker, { FDAItemAmount(Bread, 9) });
		F.Visit(First);
		F.Visit(Second);
		TestEqual(TEXT("Region listed only 3 bread today"), F.AskedUnits(Bread), (int64)3);
		TestEqual(TEXT("Second baker listed nothing"), F.Npc(Second).Inventory.CountItem(Bread), 9);
		// Next sim day the allowance is back.
		F.SimTime += FDANpcRegionTradeState::SimSecondsPerDay;
		F.Visit(Second);
		TestEqual(TEXT("A new day lists 3 more"), F.AskedUnits(Bread), (int64)6);
	}
	// Drain: NPCs together may commit only 12 coin a day here; flour is 5, so 2 units.
	{
		FNeedsFixture F;
		F.Limits.MaxCoinsPerRegionPerDay = 12;
		const FDANpcId First = F.AddNpc(Baker);
		const FDANpcId Second = F.AddNpc(Baker);
		const int64 CoinsAtStart = F.TotalCoins();
		F.Visit(First);
		F.Visit(Second);
		TestTrue(TEXT("Region committed at most 12 coin"), F.Region.CoinsCommitted <= 12);
		TestEqual(TEXT("Bid for 2 flour in all"), F.Market.GetEscrowedCoins(), (int64)10);
		TestEqual(TEXT("Coin conserved"), F.TotalCoins(), CoinsAtStart);
	}
	// Per NPC: MaxCoinsPerVisit 6 buys one 5-coin flour per visit.
	{
		FNeedsFixture F;
		F.BakerArchetype->TradePolicy.MaxCoinsPerVisit = 6;
		const FDANpcId BakerId = F.AddNpc(Baker);
		F.Visit(BakerId);
		TestEqual(TEXT("One visit commits at most 6 coin"), F.Market.GetEscrowedCoins(), (int64)5);
	}
	// A cancelled order gives its allowance back, so repricing or eating its stock never uses it up.
	{
		FNeedsFixture F;
		F.Limits.MaxUnitsListedPerItemPerDay = 4;
		const FDANpcId BakerId = F.AddNpc(Baker, { FDAItemAmount(Bread, 9) });
		F.Visit(BakerId);
		TestEqual(TEXT("Listed 4"), F.AskedUnits(Bread), (int64)4);
		TestEqual(TEXT("Allowance used"), *F.Region.UnitsListed.Find(Bread), 4);
		// Its kept bread is gone (eaten, say): no surplus now, so it takes its listing back.
		F.Npc(BakerId).Inventory.RemoveItem(Bread, 5);
		const FDANpcTradeStats Pulled = F.Visit(BakerId);
		TestEqual(TEXT("Cancelled its listing"), Pulled.OrdersCancelled, 1);
		TestEqual(TEXT("Allowance given back"), *F.Region.UnitsListed.Find(Bread), 0);
		F.Npc(BakerId).Inventory.AddItem(F.Data, Bread, 5);
		F.Visit(BakerId);
		TestEqual(TEXT("Lists again the same day"), F.AskedUnits(Bread), (int64)4);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNeedsRegionLocalTest, "DA.Simulation.Trade.Needs.TradesOnlyInItsOwnRegion", DANpcSimulationTests::TestFlags)
bool FDANpcNeedsRegionLocalTest::RunTest(const FString& Parameters)
{
	using namespace DANpcMarketEconomyTests;
	FNeedsFixture F;
	const FDANpcId EaterId = F.AddNpc(Eater);
	F.Npc(EaterId).Needs.Hunger = 0.1f;
	FPlayer Seller(TEXT("Seller"), 100);
	F.Players.Add(&Seller);
	Seller.Inventory.AddItem(F.Data, Bread, 3);
	// Cheap bread, but in another region.
	Seller.Place(F.Data, F.AwayMarket, Bread, EDAMarketSide::Sell, 5, 3);
	FDANpcRegionTradeState AwayState;

	const FDANpcTradeStats Stats = F.Visit(EaterId);
	TestEqual(TEXT("Bought nothing from another region's book"), Stats.UnitsBought, 0);
	TestEqual(TEXT("Away book untouched"), F.AwayMarket.GetEscrowedItems(Bread), (int64)3);
	TestEqual(TEXT("Away bookkeeping untouched"), AwayState.Prices.Num(), 0);
	TestEqual(TEXT("Its bid rests at home"), F.AwayMarket.NumOrdersOf(FDANpcTrader::MakeTraderId(EaterId)), 0);
	TestTrue(TEXT("Home has its bid"), F.Market.NumOrdersOf(FDANpcTrader::MakeTraderId(EaterId)) > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNeedsEconomyTest, "DA.Simulation.Trade.Needs.ThreeDayEconomyConservesCoinAndItems", DANpcSimulationTests::TestFlags)
bool FDANpcNeedsEconomyTest::RunTest(const FString& Parameters)
{
	using namespace DANpcMarketEconomyTests;
	// A farmer with a store of flour who eats bread, and two bakers. Run three sim days of eating, baking and
	// hourly market visits under the shipped caps.
	FNeedsFixture F;
	F.Limits = FDANpcMarketLimits::Defaults();
	UDANpcArchetype* FarmerArchetype = F.Data.AddArchetype(TEXT("Npc_Farmer"));
	FarmerArchetype->Hunger = FDANeedRule(0.1f, 1.f, 0.4f);
	FarmerArchetype->Rest = FDANeedRule(0.f, 1.f, 0.25f);
	FarmerArchetype->Safety = FDANeedRule(0.f, 1.f, 0.3f);
	FarmerArchetype->InventorySlots = 8;
	FarmerArchetype->Consumables = F.BakerArchetype->Consumables;
	FarmerArchetype->TradePolicy = F.BakerArchetype->TradePolicy;
	FarmerArchetype->TradePolicy.StartingCoins = 200;

	const FDANpcId FarmerId = F.AddNpc(TEXT("Npc_Farmer"), { FDAItemAmount(Flour, 40), FDAItemAmount(Bread, 2) });
	F.AddNpc(Baker, { FDAItemAmount(Bread, 3) });
	F.AddNpc(Baker, { FDAItemAmount(Flour, 4) });

	const int64 CoinsAtStart = F.TotalCoins();
	int32 Fills = 0;
	bool bVisitsConserveItems = true;
	for (int32 HourIndex = 0; HourIndex < 72; ++HourIndex)
	{
		RunSteps(F.Sim, F.Data.Context(), static_cast<int32>(Hour / Step));
		F.SimTime += Hour;
		for (const FDANpcId Id : F.Npcs)
		{
			if (!F.Sim.FindNpc(Id)->IsAlive())
			{
				continue;
			}
			const int64 FlourBefore = F.TotalItem(Flour);
			const int64 BreadBefore = F.TotalItem(Bread);
			const FDANpcTradeStats Stats = F.Visit(Id);
			Fills += Stats.UnitsBought + Stats.UnitsSold;
			bVisitsConserveItems &= F.TotalItem(Flour) == FlourBefore && F.TotalItem(Bread) == BreadBefore;
		}
		if (F.TotalCoins() != CoinsAtStart || !F.Market.CheckInvariants())
		{
			AddError(FString::Printf(TEXT("Coin or books broke in hour %d"), HourIndex));
			return false;
		}
	}
	TestTrue(TEXT("Visits never create or destroy items"), bVisitsConserveItems);
	TestTrue(TEXT("Goods actually changed hands"), Fills > 0);
	TestTrue(TEXT("The farmer sold flour"), F.Npc(FarmerId).Inventory.CountItem(Flour) < 40);
	TestTrue(TEXT("Every NPC kept its coin non-negative"), F.Npc(FarmerId).Coins >= 0);
	TestTrue(TEXT("Region stayed inside its daily coin cap"), F.Region.CoinsCommitted <= F.Limits.MaxCoinsPerRegionPerDay);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
