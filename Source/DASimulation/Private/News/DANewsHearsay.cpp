// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "News/DANewsHearsay.h"
#include "DASimRandom.h"
#include "News/DANewsNetwork.h"

// ---- Prices ----

bool FDAPriceTracker::OnTrade(FName Region, FName Item, int64 UnitPrice, double NowSimSeconds, const FDANewsHearsayRules& Rules, FDANewsReport& OutNews)
{
	if (Region.IsNone() || Item.IsNone() || UnitPrice <= 0)
	{
		return false;
	}
	FEntry& Entry = Entries.FindOrAdd(TPair<FName, FName>(Region, Item));
	const double Price = static_cast<double>(UnitPrice);
	if (Entry.Trades == 0)
	{
		Entry.Average = Price;
		Entry.Trades = 1;
		Entry.LastRatio = 1.f;
		return false;
	}
	const double Before = Entry.Average;
	const float Ratio = static_cast<float>(Price / FMath::Max(1.0, Before));
	Entry.LastRatio = Ratio;
	Entry.Average = Before + (Price - Before) * FMath::Clamp(static_cast<double>(Rules.PriceSmoothing), 0.01, 1.0);
	Entry.Trades = FMath::Min(Entry.Trades + 1, 1000000);

	const bool bRise = Ratio >= Rules.RiseRatio;
	const bool bFall = Ratio <= Rules.FallRatio;
	const bool bCooled = NowSimSeconds - Entry.LastNewsSimTime >= static_cast<double>(Rules.PriceNewsCooldownSimHours) * 3600.0;
	if ((!bRise && !bFall) || Entry.Trades <= Rules.MinTradesForNews || !bCooled)
	{
		return false;
	}
	Entry.LastNewsSimTime = NowSimSeconds;
	OutNews = FDANewsReport();
	OutNews.Kind = bRise ? EDANewsKind::PriceRise : EDANewsKind::PriceFall;
	OutNews.OriginRegion = Region;
	OutNews.Subject = Item;
	OutNews.Magnitude = Ratio;
	OutNews.Channel = EDANewsChannel::Market;
	OutNews.SimTime = NowSimSeconds;
	OutNews.Fidelity = 1.f;
	OutNews.Relevance = 0.8f;
	OutNews.bKnowsActor = false;
	return true;
}

void FDAPriceTracker::GetSignals(TArray<FDAPriceSignal>& Out) const
{
	Out.Reset();
	for (const TPair<TPair<FName, FName>, FEntry>& Pair : Entries)
	{
		if (Pair.Value.Trades >= 2 && FMath::Abs(Pair.Value.LastRatio - 1.f) >= 0.15f)
		{
			Out.Add({ Pair.Key.Key, Pair.Key.Value, Pair.Value.LastRatio });
		}
	}
	Out.Sort([](const FDAPriceSignal& A, const FDAPriceSignal& B)
	{
		if (A.Region != B.Region)
		{
			return A.Region.LexicalLess(B.Region);
		}
		return A.Item.LexicalLess(B.Item);
	});
}

float FDAPriceTracker::GetRatio(FName Region, FName Item) const
{
	const FEntry* Entry = Entries.Find(TPair<FName, FName>(Region, Item));
	return Entry && Entry->Trades > 0 ? Entry->LastRatio : 0.f;
}

// ---- Idle talk ----

namespace DANewsHearsayPrivate
{
	bool IsBeastNews(EDANewsKind Kind)
	{
		return Kind == EDANewsKind::BeastSlain || Kind == EDANewsKind::BossSlain;
	}

	FDANewsReport MakeClaim(const FDANewsHearsayInput& Input, const FDANewsHearsayRules& Rules)
	{
		FDANewsReport Claim;
		Claim.Region = Input.Region;
		Claim.Channel = EDANewsChannel::Hearsay;
		Claim.Fidelity = Rules.HearsayFidelity;
		Claim.Relevance = 0.5f;
		Claim.SimTime = Input.NowSimSeconds;
		Claim.Hops = 1;
		Claim.bKnowsActor = false;
		return Claim;
	}

