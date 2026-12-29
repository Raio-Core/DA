// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Economy/DAEconomySubsystem.h"
#include "Bank/DABankVault.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Economy/DAFairEconomySettings.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Guilds/DAGuildSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Market/DAMarketAccount.h"
#include "Market/DAMarketSubsystem.h"
#include "Persistence/DAEconomyWatchPersistence.h"
#include "Persistence/DAPersistenceSubsystem.h"
#include "TimerManager.h"

namespace DAEconomySubsystemPrivate
{
	/** The caravan guild's trader key. A holder of its own in the journal (Caravans). */
	const TCHAR* CaravanKey = TEXT("Caravan_Guild");

	/**
	 * The caravan guild as a market account: its purse and the goods it is holding between the road and a book.
	 * Room is unlimited: what it carries is bounded by MaxUnitsPerTrip and its purse, not by bag slots.
	 */
	class FCaravanAccount final : public FDAMarketAccount
	{
	public:
		explicit FCaravanAccount(FDACaravanState& InState) : State(InState) {}

		virtual FDATraderId GetTraderId() const override { return FDATraderId::Npc(CaravanKey); }
		virtual int32 CountItem(FName ItemId) const override { return static_cast<int32>(FMath::Min<int64>(State.CountStock(ItemId), MAX_int32)); }
		virtual EDAInventoryResult CanAddItem(FName ItemId, int32 Count) const override
		{
			return !ItemId.IsNone() && Count > 0 ? EDAInventoryResult::Success : EDAInventoryResult::InvalidCount;
		}
		virtual EDAInventoryResult AddItem(FName ItemId, int32 Count) override
		{
			const EDAInventoryResult Can = CanAddItem(ItemId, Count);
			if (Can == EDAInventoryResult::Success)
			{
				State.Stock.FindOrAdd(ItemId) += Count;
			}
			return Can;
		}
		virtual EDAInventoryResult AddMarkedItem(FName ItemId, const FDAItemProvenance& Mark) override
		{
			// Caravans carry goods, not keepsakes: a marked copy is kept as a plain unit. The mark goes no further.
			return AddItem(ItemId, 1);
		}
		virtual EDAInventoryResult RemoveItem(FName ItemId, int32 Count, TArray<FDAItemProvenance>& OutMarks) override
		{
			int64* Held = State.Stock.Find(ItemId);
			if (Count <= 0 || !Held || *Held < Count)
			{
				return EDAInventoryResult::NotEnoughItems;
			}
			*Held -= Count;
			if (*Held == 0)
			{
				State.Stock.Remove(ItemId);
			}
			return EDAInventoryResult::Success;
		}
		virtual int64 GetCoins() const override { return State.Purse; }
		virtual int64 GetCoinRoom() const override { return MAX_int64 / 4 - State.Purse; }
		virtual bool AddCoins(int64 Amount) override
		{
			if (Amount < 0 || Amount > GetCoinRoom())
			{
				return false;
			}
			State.Purse += Amount;
			return true;
		}
		virtual bool RemoveCoins(int64 Amount) override
		{
			if (Amount < 0 || Amount > State.Purse)
			{
				return false;
			}
			State.Purse -= Amount;
			return true;
		}

	private:
		FDACaravanState& State;
	};
}

UDAEconomySubsystem* UDAEconomySubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAEconomySubsystem>() : nullptr;
}

bool UDAEconomySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UDAEconomySubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

void UDAEconomySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!IsServerWorld())
	{
		return;
	}
	InWorld.GetTimerManager().SetTimer(
		HourlyLogTimerHandle,
		this,
		&UDAEconomySubsystem::HandleHourlyTimer,
		LogIntervalSeconds,
		true);

	const UDAFairEconomySettings& Settings = UDAFairEconomySettings::Get();
	WorldTimeAtLoad = InWorld.GetTimeSeconds();
	if (UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this))
	{
		TradeHandle = Markets->OnTradeExecuted.AddUObject(this, &UDAEconomySubsystem::HandleTrade);
	}
	if (Settings.bWatchEnabled)
	{
		InWorld.GetTimerManager().SetTimer(AuditTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this]() { RunAudit(); }),
			FMath::Max(5.f, Settings.AuditIntervalSeconds), true);
	}
	InWorld.GetTimerManager().SetTimer(StabiliserTimerHandle, this, &UDAEconomySubsystem::RunStabilisers,
		FMath::Max(10.f, Settings.StabiliserIntervalSeconds), true);

	// Saved with the world checkpoint, like chat: registered even when saving is off.
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAEconomySubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DAEconomyWatchPersistence::SectionId, DAEconomyWatchPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAEconomySubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				Self->WriteSave(OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAEconomySubsystem* Self = WeakThis.Get();
				return Self && Self->ImportSaved(SavedVersion, Data, OutError);
			});
	}
}

void UDAEconomySubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HourlyLogTimerHandle);
		World->GetTimerManager().ClearTimer(AuditTimerHandle);
		World->GetTimerManager().ClearTimer(StabiliserTimerHandle);
	}
	if (UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this))
	{
		Markets->OnTradeExecuted.Remove(TradeHandle);
	}
	TradeHandle.Reset();
	HourlyHistory.Reset();
	Super::Deinitialize();
}

void UDAEconomySubsystem::RecordFaucet(FName Source, int64 Amount)
{
	if (IsServerWorld())
	{
		Ledger.RecordFaucet(Source, Amount);
	}
}

void UDAEconomySubsystem::RecordSink(FName Source, int64 Amount)
{
	if (IsServerWorld())
	{
		Ledger.RecordSink(Source, Amount);
	}
}

void UDAEconomySubsystem::RecordWage(int64 Amount)
{
	if (IsServerWorld())
	{
		Ledger.RecordWage(Amount);
	}
}

FDAEconomySnapshot UDAEconomySubsystem::CaptureSnapshot() const
{
	int64 WalletSupply = 0;
	int64 BankSupply = 0;
	int64 GuildSupply = 0;
	int64 EscrowSupply = 0;
	int64 MarketFees = 0;

	const UWorld* World = GetWorld();
	if (World && World->GetNetMode() != NM_Client)
	{
		if (const AGameStateBase* GS = World->GetGameState())
		{
			for (const APlayerState* PS : GS->PlayerArray)
			{
				if (!PS)
				{
					continue;
				}
				if (const UDAWalletComponent* Wallet = PS->FindComponentByClass<UDAWalletComponent>())
				{
					WalletSupply += Wallet->GetCoins();
				}
				if (const UDABankComponent* Bank = PS->FindComponentByClass<UDABankComponent>())
				{
					BankSupply += Bank->GetStoredCoins();
				}
			}
		}

		if (const UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
		{
			for (const TPair<FDAGuildId, FDAGuild>& Pair : Guilds->GetRoster().Guilds)
			{
				GuildSupply += Pair.Value.Treasury;
			}
		}

		if (const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this))
		{
			for (const FName RegionId : Markets->GetRegionIds())
			{
				if (const FDARegionalMarket* Market = Markets->FindMarket(RegionId))
				{
					MarketFees += Market->GetListingFeesCollected() + Market->GetSalesTaxCollected();
				}
			}
		}
	}

	FDAEconomySnapshot Snapshot = Ledger.BuildSnapshot(WalletSupply, BankSupply, GuildSupply, EscrowSupply, MarketFees, FDateTime::UtcNow());
	if (IsServerWorld())
	{
		OnGatherCoinSupply.Broadcast(Snapshot);
	}
	return Snapshot;
}

FDAEconomySnapshot UDAEconomySubsystem::FlushHourlyLog()
{
	const FDAEconomySnapshot Snapshot = CaptureSnapshot();
	if (!IsServerWorld())
	{
		return Snapshot;
	}

	UE_LOG(LogDAGameplay, Log, TEXT("[EconomyHourly] %s"), *Snapshot.FormatSummary());
	if (HourlyHistory.Num() >= MaxStoredSnapshots)
	{
		HourlyHistory.RemoveAt(0);
	}
	HourlyHistory.Add(Snapshot);
	Ledger.ResetWindow();
	return Snapshot;
}

void UDAEconomySubsystem::HandleHourlyTimer()
{
	FlushHourlyLog();
}

// ---- Fair economy watch ----

double UDAEconomySubsystem::GetEconomyClock() const
{
	const UWorld* World = GetWorld();
	return ClockAtLoad + FMath::Max(0.0, (World ? World->GetTimeSeconds() : 0.0) - WorldTimeAtLoad);
}

