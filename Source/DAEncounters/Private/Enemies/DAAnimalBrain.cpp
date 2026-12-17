// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAAnimalBrain.h"

FString FDAWildAnimalRules::Validate() const
{
	if (!bIsAnimal)
	{
		return FString();
	}
	if (ButcheryYield.Entries.IsEmpty())
	{
		return TEXT("An animal must yield something when butchered.");
	}
	for (const FDALootEntry& Entry : ButcheryYield.Entries)
	{
		if (Entry.Item.GetItemId().IsNone() || Entry.Item.Count < 1)
		{
			return TEXT("A butchery entry has no item or a zero count.");
		}
	}
	if (FleeDistance <= StartleRadius * 0.5f)
	{
		return TEXT("FleeDistance should be well beyond half the StartleRadius, or the animal stops inside it and bolts again.");
	}
	return FString();
}

FVector FDAAnimalBrain::PickGrazePoint(const FVector& Centre, float Radius, uint32 Roll)
{
	const double Angle = (static_cast<double>(Roll & 0xFFFFu) / 65536.0) * UE_DOUBLE_TWO_PI;
	// sqrt spreads points evenly over the disc instead of bunching them at the centre.
	const double Distance = Radius * FMath::Sqrt(static_cast<double>((Roll >> 16) & 0xFFFFu) / 65536.0);
	return Centre + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0);
}

FVector FDAAnimalBrain::PickFleePoint(const FVector& Self, const FVector& Threat, float FleeDistance, bool bHasHerd, const FVector& HerdCentre)
{
	FVector Away = (Self - Threat).GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = FVector::ForwardVector;
	}
	FVector Direction = Away;
	if (bHasHerd)
	{
		// Run with the herd, but never back towards the threat.
		const FVector ToHerd = (HerdCentre - Self).GetSafeNormal2D();
		const FVector Blended = (Away * 0.75 + ToHerd * 0.25).GetSafeNormal2D();
		if (!Blended.IsNearlyZero() && FVector::DotProduct(Blended, Away) > 0.0)
		{
			Direction = Blended;
		}
	}
	const double AlreadyAway = FVector::Dist2D(Self, Threat);
	const double Run = FMath::Max(static_cast<double>(FleeDistance) - AlreadyAway, FleeDistance * 0.25);
	return Self + Direction * Run;
}

FDAAnimalDecision FDAAnimalBrain::Think(const FDAWildAnimalRules& Rules, const FDAAnimalInput& Input)
{
	FDAAnimalDecision Decision;
	const double Now = Input.Now;
	const bool bHurtRecently = Now - Input.LastHurtTime < AngerSeconds;
	const bool bHerdAlarm = Now - Input.HerdAlarmTime < AlarmFreshSeconds;

	bool bWantsToFlee = false;
	switch (Rules.Temperament)
	{
	case EDAAnimalTemperament::Aggressive:
		Mood = EDAAnimalMood::Fighting;
		Decision.Mood = Mood;
		return Decision;

	case EDAAnimalTemperament::Defensive:
		if (bHurtRecently && Input.HealthFraction > Rules.FleeBelowHealth)
		{
			Mood = EDAAnimalMood::Fighting;
			Decision.Mood = Mood;
			return Decision;
		}
		bWantsToFlee = bHurtRecently;
		break;

	case EDAAnimalTemperament::Skittish:
		bWantsToFlee = Input.bThreatNear || bHerdAlarm || bHurtRecently;
		break;
	}

	// Keep running for the minimum time even once the threat is out of sight.
	const bool bStillRunning = Mood == EDAAnimalMood::Fleeing && Now - FleeingSince < Rules.MinFleeSeconds;
	if (bWantsToFlee || bStillRunning)
	{
		FVector From = FleeingFrom;
		if (Input.bThreatNear)
		{
			From = Input.Threat;
		}
		else if (bHerdAlarm)
		{
			From = Input.HerdThreat;
		}
		else if (Mood != EDAAnimalMood::Fleeing)
		{
			// Hurt by someone it cannot see: run for home.
			From = Input.Self - (Input.Home - Input.Self).GetSafeNormal2D() * 100.0;
		}

		const bool bStarted = Mood != EDAAnimalMood::Fleeing;
		if (bStarted)
		{
			FleeingSince = Now;
		}
		FleeingFrom = From;
		Mood = EDAAnimalMood::Fleeing;

		Decision.Mood = Mood;
		Decision.bMove = true;
		Decision.Destination = PickFleePoint(Input.Self, From, Rules.FleeDistance, Input.bHasHerd, Input.HerdCentre);
		// Only a fresh scare is passed on, so an alarm does not echo round the herd forever.
		Decision.bRaiseAlarm = bStarted && (Input.bThreatNear || bHurtRecently);
		Decision.AlarmThreat = From;
		return Decision;
	}

	// Grazing.
	if (Mood != EDAAnimalMood::Grazing)
	{
		Mood = EDAAnimalMood::Grazing;
		NextGrazeTime = Now;
	}
	Decision.Mood = Mood;
	if (Now >= NextGrazeTime)
	{
		FVector Centre = Input.bHasHerd ? Input.HerdCentre : Input.Home;
		// Strayed far after a chase: drift back home rather than settle wherever the flight ended.
		if (FVector::Dist2D(Input.Self, Input.Home) > Rules.GrazeRadius * 4.0 + Rules.FleeDistance)
		{
			Centre = Input.Home;
		}
		const double Jitter = 0.75 + 0.5 * (static_cast<double>(Input.Roll >> 24) / 255.0);
		NextGrazeTime = Now + Rules.GrazeStepSeconds * Jitter;
		Decision.bMove = true;
		Decision.Destination = PickGrazePoint(Centre, Rules.GrazeRadius, Input.Roll);
	}
	return Decision;
}
