// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DACausalEcology.h"
#include "World/DACausalEcologySubsystem.h"
#include "Engine/World.h"

void FDACausalEcologyLogic::RecordPreyHunted(FDARegionEcology& State, const float Amount)
{
	if (Amount <= 0.f)
	{
		return;
	}
	State.PreyPopulation = FMath::Clamp(State.PreyPopulation - Amount, 0.f, 2.0f);
}

void FDACausalEcologyLogic::RecordRootrotSpread(FDARegionEcology& State, const float Amount)
{
	if (Amount <= 0.f)
	{
		return;
	}
	const float EffectiveAmount = State.bSaltBarrierActive ? (Amount * 0.15f) : Amount;
	State.RootrotLoad = FMath::Clamp(State.RootrotLoad + EffectiveAmount, 0.f, 1.0f);
	if (State.RootrotLoad > 0.6f)
	{
		State.WellPurity = FMath::Clamp(State.WellPurity - (EffectiveAmount * 0.25f), 0.f, 1.0f);
	}
}

void FDACausalEcologyLogic::RecordRootrotBurned(FDARegionEcology& State, const float BurnAmount, const bool bCompleteBurn)
{
	if (BurnAmount <= 0.f)
	{
		return;
	}
	const float ActualBurn = FMath::Min(State.RootrotLoad, BurnAmount);
	State.RootrotLoad = FMath::Clamp(State.RootrotLoad - ActualBurn, 0.f, 1.0f);
	State.AshFertility = FMath::Clamp(State.AshFertility + (ActualBurn * 0.8f), 0.f, 1.0f);

	if (bCompleteBurn || State.RootrotLoad <= 0.01f)
	{
		State.PendingSuckerRebound = 0.f;
	}
	else
	{
		// Partial burns leave viable root crowns that sucker back over the next day.
		State.PendingSuckerRebound = FMath::Clamp(State.PendingSuckerRebound + (ActualBurn * 0.3f), 0.f, 0.5f);
	}
}

void FDACausalEcologyLogic::RecordWellFouled(FDARegionEcology& State, const float Severity)
{
	if (Severity <= 0.f)
	{
		return;
	}
	State.WellPurity = FMath::Clamp(State.WellPurity - Severity, 0.f, 1.0f);
}

void FDACausalEcologyLogic::RecordWellCleansed(FDARegionEcology& State, const float Amount)
{
	if (Amount <= 0.f)
	{
		return;
	}
	State.WellPurity = FMath::Clamp(State.WellPurity + Amount, 0.f, 1.0f);
}

void FDACausalEcologyLogic::StepDays(FDARegionEcology& State, const float DaysElapsed)
{
	if (DaysElapsed <= 0.f)
	{
		return;
	}

	// Natural prey recovery slows when water is fouled or Rootrot chokes grazing.
	const float HealthFactor = FMath::Clamp(State.WellPurity * (1.0f - State.RootrotLoad * 0.6f), 0.1f, 1.0f);
	if (State.PreyPopulation < 1.0f)
	{
		State.PreyPopulation = FMath::Min(1.0f, State.PreyPopulation + (0.08f * HealthFactor * DaysElapsed));
	}

	// Burned-ash fertility gradually returns to baseline as herbs consume nutrients.
	State.AshFertility = FMath::Max(0.f, State.AshFertility - (0.05f * DaysElapsed));

	// Partial-burn suckers regrow unless salt barriers hold them down.
	if (State.PendingSuckerRebound > 0.f)
	{
		const float Regrowth = FMath::Min(State.PendingSuckerRebound, 0.25f * DaysElapsed);
		State.PendingSuckerRebound = FMath::Max(0.f, State.PendingSuckerRebound - Regrowth);
		const float SaltFactor = State.bSaltBarrierActive ? 0.2f : 1.0f;
		State.RootrotLoad = FMath::Clamp(State.RootrotLoad + (Regrowth * SaltFactor), 0.f, 1.0f);
	}
}

float FDACausalEcologyLogic::ComputeWolfRaidRisk(const FDARegionEcology& State)
{
	// Below 0.50 prey, starving predators shift from wild game to livestock and travellers.
	const float Scarcity = FMath::Clamp((0.50f - State.PreyPopulation) / 0.50f, 0.f, 1.0f);
	return FMath::Clamp(Scarcity * (0.4f + 0.6f * State.PredatorPressure), 0.f, 1.0f);
}

float FDACausalEcologyLogic::ComputeHerbYieldMultiplier(const FDARegionEcology& State)
{
	return 1.0f + (FMath::Clamp(State.AshFertility, 0.f, 1.0f) * 0.75f);
}

float FDACausalEcologyLogic::ComputeMigrationPressure(const FDARegionEcology& State)
{
	const float WaterStress = FMath::Clamp((0.65f - State.WellPurity) / 0.65f, 0.f, 1.0f);
	const float BlightStress = FMath::Clamp((State.RootrotLoad - 0.50f) / 0.50f, 0.f, 1.0f);
	const float RaidStress = ComputeWolfRaidRisk(State) * 0.5f;
	return FMath::Clamp(FMath::Max3(WaterStress, BlightStress, RaidStress), 0.f, 1.0f);
}

