// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "News/DANewsNetwork.h"
#include "DASimRandom.h"

// ---- FDANewsReport ----

uint32 FDANewsReport::GetVersionKey() const
{
	// What makes two copies different stories: what happened, and who won or did it. Lost detail alone does not.
	uint32 Key = GetTypeHash(static_cast<uint8>(Kind));
	Key = HashCombine(Key, GetTypeHash(Subject));
	Key = HashCombine(Key, GetTypeHash(Subject2));
	return Key;
}

bool FDANewsReport::operator==(const FDANewsReport& Other) const
{
	return EventId == Other.EventId && Kind == Other.Kind && Region == Other.Region && OriginRegion == Other.OriginRegion
		&& Actor == Other.Actor && Target == Other.Target && ActorLabel == Other.ActorLabel && TargetLabel == Other.TargetLabel
		&& Subject == Other.Subject && Subject2 == Other.Subject2 && SubjectLabel == Other.SubjectLabel
		&& Location == Other.Location && SimTime == Other.SimTime && ArrivedSimTime == Other.ArrivedSimTime
		&& Magnitude == Other.Magnitude && Fidelity == Other.Fidelity && Hops == Other.Hops && Channel == Other.Channel
		&& Relevance == Other.Relevance && SourceFactId == Other.SourceFactId && bKnowsActor == Other.bKnowsActor
		&& bKnowsPlace == Other.bKnowsPlace && bTrue == Other.bTrue;
}

// ---- FDASettlementNews ----

bool FDASettlementNews::IsGrave(EDANewsKind Kind)
{
	switch (Kind)
	{
	case EDANewsKind::Killing:
	case EDANewsKind::BossSlain:
	case EDANewsKind::WarMustered:
	case EDANewsKind::BattleWon:
	case EDANewsKind::BountyPosted:
		return true;
	default:
		return false;
	}
}

float FDASettlementNews::HalfLifeFor(EDANewsKind Kind, const FDANewsRules& Rules)
{
	if (Kind == EDANewsKind::PriceRise || Kind == EDANewsKind::PriceFall)
	{
		return FMath::Max(0.1f, Rules.MarketHalfLifeSimHours);
	}
	return FMath::Max(0.1f, IsGrave(Kind) ? Rules.GraveHalfLifeSimHours : Rules.HalfLifeSimHours);
}

namespace DANewsNetworkPrivate
{
	/** True when A should be dropped before B. */
	bool LessWorth(const FDANewsReport& A, const FDANewsReport& B)
	{
		if (A.Relevance != B.Relevance)
		{
			return A.Relevance < B.Relevance;
		}
		if (A.ArrivedSimTime != B.ArrivedSimTime)
		{
			return A.ArrivedSimTime < B.ArrivedSimTime;
		}
		return A.EventId < B.EventId;
	}
}

EDANewsAddResult FDASettlementNews::Add(const FDANewsReport& Report, const FDANewsRules& Rules)
{
	using namespace DANewsNetworkPrivate;
	if (Report.EventId <= 0 || Report.Kind == EDANewsKind::None)
	{
		return EDANewsAddResult::Ignored;
	}
	for (FDANewsReport& Known : Reports)
	{
		if (!Known.IsSameStory(Report))
		{
			continue;
		}
		const float Relevance = FMath::Min(1.f, FMath::Max(Known.Relevance, Report.Relevance) + Rules.RepeatReinforce);
		if (Report.Fidelity > Known.Fidelity)
		{
			// A better account arrived: its details win, but the story stays as old as it already was here.
			const double FirstArrived = Known.ArrivedSimTime;
			Known = Report;
			Known.ArrivedSimTime = FMath::Min(FirstArrived, Report.ArrivedSimTime);
		}
		Known.Relevance = Relevance;
		Known.Region = Region.IsNone() ? Report.Region : Region;
		return EDANewsAddResult::Reinforced;
	}

	FDANewsReport Copy = Report;
	if (!Region.IsNone())
	{
		Copy.Region = Region;
	}
	const int32 Capacity = FMath::Max(1, Rules.ReportsPerSettlement);
	if (Reports.Num() < Capacity)
	{
		Reports.Add(MoveTemp(Copy));
		return EDANewsAddResult::Added;
	}
	int32 Worst = 0;
	for (int32 Index = 1; Index < Reports.Num(); ++Index)
	{
		if (LessWorth(Reports[Index], Reports[Worst]))
		{
			Worst = Index;
		}
	}
	if (!LessWorth(Reports[Worst], Copy))
	{
		return EDANewsAddResult::Ignored;
	}
	Reports[Worst] = MoveTemp(Copy);
	return EDANewsAddResult::AddedByEviction;
}

