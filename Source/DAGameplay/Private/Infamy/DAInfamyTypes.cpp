// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAInfamyTypes.h"
#include "GameFramework/PlayerState.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "DAInfamy"

// ---- FDAPlayerKey ----

FDAPlayerKey FDAPlayerKey::FromPlayerState(const APlayerState* PlayerState, bool* bOutIsStable)
{
	if (bOutIsStable)
	{
		*bOutIsStable = false;
	}
	if (!PlayerState)
	{
		return FDAPlayerKey();
	}
	const FUniqueNetIdRepl& NetId = PlayerState->GetUniqueId();
	if (NetId.IsValid())
	{
		if (bOutIsStable)
		{
			*bOutIsStable = true;
		}
		return FDAPlayerKey(NetId.ToString());
	}
	return FDAPlayerKey(FString::Printf(TEXT("Session:%d"), PlayerState->GetPlayerId()));
}

// ---- FDAInfamyRules ----

FDAInfamyRules::FDAInfamyRules()
	: SafeZone(2.f, 60.f)
	, PartialZone(1.f, 0.f)
	, FullZone(0.f, 0.f)
{
	// IDs predate the display names (see ADASettlement::FactionId).
	FactionRedemption.Add(TEXT("Faction_EmberCrown"), EDARedemptionPath::Fine);
	FactionRedemption.Add(TEXT("Faction_Wyrdkin"), EDARedemptionPath::BloodPrice);
	FactionRedemption.Add(TEXT("Faction_GreyCloister"), EDARedemptionPath::Penance);
	LockoutFactions.Add(TEXT("Faction_EmberCrown"));
}

const FDAInfamyZoneRules& FDAInfamyRules::GetZoneRules(EDAZoneRiskTier Tier) const
{
	switch (Tier)
	{
	case EDAZoneRiskTier::Safe: return SafeZone;
	case EDAZoneRiskTier::Full: return FullZone;
	case EDAZoneRiskTier::Partial:
	default: return PartialZone;
	}
}

float FDAInfamyRules::GetThreshold(EDAInfamyTier Tier) const
{
	switch (Tier)
	{
	case EDAInfamyTier::Wanted: return WantedThreshold;
	case EDAInfamyTier::Notorious: return NotoriousThreshold;
	case EDAInfamyTier::Infamous: return InfamousThreshold;
	case EDAInfamyTier::Clean:
	default: return 0.f;
	}
}

EDAInfamyTier FDAInfamyRules::GetTierFor(float Infamy) const
{
	if (!FMath::IsFinite(Infamy))
	{
		return EDAInfamyTier::Clean;
	}
	if (Infamy >= InfamousThreshold)
	{
		return EDAInfamyTier::Infamous;
	}
	if (Infamy >= NotoriousThreshold)
	{
		return EDAInfamyTier::Notorious;
	}
	if (Infamy >= WantedThreshold)
	{
		return EDAInfamyTier::Wanted;
	}
	return EDAInfamyTier::Clean;
}

int64 FDAInfamyRules::GetSystemBountyReward(EDAInfamyTier Tier) const
{
	switch (Tier)
	{
	case EDAInfamyTier::Wanted: return FMath::Max<int64>(0, WantedBountyReward);
	case EDAInfamyTier::Notorious: return FMath::Max<int64>(0, NotoriousBountyReward);
	case EDAInfamyTier::Infamous: return FMath::Max<int64>(0, InfamousBountyReward);
	case EDAInfamyTier::Clean:
	default: return 0;
	}
}

bool FDAInfamyRules::Validate(FString& OutError) const
{
	if (!(WantedThreshold > 0.f && WantedThreshold < NotoriousThreshold && NotoriousThreshold < InfamousThreshold))
	{
		OutError = TEXT("Tier thresholds must be above 0 and rise: Wanted < Notorious < Infamous.");
		return false;
	}
	if (InfamousThreshold > MaxInfamy)
	{
		OutError = TEXT("InfamousThreshold is above MaxInfamy, so nobody can reach Infamous.");
		return false;
	}
	if (BountyClearInfamy >= WantedThreshold)
	{
		OutError = TEXT("BountyClearInfamy must be below WantedThreshold, or automatic bounties are withdrawn as soon as they are posted.");
		return false;
	}
	if (FullRelativeGap < MinRelativeGap)
	{
		OutError = TEXT("FullRelativeGap must be at least MinRelativeGap.");
		return false;
	}
	if (!FMath::IsFinite(AggressionExpirySeconds) || AggressionExpirySeconds < 0.f)
	{
		OutError = TEXT("AggressionExpirySeconds must be 0 (self-defence off) or more.");
		return false;
	}
	if (BelieversToReport < 1 || MaxPendingCrimes < 1)
	{
		OutError = TEXT("BelieversToReport and MaxPendingCrimes must be at least 1.");
		return false;
	}
	if (!FMath::IsFinite(UnreportedCrimeExpirySeconds) || UnreportedCrimeExpirySeconds < 0.f)
	{
		OutError = TEXT("UnreportedCrimeExpirySeconds must be 0 (never) or more.");
		return false;
	}
	if (!PowerRating.Validate(OutError))
	{
		return false;
	}
	if (!Justice.Validate(OutError))
	{
		return false;
	}
	return true;
}

