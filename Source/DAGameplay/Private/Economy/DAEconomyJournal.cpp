// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Economy/DAEconomyJournal.h"

const TCHAR* LexToString(EDAEconomyReasonKind Kind)
{
	switch (Kind)
	{
	case EDAEconomyReasonKind::Transfer: return TEXT("Transfer");
	case EDAEconomyReasonKind::Faucet: return TEXT("Faucet");
	case EDAEconomyReasonKind::Sink: return TEXT("Sink");
	case EDAEconomyReasonKind::FaucetOrSink: return TEXT("FaucetOrSink");
	}
	return TEXT("Unknown");
}

namespace DAEconomyJournalPrivate
{
	FName& CurrentReason()
	{
		static thread_local FName Reason;
		return Reason;
	}
}

FDAEconomyReasonScope::FDAEconomyReasonScope(FName Reason)
	: Previous(DAEconomyJournalPrivate::CurrentReason())
{
	DAEconomyJournalPrivate::CurrentReason() = Reason;
}

FDAEconomyReasonScope::~FDAEconomyReasonScope()
{
	DAEconomyJournalPrivate::CurrentReason() = Previous;
}

FName FDAEconomyReasonScope::Current()
{
	const FName Reason = DAEconomyJournalPrivate::CurrentReason();
	return Reason.IsNone() ? DAEconomyReasons::Unspecified : Reason;
}

FDAEconomyJournal::FDAEconomyJournal()
{
	using namespace DAEconomyReasons;
	// Unspecified is deliberately not registered: anything posted under it is a flow nobody has named yet.
	for (const FName Reason : { ShopTrade, MerchantTrade, HireWage, Bank, Market, Stall, Guild, TerritoryTax, QuestEscrow, QuestReward, QuestPenalty, PublicWorks, Sabotage, Tavern,
		Theft, BountyEscrow, BountyForfeit, Caravan })
	{
		RegisterReason(Reason, EDAEconomyReasonKind::Transfer);
	}
	for (const FName Reason : { LoopReward, CreatureLoot, BountyMinted, PrisonWinnings, CaravanSeed })
	{
		RegisterReason(Reason, EDAEconomyReasonKind::Faucet);
	}
	for (const FName Reason : { MarketFees, StallFees, QuestForfeit, PlotClaim, PlotUpkeep, RenownAmends, JusticeSink })
	{
		RegisterReason(Reason, EDAEconomyReasonKind::Sink);
	}
	for (const FName Reason : { Admin, Territory })
	{
		RegisterReason(Reason, EDAEconomyReasonKind::FaucetOrSink);
	}
}

void FDAEconomyJournal::RegisterReason(FName Reason, EDAEconomyReasonKind Kind)
{
	if (!Reason.IsNone())
	{
		Kinds.Add(Reason, Kind);
	}
}

EDAEconomyReasonKind FDAEconomyJournal::GetKind(FName Reason, bool& bOutKnown) const
{
	const EDAEconomyReasonKind* Kind = Kinds.Find(Reason);
	bOutKnown = Kind != nullptr;
	return Kind ? *Kind : EDAEconomyReasonKind::Transfer;
}

void FDAEconomyJournal::PostCoin(FName Reason, FName Holder, int64 Delta)
{
	Post(Reason, Holder, NAME_None, Delta);
}

void FDAEconomyJournal::PostItem(FName Reason, FName Holder, FName ItemId, int64 Delta)
{
	if (!ItemId.IsNone())
	{
		Post(Reason, Holder, ItemId, Delta);
	}
}

void FDAEconomyJournal::PostCoinTransfer(FName Reason, FName From, FName To, int64 Amount)
{
	Post(Reason, From, NAME_None, -Amount);
	Post(Reason, To, NAME_None, Amount);
}

void FDAEconomyJournal::Post(FName Reason, FName Holder, FName Asset, int64 Delta)
{
	if (Delta == 0 || Holder.IsNone())
	{
		return;
	}
	const FName Why = Reason.IsNone() ? DAEconomyReasons::Unspecified : Reason;
	Window.FindOrAdd(Why).FindOrAdd(Asset).FindOrAdd(Holder) += Delta;
	// Gross volume saturates rather than overflow: it only scales how much a hole matters.
	int64& Gross = Volume.FindOrAdd(Why).FindOrAdd(Asset);
	const int64 Abs = Delta == MIN_int64 ? MAX_int64 : FMath::Abs(Delta);
	Gross = Gross > MAX_int64 - Abs ? MAX_int64 : Gross + Abs;
	Balances.FindOrAdd(Asset).FindOrAdd(Holder) += Delta;
	++WindowPostings;
	++LifetimePostings;
}

int64 FDAEconomyJournal::GetWindowVolume(FName Reason, FName Asset) const
{
	const TMap<FName, int64>* ByAsset = Volume.Find(Reason);
	const int64* Gross = ByAsset ? ByAsset->Find(Asset) : nullptr;
	return Gross ? *Gross : 0;
}

int64 FDAEconomyJournal::GetBalance(FName Holder, FName Asset) const
{
	const FHolderDeltas* ByHolder = Balances.Find(Asset);
	const int64* Balance = ByHolder ? ByHolder->Find(Holder) : nullptr;
	return Balance ? *Balance : 0;
}

void FDAEconomyJournal::ResetWindow()
{
	Window.Reset();
	Volume.Reset();
	WindowPostings = 0;
}

void FDAEconomyJournal::Rebase()
{
	Balances.Reset();
}

void FDAEconomyJournal::RestoreBalances(const TMap<FName, FHolderDeltas>& InBalances, int64 InLifetimePostings)
{
	Balances = InBalances;
	LifetimePostings = FMath::Max<int64>(0, InLifetimePostings);
}
