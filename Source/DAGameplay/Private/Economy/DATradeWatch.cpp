// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Economy/DATradeWatch.h"

namespace DATradeWatchPrivate
{
	double Saturate(double Value, double Scale)
	{
		return Value <= 0.0 ? 0.0 : 1.0 - FMath::Exp(-Value / FMath::Max(Scale, 1e-6));
	}

	void MinHours(float& Kept, float Seen)
	{
		if (Seen >= 0.f)
		{
			Kept = Kept < 0.f ? Seen : FMath::Min(Kept, Seen);
		}
	}

	/** Oldest-first removal until Map is at most Cap entries. Only runs when over, and then trims a tenth extra. */
	template <typename TStats>
	void TrimOldest(TMap<FString, TStats>& Map, int32 Cap)
	{
		if (Map.Num() <= Cap)
		{
			return;
		}
		TArray<TPair<double, FString>> Ages;
		Ages.Reserve(Map.Num());
		for (const TPair<FString, TStats>& Pair : Map)
		{
			Ages.Add(TPair<double, FString>(Pair.Value.LastTime, Pair.Key));
		}
		Ages.Sort([](const TPair<double, FString>& X, const TPair<double, FString>& Y) { return X.Key < Y.Key; });
		const int32 Target = FMath::Max(1, Cap - Cap / 10);
		for (int32 i = 0; i < Ages.Num() && Map.Num() > Target; ++i)
		{
			Map.Remove(Ages[i].Value);
		}
	}
}

FString FDATradeWatch::PairKey(FName X, FName Y)
{
	const bool bXFirst = X.ToString().Compare(Y.ToString(), ESearchCase::CaseSensitive) <= 0;
	return bXFirst ? FString::Printf(TEXT("%s|%s"), *X.ToString(), *Y.ToString()) : FString::Printf(TEXT("%s|%s"), *Y.ToString(), *X.ToString());
}

FString FDATradeWatch::MarketKey(FName Venue, FName ItemId)
{
	return FString::Printf(TEXT("%s|%s"), *Venue.ToString(), *ItemId.ToString());
}

double FDATradeWatch::DecayFactor(double From, double To, const FDATradeWatchRules& Rules)
{
	const double Dt = To - From;
	if (Dt <= 0.0)
	{
		return 1.0;
	}
	return FMath::Pow(0.5, Dt / FMath::Max(60.0, static_cast<double>(Rules.HalfLifeSeconds)));
}

void FDATradeWatch::DecayPair(FDATradePairStats& Pair, double Now, const FDATradeWatchRules& Rules)
{
	const double K = DecayFactor(Pair.LastTime, Now, Rules);
	if (K < 1.0)
	{
		Pair.GiftToA *= K;
		Pair.GiftToB *= K;
		Pair.Gross *= K;
		Pair.DepthWeighted *= K;
		Pair.Trades *= K;
		for (TPair<FName, double>& Units : Pair.UnitsToA) { Units.Value *= K; }
		for (TPair<FName, double>& Units : Pair.UnitsToB) { Units.Value *= K; }
	}
	Pair.LastTime = FMath::Max(Pair.LastTime, Now);
}

void FDATradeWatch::DecayMarket(FDATradeMarketStats& Market, double Now, const FDATradeWatchRules& Rules)
{
	const double K = DecayFactor(Market.LastTime, Now, Rules);
	if (K < 1.0)
	{
		Market.Volume *= K;
		for (TPair<FName, double>& Units : Market.UnitsBy) { Units.Value *= K; }
		for (TPair<FName, double>& Push : Market.PushBy) { Push.Value *= K; }
		for (TPair<FName, double>& Impact : Market.ImpactBy) { Impact.Value *= K; }
	}
	Market.LastTime = FMath::Max(Market.LastTime, Now);
}