UDACausalEcologySubsystem* UDACausalEcologySubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	return World ? World->GetSubsystem<UDACausalEcologySubsystem>() : nullptr;
}

bool UDACausalEcologySubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->GetNetMode() < NM_Client;
	}
	return false;
}

bool UDACausalEcologySubsystem::HasServerAuthority() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() < NM_Client;
}

FDARegionEcology& UDACausalEcologySubsystem::FindOrAddRegion(const FName RegionId)
{
	if (FDARegionEcology* Existing = Regions.Find(RegionId))
	{
		return *Existing;
	}
	FDARegionEcology& Created = Regions.Add(RegionId);
	Created.RegionId = RegionId;
	return Created;
}

void UDACausalEcologySubsystem::RecordPreyHunted(const FName RegionId, const float Amount)
{
	if (!HasServerAuthority() || RegionId.IsNone())
	{
		return;
	}
	FDARegionEcology& State = FindOrAddRegion(RegionId);
	FDACausalEcologyLogic::RecordPreyHunted(State, Amount);
	OnRegionEcologyChanged.Broadcast(RegionId, State);
}

void UDACausalEcologySubsystem::RecordRootrotSpread(const FName RegionId, const float Amount)
{
	if (!HasServerAuthority() || RegionId.IsNone())
	{
		return;
	}
	FDARegionEcology& State = FindOrAddRegion(RegionId);
	FDACausalEcologyLogic::RecordRootrotSpread(State, Amount);
	OnRegionEcologyChanged.Broadcast(RegionId, State);
}

void UDACausalEcologySubsystem::RecordRootrotBurned(const FName RegionId, const float BurnAmount, const bool bCompleteBurn)
{
	if (!HasServerAuthority() || RegionId.IsNone())
	{
		return;
	}
	FDARegionEcology& State = FindOrAddRegion(RegionId);
	FDACausalEcologyLogic::RecordRootrotBurned(State, BurnAmount, bCompleteBurn);
	OnRegionEcologyChanged.Broadcast(RegionId, State);
}

void UDACausalEcologySubsystem::RecordWellFouled(const FName RegionId, const float Severity)
{
	if (!HasServerAuthority() || RegionId.IsNone())
	{
		return;
	}
	FDARegionEcology& State = FindOrAddRegion(RegionId);
	FDACausalEcologyLogic::RecordWellFouled(State, Severity);
	OnRegionEcologyChanged.Broadcast(RegionId, State);
}

void UDACausalEcologySubsystem::RecordWellCleansed(const FName RegionId, const float Amount)
{
	if (!HasServerAuthority() || RegionId.IsNone())
	{
		return;
	}
	FDARegionEcology& State = FindOrAddRegion(RegionId);
	FDACausalEcologyLogic::RecordWellCleansed(State, Amount);
	OnRegionEcologyChanged.Broadcast(RegionId, State);
}

void UDACausalEcologySubsystem::SetSaltBarrierActive(const FName RegionId, const bool bActive)
{
	if (!HasServerAuthority() || RegionId.IsNone())
	{
		return;
	}
	FDARegionEcology& State = FindOrAddRegion(RegionId);
	State.bSaltBarrierActive = bActive;
	OnRegionEcologyChanged.Broadcast(RegionId, State);
}

void UDACausalEcologySubsystem::StepAllRegions(const float DaysElapsed)
{
	if (!HasServerAuthority() || DaysElapsed <= 0.f)
	{
		return;
	}
	for (TPair<FName, FDARegionEcology>& Pair : Regions)
	{
		FDACausalEcologyLogic::StepDays(Pair.Value, DaysElapsed);
		OnRegionEcologyChanged.Broadcast(Pair.Key, Pair.Value);
	}
}

FDARegionEcology UDACausalEcologySubsystem::GetRegionEcology(const FName RegionId) const
{
	if (const FDARegionEcology* Found = Regions.Find(RegionId))
	{
		return *Found;
	}
	FDARegionEcology DefaultState;
	DefaultState.RegionId = RegionId;
	return DefaultState;
}

float UDACausalEcologySubsystem::GetWolfRaidRisk(const FName RegionId) const
{
	return FDACausalEcologyLogic::ComputeWolfRaidRisk(GetRegionEcology(RegionId));
}

float UDACausalEcologySubsystem::GetHerbYieldMultiplier(const FName RegionId) const
{
	return FDACausalEcologyLogic::ComputeHerbYieldMultiplier(GetRegionEcology(RegionId));
}

float UDACausalEcologySubsystem::GetMigrationPressure(const FName RegionId) const
{
	return FDACausalEcologyLogic::ComputeMigrationPressure(GetRegionEcology(RegionId));
}
