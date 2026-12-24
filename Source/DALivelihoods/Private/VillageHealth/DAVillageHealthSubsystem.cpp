// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "VillageHealth/DAVillageHealthSubsystem.h"
#include "DALivelihoods.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulation.h"
#include "DANpcSimulationSubsystem.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Farming/DAFarmSubsystem.h"
#include "Settlements/DASettlement.h"
#include "TimerManager.h"
#include "VillageHealth/DAVillageHealth.h"
#include "VillageHealth/DAVillageHealthSettings.h"
#include "VillageHealth/DAVillageHealthState.h"

UDAVillageHealthSubsystem* UDAVillageHealthSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAVillageHealthSubsystem>() : nullptr;
}

bool UDAVillageHealthSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client && Super::ShouldCreateSubsystem(Outer);
}

void UDAVillageHealthSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDAVillageHealthSettings* Settings = GetDefault<UDAVillageHealthSettings>();
	if (!Settings->bEnabled)
	{
		return;
	}
	if (UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this))
	{
		Farms->OnFarmEvent.AddDynamic(this, &UDAVillageHealthSubsystem::HandleFarmEvent);
		bBoundFarms = true;
	}
	EnsureState();
	InWorld.GetTimerManager().SetTimer(PassTimer, this, &UDAVillageHealthSubsystem::RunPass, FMath::Max(1.f, Settings->PassSeconds), true, 1.f);
}

void UDAVillageHealthSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PassTimer);
	}
	if (bBoundFarms)
	{
		if (UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this))
		{
			Farms->OnFarmEvent.RemoveDynamic(this, &UDAVillageHealthSubsystem::HandleFarmEvent);
		}
		bBoundFarms = false;
	}
	Super::Deinitialize();
}

void UDAVillageHealthSubsystem::EnsureState()
{
	if (State.IsValid())
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	State = World->SpawnActor<ADAVillageHealthState>(ADAVillageHealthState::StaticClass(), FTransform::Identity, Params);
	if (!State.IsValid())
	{
		UE_LOG(LogDALivelihoods, Error, TEXT("Village health: could not spawn ADAVillageHealthState; clients will see no village tells"));
	}
}

double UDAVillageHealthSubsystem::NowSimSeconds() const
{
	const UDANpcSimulationSubsystem* Npcs = UDANpcSimulationSubsystem::Get(this);
	return Npcs ? Npcs->GetSimTimeSeconds() : 0.0;
}

void UDAVillageHealthSubsystem::HandleFarmEvent(const FDAFarmEvent& Event)
{
	if (Event.Type != EDAFarmEventType::CropRotted)
	{
		return;
	}
	const UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this);
	const FDAFarmPlot* Plot = Farms ? Farms->GetFarms().FindPlot(Event.Site) : nullptr;
	FRottedPlot& Rotted = RottedPlots.FindOrAdd(Event.Site);
	Rotted.PlotRegion = Plot ? Plot->Region : NAME_None;
	Rotted.Location = Event.Location;
	Rotted.FarmSimTime = Event.SimTime;
}

bool UDAVillageHealthSubsystem::SetMarker(FName SettlementRegion, FName Key, EDAVillageMarkerKind Kind, FVector Location, float DurationWorldHours)
{
	if (SettlementRegion.IsNone() || Key.IsNone())
	{
		return false;
	}
	FManualMarker& Marker = ManualMarkers.FindOrAdd(SettlementRegion).FindOrAdd(Key);
	Marker.Kind = Kind;
	Marker.Location = Location;
	Marker.ExpiresSimTime = DurationWorldHours > 0.f ? NowSimSeconds() + static_cast<double>(DurationWorldHours) * 3600.0 : 0.0;
	return true;
}

bool UDAVillageHealthSubsystem::ClearMarker(FName SettlementRegion, FName Key)
{
	TMap<FName, FManualMarker>* Markers = ManualMarkers.Find(SettlementRegion);
	return Markers && Markers->Remove(Key) > 0;
}

bool UDAVillageHealthSubsystem::GetVillageHealth(FName SettlementRegion, FDAVillageHealth& OutHealth) const
{
	const FDAVillageHealth* Found = Last.Find(SettlementRegion);
	if (!Found)
	{
		return false;
	}
	OutHealth = *Found;
	return true;
}

