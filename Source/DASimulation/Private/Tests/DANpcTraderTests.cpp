// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for NPCs trading on the regional markets. A real FDARegionalMarket and plain NPC records: no world needed.
// Run: Window > Test Automation, filter "DA.Simulation.Trade".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcSimTestData.h"
#include "DANpcTrader.h"
#include "Market/DARegionalMarket.h"

using namespace DANpcSimulationTests;

namespace DANpcTraderTests
{
	inline const FName Farmer(TEXT("Npc_Farmer"));
	inline const FName Region(TEXT("Region_Test"));

	FDANpcTradeGood Good(FName Item, int32 Keep, int32 BuyUpTo, int64 Base)
	{
		FDANpcTradeGood G;
		G.Item = FPrimaryAssetId(UDAItemDefinition::ItemAssetType, Item);
		G.KeepStock = Keep;
		G.BuyUpTo = BuyUpTo;
		G.BasePrice = Base;
		return G;
	}

	/** A baker who buys flour and sells bread, and a farmer who sells flour. */
	struct FTradeFixture
	{
		FTestWorldData Data;
		FDARegionalMarket Market;
		FDANpcSimulation Sim;
		FDANpcId BakerId;
		FDANpcId FarmerId;

		FTradeFixture(int64 BakerCoins = 1000, int32 FarmerFlour = 20)
		{
			UDANpcArchetype* BakerArchetype = AddBaker(Data);
			BakerArchetype->InventorySlots = 8;
			BakerArchetype->TradePolicy.bTrades = true;
			BakerArchetype->TradePolicy.StartingCoins = BakerCoins;
			BakerArchetype->TradePolicy.Goods = { Good(Flour, 0, 10, 5), Good(Bread, 1, 0, 20) };

			UDANpcArchetype* FarmerArchetype = Data.AddArchetype(Farmer);
			FarmerArchetype->InventorySlots = 8;
			FarmerArchetype->TradePolicy.bTrades = true;
			// Listing costs a fee, so a producer with no coin can't list: producers need a little working capital.
			FarmerArchetype->TradePolicy.StartingCoins = 50;
			FarmerArchetype->TradePolicy.Goods = { Good(Flour, 0, 0, 5) };

			Market.Initialize(Region, FDAMarketTuning());
			BakerId = Sim.AddNpc(Data.Context(), BakerParams());
			FDANpcSpawnParams FarmerParams;
			FarmerParams.ArchetypeId = Farmer;
			FarmerParams.HomeRegion = Region;
			FarmerParams.ExtraItems = { FDAItemAmount(Flour, FarmerFlour) };
			FarmerId = Sim.AddNpc(Data.Context(), FarmerParams);
		}

		FDANpcRecord& Baker() { return const_cast<FDANpcRecord&>(*Sim.FindNpc(BakerId)); }
		FDANpcRecord& FarmerNpc() { return const_cast<FDANpcRecord&>(*Sim.FindNpc(FarmerId)); }

		FDANpcTradeStats Visit(FDANpcId Id)
		{
			FDANpcRecord& Npc = Id == BakerId ? Baker() : FarmerNpc();
			FDARegionalMarketPort Port(Data, Market);
			return FDANpcTrader::Visit(Data, *Data.FindArchetype(Npc.ArchetypeId), Npc, Port);
		}

		/** Every coin that exists: NPC purses, escrow, claims, and what fees and tax removed. */
		int64 TotalCoins() const
		{
			int64 Total = Sim.FindNpc(BakerId)->Coins + Sim.FindNpc(FarmerId)->Coins + Market.GetEscrowedCoins()
				+ Market.GetListingFeesCollected() + Market.GetSalesTaxCollected();
			for (const FDANpcId Id : { BakerId, FarmerId })
			{
				if (const FDAMarketClaims* Claims = Market.FindClaims(FDANpcTrader::MakeTraderId(Id)))
				{
					Total += Claims->Coins;
				}
			}
			return Total;
		}

