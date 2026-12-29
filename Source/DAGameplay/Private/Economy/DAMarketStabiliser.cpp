// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Economy/DAMarketStabiliser.h"

float FDAMarketStabiliser::NextFeeScale(float CurrentScale, double NetFlowPerDay, int64 Supply, const FDAMarketStabiliserRules& Rules)
{
	const float Low = FMath::Clamp(Rules.MinFeeScale, 0.f, 1.f);
	const float High = FMath::Max(1.f, Rules.MaxFeeScale);
	const float Current = FMath::Clamp(CurrentScale > 0.f ? CurrentScale : 1.f, Low, High);
	if (!Rules.bFeeControllerEnabled || Supply < FMath::Max<int64>(1, Rules.MinSupplyToAct))
	{
		return Current;
	}
	// Growth above target: lean fees up (more coin leaves through the market); below target: lean them down.
	const double Growth = NetFlowPerDay / static_cast<double>(Supply);
	const double Gap = Growth - static_cast<double>(Rules.TargetDailyGrowth);
	const double Wanted = static_cast<double>(Current) * FMath::Exp(FMath::Clamp(static_cast<double>(Rules.Gain) * Gap, -5.0, 5.0));
	const double Step = FMath::Clamp(Wanted - Current, -static_cast<double>(Rules.MaxStepPerAdjustment), static_cast<double>(Rules.MaxStepPerAdjustment));
	return FMath::Clamp(static_cast<float>(Current + Step), Low, High);
}

int32 FDAMarketStabiliser::ScaleBasisPoints(int32 BaseBasisPoints, float Scale)
{
	return FMath::Clamp(FMath::RoundToInt32(static_cast<float>(FMath::Max(0, BaseBasisPoints)) * FMath::Max(0.f, Scale)), 0, 10000);
}

double FDAMarketStabiliser::HaulCost(int64 UnitPrice, const FDAMarketStabiliserRules& Rules)
{
	return FMath::Max(0.f, Rules.HaulCostPerUnit) + static_cast<double>(FMath::Max<int64>(0, UnitPrice)) * FMath::Clamp(Rules.HaulCostShare, 0.f, 1.f);
}

void FDAMarketStabiliser::PlanCaravans(TConstArrayView<FDAMarketQuote> Quotes, int64 Purse, int32 TripsOnRoad, const FDAMarketStabiliserRules& Rules,
	TArray<FDACaravanPlan>& OutPlans)
{
	if (!Rules.bCaravansEnabled || Purse <= 0)
	{
		return;
	}
	const int32 RoomOnRoad = FMath::Max(0, Rules.MaxTripsOnRoad - TripsOnRoad);
	const int32 MaxTrips = FMath::Min(FMath::Max(0, Rules.MaxTripsPerRound), RoomOnRoad);
	if (MaxTrips <= 0)
	{
		return;
	}

	TArray<FDACaravanPlan> Candidates;
	for (const FDAMarketQuote& Buy : Quotes)
	{
		if (Buy.BestAsk <= 0 || Buy.AskQuantity <= 0)
		{
			continue;
		}
		for (const FDAMarketQuote& Sell : Quotes)
		{
			if (Sell.ItemId != Buy.ItemId || Sell.Region == Buy.Region || Sell.BestBid <= 0 || Sell.BidQuantity <= 0)
			{
				continue;
			}
			const double Haul = HaulCost(Buy.BestAsk, Rules);
			const double PerUnit = static_cast<double>(Sell.BestBid) - static_cast<double>(Buy.BestAsk) - Haul;
			if (PerUnit < static_cast<double>(Buy.BestAsk) * FMath::Max(0.f, Rules.MinMarginShare) || PerUnit <= 0.0)
			{
				continue;
			}
			FDACaravanPlan Plan;
			Plan.ItemId = Buy.ItemId;
			Plan.From = Buy.Region;
			Plan.To = Sell.Region;
			Plan.BuyLimit = Buy.BestAsk;
			// Never sells for less than it paid plus the haul, even if the buyers it set out for are gone on arrival.
			Plan.SellLimit = static_cast<int64>(FMath::CeilToDouble(static_cast<double>(Buy.BestAsk) + Haul));
			Plan.Quantity = static_cast<int32>(FMath::Min<int64>(FMath::Min(Buy.AskQuantity, Sell.BidQuantity), FMath::Max(1, Rules.MaxUnitsPerTrip)));
			Plan.ExpectedMargin = static_cast<int64>(PerUnit * Plan.Quantity);
			Candidates.Add(Plan);
		}
	}
	Candidates.Sort([](const FDACaravanPlan& X, const FDACaravanPlan& Y) { return X.ExpectedMargin > Y.ExpectedMargin; });

	int64 Left = Purse;
	TSet<FName> ItemsTaken;
	for (const FDACaravanPlan& Candidate : Candidates)
	{
		if (OutPlans.Num() >= MaxTrips)
		{
			break;
		}
		// One trip per item a round: two caravans chasing the same gap would only fight over it.
		if (ItemsTaken.Contains(Candidate.ItemId))
		{
			continue;
		}
		const int64 Budget = FMath::Min<int64>(Left, static_cast<int64>(static_cast<double>(Purse) * FMath::Clamp(Rules.MaxPurseSharePerTrip, 0.01f, 1.f)));
		const int64 Affordable = Candidate.BuyLimit > 0 ? Budget / Candidate.BuyLimit : 0;
		const int32 Quantity = static_cast<int32>(FMath::Min<int64>(Candidate.Quantity, Affordable));
		if (Quantity <= 0)
		{
			continue;
		}
		FDACaravanPlan& Plan = OutPlans.Add_GetRef(Candidate);
		Plan.ExpectedMargin = Candidate.Quantity > 0 ? Candidate.ExpectedMargin / Candidate.Quantity * Quantity : 0;
		Plan.Quantity = Quantity;
		Left -= Candidate.BuyLimit * Quantity;
		ItemsTaken.Add(Candidate.ItemId);
	}
}