void UDAVillageHealthSubsystem::RunPass()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const UDAVillageHealthSettings* Settings = GetDefault<UDAVillageHealthSettings>();
	const FDAVillageHealthRules& Rules = Settings->Rules;
	EnsureState();

	struct FSettlementSpot
	{
		FVector Centre = FVector::ZeroVector;
		float Radius = 0.f;
	};
	TMap<FName, FSettlementSpot> Spots;
	for (TActorIterator<ADASettlement> It(World); It; ++It)
	{
		const FName SettlementRegion = It->GetRegion();
		if (!SettlementRegion.IsNone() && !Spots.Contains(SettlementRegion))
		{
			Spots.Add(SettlementRegion, FSettlementSpot{It->GetActorLocation(), It->GetRadius()});
		}
	}
	Spots.KeySort([](const FName& A, const FName& B) { return A.LexicalLess(B); });

	TMap<FName, FDAVillageHealthInputs> Counts;
	for (const TPair<FName, FSettlementSpot>& Pair : Spots)
	{
		Counts.Add(Pair.Key);
	}

	// People.
	const UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this);
	if (const UDANpcSimulationSubsystem* Npcs = UDANpcSimulationSubsystem::Get(this))
	{
		TSet<FName> GrainItems;
		if (Farms)
		{
			for (const FDACropSpec& Crop : Farms->GetRules().Crops)
			{
				if (!Crop.YieldItem.IsNone())
				{
					GrainItems.Add(Crop.YieldItem);
				}
			}
		}
		FDAVillageHealthMath::GatherNpcs(Npcs->GetSimulation(), GrainItems, Rules,
			[](FName ArchetypeId) { return DANpcArchetypePresets::GetRole(ArchetypeId); }, Counts);
	}

	// Fields, and crops left to rot until the plot is sown again or the memory fades.
	if (Farms)
	{
		FDAVillageHealthMath::GatherPlots(Farms->GetFarms().GetPlots(), Counts);
		const double FarmNow = Farms->GetFarms().GetSimTimeSeconds();
		const double Window = FMath::Max(1.0, static_cast<double>(Rules.RecentWorldHours)) * 3600.0;
		for (auto It = RottedPlots.CreateIterator(); It; ++It)
		{
			const FDAFarmPlot* Plot = Farms->GetFarms().FindPlot(It.Key());
			const bool bReplanted = Plot && Plot->State != EDACropState::Fallow;
			if (!Plot || bReplanted || FarmNow - It.Value().FarmSimTime > Window)
			{
				It.RemoveCurrent();
			}
		}
	}

	// Rootrot creatures near each settlement, and the nearest one for the salt ring.
	TMap<FName, FVector> NearestRootrot;
	for (TActorIterator<ADAEnemyCharacter> It(World); It; ++It)
	{
		const UDAEnemyDefinition* Definition = It->GetDefinition();
		if (!Definition || !Definition->bRootrotTouched || It->IsDead())
		{
			continue;
		}
		const FVector Where = It->GetActorLocation();
		for (const TPair<FName, FSettlementSpot>& Pair : Spots)
		{
			const double Reach = static_cast<double>(Pair.Value.Radius) * FMath::Max(1.f, Rules.RootrotRadiusScale);
			const double Dist = FVector::Dist2D(Where, Pair.Value.Centre);
			if (Dist > Reach)
			{
				continue;
			}
			++Counts.FindChecked(Pair.Key).RootrotNearby;
			const FVector* Known = NearestRootrot.Find(Pair.Key);
			if (!Known || Dist < FVector::Dist2D(*Known, Pair.Value.Centre))
			{
				NearestRootrot.Add(Pair.Key, Where);
			}
		}
	}

	// Levels, smoothing and markers.
	const double SimNow = NowSimSeconds();
	TArray<FDAVillageHealth> Out;
	Out.Reserve(Spots.Num());
	for (const TPair<FName, FSettlementSpot>& Pair : Spots)
	{
		FDAVillageHealth Health = FDAVillageHealthMath::Compute(Pair.Key, Counts.FindChecked(Pair.Key), Rules);
		if (const FDAVillageHealth* Previous = Last.Find(Pair.Key))
		{
			FDAVillageHealthMath::SmoothActivity(*Previous, Health, Rules.ActivitySmoothing);
		}

		if (Health.GetRootrot() >= Rules.SaltRingAtRootrot)
		{
			const FVector* Toward = NearestRootrot.Find(Pair.Key);
			Health.Markers.Emplace(EDAVillageMarkerKind::SaltRing, FName(TEXT("SaltRing")),
				FDAVillageHealthMath::SaltRingSpot(Pair.Value.Centre, Pair.Value.Radius, Toward ? *Toward : Pair.Value.Centre));
		}
		for (const TPair<FName, FRottedPlot>& Rotted : RottedPlots)
		{
			if (Rotted.Value.PlotRegion == Pair.Key)
			{
				Health.Markers.Emplace(EDAVillageMarkerKind::BlightedPlot, Rotted.Key, Rotted.Value.Location);
			}
		}
		if (TMap<FName, FManualMarker>* Manual = ManualMarkers.Find(Pair.Key))
		{
			for (auto It = Manual->CreateIterator(); It; ++It)
			{
				if (It.Value().ExpiresSimTime > 0.0 && SimNow >= It.Value().ExpiresSimTime)
				{
					It.RemoveCurrent();
					continue;
				}
				Health.Markers.Emplace(It.Value().Kind, It.Key(), It.Value().Location);
			}
		}
		FDAVillageHealthMath::SelectMarkers(Health.Markers, Rules.MaxMarkers);

		Last.Add(Pair.Key, Health);
		Out.Add(MoveTemp(Health));
	}

	// Forget settlements that are gone (streamed out, deleted in the editor).
	for (auto It = Last.CreateIterator(); It; ++It)
	{
		if (!Spots.Contains(It.Key()))
		{
			It.RemoveCurrent();
		}
	}

	if (State.IsValid())
	{
		State->SetVillages(Out);
	}
}