		int64 TotalFlour() const
		{
			int64 Total = Sim.FindNpc(BakerId)->Inventory.CountItem(Flour) + Sim.FindNpc(FarmerId)->Inventory.CountItem(Flour) + Market.GetEscrowedItems(Flour);
			for (const FDANpcId Id : { BakerId, FarmerId })
			{
				if (const FDAMarketClaims* Claims = Market.FindClaims(FDANpcTrader::MakeTraderId(Id)))
				{
					for (const FDAMarketClaimItem& Item : Claims->Items)
					{
						Total += Item.ItemId == Flour ? Item.Count : 0;
					}
				}
			}
			return Total;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcTradePricesTest, "DA.Simulation.Trade.PricesStayInsideTheBand", TestFlags)
bool FDANpcTradePricesTest::RunTest(const FString& Parameters)
{
	// Sell: a bid at or over the floor is taken; a lowball bid is ignored; an empty book lists at base.
	TestEqual(TEXT("Takes a fair bid"), FDANpcTrader::ChooseSellPrice(8, 0, 10, 60), (int64)8);
	TestEqual(TEXT("Ignores a bid under the floor, rests under the ask"), FDANpcTrader::ChooseSellPrice(2, 12, 10, 60), (int64)11);
	TestEqual(TEXT("Never undercuts below the floor"), FDANpcTrader::ChooseSellPrice(0, 5, 10, 60), (int64)6);
	TestEqual(TEXT("Empty book lists at base"), FDANpcTrader::ChooseSellPrice(0, 0, 10, 60), (int64)10);
	// Buy: an ask inside the ceiling is bought; a dear ask is not chased.
	TestEqual(TEXT("Buys a fair ask"), FDANpcTrader::ChooseBuyPrice(0, 12, 10, 150), (int64)12);
	TestEqual(TEXT("Won't pay over the ceiling: rests a bid"), FDANpcTrader::ChooseBuyPrice(9, 40, 10, 150), (int64)10);
	TestEqual(TEXT("Bid is capped at the ceiling"), FDANpcTrader::ChooseBuyPrice(20, 40, 10, 150), (int64)15);
	TestEqual(TEXT("Empty book bids base"), FDANpcTrader::ChooseBuyPrice(0, 0, 10, 150), (int64)10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcTradeFlourTest, "DA.Simulation.Trade.BakerBuysFarmersFlour", TestFlags)
bool FDANpcTradeFlourTest::RunTest(const FString& Parameters)
{
	DANpcTraderTests::FTradeFixture F;
	const int64 CoinsAtStart = F.TotalCoins();
	TestEqual(TEXT("Both NPCs start with their policy coin"), CoinsAtStart, (int64)1050);
	const int64 FlourAtStart = F.TotalFlour();
	TestEqual(TEXT("Baker started with its policy coin"), F.Baker().Coins, (int64)1000);

	// The farmer lists its flour first, then the baker visits and buys it.
	const FDANpcTradeStats FarmerList = F.Visit(F.FarmerId);
	TestEqual(TEXT("Farmer listed an order"), FarmerList.OrdersPlaced, 1);
	TestEqual(TEXT("Flour left the farmer's bag into escrow"), F.FarmerNpc().Inventory.CountItem(Flour), 0);

	const FDANpcTradeStats BakerBuy = F.Visit(F.BakerId);
	TestTrue(TEXT("Baker bought flour"), BakerBuy.UnitsBought > 0);
	TestEqual(TEXT("Baker holds its target stock"), F.Baker().Inventory.CountItem(Flour), 10);
	TestTrue(TEXT("Baker paid"), F.Baker().Coins < 1000);

	// The farmer's next visit banks the sale.
	const FDANpcTradeStats FarmerSettle = F.Visit(F.FarmerId);
	TestTrue(TEXT("Farmer earned coin beyond its working capital"), F.FarmerNpc().Coins > 50);
	TestTrue(TEXT("Earnings are counted"), FarmerSettle.CoinsEarned > 0);

	TestEqual(TEXT("Coin is conserved: fees and tax are the only sink"), F.TotalCoins(), CoinsAtStart);
	TestEqual(TEXT("Flour is conserved"), F.TotalFlour(), FlourAtStart);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcTradeLimitsTest, "DA.Simulation.Trade.RespectsCoinReserveAndPoliciesThatAreOff", TestFlags)
bool FDANpcTradeLimitsTest::RunTest(const FString& Parameters)
{
	// A broke baker places nothing, and spending stops at the coin reserve.
	{
		DANpcTraderTests::FTradeFixture F(/*BakerCoins*/ 0);
		F.Visit(F.FarmerId);
		const FDANpcTradeStats Stats = F.Visit(F.BakerId);
		TestEqual(TEXT("No coin, no orders"), Stats.OrdersPlaced, 0);
		TestEqual(TEXT("Nothing bought"), F.Baker().Inventory.CountItem(Flour), 0);
	}
	{
		DANpcTraderTests::FTradeFixture F(/*BakerCoins*/ 100);
		F.Data.FindArchetype(Baker);
		const_cast<UDANpcArchetype*>(F.Data.FindArchetype(Baker))->TradePolicy.CoinReserve = 90;
		F.Visit(F.FarmerId);
		F.Visit(F.BakerId);
		TestTrue(TEXT("Baker never spends below its reserve"), F.Baker().Coins >= 90);
	}
	// bTrades off, or a dead NPC: the visit does nothing.
	{
		DANpcTraderTests::FTradeFixture F;
		const_cast<UDANpcArchetype*>(F.Data.FindArchetype(Baker))->TradePolicy.bTrades = false;
		TestEqual(TEXT("Policy off: no orders"), F.Visit(F.BakerId).OrdersPlaced, 0);
		const_cast<UDANpcArchetype*>(F.Data.FindArchetype(DANpcTraderTests::Farmer))->TradePolicy.bTrades = true;
		F.Sim.KillNpc(F.FarmerId, EDANpcDeathCause::Killed);
		TestEqual(TEXT("Dead NPCs don't trade"), F.Visit(F.FarmerId).OrdersPlaced, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcTradeRepriceTest, "DA.Simulation.Trade.RepricesStaleOrdersOnce", TestFlags)
bool FDANpcTradeRepriceTest::RunTest(const FString& Parameters)
{
	DANpcTraderTests::FTradeFixture F;
	F.Visit(F.FarmerId);
	TestEqual(TEXT("One resting order"), F.Market.NumOpenOrders(), 1);
	// Nothing changed: visiting again must not pile on more orders or cancel the good one.
	const FDANpcTradeStats Again = F.Visit(F.FarmerId);
	TestEqual(TEXT("Still one order"), F.Market.NumOpenOrders(), 1);
	TestEqual(TEXT("No churn"), Again.OrdersCancelled + Again.OrdersPlaced, 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