void UDAEconomySubsystem::PostCoin(FName Holder, int64 Delta)
{
	PostCoinAs(FDAEconomyReasonScope::Current(), Holder, Delta);
}

void UDAEconomySubsystem::PostCoinAs(FName Reason, FName Holder, int64 Delta)
{
	if (IsServerWorld())
	{
		Journal.PostCoin(Reason, Holder, Delta);
	}
}

void UDAEconomySubsystem::PostItemAs(FName Reason, FName Holder, FName ItemId, int64 Delta)
{
	if (IsServerWorld())
	{
		Journal.PostItem(Reason, Holder, ItemId, Delta);
	}
}

FName UDAEconomySubsystem::HolderForTrader(const FDATraderId& Trader, bool bGoods)
{
	if (Trader.Kind == EDATraderKind::Player)
	{
		return bGoods ? DAEconomyHolders::PlayerBags : DAEconomyHolders::PlayerWallets;
	}
	if (Trader.Key == FName(DAEconomySubsystemPrivate::CaravanKey))
	{
		return DAEconomyHolders::Caravans;
	}
	return bGoods ? DAEconomyHolders::NpcStores : DAEconomyHolders::NpcPurses;
}

void UDAEconomySubsystem::ObserveTrade(FDATradeObservation Trade)
{
	if (!IsServerWorld() || !UDAFairEconomySettings::Get().bWatchEnabled)
	{
		return;
	}
	Trade.Time = GetEconomyClock();
	TradeWatch.Observe(Trade, UDAFairEconomySettings::Get().Trades);
}

void UDAEconomySubsystem::HandleTrade(FName RegionId, const FDAMarketFill& Fill)
{
	// Every fill is watched, NPCs included: a player can collude with nobody through an NPC, but an NPC's trades still
	// shape the fair price everyone is judged against.
	FDATradeObservation Trade;
	Trade.Venue = RegionId;
	Trade.ItemId = Fill.ItemId;
	Trade.Buyer = FName(*FString::Printf(TEXT("%s:%s"), Fill.Buyer.Kind == EDATraderKind::Npc ? TEXT("Npc") : TEXT("Player"), *Fill.Buyer.Key.ToString()));
	Trade.Seller = FName(*FString::Printf(TEXT("%s:%s"), Fill.Seller.Kind == EDATraderKind::Npc ? TEXT("Npc") : TEXT("Player"), *Fill.Seller.Key.ToString()));
	Trade.Quantity = Fill.Quantity;
	Trade.UnitPrice = Fill.UnitPrice;
	ObserveTrade(Trade);
}

TMap<FName, int64> UDAEconomySubsystem::MeasureHoldings() const
{
	TMap<FName, int64> Holdings;
	if (!IsServerWorld())
	{
		return Holdings;
	}
	if (const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this))
	{
		int64 Books = 0;
		for (const FName RegionId : Markets->GetRegionIds())
		{
			if (const FDARegionalMarket* Market = Markets->FindMarket(RegionId))
			{
				Books += Market->GetEscrowedCoins() + Market->GetClaimedCoins();
			}
		}
		Holdings.Add(DAEconomyHolders::MarketBooks, Books);
	}
	if (const UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
	{
		int64 Treasuries = 0;
		for (const TPair<FDAGuildId, FDAGuild>& Pair : Guilds->GetRoster().Guilds)
		{
			Treasuries += Pair.Value.Treasury;
		}
		Holdings.Add(DAEconomyHolders::GuildTreasuries, Treasuries);
	}
	Holdings.Add(DAEconomyHolders::Caravans, Caravans.Purse);
	OnGatherHoldings.Broadcast(Holdings);
	return Holdings;
}

void UDAEconomySubsystem::Rebase()
{
	if (!IsServerWorld())
	{
		return;
	}
	Auditor.SetBaseline(MeasureHoldings());
	Journal.Rebase();
	UE_LOG(LogDAGameplay, Log, TEXT("[EconomyWatch] rebased: holders measured afresh, journal balances zeroed"));
}

