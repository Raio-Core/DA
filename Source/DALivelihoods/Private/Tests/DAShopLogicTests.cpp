// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// NPC shops as pure rules (FDAShopLogic): hours, prices that move with the NPC's own stock, and buys and sells that
// either move coin and goods between the two sides exactly or change nothing. No world, no actors.
// Run: UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Livelihoods.Shop;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Crafting/DAQualityEffects.h"
#include "DALivelihoodTestCatalog.h"
#include "DANpcArchetype.h"
#include "DANpcTypes.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Shops/DAHaggleBook.h"
#include "Shops/DAShopLogic.h"

namespace DAShopTests
{
	const FName Log(TEXT("Item_Log"));
	const FName Plank(TEXT("Item_Plank"));
	const FName Bread(TEXT("Item_NotTradedHere"));

	FDANpcTradeGood Good(FName Item, int32 Keep, int32 BuyUpTo, int64 Base)
	{
		FDANpcTradeGood G;
		G.Item = FPrimaryAssetId(UDAItemDefinition::ItemAssetType, Item);
		G.KeepStock = Keep;
		G.BuyUpTo = BuyUpTo;
		G.BasePrice = Base;
		return G;
	}

	/** A carpenter: sells planks above the 2 it keeps, buys logs up to 10. 50 coin held back from trading. */
	struct FShopFixture
	{
		DALivelihoodTests::FPresetCatalog Catalog;
		TStrongObjectPtr<UDANpcArchetype> Archetype;
		FDANpcRecord Npc;
		FDAInventory PlayerBag;
		int64 PlayerCoins = 500;

		FShopFixture()
		{
			Archetype.Reset(NewObject<UDANpcArchetype>(GetTransientPackage(), NAME_None, RF_Transient));
			Archetype->Shop.bKeepsShop = true;
			Archetype->TradePolicy.CoinReserve = 50;
			Archetype->TradePolicy.Goods = { Good(Plank, 2, 0, 10), Good(Log, 0, 10, 8) };
			Npc.Inventory.Initialize(8);
			Npc.Inventory.AddItem(Catalog, Plank, 12);
			Npc.Coins = 200;
			PlayerBag.Initialize(8);
		}

		int64 TotalCoins() const { return PlayerCoins + Npc.Coins; }
		int32 TotalItems(FName Item) const { return PlayerBag.CountItem(Item) + Npc.Inventory.CountItem(Item); }
	};
}

