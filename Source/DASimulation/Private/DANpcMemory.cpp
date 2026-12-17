// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcMemory.h"
#include "DASimRandom.h"

namespace DANpcMemoryPrivate
{
	constexpr double SecondsPerHour = 3600.0;

	/** The order memories are forgotten in: least salient, then oldest, then lowest FactId. Total, so it is deterministic. */
	bool IsWeaker(const FDANpcMemory& A, const FDANpcMemory& B)
	{
		if (A.Salience != B.Salience)
		{
			return A.Salience < B.Salience;
		}
		if (A.LearnedSimTime != B.LearnedSimTime)
		{
			return A.LearnedSimTime < B.LearnedSimTime;
		}
		return A.Fact.FactId < B.Fact.FactId;
	}

	int32 FindWeakest(const TArray<FDANpcMemory>& Memories)
	{
		int32 Weakest = INDEX_NONE;
		for (int32 Index = 0; Index < Memories.Num(); ++Index)
		{
			if (Weakest == INDEX_NONE || IsWeaker(Memories[Index], Memories[Weakest]))
			{
				Weakest = Index;
			}
		}
		return Weakest;
	}

	int32 TrimToCapacity(TArray<FDANpcMemory>& Memories, int32 Capacity)
	{
		int32 Removed = 0;
		while (Memories.Num() > FMath::Max(0, Capacity))
		{
			Memories.RemoveAt(FindWeakest(Memories));
			++Removed;
		}
		return Removed;
	}

	/** Copies details New knows and Existing doesn't. Returns true if anything changed. */
	bool FillMissingDetails(FDANpcMemory& Existing, const FDANpcMemory& New)
	{
		bool bChanged = false;
		if (!Existing.bKnowsActor && New.bKnowsActor)
		{
			Existing.bKnowsActor = true;
			Existing.Fact.Actor = New.Fact.Actor;
			bChanged = true;
		}
		if (!Existing.bKnowsTarget && New.bKnowsTarget)
		{
			Existing.bKnowsTarget = true;
			Existing.Fact.Target = New.Fact.Target;
			bChanged = true;
		}
		if (!Existing.bKnowsRegion && New.bKnowsRegion)
		{
			Existing.bKnowsRegion = true;
			Existing.Fact.Region = New.Fact.Region;
			bChanged = true;
		}
		if (!Existing.bKnowsLocation && New.bKnowsLocation)
		{
			Existing.bKnowsLocation = true;
			Existing.Fact.Location = New.Fact.Location;
			bChanged = true;
		}
		if (!Existing.bKnowsSeverity && New.bKnowsSeverity)
		{
			Existing.bKnowsSeverity = true;
			Existing.Fact.Severity = New.Fact.Severity;
			bChanged = true;
		}
		if (New.TimeUncertaintySeconds < Existing.TimeUncertaintySeconds)
		{
			Existing.TimeUncertaintySeconds = New.TimeUncertaintySeconds;
			Existing.Fact.SimTime = New.Fact.SimTime;
			bChanged = true;
		}
		return bChanged;
	}

	EDARememberResult Merge(FDANpcMemory& Existing, const FDANpcMemory& New, const FDANpcMemoryRules& Rules)
	{
		const bool bExistingFirstHand = Existing.IsFirstHand();
		const bool bNewFirstHand = New.IsFirstHand();

		if (bExistingFirstHand && !bNewFirstHand)
		{
			// Hearing your own story back is not news.
			return EDARememberResult::Ignored;
		}

		if (bNewFirstHand && !bExistingFirstHand)
		{
			// Seeing it yourself replaces whatever you'd heard.
			const float Salience = FMath::Max(Existing.Salience, New.Salience);
			Existing = New;
			Existing.Salience = Salience;
			return EDARememberResult::Updated;
		}

		if (bNewFirstHand && bExistingFirstHand)
		{
			// Two first-hand views (a relative who also saw it): keep every detail either one has.
			bool bChanged = FillMissingDetails(Existing, New);
			if (Existing.Source == EDAMemorySource::Family && New.Source != EDAMemorySource::Family)
			{
				Existing.Source = New.Source;
				bChanged = true;
			}
			Existing.Confidence = FMath::Max(Existing.Confidence, New.Confidence);
			Existing.Salience = FMath::Max(Existing.Salience, New.Salience);
			return bChanged ? EDARememberResult::Updated : EDARememberResult::Reinforced;
		}

		// Two rumours. Only a source at least as close to the event, and not the same teller, corroborates;
		// that stops a story going round a loop of NPCs from growing more believable each lap.
		const bool bCorroborates = New.Hops <= Existing.Hops && New.ToldBy != Existing.ToldBy;
		const float Stronger = FMath::Max(Existing.Confidence, New.Confidence);
		const float Weaker = FMath::Min(Existing.Confidence, New.Confidence);
		const float Confidence = bCorroborates
			? FMath::Min(Rules.MaxRumourConfidence, Stronger + Rules.CorroborationBonus * Weaker)
			: Stronger;
		const float Salience = bCorroborates
			? FMath::Min(1.f, FMath::Max(Existing.Salience, New.Salience) + Rules.RepeatReinforce)
			: FMath::Max(Existing.Salience, New.Salience);

		EDARememberResult Result = bCorroborates ? EDARememberResult::Reinforced : EDARememberResult::Ignored;
		if (New.Confidence > Existing.Confidence)
		{
			// The better-sourced telling wins; keep the listener's own retell timer.
			const double NextRetell = Existing.NextRetellSimTime;
			const double Learned = Existing.LearnedSimTime;
			Existing = New;
			Existing.NextRetellSimTime = NextRetell;
			Existing.LearnedSimTime = Learned;
			Result = EDARememberResult::Updated;
		}
		if (Existing.Confidence != Confidence || Existing.Salience != Salience)
		{
			Existing.Confidence = Confidence;
			Existing.Salience = Salience;
			if (Result == EDARememberResult::Ignored)
			{
				Result = EDARememberResult::Reinforced;
			}
		}
		return Result;
	}
}