TArray<FDAEconomyFinding> UDAEconomySubsystem::RunAudit()
{
	TArray<FDAEconomyFinding> Findings;
	if (!IsServerWorld())
	{
		return Findings;
	}
	const UDAFairEconomySettings& Settings = UDAFairEconomySettings::Get();
	const double Now = GetEconomyClock();

	// 1. The journal's window balances, every flow is named, faucets and sinks go the right way.
	FDAEconomyAuditor::AuditJournal(Journal, Settings.Audit, Findings);

	// 2. The vaults against the books. A holder seen for the first time joins the baseline as it stands.
	const TMap<FName, int64> Holdings = MeasureHoldings();
	TMap<FName, int64> Baseline = Auditor.GetBaseline();
	bool bNewHolder = false;
	for (const TPair<FName, int64>& Pair : Holdings)
	{
		if (!Baseline.Contains(Pair.Key))
		{
			// The journal's balance so far counts as already in the baseline, so the check starts clean.
			Baseline.Add(Pair.Key, Pair.Value - Journal.GetBalance(Pair.Key));
			bNewHolder = true;
		}
	}
	if (bNewHolder)
	{
		Auditor.SetBaseline(Baseline);
	}
	Auditor.Reconcile(Holdings, Journal, Settings.Audit, Findings);

	// 3. Each market's books, index and escrow agree with each other.
	if (const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this))
	{
		for (const FName RegionId : Markets->GetRegionIds())
		{
			const FDARegionalMarket* Market = Markets->FindMarket(RegionId);
			FString Error;
			if (Market && !Market->CheckInvariants(&Error))
			{
				FDAEconomyFinding& F = Findings.AddDefaulted_GetRef();
				F.Kind = EDAEconomyFindingKind::MarketInvariant;
				F.Subject = RegionId;
				F.Severity = 1.f;
				F.Detail = Error;
			}
		}
	}

	// 4. Who trades with whom, and how.
	TradeWatch.DecayAll(Now, Settings.Trades);
	TradeWatch.Evaluate(Now, Settings.Trades, Findings);

	// Coin made minus destroyed this window, for the fee controller: World's coin legs, negated.
	int64 WorldNet = 0;
	for (const TPair<FName, FDAEconomyJournal::FAssetDeltas>& Reason : Journal.GetWindow())
	{
		if (const FDAEconomyJournal::FHolderDeltas* Coin = Reason.Value.Find(NAME_None))
		{
			if (const int64* WorldLeg = Coin->Find(DAEconomyHolders::World))
			{
				WorldNet -= *WorldLeg;
			}
		}
	}
	const double Window = LastAuditClock >= 0.0 ? Now - LastAuditClock : FMath::Max(5.f, Settings.AuditIntervalSeconds);
	NetFlowPerSecond = Window > 0.0 ? static_cast<double>(WorldNet) / Window : 0.0;
	LastAuditClock = Now;

	const TArray<FDAEconomyFlag> Opened = Auditor.Absorb(Findings, Now, Settings.Audit);
	for (const FDAEconomyFlag& Flag : Opened)
	{
		if (Settings.bLogOpenedFlags)
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("[EconomyWatch] flag opened: %s"), *Flag.Describe());
		}
		OnFlagOpened.Broadcast(Flag);
	}
	Journal.ResetWindow();
	return Findings;
}

void UDAEconomySubsystem::RunStabilisers()
{
	if (!IsServerWorld())
	{
		return;
	}
	const FDAMarketStabiliserRules& Rules = UDAFairEconomySettings::Get().Stabilisers;
	const FDAEconomySnapshot Snapshot = CaptureSnapshot();
	const float Next = FDAMarketStabiliser::NextFeeScale(FeeScale, NetFlowPerSecond * 86400.0, Snapshot.GetTotalCoinSupply(), Rules);
	if (!FMath::IsNearlyEqual(Next, FeeScale) || !Rules.bFeeControllerEnabled)
	{
		FeeScale = Rules.bFeeControllerEnabled ? Next : 1.f;
		ApplyFeeScale();
	}
	RunCaravans();
}