using namespace DAShopTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAShopHoursTest, "DA.Livelihoods.Shop.Hours", DALivelihoodTests::Flags)
bool FDAShopHoursTest::RunTest(const FString& Parameters)
{
	FDANpcShopPolicy Day;
	Day.OpenHour = 6.f;
	Day.CloseHour = 21.f;
	TestFalse(TEXT("Shut before dawn"), FDAShopLogic::IsOpen(Day, 5.9f));
	TestTrue(TEXT("Open at opening time"), FDAShopLogic::IsOpen(Day, 6.f));
	TestTrue(TEXT("Open at noon"), FDAShopLogic::IsOpen(Day, 12.f));
	TestFalse(TEXT("Shut at closing time"), FDAShopLogic::IsOpen(Day, 21.f));

	FDANpcShopPolicy Tavern;
	Tavern.OpenHour = 16.f;
	Tavern.CloseHour = 2.f;
	TestTrue(TEXT("Night hours run past midnight"), FDAShopLogic::IsOpen(Tavern, 1.f));
	TestTrue(TEXT("Night hours, evening"), FDAShopLogic::IsOpen(Tavern, 20.f));
	TestFalse(TEXT("Night hours, morning"), FDAShopLogic::IsOpen(Tavern, 9.f));

	FDANpcShopPolicy Always;
	Always.OpenHour = 0.f;
	Always.CloseHour = 0.f;
	TestTrue(TEXT("Equal hours mean always open"), FDAShopLogic::IsOpen(Always, 3.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAShopPricesTest, "DA.Livelihoods.Shop.PricesFollowStock", DALivelihoodTests::Flags)
bool FDAShopPricesTest::RunTest(const FString& Parameters)
{
	const FDANpcShopPolicy Policy;
	const FDANpcTradeGood Planks = Good(Plank, 2, 0, 10);

	TestEqual(TEXT("No market price: base price"), FDAShopLogic::ReferencePrice(Planks, 0), int64(10));
	TestEqual(TEXT("Market price inside the band is used"), FDAShopLogic::ReferencePrice(Planks, 12), int64(12));
	TestEqual(TEXT("A crashed market is held at the floor"), FDAShopLogic::ReferencePrice(Planks, 1), int64(6));
	TestEqual(TEXT("A spiked market is held at the ceiling"), FDAShopLogic::ReferencePrice(Planks, 999), int64(15));

	const int64 Plenty = FDAShopLogic::UnitSellPrice(Policy, 10, Policy.PlentifulUnits, false);
	const int64 LastOne = FDAShopLogic::UnitSellPrice(Policy, 10, 1, false);
	TestTrue(TEXT("The last unit costs more than one from a full shelf"), LastOne > Plenty);
	TestTrue(TEXT("A friend pays less"), FDAShopLogic::UnitSellPrice(Policy, 10, Policy.PlentifulUnits, true) < Plenty);
	TestTrue(TEXT("Asking price is above the reference"), Plenty > 10);

	const int64 FirstBought = FDAShopLogic::UnitBuyPrice(Policy, 10, 0, 10);
	const int64 LastBought = FDAShopLogic::UnitBuyPrice(Policy, 10, 9, 10);
	TestTrue(TEXT("They pay less as they fill up"), LastBought < FirstBought);
	TestTrue(TEXT("They pay below the reference"), FirstBought < 10);
	TestTrue(TEXT("Never a free unit"), FDAShopLogic::UnitBuyPrice(Policy, 1, 9, 10) >= 1 && FDAShopLogic::UnitSellPrice(Policy, 1, 99, true) >= 1);

	const int64 Three = FDAShopLogic::QuotePlayerBuys(Policy, Planks, 10, 12, 3, false);
	TestEqual(TEXT("A bulk deal is the sum of its units"), Three,
		FDAShopLogic::UnitSellPrice(Policy, 10, 10, false) + FDAShopLogic::UnitSellPrice(Policy, 10, 9, false) + FDAShopLogic::UnitSellPrice(Policy, 10, 8, false));
	TestEqual(TEXT("They keep their own stock back"), FDAShopLogic::QuotePlayerBuys(Policy, Planks, 10, 12, 11, false), int64(-1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAShopNoPumpTest, "DA.Livelihoods.Shop.NeverBuysAndSellsTheSameGood", DALivelihoodTests::Flags)
bool FDAShopNoPumpTest::RunTest(const FString& Parameters)
{
	for (const FDANpcTradeGood& G : { Good(Plank, 2, 0, 10), Good(Log, 0, 10, 8), Good(Log, 4, 6, 8), Good(Log, 8, 3, 8) })
	{
		for (int32 Held = 0; Held <= 20; ++Held)
		{
			const bool bSells = FDAShopLogic::ForSale(G, Held) > 0;
			const bool bBuys = FDAShopLogic::Wanted(G, Held) > 0;
			TestFalse(*FString::Printf(TEXT("Keep %d, buy up to %d, holding %d: not both"), G.KeepStock, G.BuyUpTo, Held), bSells && bBuys);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAShopPlayerBuysTest, "DA.Livelihoods.Shop.PlayerBuys", DALivelihoodTests::Flags)
bool FDAShopPlayerBuysTest::RunTest(const FString& Parameters)
{
	FShopFixture F;
	const int64 Coins = F.TotalCoins();
	const int32 Planks = F.TotalItems(Plank);

	int64 Total = 0;
	const EDAShopResult Ok = FDAShopLogic::PlayerBuys(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, Plank, 3, 10, false, 0, Total);
	TestTrue(TEXT("Bought"), Ok == EDAShopResult::Ok);
	TestTrue(TEXT("Paid something"), Total > 0);
	TestEqual(TEXT("Planks moved to the player"), F.PlayerBag.CountItem(Plank), 3);
	TestEqual(TEXT("No coin made or lost"), F.TotalCoins(), Coins);
	TestEqual(TEXT("No planks made or lost"), F.TotalItems(Plank), Planks);
	TestEqual(TEXT("The coin went to the NPC"), F.Npc.Coins, int64(200) + Total);

	auto Unchanged = [&](const TCHAR* What, EDAShopResult Expected, FName Item, int32 Count, int64 MaxTotal)
	{
		const int64 PlayerBefore = F.PlayerCoins;
		const int64 NpcBefore = F.Npc.Coins;
		const int32 BagBefore = F.PlayerBag.CountItem(Plank);
		int64 Out = 123;
		const EDAShopResult Result = FDAShopLogic::PlayerBuys(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, Item, Count, 10, false, MaxTotal, Out);
		TestTrue(*FString::Printf(TEXT("%s: refused as expected"), What), Result == Expected);
		TestEqual(*FString::Printf(TEXT("%s: player coin unchanged"), What), F.PlayerCoins, PlayerBefore);
		TestEqual(*FString::Printf(TEXT("%s: NPC coin unchanged"), What), F.Npc.Coins, NpcBefore);
		TestEqual(*FString::Printf(TEXT("%s: bag unchanged"), What), F.PlayerBag.CountItem(Plank), BagBefore);
		TestEqual(*FString::Printf(TEXT("%s: no total"), What), Out, int64(0));
	};
	Unchanged(TEXT("More than they spare"), EDAShopResult::NotEnoughStock, Plank, 8, 0);
	Unchanged(TEXT("Price above the limit"), EDAShopResult::PriceChanged, Plank, 2, 1);
	Unchanged(TEXT("Not a trade good"), EDAShopResult::NotTraded, Bread, 1, 0);
	Unchanged(TEXT("Zero count"), EDAShopResult::BadCount, Plank, 0, 0);
	F.PlayerCoins = 5;
	Unchanged(TEXT("Cannot afford"), EDAShopResult::CannotAfford, Plank, 2, 0);
	F.PlayerCoins = 500;

	F.Npc.bAlive = false;
	Unchanged(TEXT("The dead keep no shop"), EDAShopResult::NotAlive, Plank, 1, 0);
	F.Npc.bAlive = true;
	F.Archetype->Shop.bKeepsShop = false;
	Unchanged(TEXT("Not a shopkeeper"), EDAShopResult::NotAShop, Plank, 1, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAShopPlayerSellsTest, "DA.Livelihoods.Shop.PlayerSells", DALivelihoodTests::Flags)
bool FDAShopPlayerSellsTest::RunTest(const FString& Parameters)
{
	FShopFixture F;
	F.PlayerBag.AddItem(F.Catalog, Log, 6);
	const int64 Coins = F.TotalCoins();
	const int32 Logs = F.TotalItems(Log);

	int64 Total = 0;
	TestTrue(TEXT("Sold"), FDAShopLogic::PlayerSells(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, 100000, Log, 4, 8, 0, Total) == EDAShopResult::Ok);
	TestTrue(TEXT("Was paid"), Total > 0);
	TestEqual(TEXT("Logs moved to the NPC"), F.Npc.Inventory.CountItem(Log), 4);
	TestEqual(TEXT("No coin made or lost"), F.TotalCoins(), Coins);
	TestEqual(TEXT("No logs made or lost"), F.TotalItems(Log), Logs);

	int64 Out = 0;
	TestTrue(TEXT("Cannot sell what you lack"), FDAShopLogic::PlayerSells(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, 100000, Log, 5, 8, 0, Out) == EDAShopResult::MissingItems);
	TestTrue(TEXT("Below the player's floor"), FDAShopLogic::PlayerSells(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, 100000, Log, 1, 8, 1000, Out) == EDAShopResult::PriceChanged);
	TestTrue(TEXT("Player purse full"), FDAShopLogic::PlayerSells(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, 0, Log, 1, 8, 0, Out) == EDAShopResult::NoRoom);
	F.PlayerBag.AddItem(F.Catalog, Plank, 1);
	TestTrue(TEXT("They do not buy what they sell"), FDAShopLogic::PlayerSells(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, 100000, Plank, 1, 10, 0, Out) == EDAShopResult::NotWanted);

	// The NPC never spends the coin it keeps back for itself.
	F.Npc.Coins = 52;
	TestTrue(TEXT("Shop too poor above its reserve"), FDAShopLogic::PlayerSells(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, 100000, Log, 1, 8, 0, Out) == EDAShopResult::ShopCannotAfford);
	TestEqual(TEXT("Reserve untouched"), F.Npc.Coins, int64(52));

	F.Npc.Coins = 1000;
	F.Archetype->Shop.bBuysFromPlayers = false;
	TestTrue(TEXT("Some shops only sell"), FDAShopLogic::PlayerSells(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, 100000, Log, 1, 8, 0, Out) == EDAShopResult::NotWanted);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAShopRoundTripTest, "DA.Livelihoods.Shop.RoundTripLosesCoin", DALivelihoodTests::Flags)
bool FDAShopRoundTripTest::RunTest(const FString& Parameters)
{
	// A carpenter who both keeps and buys logs: buy what they spare, then offer it back. The player must come out
	// behind, or a player could drain the shop's purse by trading back and forth.
	FShopFixture F;
	F.Archetype->TradePolicy.Goods = { Good(Log, 2, 6, 8) };
	F.Npc.Inventory.AddItem(F.Catalog, Log, 10);
	const int64 Start = F.PlayerCoins;

	int64 Paid = 0;
	TestTrue(TEXT("Bought the spare logs"), FDAShopLogic::PlayerBuys(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, Log, 4, 8, false, 0, Paid) == EDAShopResult::Ok);
	int64 Got = 0;
	const EDAShopResult Back = FDAShopLogic::PlayerSells(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, 100000, Log, 4, 8, 0, Got);
	TestTrue(TEXT("At their keep line they want none back"), Back == EDAShopResult::NotWanted);
	TestTrue(TEXT("The player is never ahead"), F.PlayerCoins <= Start);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAShopEntriesTest, "DA.Livelihoods.Shop.Entries", DALivelihoodTests::Flags)
bool FDAShopEntriesTest::RunTest(const FString& Parameters)
{
	FShopFixture F;
	F.PlayerBag.AddItem(F.Catalog, Log, 3);
	TArray<FDAShopEntry> Entries;
	FDAShopLogic::BuildEntries(*F.Archetype, F.Npc, &F.PlayerBag, false, [](FName) { return int64(0); }, Entries);
	if (!TestEqual(TEXT("One line per trade good"), Entries.Num(), 2))
	{
		return true;
	}
	TestTrue(TEXT("Archetype order"), Entries[0].ItemId == Plank && Entries[1].ItemId == Log);
	TestEqual(TEXT("Planks for sale above the keep line"), Entries[0].ForSale, 10);
	TestTrue(TEXT("Planks priced"), Entries[0].SellPrice > 0);
	TestEqual(TEXT("Planks not wanted"), Entries[0].Wanted, 0);
	TestEqual(TEXT("Logs not for sale"), Entries[1].ForSale, 0);
	TestEqual(TEXT("Logs wanted up to the cap"), Entries[1].Wanted, 10);
	TestTrue(TEXT("Logs priced"), Entries[1].BuyPrice > 0);
	TestEqual(TEXT("Shows what the player carries"), Entries[1].PlayerHas, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAShopHaggleTest, "DA.Livelihoods.Shop.Haggle", DALivelihoodTests::Flags)
bool FDAShopHaggleTest::RunTest(const FString& Parameters)
{
	// A bargain moves the price, never the sum of coin, and never past what the goods are worth.
	FShopFixture Plain;
	FShopFixture Won;
	const int64 CoinsBefore = Won.TotalCoins();
	int64 PlainTotal = 0;
	int64 WonTotal = 0;
	TestTrue(TEXT("Plain buy"), FDAShopLogic::PlayerBuys(Plain.Catalog, *Plain.Archetype, Plain.Npc, Plain.PlayerBag, Plain.PlayerCoins, Plank, 3, 10, false, 0, PlainTotal) == EDAShopResult::Ok);
	TestTrue(TEXT("Haggled buy"), FDAShopLogic::PlayerBuys(Won.Catalog, *Won.Archetype, Won.Npc, Won.PlayerBag, Won.PlayerCoins, Plank, 3, 10, false, 0, WonTotal, 8) == EDAShopResult::Ok);
	TestTrue(TEXT("Cheaper"), WonTotal < PlainTotal);
	TestTrue(TEXT("Not below the goods' worth"), WonTotal >= 30);
	TestEqual(TEXT("No coin made or lost buying"), Won.TotalCoins(), CoinsBefore);

	Won.PlayerBag.AddItem(Won.Catalog, Log, 2);
	const int64 PlainOffer = FDAShopLogic::QuotePlayerSells(Won.Archetype->Shop, Won.Archetype->TradePolicy.Goods[1], 8, 0, 2);
	int64 SoldFor = 0;
	TestTrue(TEXT("Haggled sale"), FDAShopLogic::PlayerSells(Won.Catalog, *Won.Archetype, Won.Npc, Won.PlayerBag, Won.PlayerCoins, FDACoinPurse::MaxCoins, Log, 2, 8, 0, SoldFor, 12) == EDAShopResult::Ok);
	TestTrue(TEXT("Pays more"), SoldFor > PlainOffer);
	TestTrue(TEXT("Not above the goods' worth"), SoldFor <= 16);
	TestEqual(TEXT("No coin made or lost selling"), Won.TotalCoins(), CoinsBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAShopSurchargeTest, "DA.Livelihoods.Shop.BadNameCostsMore", DALivelihoodTests::Flags)
bool FDAShopSurchargeTest::RunTest(const FString& Parameters)
{
	// A percent below 0 is a surcharge (renown): dearer to buy, worse to sell, and still no coin made or lost.
	FShopFixture Shop;
	const FDANpcShopPolicy& Policy = Shop.Archetype->Shop;
	const FDANpcTradeGood& Planks = Shop.Archetype->TradePolicy.Goods[0];
	const FDANpcTradeGood& Logs = Shop.Archetype->TradePolicy.Goods[1];
	const int64 Plain = FDAShopLogic::QuotePlayerBuys(Policy, Planks, 10, 12, 3, false);
	const int64 Dear = FDAShopLogic::QuotePlayerBuys(Policy, Planks, 10, 12, 3, false, -25);
	TestEqual(TEXT("A quarter more, rounded up"), Dear, Plain + (Plain * 25 + 99) / 100);
	const int64 Offer = FDAShopLogic::QuotePlayerSells(Policy, Logs, 8, 0, 2);
	const int64 Mean = FDAShopLogic::QuotePlayerSells(Policy, Logs, 8, 0, 2, -25);
	TestTrue(TEXT("Pays less"), Mean < Offer);
	TestTrue(TEXT("Never nothing"), FDAShopLogic::QuotePlayerSells(Policy, Logs, 8, 0, 1, -100) >= 1);

	const int64 CoinsBefore = Shop.TotalCoins();
	int64 Total = 0;
	TestTrue(TEXT("Buys at the surcharge"), FDAShopLogic::PlayerBuys(Shop.Catalog, *Shop.Archetype, Shop.Npc, Shop.PlayerBag, Shop.PlayerCoins, Plank, 3, 10, false, 0, Total, -25) == EDAShopResult::Ok);
	TestEqual(TEXT("At the quoted price"), Total, Dear);
	TestEqual(TEXT("No coin made or lost"), Shop.TotalCoins(), CoinsBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAHaggleBookTest, "DA.Livelihoods.Shop.HaggleBook", DALivelihoodTests::Flags)
bool FDAHaggleBookTest::RunTest(const FString& Parameters)
{
	FDAWorldDiceRules Rules;
	Rules.BargainSeconds = 300.f;
	Rules.HaggleRetrySeconds = 200.f;
	Rules.HaggleInsultSeconds = 900.f;
	const FDAPersonRef Ann = FDAPersonRef::FromPlayer(1);
	const FDAPersonRef Bob = FDAPersonRef::FromPlayer(2);
	const FDANpcId Smith(7);
	const FDANpcId Cook(8);
	FDAHaggleBook Book;

	FDADiceRollResult Lost;
	Book.Record(Ann, Smith, 0.0, Lost, Rules);
	const FDAHaggleDeal* Deal = Book.Find(Ann, Smith, 100.0);
	TestTrue(TEXT("A lost haggle can't be tried again at once"), Deal && !Deal->IsBargain());
	TestNull(TEXT("Another customer may"), Book.Find(Bob, Smith, 100.0));
	TestNull(TEXT("Another shopkeeper will"), Book.Find(Ann, Cook, 100.0));
	TestNull(TEXT("Later they will hear it again"), Book.Find(Ann, Smith, 200.0));

	FDADiceRollResult Insult;
	Insult.bCriticalFailure = true;
	Book.Record(Ann, Smith, 200.0, Insult, Rules);
	TestNotNull(TEXT("A natural 1 is remembered longer"), Book.Find(Ann, Smith, 1000.0));

	FDADiceRollResult Won;
	Won.bSuccess = true;
	Book.Record(Bob, Smith, 1200.0, Won, Rules);
	Deal = Book.Find(Bob, Smith, 1400.0);
	TestTrue(TEXT("A won haggle is a bargain"), Deal && Deal->BuyPercent == Rules.HaggleBuyPercent && Deal->SellPercent == Rules.HaggleSellPercent);
	TestNull(TEXT("...that runs out"), Book.Find(Bob, Smith, 1500.0));
	TestEqual(TEXT("What has run out is dropped"), Book.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAShopMarkedCopyTest, "DA.Livelihoods.Shop.MarkedCopiesKeepTheirQuality", DALivelihoodTests::Flags)
bool FDAShopMarkedCopyTest::RunTest(const FString& Parameters)
{
	const FName Axe(TEXT("Item_Axe"));
	FShopFixture F;
	// Buys axes until it holds one, then sells any above that.
	F.Archetype->TradePolicy.Goods = { Good(Axe, 0, 1, 40) };
	FDAInventorySlot Marked(Axe, 1);
	Marked.Provenance = FDAItemProvenanceRules::MakeCraftStamp(TEXT("Edda"), TEXT("steam_1"), NAME_None, EDACraftQualityTier::Masterwork, 1000);
	const FGuid Copy = Marked.Provenance.InstanceId;
	TestEqual(TEXT("The player holds a marked axe"), F.PlayerBag.AddStack(F.Catalog, Marked), EDAInventoryResult::Success);

	TArray<FDAShopEntry> Entries;
	auto NoMarket = [](FName) { return int64(0); };
	FDAShopLogic::BuildEntries(*F.Archetype, F.Npc, &F.PlayerBag, false, NoMarket, Entries);
	if (!TestTrue(TEXT("Offered for sale as a copy, not as plain goods"), Entries.Num() == 1 && Entries[0].PlayerHas == 0 && Entries[0].PlayerCopies.Num() == 1))
	{
		return false;
	}
	const int64 Pays = Entries[0].PlayerCopies[0].Price;
	TestEqual(TEXT("Priced for its quality"), Pays, FDAQualityEffects::Get().PriceToPay(Entries[0].BuyPrice, Marked.Provenance));
	TestTrue(TEXT("The maker's account is not in the view"), Entries[0].PlayerCopies[0].Mark.MakerKey.IsEmpty());

	const int64 Before = F.TotalCoins();
	int64 Total = 0;
	TestTrue(TEXT("A plain sale does not take it"), FDAShopLogic::PlayerSells(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, 100000, Axe, 1, 40, 0, Total) == EDAShopResult::MissingItems);
	TestTrue(TEXT("Sold"), FDAShopLogic::PlayerSells(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, 100000, Axe, 1, 40, Pays, Total, 0, Copy) == EDAShopResult::Ok);
	TestEqual(TEXT("At the price shown"), Total, Pays);
	TestTrue(TEXT("The NPC holds the same axe"), F.Npc.Inventory.FindMarkedCopy(Axe, Copy) != INDEX_NONE);

	// A second, plain axe makes one spare: either may be bought.
	F.Npc.Inventory.AddItem(F.Catalog, Axe, 1);
	Entries.Reset();
	FDAShopLogic::BuildEntries(*F.Archetype, F.Npc, &F.PlayerBag, false, NoMarket, Entries);
	if (!TestTrue(TEXT("Both are on offer"), Entries.Num() == 1 && Entries[0].ForSale == 1 && Entries[0].CopiesForSale.Num() == 1))
	{
		return false;
	}
	const FDAItemProvenance SoldOn = FDAItemProvenanceRules::SoldOnByTrader(Marked.Provenance);
	TestTrue(TEXT("Listed under the mark the buyer gets"), Entries[0].CopiesForSale[0].Mark.MakerName == SoldOn.MakerName && Entries[0].CopiesForSale[0].Mark.InstanceId == Copy);
	const int64 Asks = Entries[0].CopiesForSale[0].Price;
	TestTrue(TEXT("They ask more than they paid"), Asks > Pays);
	TestTrue(TEXT("Bought back"), FDAShopLogic::PlayerBuys(F.Catalog, *F.Archetype, F.Npc, F.PlayerBag, F.PlayerCoins, Axe, 1, 40, false, Asks, Total, 0, Copy) == EDAShopResult::Ok);
	const int32 Held = F.PlayerBag.FindMarkedCopy(Axe, Copy);
	TestTrue(TEXT("The same axe, under the mark a trader leaves"), Held != INDEX_NONE && F.PlayerBag.Slots[Held].Provenance == SoldOn);
	TestEqual(TEXT("Coin only changed hands"), F.TotalCoins(), Before);
	return true;
}

#endif