EDARememberResult FDANpcMemoryBank::Remember(TArray<FDANpcMemory>& Memories, const FDANpcMemory& NewMemory, const FDANpcMemoryRules& Rules)
{
	using namespace DANpcMemoryPrivate;

	if (NewMemory.Fact.FactId <= 0 || Rules.Capacity <= 0)
	{
		return EDARememberResult::Ignored;
	}

	FDANpcMemory New = NewMemory;
	New.Salience = FMath::Clamp(New.Salience, 0.f, 1.f);
	New.Confidence = FMath::Clamp(New.Confidence, 0.f, New.IsFirstHand() ? 1.f : Rules.MaxRumourConfidence);

	for (FDANpcMemory& Existing : Memories)
	{
		if (Existing.Fact.FactId == New.Fact.FactId)
		{
			return Merge(Existing, New, Rules);
		}
	}

	if (New.Salience < Rules.ForgetBelowSalience)
	{
		return EDARememberResult::Ignored;
	}

	TrimToCapacity(Memories, Rules.Capacity); // in case Capacity was lowered in settings
	if (Memories.Num() < Rules.Capacity)
	{
		Memories.Add(New);
		return EDARememberResult::Added;
	}

	const int32 Weakest = FindWeakest(Memories);
	if (Weakest == INDEX_NONE || !IsWeaker(Memories[Weakest], New))
	{
		return EDARememberResult::Ignored;
	}
	Memories[Weakest] = New;
	return EDARememberResult::AddedByEviction;
}

double FDANpcMemoryBank::FadeFactor(const FDANpcMemory& Memory, const FDANpcMemoryRules& Rules, double DtSimSeconds)
{
	const double HalfLifeHours = Memory.IsFirstHand() ? Rules.FirstHandHalfLifeSimHours : Rules.RumourHalfLifeSimHours;
	if (HalfLifeHours <= 0.0 || !FMath::IsFinite(DtSimSeconds) || DtSimSeconds <= 0.0)
	{
		return 1.0; // 0 half-life means "never fades"
	}
	return FMath::Pow(0.5, DtSimSeconds / (HalfLifeHours * DANpcMemoryPrivate::SecondsPerHour));
}

int32 FDANpcMemoryBank::Fade(TArray<FDANpcMemory>& Memories, const FDANpcMemoryRules& Rules, double DtSimSeconds)
{
	// Two Pow calls per NPC, not one per memory: every first-hand memory fades by the same factor, and so does every rumour.
	FDANpcMemory Probe;
	Probe.Source = EDAMemorySource::Witnessed;
	const double FirstHandFactor = FadeFactor(Probe, Rules, DtSimSeconds);
	Probe.Source = EDAMemorySource::Rumour;
	const double RumourFactor = FadeFactor(Probe, Rules, DtSimSeconds);
	for (FDANpcMemory& Memory : Memories)
	{
		Memory.Salience = static_cast<float>(Memory.Salience * (Memory.IsFirstHand() ? FirstHandFactor : RumourFactor));
	}
	const int32 Before = Memories.Num();
	const float ForgetBelow = Rules.ForgetBelowSalience;
	Memories.RemoveAll([ForgetBelow](const FDANpcMemory& Memory) { return Memory.Salience < ForgetBelow; });
	const int32 Faded = Before - Memories.Num();
	return Faded + DANpcMemoryPrivate::TrimToCapacity(Memories, Rules.Capacity);
}

bool FDANpcMemoryBank::CanRetell(const FDANpcMemory& Memory, double NowSimSeconds, const FDANpcRumourRules& Rules)
{
	return Memory.Fact.FactId > 0
		&& Memory.Confidence >= Rules.MinConfidenceToRetell
		&& Memory.Salience >= Rules.MinSalienceToRetell
		&& NowSimSeconds >= Memory.NextRetellSimTime;
}