void UDAEconomySubsystem::ApplyFeeScale()
{
	UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	if (!Markets)
	{
		return;
	}
	for (const FName RegionId : Markets->GetRegionIds())
	{
		const FDARegionalMarket* Market = Markets->FindMarket(RegionId);
		if (!Market)
		{
			continue;
		}
		FDAMarketTuning Tuning = Market->GetTuning();
		const TPair<int32, int32>& Base = BaseFees.FindOrAdd(RegionId, TPair<int32, int32>(Tuning.ListingFeeBasisPoints, Tuning.SalesTaxBasisPoints));
		// One scale for every region and every trader: the controller moves the market, never one trader's price.
		Tuning.ListingFeeBasisPoints = FDAMarketStabiliser::ScaleBasisPoints(Base.Key, FeeScale);
		Tuning.SalesTaxBasisPoints = FDAMarketStabiliser::ScaleBasisPoints(Base.Value, FeeScale);
		Markets->RegisterRegion(RegionId, Tuning);
	}
}

void UDAEconomySubsystem::RunCaravans()
{
	using namespace DAEconomySubsystemPrivate;
	const FDAMarketStabiliserRules& Rules = UDAFairEconomySettings::Get().Stabilisers;
	UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	if (!Rules.bCaravansEnabled || !Markets)
	{
		return;
	}
	const double Now = GetEconomyClock();
	if (!Caravans.bSeeded)
	{
		Caravans.bSeeded = true;
		Caravans.Purse += FMath::Max<int64>(0, Rules.SeedCoins);
		Journal.PostCoin(DAEconomyReasons::CaravanSeed, DAEconomyHolders::World, -FMath::Max<int64>(0, Rules.SeedCoins));
		Journal.PostCoin(DAEconomyReasons::CaravanSeed, DAEconomyHolders::Caravans, FMath::Max<int64>(0, Rules.SeedCoins));
	}

	FCaravanAccount Account(Caravans);
	const TArray<FName> Regions = Markets->GetRegionIds();
	// What sold, and refunds: into the purse. The market posts the journal legs.
	for (const FName RegionId : Regions)
	{
		Markets->Collect(RegionId, Account);
	}

	// Arrivals go on the book where they were taken, never below what they cost plus the haul.
	for (int32 i = Caravans.OnRoad.Num() - 1; i >= 0; --i)
	{
		FDACaravanCargo Cargo = Caravans.OnRoad[i];
		if (Cargo.ArriveAt > Now)
		{
			continue;
		}
		Caravans.OnRoad.RemoveAt(i);
		Caravans.Stock.FindOrAdd(Cargo.ItemId) += Cargo.Count;
		const FDARegionalMarket* Market = Markets->FindMarket(Cargo.To);
		const FDAMarketItemSummary Summary = Market ? Market->GetItemSummary(Cargo.ItemId, 1) : FDAMarketItemSummary();
		FDAMarketOrderRequest Sell;
		Sell.ItemId = Cargo.ItemId;
		Sell.Side = EDAMarketSide::Sell;
		Sell.UnitPrice = FMath::Max(Cargo.SellLimit, Summary.Bids.Num() > 0 ? Summary.Bids[0].UnitPrice : 0);
		Sell.Quantity = Cargo.Count;
		if (!Markets->PlaceOrder(Cargo.To, Account, Sell).Succeeded())
		{
			// Closed market or the like: wait a round and try again.
			Caravans.Stock.FindOrAdd(Cargo.ItemId) -= Cargo.Count;
			Cargo.ArriveAt = Now;
			Caravans.OnRoad.Add(Cargo);
		}
	}

	// Gaps worth a trip.
	TArray<FDAMarketQuote> Quotes;
	for (const FName RegionId : Regions)
	{
		const FDARegionalMarket* Market = Markets->FindMarket(RegionId);
		for (int32 Offset = 0; Market; Offset += FDARegionalMarket::MaxListingsPerQuery)
		{
			const TArray<FDAMarketListing> Listings = Market->GetListings(Offset, FDARegionalMarket::MaxListingsPerQuery);
			for (const FDAMarketListing& Listing : Listings)
			{
				const FDAMarketItemSummary Summary = Market->GetItemSummary(Listing.ItemId, 1);
				FDAMarketQuote& Quote = Quotes.AddDefaulted_GetRef();
				Quote.Region = RegionId;
				Quote.ItemId = Listing.ItemId;
				if (Summary.Bids.Num() > 0)
				{
					Quote.BestBid = Summary.Bids[0].UnitPrice;
					Quote.BidQuantity = Summary.Bids[0].Quantity;
				}
				if (Summary.Asks.Num() > 0)
				{
					Quote.BestAsk = Summary.Asks[0].UnitPrice;
					Quote.AskQuantity = Summary.Asks[0].Quantity;
				}
			}
			if (Listings.Num() < FDARegionalMarket::MaxListingsPerQuery)
			{
				break;
			}
		}
	}
	TArray<FDACaravanPlan> Plans;
	FDAMarketStabiliser::PlanCaravans(Quotes, Caravans.Purse, Caravans.OnRoad.Num(), Rules, Plans);
	for (const FDACaravanPlan& Plan : Plans)
	{
		const int64 Before = Caravans.CountStock(Plan.ItemId);
		FDAMarketOrderRequest Buy;
		Buy.ItemId = Plan.ItemId;
		Buy.Side = EDAMarketSide::Buy;
		Buy.UnitPrice = Plan.BuyLimit;
		Buy.Quantity = Plan.Quantity;
		const FDAMarketPlaceResult Placed = Markets->PlaceOrder(Plan.From, Account, Buy);
		if (!Placed.Succeeded())
		{
			continue;
		}
		// Caravans never leave a buy order waiting: what did not fill at once is taken back.
		if (Placed.OrderId != 0)
		{
			Markets->CancelOrder(Plan.From, Account.GetTraderId(), Placed.OrderId);
		}
		Markets->Collect(Plan.From, Account);
		const int64 Bought = Caravans.CountStock(Plan.ItemId) - Before;
		if (Bought > 0)
		{
			Caravans.Stock.FindOrAdd(Plan.ItemId) -= Bought;
			FDACaravanCargo& Cargo = Caravans.OnRoad.AddDefaulted_GetRef();
			Cargo.ItemId = Plan.ItemId;
			Cargo.Count = static_cast<int32>(Bought);
			Cargo.To = Plan.To;
			Cargo.ArriveAt = Now + FMath::Max(10.f, Rules.TravelSeconds);
			Cargo.SellLimit = Plan.SellLimit;
			UE_LOG(LogDAGameplay, Log, TEXT("[EconomyWatch] caravan set out: %lld %s from %s to %s (bought at up to %lld, sells at %lld or more)"), Bought,
				*Plan.ItemId.ToString(), *Plan.From.ToString(), *Plan.To.ToString(), Plan.BuyLimit, Plan.SellLimit);
		}
	}
	for (auto It = Caravans.Stock.CreateIterator(); It; ++It)
	{
		if (It.Value() <= 0)
		{
			It.RemoveCurrent();
		}
	}
}