void FDATradeWatch::Observe(const FDATradeObservation& Trade, const FDATradeWatchRules& Rules)
{
	using namespace DATradeWatchPrivate;
	if (Trade.Buyer.IsNone() || Trade.Seller.IsNone() || Trade.Buyer == Trade.Seller || Trade.ItemId.IsNone() || Trade.Quantity <= 0 || Trade.UnitPrice <= 0)
	{
		return;
	}
	const double Q = static_cast<double>(Trade.Quantity);
	const double P = static_cast<double>(Trade.UnitPrice);

	// The market first: the trade is judged against the fair price as it stood before this trade.
	FDATradeMarketStats& Market = Markets.FindOrAdd(MarketKey(Trade.Venue, Trade.ItemId));
	Market.Venue = Trade.Venue;
	Market.ItemId = Trade.ItemId;
	DecayMarket(Market, Trade.Time, Rules);
	const double Fair = Market.FairPrice > 0.0 ? Market.FairPrice : P;
	const double Deviation = (P - Fair) / Fair;

	if (Market.FairPrice <= 0.0)
	{
		Market.FairPrice = P;
		Market.TypicalTrade = Q;
	}
	else
	{
		// A trade the usual size moves the fair price by the learn rate, a smaller one less, never more than the cap.
		const double Weight = Rules.FairPriceLearnRate * FMath::Min(1.0, Q / FMath::Max(1.0, Market.TypicalTrade));
		const double Cap = Rules.FairPriceMaxStep * Market.FairPrice;
		const double OldFair = Market.FairPrice;
		Market.FairPrice = FMath::Max(1.0, Market.FairPrice + FMath::Clamp(Weight * (P - Market.FairPrice), -Cap, Cap));
		Market.TypicalTrade += 0.2 * (Q - Market.TypicalTrade);
		// Who moved the price: both sides of the trade share it. Many small honest moves cancel out; a steady push adds up.
		const double Moved = (Market.FairPrice - OldFair) / OldFair;
		Market.ImpactBy.FindOrAdd(Trade.Buyer) += Moved;
		Market.ImpactBy.FindOrAdd(Trade.Seller) += Moved;
	}
	Market.Volume += Q;
	Market.UnitsBy.FindOrAdd(Trade.Buyer) += Q;
	Market.UnitsBy.FindOrAdd(Trade.Seller) += Q;
	// Paying over fair pushes the price up; selling under fair pushes it down. Both are signed the same way.
	Market.PushBy.FindOrAdd(Trade.Buyer) += Deviation * Q;
	Market.PushBy.FindOrAdd(Trade.Seller) += Deviation * Q;

	// Then the pair.
	FDATradePairStats& Pair = Pairs.FindOrAdd(PairKey(Trade.Buyer, Trade.Seller));
	const bool bBuyerIsA = Trade.Buyer.ToString().Compare(Trade.Seller.ToString(), ESearchCase::CaseSensitive) <= 0;
	Pair.A = bBuyerIsA ? Trade.Buyer : Trade.Seller;
	Pair.B = bBuyerIsA ? Trade.Seller : Trade.Buyer;
	DecayPair(Pair, Trade.Time, Rules);
	const double Value = Fair * Q;
	const double Gift = FMath::Abs(P - Fair) * Q;
	// Under fair the buyer gains; over fair the seller does.
	const bool bBuyerGains = P < Fair;
	double& GiftToBuyer = bBuyerIsA ? Pair.GiftToA : Pair.GiftToB;
	double& GiftToSeller = bBuyerIsA ? Pair.GiftToB : Pair.GiftToA;
	(bBuyerGains ? GiftToBuyer : GiftToSeller) += Gift;
	Pair.Gross += Value;
	Pair.DepthWeighted += FMath::Abs(Deviation) * Value;
	Pair.Trades += 1.0;
	// Goods go from seller to buyer.
	(bBuyerIsA ? Pair.UnitsToA : Pair.UnitsToB).FindOrAdd(Trade.ItemId) += Q;
	MinHours(bBuyerIsA ? Pair.MinPlayHoursA : Pair.MinPlayHoursB, Trade.BuyerPlayHours);
	MinHours(bBuyerIsA ? Pair.MinPlayHoursB : Pair.MinPlayHoursA, Trade.SellerPlayHours);

	Trim(Rules);
}

void FDATradeWatch::Trim(const FDATradeWatchRules& Rules)
{
	DATradeWatchPrivate::TrimOldest(Pairs, FMath::Max(64, Rules.MaxPairs));
	DATradeWatchPrivate::TrimOldest(Markets, FMath::Max(64, Rules.MaxMarkets));
}

double FDATradeWatch::AltLikeness(float PlayHours, const FDATradeWatchRules& Rules)
{
	return PlayHours < 0.f ? 0.0 : FMath::Exp(-static_cast<double>(PlayHours) / FMath::Max(0.1, static_cast<double>(Rules.AltPlayHoursScale)));
}

float FDATradeWatch::Logistic(double Sum, const FDATradeWatchRules& Rules)
{
	return static_cast<float>(1.0 / (1.0 + FMath::Exp(-static_cast<double>(Rules.Steepness) * (Sum - Rules.Midpoint))));
}