int32 FDASettlementNews::Fade(const FDANewsRules& Rules, double DtSimSeconds)
{
	if (DtSimSeconds <= 0.0)
	{
		return 0;
	}
	const int32 Before = Reports.Num();
	for (FDANewsReport& Report : Reports)
	{
		const double HalfLifeSeconds = static_cast<double>(HalfLifeFor(Report.Kind, Rules)) * 3600.0;
		Report.Relevance = static_cast<float>(Report.Relevance * FMath::Pow(0.5, DtSimSeconds / HalfLifeSeconds));
	}
	Reports.RemoveAll([&Rules](const FDANewsReport& Report) { return Report.Relevance < Rules.ForgetBelowRelevance; });
	return Before - Reports.Num();
}

void FDASettlementNews::GetSorted(TArray<const FDANewsReport*>& Out) const
{
	Out.Reset(Reports.Num());
	for (const FDANewsReport& Report : Reports)
	{
		Out.Add(&Report);
	}
	Out.Sort([](const FDANewsReport& A, const FDANewsReport& B)
	{
		if (A.Relevance != B.Relevance)
		{
			return A.Relevance > B.Relevance;
		}
		if (A.ArrivedSimTime != B.ArrivedSimTime)
		{
			return A.ArrivedSimTime > B.ArrivedSimTime;
		}
		if (A.EventId != B.EventId)
		{
			return A.EventId < B.EventId;
		}
		return A.GetVersionKey() < B.GetVersionKey();
	});
}

int32 FDASettlementNews::CountVersions(int64 EventId) const
{
	int32 Count = 0;
	for (const FDANewsReport& Report : Reports)
	{
		Count += Report.EventId == EventId ? 1 : 0;
	}
	return Count;
}

const FDANewsReport* FDASettlementNews::FindBest(int64 EventId) const
{
	const FDANewsReport* Best = nullptr;
	for (const FDANewsReport& Report : Reports)
	{
		if (Report.EventId == EventId && (!Best || Report.Fidelity > Best->Fidelity))
		{
			Best = &Report;
		}
	}
	return Best;
}

float FDASettlementNews::GetThreat() const
{
	float Threat = 0.f;
	for (const FDANewsReport& Report : Reports)
	{
		float Weight = 0.f;
		switch (Report.Kind)
		{
		case EDANewsKind::Killing: Weight = 1.f; break;
		case EDANewsKind::Assault: Weight = 0.5f; break;
		case EDANewsKind::Robbery: Weight = 0.4f; break;
		case EDANewsKind::Sighting: Weight = 0.3f; break;
		case EDANewsKind::WarMustered: Weight = 0.8f; break;
		case EDANewsKind::BattleWon: Weight = 0.6f; break;
		case EDANewsKind::PlayerFell: Weight = 0.5f; break;
		default: break;
		}
		// People fear what they believe, true or not; nearer news (more faithful) weighs more.
		Threat += Weight * Report.Relevance * (0.5f + 0.5f * Report.Fidelity);
	}
	return Threat;
}

// ---- FDANewsNetwork ----

void FDANewsNetwork::SetAnchor(FName Region, const FVector& Location)
{
	if (!Region.IsNone())
	{
		Anchors.Add(Region, Location);
	}
}

