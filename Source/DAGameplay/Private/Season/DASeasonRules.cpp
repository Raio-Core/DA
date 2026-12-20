// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Season/DASeasonRules.h"

namespace DASeasonRulesPrivate
{
	/** NaN and negatives give 0, so a bad number can only switch something off, never blow it up. */
	float NonNegative(float Value)
	{
		return Value > 0.f ? Value : 0.f;
	}

	bool IsUsable(float Value)
	{
		return Value >= 0.f && FMath::IsFinite(Value);
	}
}

// ---- FDASeasonLootModifiers ----

bool FDASeasonLootModifiers::IsNeutral() const
{
	return PartialInventoryDropShareMultiplier == 1.f && PartialEquipmentDropShareMultiplier == 1.f
		&& ExclusiveLootSecondsMultiplier == 1.f && ContainerLifetimeMultiplier == 1.f;
}

void FDASeasonLootModifiers::Apply(EDAZoneRiskTier Tier, FDADeathDropRules& Rules) const
{
	using namespace DASeasonRulesPrivate;
	if (Tier == EDAZoneRiskTier::Safe)
	{
		return;
	}
	if (Tier == EDAZoneRiskTier::Partial)
	{
		Rules.InventoryDropShare = FMath::Clamp(NonNegative(Rules.InventoryDropShare) * NonNegative(PartialInventoryDropShareMultiplier), 0.f, 1.f);
		Rules.EquipmentDropShare = FMath::Clamp(NonNegative(Rules.EquipmentDropShare) * NonNegative(PartialEquipmentDropShareMultiplier), 0.f, 1.f);
	}
	Rules.ExclusiveLootSeconds = NonNegative(Rules.ExclusiveLootSeconds) * NonNegative(ExclusiveLootSecondsMultiplier);
	Rules.ContainerLifetimeSeconds = FMath::Max(MinContainerLifetimeSeconds,
		NonNegative(Rules.ContainerLifetimeSeconds) * NonNegative(ContainerLifetimeMultiplier));
}

bool FDASeasonLootModifiers::Validate(FString& OutError) const
{
	using namespace DASeasonRulesPrivate;
	if (!IsUsable(PartialInventoryDropShareMultiplier) || !IsUsable(PartialEquipmentDropShareMultiplier)
		|| !IsUsable(ExclusiveLootSecondsMultiplier) || !IsUsable(ContainerLifetimeMultiplier))
	{
		OutError = TEXT("Loot multipliers must be 0 or more.");
		return false;
	}
	return true;
}

// ---- FDASeasonDamageModifiers ----

bool FDASeasonDamageModifiers::IsNeutral() const
{
	return SafePvPDamageMultiplier == 1.f && PartialPvPDamageMultiplier == 1.f && FullPvPDamageMultiplier == 1.f;
}

float FDASeasonDamageModifiers::GetPvPMultiplier(EDAZoneRiskTier Tier) const
{
	float Value = 1.f;
	switch (Tier)
	{
	case EDAZoneRiskTier::Safe:    Value = SafePvPDamageMultiplier; break;
	case EDAZoneRiskTier::Full:    Value = FullPvPDamageMultiplier; break;
	case EDAZoneRiskTier::Partial:
	default:                       Value = PartialPvPDamageMultiplier; break;
	}
	// A broken number must not one-shot anyone or make players unkillable by accident: NaN means "no change".
	if (!FMath::IsFinite(Value))
	{
		return 1.f;
	}
	return FMath::Clamp(Value, 0.f, MaxPvPDamageMultiplier);
}

bool FDASeasonDamageModifiers::Validate(FString& OutError) const
{
	for (const float Value : { SafePvPDamageMultiplier, PartialPvPDamageMultiplier, FullPvPDamageMultiplier })
	{
		if (!DASeasonRulesPrivate::IsUsable(Value) || Value > MaxPvPDamageMultiplier)
		{
			OutError = FString::Printf(TEXT("PvP damage multipliers must be between 0 and %.0f."), MaxPvPDamageMultiplier);
			return false;
		}
	}
	return true;
}

// ---- FDASeasonSchedule ----

int32 FDASeasonSchedule::FindActive(TConstArrayView<FDASeasonWindow> Windows, int64 NowUnix)
{
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Index < Windows.Num(); ++Index)
	{
		const FDASeasonWindow& Window = Windows[Index];
		if (Window.SeasonId.IsNone() || !Window.Contains(NowUnix))
		{
			continue;
		}
		if (Best == INDEX_NONE || Window.StartUnix > Windows[Best].StartUnix)
		{
			Best = Index;
		}
	}
	return Best;
}

int32 FDASeasonSchedule::FindNext(TConstArrayView<FDASeasonWindow> Windows, int64 NowUnix)
{
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Index < Windows.Num(); ++Index)
	{
		const FDASeasonWindow& Window = Windows[Index];
		if (Window.SeasonId.IsNone() || Window.StartUnix <= NowUnix || Window.EndUnix <= Window.StartUnix)
		{
			continue;
		}
		if (Best == INDEX_NONE || Window.StartUnix < Windows[Best].StartUnix)
		{
			Best = Index;
		}
	}
	return Best;
}

int32 FDASeasonSchedule::FindById(TConstArrayView<FDASeasonWindow> Windows, FName SeasonId)
{
	if (SeasonId.IsNone())
	{
		return INDEX_NONE;
	}
	for (int32 Index = 0; Index < Windows.Num(); ++Index)
	{
		if (Windows[Index].SeasonId == SeasonId)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

FDASeasonResolution FDASeasonSchedule::Resolve(TConstArrayView<FDASeasonWindow> Windows, int64 NowUnix, FName ForcedSeasonId)
{
	FDASeasonResolution Result;
	const int32 Forced = FindById(Windows, ForcedSeasonId);
	if (Forced != INDEX_NONE)
	{
		Result.ActiveIndex = Forced;
		Result.bForced = true;
	}
	else
	{
		Result.ActiveIndex = FindActive(Windows, NowUnix);
	}
	Result.NextIndex = FindNext(Windows, NowUnix);
	return Result;
}

bool FDASeasonSchedule::Validate(TConstArrayView<FDASeasonWindow> Windows, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	for (int32 Index = 0; Index < Windows.Num(); ++Index)
	{
		const FDASeasonWindow& Window = Windows[Index];
		if (Window.SeasonId.IsNone())
		{
			OutErrors.Add(FString::Printf(TEXT("Season %d has no ID."), Index));
			continue;
		}
		if (Window.EndUnix <= Window.StartUnix)
		{
			OutErrors.Add(FString::Printf(TEXT("Season %s ends at or before it starts."), *Window.SeasonId.ToString()));
		}
		for (int32 Other = Index + 1; Other < Windows.Num(); ++Other)
		{
			const FDASeasonWindow& OtherWindow = Windows[Other];
			if (OtherWindow.SeasonId.IsNone())
			{
				continue;
			}
			if (OtherWindow.SeasonId == Window.SeasonId)
			{
				OutErrors.Add(FString::Printf(TEXT("Season ID %s is used twice."), *Window.SeasonId.ToString()));
			}
			const bool bBothValid = Window.EndUnix > Window.StartUnix && OtherWindow.EndUnix > OtherWindow.StartUnix;
			if (bBothValid && Window.StartUnix < OtherWindow.EndUnix && OtherWindow.StartUnix < Window.EndUnix)
			{
				OutErrors.Add(FString::Printf(TEXT("Seasons %s and %s overlap."), *Window.SeasonId.ToString(), *OtherWindow.SeasonId.ToString()));
			}
		}
	}
	return OutErrors.Num() == ErrorsBefore;
}