void UDAEconomySubsystem::WriteSave(TArray<uint8>& OutData) const
{
	FDAEconomyWatchSave Save;
	Save.Clock = GetEconomyClock();
	Save.Balances = Journal.GetBalances();
	Save.LifetimePostings = Journal.GetLifetimePostings();
	Save.Baseline = Auditor.GetBaseline();
	Auditor.GetFlags().GenerateValueArray(Save.Flags);
	Save.Pairs = TradeWatch.GetPairs();
	Save.Markets = TradeWatch.GetMarkets();
	Save.FeeScale = FeeScale;
	Save.Caravans = Caravans;
	DAEconomyWatchPersistence::Write(Save, OutData);
}

bool UDAEconomySubsystem::ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
{
	FDAEconomyWatchSave Save;
	if (!DAEconomyWatchPersistence::Read(SavedVersion, Data, Save, OutError))
	{
		return false;
	}
	// Anything posted before the load (a market opening, a caravan seed) is folded in on top of the saved balances.
	TMap<FName, FDAEconomyJournal::FHolderDeltas> Balances = Save.Balances;
	for (const TPair<FName, FDAEconomyJournal::FHolderDeltas>& Asset : Journal.GetBalances())
	{
		for (const TPair<FName, int64>& Holder : Asset.Value)
		{
			Balances.FindOrAdd(Asset.Key).FindOrAdd(Holder.Key) += Holder.Value;
		}
	}
	Journal.RestoreBalances(Balances, Save.LifetimePostings + Journal.GetLifetimePostings());
	Auditor.Restore(Save.Baseline, Save.Flags);
	TradeWatch.Restore(MoveTemp(Save.Pairs), MoveTemp(Save.Markets));
	FeeScale = Save.FeeScale;
	const bool bWasSeeded = Caravans.bSeeded;
	const int64 PurseBefore = Caravans.Purse;
	Caravans = Save.Caravans;
	if (bWasSeeded && !Save.Caravans.bSeeded)
	{
		// Seeded this session before the save loaded, on a world whose save had no caravans yet: keep that seed.
		Caravans.bSeeded = true;
		Caravans.Purse += PurseBefore;
	}
	ClockAtLoad = Save.Clock;
	const UWorld* World = GetWorld();
	WorldTimeAtLoad = World ? World->GetTimeSeconds() : 0.0;
	ApplyFeeScale();
	UE_LOG(LogDAGameplay, Log, TEXT("[EconomyWatch] restored: %d flag(s) (%d open), %d trading pair(s), %d market(s), fee scale %.2f, caravan purse %lld"),
		Auditor.GetFlags().Num(), Auditor.NumOpenFlags(), TradeWatch.GetPairs().Num(), TradeWatch.GetMarkets().Num(), FeeScale, Caravans.Purse);
	return true;
}