FDASettlementNews& FDANewsNetwork::FindOrAddStore(FName Region)
{
	FDASettlementNews& Store = Stores.FindOrAdd(Region);
	Store.Region = Region;
	return Store;
}

double FDANewsNetwork::SpeedFor(EDANewsChannel Channel, const FDANewsRules& Rules)
{
	switch (Channel)
	{
	case EDANewsChannel::WordOfMouth:
	case EDANewsChannel::Witness:
		return FMath::Max(1.f, Rules.WordOfMouthCmPerSimHour);
	case EDANewsChannel::Caravan:
		return FMath::Max(1.f, Rules.CaravanCmPerSimHour);
	case EDANewsChannel::Herald:
		return FMath::Max(1.f, Rules.HeraldCmPerSimHour);
	default:
		return 0.0;
	}
}

EDANewsKind FDANewsNetwork::TurnedKind(EDANewsKind Kind)
{
	switch (Kind)
	{
	case EDANewsKind::Assault: return EDANewsKind::Killing;
	case EDANewsKind::Robbery: return EDANewsKind::Assault;
	case EDANewsKind::Death: return EDANewsKind::Killing;
	case EDANewsKind::PriceRise: return EDANewsKind::PriceFall;
	case EDANewsKind::PriceFall: return EDANewsKind::PriceRise;
	case EDANewsKind::BeastSlain: return EDANewsKind::Sighting;
	default: return Kind;
	}
}

FDANewsReport FDANewsNetwork::MakeCopy(const FDANewsReport& Source, FName Destination, double DistanceCm, double ArriveSimTime,
	const FDANewsRules& Rules, FDASimRandom& Random)
{
	FDANewsReport Copy = Source;
	Copy.Region = Destination;
	Copy.ArrivedSimTime = ArriveSimTime;
	Copy.Hops = Source.Hops + 1;
	if (Copy.Channel == EDANewsChannel::Witness)
	{
		Copy.Channel = EDANewsChannel::WordOfMouth;
	}

	const double Km = FMath::Max(0.0, DistanceCm) / 100000.0;
	const double LossPerKm = Rules.FidelityLossPerKm * (Copy.Channel == EDANewsChannel::Herald ? 0.25 : 1.0);
	Copy.Fidelity = static_cast<float>(FMath::Clamp(Source.Fidelity * FMath::Max(0.0, 1.0 - LossPerKm * Km), 0.0, 1.0));
	// Further news is talked about less here, but never below a floor: a war two valleys over still matters.
	Copy.Relevance = FMath::Clamp(Source.Relevance * (0.5f + 0.5f * Copy.Fidelity), 0.f, 1.f);

	// Every roll is made, used or not, so one rule's outcome never shifts another's.
	const double ActorRoll = Random.Unit();
	const double PlaceRoll = Random.Unit();
	const double GrowRoll = Random.Range(-0.3, 1.0);
	const double TurnRoll = Random.Unit();

	const double Doubt = 1.0 - Copy.Fidelity;
	if (Copy.bKnowsActor && Copy.Fidelity < Rules.ForgetActorBelowFidelity && ActorRoll < Doubt)
	{
		Copy.bKnowsActor = false;
		Copy.Actor = FDAPersonRef();
		Copy.ActorLabel.Reset();
	}
	if (Copy.bKnowsPlace && Copy.Fidelity < Rules.ForgetPlaceBelowFidelity && PlaceRoll < Doubt)
	{
		Copy.bKnowsPlace = false;
	}

	const bool bPrice = Copy.Kind == EDANewsKind::PriceRise || Copy.Kind == EDANewsKind::PriceFall;
	if (!bPrice)
	{
		Copy.Magnitude = FMath::Max(0.f, static_cast<float>(Copy.Magnitude * (1.0 + GrowRoll * Rules.ExaggerationPer10Km * (Km / 10.0))));
	}

	if (TurnRoll < Rules.TurnStoryChance * Doubt)
	{
		if (Copy.Kind == EDANewsKind::BattleWon && !Copy.Subject2.IsNone())
		{
			Swap(Copy.Subject, Copy.Subject2);
			Copy.bTrue = false;
		}
		else if (const EDANewsKind Turned = TurnedKind(Copy.Kind); Turned != Copy.Kind)
		{
			Copy.Kind = Turned;
			if (bPrice)
			{
				Copy.Magnitude = Copy.Magnitude > 0.f ? 1.f / Copy.Magnitude : 1.f;
			}
			Copy.bTrue = false;
		}
	}
	return Copy;
}