	/** Regions talk can be about: here and the places people have heard of. */
	TArray<FName> Places(const FDANewsHearsayInput& Input)
	{
		TArray<FName> Out;
		Out.Add(Input.Region);
		for (const FName Region : Input.OtherRegions)
		{
			Out.AddUnique(Region);
		}
		return Out;
	}
}

bool FDANewsHearsay::HasRecentBeasts(const TMap<FName, FDASettlementNews>& Stores, FName Region, const FString& Label, double NowSimSeconds,
	const FDANewsHearsayRules& Rules)
{
	using namespace DANewsHearsayPrivate;
	const double Window = static_cast<double>(Rules.SightingTruthWindowSimHours) * 3600.0;
	for (const TPair<FName, FDASettlementNews>& Pair : Stores)
	{
		for (const FDANewsReport& Report : Pair.Value.Reports)
		{
			if (IsBeastNews(Report.Kind) && Report.bTrue && Report.OriginRegion == Region && NowSimSeconds - Report.SimTime <= Window
				&& (Label.IsEmpty() || Report.SubjectLabel.Equals(Label, ESearchCase::IgnoreCase)))
			{
				return true;
			}
		}
	}
	return false;
}

bool FDANewsHearsay::Make(const FDANewsHearsayInput& Input, const FDANewsHearsayRules& Rules, FDANewsReport& Out)
{
	using namespace DANewsHearsayPrivate;
	if (Input.Region.IsNone())
	{
		return false;
	}
	FDASimRandom Random(Input.Seed);
	const bool bFalse = Random.Chance(Rules.FalseChance);
	const double TopicRoll = Random.Unit();
	const double PickRoll = Random.Unit();
	const double TwistRoll = Random.Unit();
	const TArray<FName> Places = DANewsHearsayPrivate::Places(Input);
	static const TMap<FName, FDASettlementNews> NoStores;
	const TMap<FName, FDASettlementNews>& Stores = Input.AllStores ? *Input.AllStores : NoStores;

	// What is true and could be talked about.
	TArray<FDAPriceSignal> Prices;
	for (const FDAPriceSignal& Signal : Input.Prices)
	{
		if (Places.Contains(Signal.Region))
		{
			Prices.Add(Signal);
		}
	}
	struct FBeasts
	{
		FName Region;
		FString Label;
	};
	TArray<FBeasts> Beasts;
	const double Window = static_cast<double>(Rules.SightingTruthWindowSimHours) * 3600.0;
	if (Input.Store)
	{
		TArray<const FDANewsReport*> Sorted;
		Input.Store->GetSorted(Sorted);
		for (const FDANewsReport* Report : Sorted)
		{
			if (Report->Kind == EDANewsKind::BeastSlain && Report->bTrue && !Report->SubjectLabel.IsEmpty() && Input.NowSimSeconds - Report->SimTime <= Window)
			{
				Beasts.Add({ Report->OriginRegion, Report->SubjectLabel });
			}
		}
	}

	// Topic: prices when the market moved, beasts when they're about, war when there is one; otherwise idle alarm.
	enum class ETopic { Price, Sighting, Muster };
	TArray<ETopic> Topics;
	if (!Prices.IsEmpty())
	{
		Topics.Add(ETopic::Price);
	}
	if (!Beasts.IsEmpty() || bFalse)
	{
		Topics.Add(ETopic::Sighting);
	}
	if (!Input.Wars.IsEmpty() && bFalse)
	{
		Topics.Add(ETopic::Muster); // Muster talk with no muster behind it is the classic false alarm.
	}
	if (Topics.IsEmpty())
	{
		return false;
	}
	const ETopic Topic = Topics[FMath::Min(Topics.Num() - 1, static_cast<int32>(TopicRoll * Topics.Num()))];

	Out = MakeClaim(Input, Rules);
	switch (Topic)
	{
	case ETopic::Price:
	{
		const FDAPriceSignal& Signal = Prices[FMath::Min(Prices.Num() - 1, static_cast<int32>(PickRoll * Prices.Num()))];
		Out.Subject = Signal.Item;
		Out.OriginRegion = Signal.Region;
		Out.Kind = Signal.Ratio >= 1.f ? EDANewsKind::PriceRise : EDANewsKind::PriceFall;
		Out.Magnitude = Signal.Ratio;
		Out.bTrue = true;
		if (bFalse)
		{
			TArray<FName> Elsewhere = Places;
			Elsewhere.Remove(Signal.Region);
			if (TwistRoll < 0.5 || Elsewhere.IsEmpty())
			{
				// The wrong way round.
				Out.Kind = Out.Kind == EDANewsKind::PriceRise ? EDANewsKind::PriceFall : EDANewsKind::PriceRise;
				Out.Magnitude = Signal.Ratio > 0.f ? 1.f / Signal.Ratio : 1.f;
				Out.bTrue = false;
			}
			else
			{
				// The wrong place: true only if that market happens to be moving the same way.
				Out.OriginRegion = Elsewhere[FMath::Min(Elsewhere.Num() - 1, static_cast<int32>((TwistRoll * 2.0 - 1.0) * Elsewhere.Num()))];
				const FDAPriceSignal* There = Input.Prices.FindByPredicate([&Out](const FDAPriceSignal& S) { return S.Region == Out.OriginRegion && S.Item == Out.Subject; });
				Out.bTrue = There && ((There->Ratio >= 1.f) == (Out.Kind == EDANewsKind::PriceRise));
			}
		}
		return true;
	}
	case ETopic::Sighting:
	{
		Out.Kind = EDANewsKind::Sighting;
		if (!bFalse && !Beasts.IsEmpty())
		{
			const FBeasts& Seen = Beasts[FMath::Min(Beasts.Num() - 1, static_cast<int32>(PickRoll * Beasts.Num()))];
			Out.OriginRegion = Seen.Region;
			Out.SubjectLabel = Seen.Label;
			Out.bTrue = true;
			return true;
		}
		// An alarm about a place with no beast news: false, unless the world proves it otherwise later.
		const FString Label = Beasts.IsEmpty() ? Rules.DefaultBeastLabel : Beasts[0].Label;
		TArray<FName> Quiet;
		for (const FName Place : Places)
		{
			if (!HasRecentBeasts(Stores, Place, Label, Input.NowSimSeconds, Rules))
			{
				Quiet.Add(Place);
			}
		}
		if (Quiet.IsEmpty())
		{
			return false;
		}
		Out.OriginRegion = Quiet[FMath::Min(Quiet.Num() - 1, static_cast<int32>(PickRoll * Quiet.Num()))];
		Out.SubjectLabel = Label;
		Out.bTrue = false;
		return true;
	}
	case ETopic::Muster:
	{
		const TPair<FName, FName>& War = Input.Wars[FMath::Min(Input.Wars.Num() - 1, static_cast<int32>(PickRoll * Input.Wars.Num()))];
		Out.Kind = EDANewsKind::WarMustered;
		Out.Subject = TwistRoll < 0.5 ? War.Key : War.Value;
		Out.Subject2 = TwistRoll < 0.5 ? War.Value : War.Key;
		Out.OriginRegion = Input.Region;
		Out.bKnowsPlace = false;
		Out.bTrue = false;
		return true;
	}
	}
	return false;
}

EDANewsVerdict FDANewsHearsay::Verify(const FDANewsReport& Claim, const FDAPriceTracker& Prices, const TMap<FName, FDASettlementNews>& Stores,
	double NowSimSeconds, const FDANewsHearsayRules& Rules)
{
	switch (Claim.Kind)
	{
	case EDANewsKind::None:
		return EDANewsVerdict::Unknown;
	case EDANewsKind::PriceRise:
	case EDANewsKind::PriceFall:
	{
		const float Ratio = Prices.GetRatio(Claim.OriginRegion, Claim.Subject);
		if (Ratio <= 0.f)
		{
			return EDANewsVerdict::Unknown;
		}
		const bool bRising = Ratio > 1.f;
		return bRising == (Claim.Kind == EDANewsKind::PriceRise) ? EDANewsVerdict::True : EDANewsVerdict::False;
	}
	case EDANewsKind::Sighting:
		return HasRecentBeasts(Stores, Claim.OriginRegion, Claim.SubjectLabel, NowSimSeconds, Rules) ? EDANewsVerdict::True : EDANewsVerdict::False;
	default:
		return Claim.bTrue ? EDANewsVerdict::True : EDANewsVerdict::False;
	}
}
