// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Zones/DAZoneRiskTypes.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "DAZoneRisk"

// ---- FDADeathDropRules ----

int32 FDADeathDropRules::ShareToBasisPoints(float Share)
{
	// NaN fails both comparisons, so it lands on 0 with the negatives.
	if (!(Share > 0.f))
	{
		return 0;
	}
	if (Share >= 1.f)
	{
		return FullShareBasisPoints;
	}
	return FMath::Clamp(FMath::RoundToInt(Share * static_cast<float>(FullShareBasisPoints)), 0, FullShareBasisPoints);
}

int32 FDADeathDropRules::GetInventoryDropBasisPoints(EDAZoneRiskTier Tier) const
{
	switch (Tier)
	{
	case EDAZoneRiskTier::Partial: return ShareToBasisPoints(InventoryDropShare);
	case EDAZoneRiskTier::Full:    return FullShareBasisPoints;
	default:                       return 0;
	}
}

int32 FDADeathDropRules::GetEquipmentDropBasisPoints(EDAZoneRiskTier Tier) const
{
	switch (Tier)
	{
	case EDAZoneRiskTier::Partial: return ShareToBasisPoints(EquipmentDropShare);
	case EDAZoneRiskTier::Full:    return FullShareBasisPoints;
	default:                       return 0;
	}
}

FDADeathDropRules FDADeathDropRules::MakeDefault(EDAZoneRiskTier Tier)
{
	FDADeathDropRules Rules;
	switch (Tier)
	{
	case EDAZoneRiskTier::Partial:
		// Half the bag and a quarter of worn gear; the killer and victim get the first minute.
		Rules.InventoryDropShare = 0.5f;
		Rules.EquipmentDropShare = 0.25f;
		Rules.ExclusiveLootSeconds = 60.f;
		Rules.ContainerLifetimeSeconds = 600.f;
		break;
	case EDAZoneRiskTier::Full:
		Rules.InventoryDropShare = 1.f;
		Rules.EquipmentDropShare = 1.f;
		Rules.ExclusiveLootSeconds = 0.f;
		Rules.ContainerLifetimeSeconds = 600.f;
		break;
	default:
		break;
	}
	return Rules;
}

// ---- UDAZoneRiskProfile ----

#if WITH_EDITOR
EDataValidationResult UDAZoneRiskProfile::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}

	const bool bHasShares = Rules.InventoryDropShare > 0.f || Rules.EquipmentDropShare > 0.f;
	if (Tier == EDAZoneRiskTier::Safe && bHasShares)
	{
		Context.AddWarning(LOCTEXT("SafeShares", "Safe zones never drop anything; the drop shares on this profile are ignored."));
	}
	if (Tier == EDAZoneRiskTier::Full && (Rules.InventoryDropShare < 1.f || Rules.EquipmentDropShare < 1.f))
	{
		Context.AddWarning(LOCTEXT("FullShares", "Full-loot zones drop everything but Tether gear; the drop shares on this profile are ignored."));
	}
	if (Tier == EDAZoneRiskTier::Partial && !bHasShares)
	{
		Context.AddWarning(LOCTEXT("PartialNoShares", "This partial-loot profile drops nothing. Use a Safe profile if that is intended."));
	}
	if (DisplayName.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("NoName", "Give the profile a display name so players can be told which zone they are in."));
	}
	return Result;
}
#endif

// ---- FDAZoneResolver ----

int32 FDAZoneResolver::PickZone(TConstArrayView<FDAZoneCandidate> Candidates)
{
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		if (Best == INDEX_NONE)
		{
			Best = Index;
			continue;
		}
		const FDAZoneCandidate& Current = Candidates[Index];
		const FDAZoneCandidate& Winner = Candidates[Best];
		if (Current.Priority > Winner.Priority
			|| (Current.Priority == Winner.Priority && static_cast<uint8>(Current.Tier) > static_cast<uint8>(Winner.Tier)))
		{
			Best = Index;
		}
	}
	return Best;
}

#undef LOCTEXT_NAMESPACE