int64 FDANewsNetwork::PostLocal(const FDANewsReport& Report, double NowSimSeconds, const FDANewsRules& Rules)
{
	const FName Region = Report.Region.IsNone() ? Report.OriginRegion : Report.Region;
	if (Report.Kind == EDANewsKind::None || Region.IsNone())
	{
		return 0;
	}
	FDANewsReport Copy = Report;
	Copy.EventId = Report.EventId > 0 ? Report.EventId : NextEventId++;
	NextEventId = FMath::Max(NextEventId, Copy.EventId + 1);
	Copy.Region = Region;
	if (Copy.OriginRegion.IsNone())
	{
		Copy.OriginRegion = Region;
	}
	if (Copy.SimTime <= 0.0)
	{
		Copy.SimTime = NowSimSeconds;
	}
	Copy.ArrivedSimTime = NowSimSeconds;
	Copy.Fidelity = FMath::Clamp(Copy.Fidelity, 0.f, 1.f);
	Copy.Relevance = FMath::Clamp(Copy.Relevance, 0.f, 1.f);
	FindOrAddStore(Region).Add(Copy, Rules);
	return Copy.EventId;
}

int64 FDANewsNetwork::Post(const FDANewsReport& Report, double NowSimSeconds, const FDANewsRules& Rules)
{
	if (Report.Kind == EDANewsKind::None || Report.OriginRegion.IsNone())
	{
		return 0;
	}
	FDANewsReport Origin = Report;
	Origin.EventId = 0;
	Origin.Region = Report.OriginRegion;
	Origin.Hops = 0;
	const int64 EventId = PostLocal(Origin, NowSimSeconds, Rules);
	if (EventId == 0)
	{
		return 0;
	}
	Origin.EventId = EventId;
	if (Origin.SimTime <= 0.0)
	{
		Origin.SimTime = NowSimSeconds;
	}

	const double Speed = SpeedFor(Origin.Channel, Rules);
	const FVector* From = Anchors.Find(Origin.OriginRegion);
	if (Speed <= 0.0 || !From || Origin.Fidelity < Rules.MinFidelityToSpread)
	{
		return EventId;
	}

	// Destinations in name order, so scheduling never depends on map layout.
	TArray<FName> Destinations;
	Anchors.GetKeys(Destinations);
	Destinations.Sort(FNameLexicalLess());
	const double MaxSpread = FMath::Max(0.f, Rules.MaxSpreadCm);
	for (const FName Destination : Destinations)
	{
		if (Destination == Origin.OriginRegion)
		{
			continue;
		}
		const double Distance = FVector::Dist(*From, Anchors[Destination]);
		if (Distance > MaxSpread)
		{
			continue;
		}
		FDASimRandom Random(FDASimRandom::Seed(static_cast<uint64>(Rules.Seed), static_cast<uint64>(EventId), GetTypeHash(Destination.ToString())));
		const double Arrive = NowSimSeconds + Distance / Speed * 3600.0;
		FDANewsReport Copy = MakeCopy(Origin, Destination, Distance, Arrive, Rules, Random);
		if (Copy.Fidelity <= 0.f)
		{
			continue;
		}
		FDANewsDelivery Delivery;
		Delivery.ArriveSimTime = Arrive;
		Delivery.Report = MoveTemp(Copy);
		Schedule(MoveTemp(Delivery), Rules);
	}
	return EventId;
}