// ---- FDAPvPSeasonModifiers ----

float FDAPvPSeasonModifiers::GetZoneGapMultiplier(EDAZoneRiskTier Tier) const
{
	switch (Tier)
	{
	case EDAZoneRiskTier::Safe: return SafeZoneGapMultiplier;
	case EDAZoneRiskTier::Full: return FullZoneGapMultiplier;
	case EDAZoneRiskTier::Partial:
	default: return PartialZoneGapMultiplier;
	}
}

float FDAPvPSeasonModifiers::GetZoneFlatBonus(EDAZoneRiskTier Tier) const
{
	switch (Tier)
	{
	case EDAZoneRiskTier::Safe: return SafeZoneFlatBonus;
	case EDAZoneRiskTier::Full: return FullZoneFlatBonus;
	case EDAZoneRiskTier::Partial:
	default: return PartialZoneFlatBonus;
	}
}

// ---- FDAInfamyRecord ----

void FDAInfamyRecord::NoteVictim(const FDAPlayerKey& Victim)
{
	if (!Victim.IsValid())
	{
		return;
	}
	RecentVictims.Remove(Victim);
	RecentVictims.Add(Victim);
	while (RecentVictims.Num() > MaxRecentVictims)
	{
		RecentVictims.RemoveAt(0);
	}
}

float FDAInfamyRecord::GetInfamyInLand(FName Land) const
{
	const float* Share = InfamyByLand.Find(Land);
	return Share && FMath::IsFinite(*Share) ? FMath::Clamp(*Share, 0.f, FMath::Max(0.f, Infamy)) : 0.f;
}

void FDAInfamyRecord::ScaleLandsFrom(float OldInfamy)
{
	if (!FMath::IsFinite(Infamy) || Infamy <= 0.f || !FMath::IsFinite(OldInfamy) || OldInfamy <= 0.f)
	{
		InfamyByLand.Reset();
		WorstCrimeByLand.Reset();
		return;
	}
	if (Infamy >= OldInfamy)
	{
		return;
	}
	const float Ratio = Infamy / OldInfamy;
	for (auto It = InfamyByLand.CreateIterator(); It; ++It)
	{
		It.Value() *= Ratio;
		if (!FMath::IsFinite(It.Value()) || It.Value() <= UE_KINDA_SMALL_NUMBER)
		{
			It.RemoveCurrent();
		}
	}
	PruneCrimeKinds();
}

EDACrimeKind FDAInfamyRecord::GetWorstCrimeInLand(FName Land) const
{
	if (GetInfamyInLand(Land) <= 0.f)
	{
		return EDACrimeKind::Unknown;
	}
	const EDACrimeKind* Kind = WorstCrimeByLand.Find(Land);
	return Kind ? *Kind : EDACrimeKind::Unknown;
}

void FDAInfamyRecord::NoteCrimeInLand(FName Land, EDACrimeKind Kind, const FDAJusticeRules& Justice)
{
	EDACrimeKind* Existing = WorstCrimeByLand.Find(Land);
	if (!Existing)
	{
		WorstCrimeByLand.Add(Land, Kind);
		return;
	}
	*Existing = Justice.Worse(*Existing, Kind);
}

void FDAInfamyRecord::PruneCrimeKinds()
{
	for (auto It = WorstCrimeByLand.CreateIterator(); It; ++It)
	{
		if (!InfamyByLand.Contains(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
}

// ---- Assets ----

#if WITH_EDITOR
EDataValidationResult UDAInfamyRulesAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	FString Error;
	if (!Rules.Validate(Error))
	{
		Context.AddError(FText::FromString(Error));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