const FDANpcMemory* FDANpcMemoryBank::FindFact(const TArray<FDANpcMemory>& Memories, int64 FactId)
{
	for (const FDANpcMemory& Memory : Memories)
	{
		if (Memory.Fact.FactId == FactId)
		{
			return &Memory;
		}
	}
	return nullptr;
}

EDAFactKind FDANpcMemoryBank::EscalatedKind(EDAFactKind Kind)
{
	switch (Kind)
	{
	case EDAFactKind::Assaulted: return EDAFactKind::Killed;
	case EDAFactKind::Robbed:    return EDAFactKind::Assaulted;
	default:                     return Kind;
	}
}

FDANpcMemory FDANpcMemoryBank::Retell(const FDANpcMemory& Told, FDANpcId Teller, double NowSimSeconds, const FDANpcSocialRules& Rules, FDASimRandom& Random)
{
	using namespace DANpcMemoryPrivate;
	const FDANpcRumourRules& R = Rules.Rumour;

	FDANpcMemory Out = Told;
	Out.Source = EDAMemorySource::Rumour;
	Out.Hops = Told.Hops + 1;
	Out.ToldBy = Teller;
	Out.LearnedSimTime = NowSimSeconds;
	Out.NextRetellSimTime = NowSimSeconds + FMath::Max(0.f, R.RetellCooldownSimHours) * SecondsPerHour;
	Out.Confidence = FMath::Clamp(Told.Confidence * R.ConfidenceKeptPerHop, 0.f, Rules.Memory.MaxRumourConfidence);
	Out.Salience = FMath::Clamp(Told.Salience * R.SalienceKeptPerHop, 0.f, 1.f);

	// Every roll is made every time, in this order, so one detail's state never shifts another's roll.
	const bool bDropActor = Random.Chance(R.DropActorChance);
	const bool bDropTarget = Random.Chance(R.DropTargetChance);
	const bool bDropRegion = Random.Chance(R.DropRegionChance);
	const bool bDropLocation = Random.Chance(R.DropLocationChance);
	const bool bDropSeverity = Random.Chance(R.DropSeverityChance);
	const double JitterX = Random.Range(-1.0, 1.0);
	const double JitterY = Random.Range(-1.0, 1.0);
	const double TimeShift = Random.Range(-1.0, 1.0);
	const double Exaggerate = Random.Range(-0.5, 1.0);
	const bool bDistort = Random.Chance(R.DistortionChance);

	if (Out.bKnowsActor && bDropActor)
	{
		Out.bKnowsActor = false;
		Out.Fact.Actor = FDAPersonRef();
	}
	if (Out.bKnowsTarget && bDropTarget)
	{
		Out.bKnowsTarget = false;
		Out.Fact.Target = FDAPersonRef();
	}
	if (Out.bKnowsRegion && bDropRegion)
	{
		Out.bKnowsRegion = false;
		Out.Fact.Region = NAME_None;
	}
	if (Out.bKnowsLocation)
	{
		if (bDropLocation)
		{
			Out.bKnowsLocation = false;
			Out.Fact.Location = FVector::ZeroVector;
		}
		else
		{
			const double Blur = FMath::Max(0.f, R.LocationBlurPerHopCm);
			Out.Fact.Location.X += JitterX * Blur;
			Out.Fact.Location.Y += JitterY * Blur;
		}
	}

	const double TimeBlur = FMath::Max(0.f, R.TimeBlurPerHopSimHours) * SecondsPerHour;
	Out.Fact.SimTime = FMath::Clamp(Out.Fact.SimTime + TimeShift * TimeBlur, 0.0, FMath::Max(0.0, NowSimSeconds));
	Out.TimeUncertaintySeconds += TimeBlur;

	const float MaxSeverity = FMath::Max(0.f, R.MaxSeverity);
	if (Out.bKnowsSeverity)
	{
		if (bDropSeverity)
		{
			Out.bKnowsSeverity = false;
			Out.Fact.Severity = 0.f;
		}
		else
		{
			Out.Fact.Severity = FMath::Clamp(static_cast<float>(Out.Fact.Severity * (1.0 + Exaggerate * R.ExaggerationPerHop)), 0.f, MaxSeverity);
		}
	}

	if (bDistort)
	{
		const EDAFactKind Escalated = EscalatedKind(Out.Fact.Kind);
		if (Escalated != Out.Fact.Kind)
		{
			Out.Fact.Kind = Escalated;
			Out.bDistorted = true;
		}
		else if (Out.bKnowsSeverity)
		{
			Out.Fact.Severity = FMath::Clamp(Out.Fact.Severity * (1.f + 2.f * R.ExaggerationPerHop), 0.f, MaxSeverity);
			Out.bDistorted = true;
		}
	}
	return Out;
}