void FDANewsNetwork::Schedule(FDANewsDelivery&& Delivery, const FDANewsRules& Rules)
{
	Delivery.Sequence = NextSequence++;
	// Sequence only grows, so the new delivery goes after every one due at or before the same time.
	int32 Insert = Pending.Num();
	while (Insert > 0 && Pending[Insert - 1].ArriveSimTime > Delivery.ArriveSimTime)
	{
		--Insert;
	}
	Pending.Insert(MoveTemp(Delivery), Insert);
	const int32 Max = FMath::Max(0, Rules.MaxPendingDeliveries);
	if (Pending.Num() > Max)
	{
		// Over budget: the news posted longest ago gives way (lowest sequence), whenever it was due.
		int32 Oldest = 0;
		for (int32 Index = 1; Index < Pending.Num(); ++Index)
		{
			if (Pending[Index].Sequence < Pending[Oldest].Sequence)
			{
				Oldest = Index;
			}
		}
		Pending.RemoveAt(Oldest);
	}
}

int32 FDANewsNetwork::Advance(double NowSimSeconds, const FDANewsRules& Rules)
{
	return Advance(NowSimSeconds, Rules, [](const FDANewsReport&) {});
}

int32 FDANewsNetwork::Advance(double NowSimSeconds, const FDANewsRules& Rules, TFunctionRef<void(const FDANewsReport&)> OnArrived)
{
	int32 Due = 0;
	while (Due < Pending.Num() && Pending[Due].ArriveSimTime <= NowSimSeconds)
	{
		++Due;
	}
	if (Due == 0)
	{
		return 0;
	}
	TArray<FDANewsDelivery> Arriving;
	Arriving.Append(Pending.GetData(), Due);
	Pending.RemoveAt(0, Due);
	int32 Arrived = 0;
	for (const FDANewsDelivery& Delivery : Arriving)
	{
		FDASettlementNews& Store = FindOrAddStore(Delivery.Report.Region);
		const EDANewsAddResult Result = Store.Add(Delivery.Report, Rules);
		if (Result != EDANewsAddResult::Ignored)
		{
			++Arrived;
			if (const FDANewsReport* Kept = Store.Reports.FindByPredicate([&Delivery](const FDANewsReport& R) { return R.IsSameStory(Delivery.Report); }))
			{
				OnArrived(*Kept);
			}
		}
	}
	return Arrived;
}

int32 FDANewsNetwork::Fade(const FDANewsRules& Rules, double DtSimSeconds)
{
	int32 Forgotten = 0;
	for (TPair<FName, FDASettlementNews>& Pair : Stores)
	{
		Forgotten += Pair.Value.Fade(Rules, DtSimSeconds);
	}
	return Forgotten;
}

void FDANewsNetwork::Restore(TMap<FName, FDASettlementNews>&& InStores, TArray<FDANewsDelivery>&& InPending, int64 InNextEventId, int64 InNextSequence)
{
	Stores = MoveTemp(InStores);
	Pending = MoveTemp(InPending);
	Pending.Sort([](const FDANewsDelivery& A, const FDANewsDelivery& B)
	{
		return A.ArriveSimTime != B.ArriveSimTime ? A.ArriveSimTime < B.ArriveSimTime : A.Sequence < B.Sequence;
	});
	NextEventId = FMath::Max<int64>(1, InNextEventId);
	NextSequence = FMath::Max<int64>(1, InNextSequence);
	for (const TPair<FName, FDASettlementNews>& Pair : Stores)
	{
		for (const FDANewsReport& Report : Pair.Value.Reports)
		{
			NextEventId = FMath::Max(NextEventId, Report.EventId + 1);
		}
	}
	for (const FDANewsDelivery& Delivery : Pending)
	{
		NextEventId = FMath::Max(NextEventId, Delivery.Report.EventId + 1);
		NextSequence = FMath::Max(NextSequence, Delivery.Sequence + 1);
	}
}