float FDATradeWatch::ScoreOffMarket(const FDATradePairStats& Pair, const FDATradeWatchRules& Rules)
{
	using namespace DATradeWatchPrivate;
	if (Pair.Gross <= 0.0)
	{
		return 0.f;
	}
	const double GiftTotal = Pair.GiftToA + Pair.GiftToB;
	const double Depth = Saturate(Pair.DepthWeighted / Pair.Gross, Rules.OffMarketScale);
	const double Size = Saturate(GiftTotal, Rules.GiftScaleCoins);
	const double Repeat = Saturate(Pair.Trades, Rules.RepeatScale);
	// One-sidedness only counts as far as there is a gift to be one-sided about.
	const double OneSided = GiftTotal > 0.0 ? FMath::Abs(Pair.GiftToA - Pair.GiftToB) / GiftTotal * Size : 0.0;
	const double Alt = FMath::Max(AltLikeness(Pair.MinPlayHoursA, Rules), AltLikeness(Pair.MinPlayHoursB, Rules));
	return Logistic(Rules.WeightDepth * Depth + Rules.WeightGift * Size + Rules.WeightRepeat * Repeat + Rules.WeightOneSided * OneSided
		+ Rules.WeightAlt * Alt * Size, Rules);
}

float FDATradeWatch::ScoreWash(const FDATradePairStats& Pair, const FDATradeWatchRules& Rules)
{
	double Washed = 0.0;
	double Moved = 0.0;
	for (const TPair<FName, double>& ToA : Pair.UnitsToA)
	{
		const double* ToB = Pair.UnitsToB.Find(ToA.Key);
		if (ToB)
		{
			Washed += FMath::Min(ToA.Value, *ToB);
		}
	}
	for (const TPair<FName, double>& ToA : Pair.UnitsToA) { Moved += ToA.Value; }
	for (const TPair<FName, double>& ToB : Pair.UnitsToB) { Moved += ToB.Value; }
	if (Moved <= 0.0 || Washed <= 0.0)
	{
		return 0.f;
	}
	// 1 when every unit came straight back; 0 when nothing did.
	const double Balance = FMath::Clamp(2.0 * Washed / Moved, 0.0, 1.0);
	const double Repeat = DATradeWatchPrivate::Saturate(Pair.Trades, Rules.RepeatScale);
	return Logistic(Rules.WeightWashBalance * Balance + Rules.WeightWashRepeat * Repeat, Rules);
}

