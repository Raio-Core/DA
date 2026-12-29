// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The fair economy watch as plain data: the double-entry journal and its audit, holders checked against the journal,
// flags that open on lasting problems and not on blips, the trade watch's collusion scores, the market stabilisers,
// and saving it all. No world, no actors.
// Run: Window > Test Automation, filter "DA.Gameplay.Economy.Fair", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Economy.Fair;Quit" -unattended -nullrhi -nosound
//
// Everything is qualified with DAFairEconomyTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Economy/DAEconomyAudit.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAMarketStabiliser.h"
#include "Economy/DATradeWatch.h"
#include "Persistence/DAEconomyWatchPersistence.h"

namespace DAFairEconomyTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	int32 CountKind(const TArray<FDAEconomyFinding>& Findings, EDAEconomyFindingKind Kind)
	{
		int32 Count = 0;
		for (const FDAEconomyFinding& F : Findings)
		{
			Count += F.Kind == Kind ? 1 : 0;
		}
		return Count;
	}

	float WorstOf(const TArray<FDAEconomyFinding>& Findings, EDAEconomyFindingKind Kind)
	{
		float Worst = 0.f;
		for (const FDAEconomyFinding& F : Findings)
		{
			Worst = F.Kind == Kind ? FMath::Max(Worst, F.Severity) : Worst;
		}
		return Worst;
	}

	FDATradeObservation Trade(double Time, const TCHAR* Buyer, const TCHAR* Seller, const TCHAR* Item, int32 Quantity, int64 Price)
	{
		FDATradeObservation T;
		T.Time = Time;
		T.Venue = TEXT("Hollow");
		T.ItemId = Item;
		T.Buyer = Buyer;
		T.Seller = Seller;
		T.Quantity = Quantity;
		T.UnitPrice = Price;
		return T;
	}

	/** An honest market: many traders, all near 10. */
	void HonestMarket(FDATradeWatch& Watch, const FDATradeWatchRules& Rules, double& Time)
	{
		const TCHAR* Names[] = { TEXT("Ann"), TEXT("Bob"), TEXT("Cai"), TEXT("Dee"), TEXT("Eli"), TEXT("Fen"), TEXT("Gus"), TEXT("Hal") };
		for (int32 i = 0; i < 60; ++i)
		{
			// (i * 3 + 1) and i always differ mod 8, so nobody trades with themselves.
			Watch.Observe(Trade(Time, Names[i % 8], Names[(i * 3 + 1) % 8], TEXT("Item_Iron"), 2, 9 + (i % 3)), Rules);
			Time += 30.0;
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFairJournalTest, "DA.Gameplay.Economy.Fair.JournalBalances", DAFairEconomyTests::Flags)
bool FDAFairJournalTest::RunTest(const FString& Parameters)
{
	const FDAEconomyAuditRules Rules;
	FDAEconomyJournal Journal;

	// A shop trade: the wallet pays, the NPC is paid, goods go the other way. Nothing to report.
	Journal.PostCoin(DAEconomyReasons::ShopTrade, DAEconomyHolders::PlayerWallets, -30);
	Journal.PostCoin(DAEconomyReasons::ShopTrade, DAEconomyHolders::NpcPurses, 30);
	Journal.PostItem(DAEconomyReasons::ShopTrade, DAEconomyHolders::PlayerBags, TEXT("Item_Plank"), 3);
	Journal.PostItem(DAEconomyReasons::ShopTrade, DAEconomyHolders::NpcStores, TEXT("Item_Plank"), -3);
	// A creature drops coin: a named faucet, out of World.
	Journal.PostCoin(DAEconomyReasons::CreatureLoot, DAEconomyHolders::PlayerWallets, 12);
	Journal.PostCoin(DAEconomyReasons::CreatureLoot, DAEconomyHolders::World, -12);
	// A fee leaves the economy: a named sink, into World.
	Journal.PostCoinTransfer(DAEconomyReasons::MarketFees, DAEconomyHolders::MarketBooks, DAEconomyHolders::World, 4);
	TArray<FDAEconomyFinding> Clean;
	FDAEconomyAuditor::AuditJournal(Journal, Rules, Clean);
	TestEqual(TEXT("Balanced, named flows find nothing"), Clean.Num(), 0);
	TestEqual(TEXT("The wallet's running balance"), Journal.GetBalance(DAEconomyHolders::PlayerWallets), int64(-18));

	// A wallet change nobody named and nobody balanced: coin from nowhere.
	Journal.ResetWindow();
	Journal.PostCoin(NAME_None, DAEconomyHolders::PlayerWallets, 500);
	// A transfer that destroys coin, a faucet that destroys, a sink that makes.
	Journal.PostCoinTransfer(DAEconomyReasons::Bank, DAEconomyHolders::PlayerWallets, DAEconomyHolders::World, 7);
	Journal.PostCoinTransfer(DAEconomyReasons::CreatureLoot, DAEconomyHolders::PlayerWallets, DAEconomyHolders::World, 9);
	Journal.PostCoinTransfer(DAEconomyReasons::PlotUpkeep, DAEconomyHolders::World, DAEconomyHolders::PlayerWallets, 11);
	// An admin may do either.
	Journal.PostCoinTransfer(DAEconomyReasons::Admin, DAEconomyHolders::World, DAEconomyHolders::PlayerWallets, 100);
	TArray<FDAEconomyFinding> Holes;
	FDAEconomyAuditor::AuditJournal(Journal, Rules, Holes);
	TestEqual(TEXT("The unnamed coin is unbalanced"), DAFairEconomyTests::CountKind(Holes, EDAEconomyFindingKind::UnbalancedReason), 1);
	TestEqual(TEXT("...and unnamed"), DAFairEconomyTests::CountKind(Holes, EDAEconomyFindingKind::UnnamedFlow), 1);
	TestTrue(TEXT("500 coin from nowhere is near certain to matter"), DAFairEconomyTests::WorstOf(Holes, EDAEconomyFindingKind::UnbalancedReason) > 0.99f);
	TestEqual(TEXT("A transfer touched World"), DAFairEconomyTests::CountKind(Holes, EDAEconomyFindingKind::TransferTouchedWorld), 1);
	TestEqual(TEXT("A faucet destroyed"), DAFairEconomyTests::CountKind(Holes, EDAEconomyFindingKind::WrongWayFaucet), 1);
	TestEqual(TEXT("A sink made"), DAFairEconomyTests::CountKind(Holes, EDAEconomyFindingKind::WrongWaySink), 1);

	// Reason scopes nest and restore.
	TestEqual(TEXT("No scope: Unspecified"), FDAEconomyReasonScope::Current(), DAEconomyReasons::Unspecified);
	{
		FDAEconomyReasonScope Outer(DAEconomyReasons::Market);
		{
			FDAEconomyReasonScope Inner(DAEconomyReasons::MarketFees);
			TestEqual(TEXT("Innermost wins"), FDAEconomyReasonScope::Current(), DAEconomyReasons::MarketFees);
		}
		TestEqual(TEXT("Outer comes back"), FDAEconomyReasonScope::Current(), DAEconomyReasons::Market);
	}
	TestEqual(TEXT("And none after"), FDAEconomyReasonScope::Current(), DAEconomyReasons::Unspecified);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFairReconcileTest, "DA.Gameplay.Economy.Fair.VaultsCheckTheBooks", DAFairEconomyTests::Flags)
bool FDAFairReconcileTest::RunTest(const FString& Parameters)
{
	const FDAEconomyAuditRules Rules;
	FDAEconomyJournal Journal;
	FDAEconomyAuditor Auditor;
	TMap<FName, int64> Start;
	Start.Add(DAEconomyHolders::MarketBooks, 1000);
	Start.Add(DAEconomyHolders::TownTreasuries, 400);
	Auditor.SetBaseline(Start);

	// 250 went onto the books, 30 left as fees, 50 of tax reached a treasury.
	Journal.PostCoin(DAEconomyReasons::Market, DAEconomyHolders::MarketBooks, 250);
	Journal.PostCoin(DAEconomyReasons::MarketFees, DAEconomyHolders::MarketBooks, -30);
	Journal.PostCoin(DAEconomyReasons::Stall, DAEconomyHolders::TownTreasuries, 50);
	TMap<FName, int64> Now;
	Now.Add(DAEconomyHolders::MarketBooks, 1220);
	Now.Add(DAEconomyHolders::TownTreasuries, 450);
	Now.Add(DAEconomyHolders::GuildTreasuries, 77); // No baseline yet: not checked.
	TArray<FDAEconomyFinding> Agree;
	Auditor.Reconcile(Now, Journal, Rules, Agree);
	TestEqual(TEXT("Holdings match the journal"), Agree.Num(), 0);

	// The books hold 5 more than the journal can explain: a small mismatch. 5000 more: a big one.
	Now.Add(DAEconomyHolders::MarketBooks, 1225);
	TArray<FDAEconomyFinding> Small;
	Auditor.Reconcile(Now, Journal, Rules, Small);
	Now.Add(DAEconomyHolders::MarketBooks, 6220);
	TArray<FDAEconomyFinding> Big;
	Auditor.Reconcile(Now, Journal, Rules, Big);
	TestEqual(TEXT("One mismatch"), DAFairEconomyTests::CountKind(Small, EDAEconomyFindingKind::HolderMismatch), 1);
	TestTrue(TEXT("A small mismatch matters a little"), DAFairEconomyTests::WorstOf(Small, EDAEconomyFindingKind::HolderMismatch) < 0.1f);
	TestTrue(TEXT("A big one matters a lot"), DAFairEconomyTests::WorstOf(Big, EDAEconomyFindingKind::HolderMismatch) > 0.95f);
	TestEqual(TEXT("It says by how much"), Big.Num() > 0 ? Big[0].Amount : 0, int64(5000));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFairFlagsTest, "DA.Gameplay.Economy.Fair.FlagsOpenOnLastingProblems", DAFairEconomyTests::Flags)
bool FDAFairFlagsTest::RunTest(const FString& Parameters)
{
	FDAEconomyAuditRules Rules;
	Rules.Smoothing = 0.4f;
	Rules.OpenLevel = 0.65f;
	Rules.CloseLevel = 0.3f;
	FDAEconomyAuditor Auditor;
	FDAEconomyFinding Hole;
	Hole.Kind = EDAEconomyFindingKind::UnbalancedReason;
	Hole.Subject = TEXT("Unspecified");
	Hole.Severity = 1.f;
	const TArray<FDAEconomyFinding> Once = { Hole };

	TestEqual(TEXT("One bad audit opens nothing"), Auditor.Absorb(Once, 0.0, Rules).Num(), 0);
	TestEqual(TEXT("Quiet audits after it"), Auditor.Absorb({}, 60.0, Rules).Num(), 0);
	TestEqual(TEXT("Still closed"), Auditor.NumOpenFlags(), 0);

	int32 Opened = 0;
	for (int32 i = 0; i < 4; ++i)
	{
		Opened += Auditor.Absorb(Once, 120.0 + 60.0 * i, Rules).Num();
	}
	TestEqual(TEXT("It opens once when it keeps coming back"), Opened, 1);
	TestEqual(TEXT("One open flag"), Auditor.NumOpenFlags(), 1);
	const FString Key = FDAEconomyAuditor::MakeKey(Hole.Kind, Hole.Subject, NAME_None, NAME_None);
	TestTrue(TEXT("An admin can mark it seen"), Auditor.Acknowledge(Key));
	TestFalse(TEXT("...but not one that is not there"), Auditor.Acknowledge(TEXT("nope")));

	// One quiet audit is not enough to close it (hysteresis); several are.
	Auditor.Absorb({}, 400.0, Rules);
	TestEqual(TEXT("Stays open through one quiet audit"), Auditor.NumOpenFlags(), 1);
	for (int32 i = 0; i < 6; ++i)
	{
		Auditor.Absorb({}, 460.0 + 60.0 * i, Rules);
	}
	TestEqual(TEXT("Closes once it has stayed quiet"), Auditor.NumOpenFlags(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFairTradeWatchTest, "DA.Gameplay.Economy.Fair.TradeWatchScores", DAFairEconomyTests::Flags)
bool FDAFairTradeWatchTest::RunTest(const FString& Parameters)
{
	const FDATradeWatchRules Rules;

	// An honest market raises nothing.
	{
		FDATradeWatch Watch;
		double Time = 0.0;
		DAFairEconomyTests::HonestMarket(Watch, Rules, Time);
		TArray<FDAEconomyFinding> Findings;
		Watch.Evaluate(Time, Rules, Findings);
		TestEqual(TEXT("Honest trading: nothing to report"), Findings.Num(), 0);
		TestTrue(TEXT("Fair price near 10"), FMath::Abs(Watch.GetFairPrice(TEXT("Hollow"), TEXT("Item_Iron")) - 10.0) < 1.5);
	}

	// One huge rigged trade barely moves "fair".
	{
		FDATradeWatch Watch;
		double Time = 0.0;
		DAFairEconomyTests::HonestMarket(Watch, Rules, Time);
		const double Before = Watch.GetFairPrice(TEXT("Hollow"), TEXT("Item_Iron"));
		Watch.Observe(DAFairEconomyTests::Trade(Time, TEXT("Rig"), TEXT("Ger"), TEXT("Item_Iron"), 500, 1), Rules);
		TestTrue(TEXT("Capped step"), Watch.GetFairPrice(TEXT("Hollow"), TEXT("Item_Iron")) >= Before * (1.0 - Rules.FairPriceMaxStep) - 1e-6);
	}

	// Two friends keep selling each other iron at half price: off-market and one-sided.
	{
		FDATradeWatch Watch;
		double Time = 0.0;
		DAFairEconomyTests::HonestMarket(Watch, Rules, Time);
		for (int32 i = 0; i < 8; ++i)
		{
			Watch.Observe(DAFairEconomyTests::Trade(Time, TEXT("Mule"), TEXT("Main"), TEXT("Item_Iron"), 40, 5), Rules);
			Time += 60.0;
		}
		TArray<FDAEconomyFinding> Findings;
		Watch.Evaluate(Time, Rules, Findings);
		TestTrue(TEXT("Below-market pair flagged strongly"), DAFairEconomyTests::WorstOf(Findings, EDAEconomyFindingKind::OffMarketPair) > 0.8f);
	}

	// One fair-ish discount once is not a pattern.
	{
		FDATradeWatch Watch;
		double Time = 0.0;
		DAFairEconomyTests::HonestMarket(Watch, Rules, Time);
		Watch.Observe(DAFairEconomyTests::Trade(Time, TEXT("Kin"), TEXT("Pal"), TEXT("Item_Iron"), 3, 8), Rules);
		TArray<FDAEconomyFinding> Findings;
		Watch.Evaluate(Time, Rules, Findings);
		TestEqual(TEXT("A one-off small favour is not reported"), DAFairEconomyTests::CountKind(Findings, EDAEconomyFindingKind::OffMarketPair), 0);
	}

	// The same goods back and forth: wash trading.
	{
		FDATradeWatch Watch;
		double Time = 0.0;
		DAFairEconomyTests::HonestMarket(Watch, Rules, Time);
		for (int32 i = 0; i < 10; ++i)
		{
			const bool bEven = i % 2 == 0;
			Watch.Observe(DAFairEconomyTests::Trade(Time, bEven ? TEXT("Wax") : TEXT("Wan"), bEven ? TEXT("Wan") : TEXT("Wax"), TEXT("Item_Iron"), 20, 10), Rules);
			Time += 60.0;
		}
		TArray<FDAEconomyFinding> Findings;
		Watch.Evaluate(Time, Rules, Findings);
		TestTrue(TEXT("Wash trading flagged"), DAFairEconomyTests::WorstOf(Findings, EDAEconomyFindingKind::WashTrading) > 0.65f);
	}

	// Fresh accounts feeding one main: funnelling.
	{
		FDATradeWatch Watch;
		double Time = 0.0;
		DAFairEconomyTests::HonestMarket(Watch, Rules, Time);
		const TCHAR* Alts[] = { TEXT("Alt1"), TEXT("Alt2"), TEXT("Alt3"), TEXT("Alt4") };
		for (int32 i = 0; i < 8; ++i)
		{
			FDATradeObservation T = DAFairEconomyTests::Trade(Time, TEXT("Boss"), Alts[i % 4], TEXT("Item_Iron"), 50, 2);
			T.SellerPlayHours = 0.5f;
			T.BuyerPlayHours = 400.f;
			Watch.Observe(T, Rules);
			Time += 60.0;
		}
		TArray<FDAEconomyFinding> Findings;
		Watch.Evaluate(Time, Rules, Findings);
		TestTrue(TEXT("Funnelling flagged"), DAFairEconomyTests::WorstOf(Findings, EDAEconomyFindingKind::Funnelling) > 0.65f);
	}

	// One trader dominating a thin market and always paying over: manipulation.
	{
		FDATradeWatch Watch;
		double Time = 0.0;
		DAFairEconomyTests::HonestMarket(Watch, Rules, Time);
		const TCHAR* Sellers[] = { TEXT("Ann"), TEXT("Bob"), TEXT("Cai"), TEXT("Dee") };
		for (int32 i = 0; i < 30; ++i)
		{
			Watch.Observe(DAFairEconomyTests::Trade(Time, TEXT("Pump"), Sellers[i % 4], TEXT("Item_Iron"), 10, 16), Rules);
			Time += 30.0;
		}
		TArray<FDAEconomyFinding> Findings;
		Watch.Evaluate(Time, Rules, Findings);
		TestTrue(TEXT("Manipulation flagged"), DAFairEconomyTests::WorstOf(Findings, EDAEconomyFindingKind::PriceManipulation) > 0.65f);
	}

	// What a pair did fades with time.
	{
		FDATradeWatch Watch;
		double Time = 0.0;
		for (int32 i = 0; i < 8; ++i)
		{
			Watch.Observe(DAFairEconomyTests::Trade(Time, TEXT("Mule"), TEXT("Main"), TEXT("Item_Iron"), 40, i == 0 ? 10 : 5), Rules);
			Time += 60.0;
		}
		TArray<FDAEconomyFinding> Later;
		Watch.Evaluate(Time + 20.0 * Rules.HalfLifeSeconds, Rules, Later);
		TestEqual(TEXT("Long ago is forgiven"), DAFairEconomyTests::CountKind(Later, EDAEconomyFindingKind::OffMarketPair), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFairStabiliserTest, "DA.Gameplay.Economy.Fair.Stabilisers", DAFairEconomyTests::Flags)
bool FDAFairStabiliserTest::RunTest(const FString& Parameters)
{
	FDAMarketStabiliserRules Rules;
	const int64 Supply = 1000000;
	// Coin growing 5% a day: fees lean up, by at most one step.
	const float Up = FDAMarketStabiliser::NextFeeScale(1.f, 0.05 * Supply, Supply, Rules);
	TestTrue(TEXT("Inflation raises fees"), Up > 1.f);
	TestTrue(TEXT("...by at most one step"), Up <= 1.f + Rules.MaxStepPerAdjustment + 1e-4f);
	// Coin shrinking: fees lean down.
	TestTrue(TEXT("Deflation lowers fees"), FDAMarketStabiliser::NextFeeScale(1.f, -0.05 * Supply, Supply, Rules) < 1.f);
	// On target: nearly still.
	TestTrue(TEXT("On target holds"), FMath::Abs(FDAMarketStabiliser::NextFeeScale(1.f, Rules.TargetDailyGrowth * Supply, Supply, Rules) - 1.f) < 1e-3f);
	// Never past the band.
	float Scale = 1.f;
	for (int32 i = 0; i < 200; ++i)
	{
		Scale = FDAMarketStabiliser::NextFeeScale(Scale, 0.5 * Supply, Supply, Rules);
	}
	TestEqual(TEXT("Capped at the top of the band"), Scale, Rules.MaxFeeScale);
	TestEqual(TEXT("Too little coin to read: holds still"), FDAMarketStabiliser::NextFeeScale(1.2f, 1e9, 10, Rules), 1.2f);
	TestEqual(TEXT("Basis points scale and clamp"), FDAMarketStabiliser::ScaleBasisPoints(200, 1.5f), 300);
	TestEqual(TEXT("...never past 100%"), FDAMarketStabiliser::ScaleBasisPoints(9000, 2.f), 10000);
	Rules.bFeeControllerEnabled = false;
	TestEqual(TEXT("Off: unchanged"), FDAMarketStabiliser::NextFeeScale(1.3f, 0.5 * Supply, Supply, Rules), 1.3f);

	// Caravans: iron is 10 in Hollow and wanted at 20 in Highmoor; salt's gap is too thin to bother.
	FDAMarketStabiliserRules Caravans;
	TArray<FDAMarketQuote> Quotes;
	auto Quote = [&Quotes](const TCHAR* Region, const TCHAR* Item, int64 Bid, int64 BidQ, int64 Ask, int64 AskQ)
	{
		FDAMarketQuote& Q = Quotes.AddDefaulted_GetRef();
		Q.Region = Region;
		Q.ItemId = Item;
		Q.BestBid = Bid;
		Q.BidQuantity = BidQ;
		Q.BestAsk = Ask;
		Q.AskQuantity = AskQ;
	};
	Quote(TEXT("Hollow"), TEXT("Item_Iron"), 8, 50, 10, 100);
	Quote(TEXT("Highmoor"), TEXT("Item_Iron"), 20, 30, 24, 10);
	Quote(TEXT("Hollow"), TEXT("Item_Salt"), 4, 50, 5, 100);
	Quote(TEXT("Highmoor"), TEXT("Item_Salt"), 6, 50, 7, 100);
	TArray<FDACaravanPlan> Plans;
	FDAMarketStabiliser::PlanCaravans(Quotes, 100000, 0, Caravans, Plans);
	TestEqual(TEXT("One trip worth making"), Plans.Num(), 1);
	if (Plans.Num() == 1)
	{
		TestEqual(TEXT("Iron, Hollow to Highmoor"), Plans[0].ItemId, FName(TEXT("Item_Iron")));
		TestEqual(TEXT("From the cheap side"), Plans[0].From, FName(TEXT("Hollow")));
		TestEqual(TEXT("No more than buyers want there"), Plans[0].Quantity, 30);
		TestTrue(TEXT("Never sells below cost and haul"), Plans[0].SellLimit >= 10 + static_cast<int64>(FDAMarketStabiliser::HaulCost(10, Caravans)));
	}
	TArray<FDACaravanPlan> Poor;
	FDAMarketStabiliser::PlanCaravans(Quotes, 100, 0, Caravans, Poor);
	TestTrue(TEXT("A thin purse buys less"), Poor.Num() == 1 && Poor[0].Quantity < 30);
	TArray<FDACaravanPlan> Busy;
	FDAMarketStabiliser::PlanCaravans(Quotes, 100000, Caravans.MaxTripsOnRoad, Caravans, Busy);
	TestEqual(TEXT("No trips while the road is full"), Busy.Num(), 0);
	Caravans.bCaravansEnabled = false;
	TArray<FDACaravanPlan> Off;
	FDAMarketStabiliser::PlanCaravans(Quotes, 100000, 0, Caravans, Off);
	TestEqual(TEXT("Off: no trips"), Off.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFairPersistenceTest, "DA.Gameplay.Economy.Fair.SaveAndLoad", DAFairEconomyTests::Flags)
bool FDAFairPersistenceTest::RunTest(const FString& Parameters)
{
	FDAEconomyWatchSave Save;
	Save.Clock = 12345.5;
	Save.LifetimePostings = 99;
	Save.Balances.FindOrAdd(NAME_None).Add(DAEconomyHolders::MarketBooks, 250);
	Save.Balances.FindOrAdd(TEXT("Item_Iron")).Add(DAEconomyHolders::PlayerBags, -4);
	Save.Baseline.Add(DAEconomyHolders::MarketBooks, 1000);
	FDAEconomyFlag Flag;
	Flag.Kind = EDAEconomyFindingKind::OffMarketPair;
	Flag.Subject = TEXT("Player:Main");
	Flag.Other = TEXT("Player:Mule");
	Flag.Score = 0.8f;
	Flag.Hits = 5;
	Flag.bOpen = true;
	Flag.LastDetail = TEXT("detail");
	Save.Flags.Add(Flag);
	FDATradeWatch Watch;
	const FDATradeWatchRules Rules;
	Watch.Observe(DAFairEconomyTests::Trade(10.0, TEXT("A"), TEXT("B"), TEXT("Item_Iron"), 3, 10), Rules);
	Save.Pairs = Watch.GetPairs();
	Save.Markets = Watch.GetMarkets();
	Save.FeeScale = 1.25f;
	Save.Caravans.bSeeded = true;
	Save.Caravans.Purse = 4321;
	FDACaravanCargo& Cargo = Save.Caravans.OnRoad.AddDefaulted_GetRef();
	Cargo.ItemId = TEXT("Item_Iron");
	Cargo.Count = 30;
	Cargo.To = TEXT("Highmoor");
	Cargo.ArriveAt = 14000.0;
	Cargo.SellLimit = 12;

	TArray<uint8> Bytes;
	DAEconomyWatchPersistence::Write(Save, Bytes);
	TArray<uint8> Again;
	DAEconomyWatchPersistence::Write(Save, Again);
	TestTrue(TEXT("Same data, same bytes"), Bytes == Again);

	FDAEconomyWatchSave Loaded;
	FString Error;
	TestTrue(TEXT("Reads back"), DAEconomyWatchPersistence::Read(DAEconomyWatchPersistence::SectionVersion, Bytes, Loaded, Error));
	TestEqual(TEXT("Clock"), Loaded.Clock, 12345.5);
	TestEqual(TEXT("Balance"), Loaded.Balances.FindOrAdd(NAME_None).FindOrAdd(DAEconomyHolders::MarketBooks), int64(250));
	TestEqual(TEXT("Item balance"), Loaded.Balances.FindOrAdd(TEXT("Item_Iron")).FindOrAdd(DAEconomyHolders::PlayerBags), int64(-4));
	TestEqual(TEXT("Baseline"), Loaded.Baseline.FindOrAdd(DAEconomyHolders::MarketBooks), int64(1000));
	TestTrue(TEXT("Flag"), Loaded.Flags.Num() == 1 && Loaded.Flags[0].bOpen && Loaded.Flags[0].Other == FName(TEXT("Player:Mule")));
	TestEqual(TEXT("Pairs"), Loaded.Pairs.Num(), 1);
	TestTrue(TEXT("Fair price"), Loaded.Markets.Num() == 1 && FMath::IsNearlyEqual(Loaded.Markets.CreateConstIterator().Value().FairPrice, 10.0));
	TestEqual(TEXT("Fee scale"), Loaded.FeeScale, 1.25f);
	TestTrue(TEXT("Caravans"), Loaded.Caravans.bSeeded && Loaded.Caravans.Purse == 4321 && Loaded.Caravans.OnRoad.Num() == 1 && Loaded.Caravans.OnRoad[0].Count == 30);

	FDAEconomyWatchSave Untouched;
	Untouched.Clock = 7.0;
	TArray<uint8> Cut = Bytes;
	Cut.SetNum(Cut.Num() / 2);
	TestFalse(TEXT("A cut section is refused"), DAEconomyWatchPersistence::Read(DAEconomyWatchPersistence::SectionVersion, Cut, Untouched, Error));
	TestEqual(TEXT("...and nothing is replaced"), Untouched.Clock, 7.0);
	TArray<uint8> Longer = Bytes;
	Longer.Add(0);
	TestFalse(TEXT("Trailing bytes are refused"), DAEconomyWatchPersistence::Read(DAEconomyWatchPersistence::SectionVersion, Longer, Untouched, Error));
	TestFalse(TEXT("Another version is refused"), DAEconomyWatchPersistence::Read(DAEconomyWatchPersistence::SectionVersion + 1, Bytes, Untouched, Error));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