#if !UE_BUILD_SHIPPING
namespace DAEconomySubsystemPrivate
{
	UDAEconomySubsystem* ServerEconomy(UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Economy: run this on the server (dedicated server console or listen server)"));
			return nullptr;
		}
		return World->GetSubsystem<UDAEconomySubsystem>();
	}

	FAutoConsoleCommandWithWorld AuditCommand(TEXT("DA.Economy.Audit"), TEXT("Runs an economy audit now and logs what it found."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UDAEconomySubsystem* Economy = ServerEconomy(World))
			{
				const TArray<FDAEconomyFinding> Findings = Economy->RunAudit();
				UE_LOG(LogDAGameplay, Display, TEXT("[EconomyWatch] audit: %d finding(s), %d open flag(s)"), Findings.Num(), Economy->GetAuditor().NumOpenFlags());
				for (const FDAEconomyFinding& F : Findings)
				{
					UE_LOG(LogDAGameplay, Display, TEXT("  %s %s: severity %.2f, %s"), LexToString(F.Kind), *F.Subject.ToString(), F.Severity, *F.Detail);
				}
			}
		}));

	FAutoConsoleCommandWithWorld FlagsCommand(TEXT("DA.Economy.Flags"), TEXT("Logs every economy flag, open ones first, with the key to acknowledge it."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (const UDAEconomySubsystem* Economy = ServerEconomy(World))
			{
				for (const bool bOpen : { true, false })
				{
					for (const TPair<FString, FDAEconomyFlag>& Pair : Economy->GetAuditor().GetFlags())
					{
						if (Pair.Value.bOpen == bOpen)
						{
							UE_LOG(LogDAGameplay, Display, TEXT("  %s\n    key: %s"), *Pair.Value.Describe(), *Pair.Key);
						}
					}
				}
				UE_LOG(LogDAGameplay, Display, TEXT("[EconomyWatch] fee scale %.2f, caravan purse %lld, %d caravan(s) on the road"), Economy->GetFeeScale(),
					Economy->GetCaravans().Purse, Economy->GetCaravans().OnRoad.Num());
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs AckCommand(TEXT("DA.Economy.Ack"), TEXT("DA.Economy.Ack <key>: marks a flag as seen (see DA.Economy.Flags)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDAEconomySubsystem* Economy = ServerEconomy(World);
			if (Economy && Args.Num() >= 1 && !Economy->AcknowledgeFlag(Args[0]))
			{
				UE_LOG(LogDAGameplay, Warning, TEXT("Economy: no flag with key %s"), *Args[0]);
			}
		}));

	FAutoConsoleCommandWithWorld RebaseCommand(TEXT("DA.Economy.Rebase"),
		TEXT("Measures every holder afresh as the new baseline. Use after fixing a cause a HolderMismatch flag found."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UDAEconomySubsystem* Economy = ServerEconomy(World))
			{
				Economy->Rebase();
			}
		}));

	FAutoConsoleCommandWithWorld StabiliseCommand(TEXT("DA.Economy.Stabilise"), TEXT("Runs a stabiliser round now (fee controller and caravans)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UDAEconomySubsystem* Economy = ServerEconomy(World))
			{
				Economy->RunStabilisers();
			}
		}));
}
#endif // !UE_BUILD_SHIPPING