void FDATradeWatch::Evaluate(double Now, const FDATradeWatchRules& Rules, TArray<FDAEconomyFinding>& OutFindings) const
{
	using namespace DATradeWatchPrivate;

	struct FReceiver
	{
		double Gifts = 0.0;
		double AltGifts = 0.0;
		int32 Givers = 0;
	};
	TMap<FName, FReceiver> Receivers;

	for (const TPair<FString, FDATradePairStats>& Entry : Pairs)
	{
		FDATradePairStats Pair = Entry.Value;
		DecayPair(Pair, Now, Rules);

		const float OffMarket = ScoreOffMarket(Pair, Rules);
		if (OffMarket >= Rules.ReportFloor)
		{
			FDAEconomyFinding& F = OutFindings.AddDefaulted_GetRef();
			F.Kind = EDAEconomyFindingKind::OffMarketPair;
			F.Subject = Pair.A;
			F.Other = Pair.B;
			F.Amount = FMath::RoundToInt64(Pair.GiftToA + Pair.GiftToB);
			F.Severity = OffMarket;
			F.Detail = FString::Printf(TEXT("%.1f trade(s), %.0f%% off fair on average, value moved to %s %.0f / to %s %.0f"), Pair.Trades,
				Pair.Gross > 0.0 ? 100.0 * Pair.DepthWeighted / Pair.Gross : 0.0, *Pair.A.ToString(), Pair.GiftToA, *Pair.B.ToString(), Pair.GiftToB);
		}
		const float Wash = ScoreWash(Pair, Rules);
		if (Wash >= Rules.ReportFloor)
		{
			FDAEconomyFinding& F = OutFindings.AddDefaulted_GetRef();
			F.Kind = EDAEconomyFindingKind::WashTrading;
			F.Subject = Pair.A;
			F.Other = Pair.B;
			F.Amount = FMath::RoundToInt64(Pair.Gross);
			F.Severity = Wash;
			F.Detail = FString::Printf(TEXT("%.1f trade(s) with the same goods going both ways"), Pair.Trades);
		}

		// Gifts counted toward each receiver, for the funnel score.
		const double Threshold = Rules.GiftScaleCoins * 0.05;
		auto AddGift = [&Receivers, &Rules, Threshold](FName To, double Gift, float GiverHours)
		{
			if (Gift <= 0.0)
			{
				return;
			}
			FReceiver& R = Receivers.FindOrAdd(To);
			R.Gifts += Gift;
			R.AltGifts += Gift * AltLikeness(GiverHours, Rules);
			R.Givers += Gift >= Threshold ? 1 : 0;
		};
		AddGift(Pair.A, Pair.GiftToA, Pair.MinPlayHoursB);
		AddGift(Pair.B, Pair.GiftToB, Pair.MinPlayHoursA);
	}

	for (const TPair<FName, FReceiver>& Entry : Receivers)
	{
		const FReceiver& R = Entry.Value;
		const double Size = Saturate(R.Gifts, Rules.GiftScaleCoins * 2.0);
		const double Many = Saturate(static_cast<double>(FMath::Max(0, R.Givers - 1)), Rules.GiverScale);
		const double AltShare = R.Gifts > 0.0 ? R.AltGifts / R.Gifts : 0.0;
		const float Score = Logistic(Rules.WeightFunnelGift * Size + Rules.WeightFunnelGivers * Many + Rules.WeightFunnelAlt * AltShare, Rules);
		if (Score >= Rules.ReportFloor)
		{
			FDAEconomyFinding& F = OutFindings.AddDefaulted_GetRef();
			F.Kind = EDAEconomyFindingKind::Funnelling;
			F.Subject = Entry.Key;
			F.Amount = FMath::RoundToInt64(R.Gifts);
			F.Severity = Score;
			F.Detail = FString::Printf(TEXT("received %.0f value beyond fair from %d giver(s), %.0f%% of it from alt-like accounts"), R.Gifts, R.Givers,
				100.0 * AltShare);
		}
	}

	for (const TPair<FString, FDATradeMarketStats>& Entry : Markets)
	{
		FDATradeMarketStats Market = Entry.Value;
		DecayMarket(Market, Now, Rules);
		if (Market.Volume < Rules.MinMarketVolume)
		{
			continue;
		}
		for (const TPair<FName, double>& Units : Market.UnitsBy)
		{
			const double* Push = Market.PushBy.Find(Units.Key);
			if (!Push || Units.Value <= 0.0)
			{
				continue;
			}
			const double Share = FMath::Clamp(Units.Value / Market.Volume, 0.0, 1.0);
			const double* Impact = Market.ImpactBy.Find(Units.Key);
			// Paying off the fair price, or having moved the fair price itself a long way: either is pushing.
			const double Pushing = FMath::Max(Saturate(FMath::Abs(*Push) / Units.Value, Rules.OffMarketScale),
				Saturate(Impact ? FMath::Abs(*Impact) : 0.0, Rules.OffMarketScale));
			const float Score = Logistic(Rules.WeightShare * Share + Rules.WeightPush * Pushing, Rules);
			if (Score >= Rules.ReportFloor)
			{
				FDAEconomyFinding& F = OutFindings.AddDefaulted_GetRef();
				F.Kind = EDAEconomyFindingKind::PriceManipulation;
				F.Subject = Units.Key;
				F.Other = Market.Venue;
				F.Asset = Market.ItemId;
				F.Amount = FMath::RoundToInt64(Units.Value);
				F.Severity = Score;
				F.Detail = FString::Printf(TEXT("%.0f%% of %s's volume in %s, pushing the price %s by %.0f%% on average (fair %.1f)"), 100.0 * Share,
					*Market.ItemId.ToString(), *Market.Venue.ToString(), *Push > 0.0 ? TEXT("up") : TEXT("down"), 100.0 * FMath::Abs(*Push) / Units.Value,
					Market.FairPrice);
			}
		}
	}
}

double FDATradeWatch::GetFairPrice(FName Venue, FName ItemId) const
{
	const FDATradeMarketStats* Market = Markets.Find(MarketKey(Venue, ItemId));
	return Market ? Market->FairPrice : 0.0;
}

void FDATradeWatch::DecayAll(double Now, const FDATradeWatchRules& Rules)
{
	for (TPair<FString, FDATradePairStats>& Pair : Pairs)
	{
		DecayPair(Pair.Value, Now, Rules);
	}
	for (TPair<FString, FDATradeMarketStats>& Market : Markets)
	{
		DecayMarket(Market.Value, Now, Rules);
	}
}

void FDATradeWatch::Restore(TMap<FString, FDATradePairStats>&& InPairs, TMap<FString, FDATradeMarketStats>&& InMarkets)
{
	Pairs = MoveTemp(InPairs);
	Markets = MoveTemp(InMarkets);
}
