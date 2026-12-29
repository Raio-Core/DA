// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "VillageHealth/DAVillageTellsSubsystem.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Settlements/DASettlement.h"
#include "VillageHealth/DAVillageHealthSettings.h"
#include "VillageHealth/DAVillageHealthState.h"
#include "VillageHealth/DAVillageMarkerActor.h"
#include "VillageHealth/DAVillageTellAnchor.h"
#include "Wildlife/DAAmbientWildlifeSubsystem.h"

namespace DAVillageTellsPrivate
{
	float LevelFor(const FDAVillageHealth& Health, EDAVillageTellKind Kind)
	{
		switch (Kind)
		{
		case EDAVillageTellKind::Hearth:   return Health.GetHearth();
		case EDAVillageTellKind::Smithy:   return Health.GetSmithy();
		case EDAVillageTellKind::Workshop: return Health.GetWorkshop();
		case EDAVillageTellKind::Mill:     return Health.GetMill();
		case EDAVillageTellKind::Bell:     return 0.f;
		}
		return 0.f;
	}

	FString MarkerId(FName VillageRegion, const FDAVillageMarker& Marker)
	{
		return FString::Printf(TEXT("%s|%s|%d"), *VillageRegion.ToString(), *Marker.Key.ToString(), static_cast<int32>(Marker.Kind));
	}
}

UDAVillageTellsSubsystem* UDAVillageTellsSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAVillageTellsSubsystem>() : nullptr;
}

bool UDAVillageTellsSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_DedicatedServer && Super::ShouldCreateSubsystem(Outer);
}

TStatId UDAVillageTellsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDAVillageTellsSubsystem, STATGROUP_Tickables);
}

void UDAVillageTellsSubsystem::Deinitialize()
{
	ClearMarkers();
	ClearCrows();
	Anchors.Reset();
	Super::Deinitialize();
}

void UDAVillageTellsSubsystem::RegisterAnchor(ADAVillageTellAnchor* Anchor)
{
	if (Anchor)
	{
		Anchors.AddUnique(Anchor);
		SecondsSinceRefresh = TNumericLimits<float>::Max();
	}
}

void UDAVillageTellsSubsystem::UnregisterAnchor(ADAVillageTellAnchor* Anchor)
{
	Anchors.Remove(Anchor);
}

void UDAVillageTellsSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	SecondsSinceRefresh += DeltaTime;
	if (SecondsSinceRefresh < GetDefault<UDAVillageHealthSettings>()->ClientRefreshSeconds)
	{
		return;
	}
	SecondsSinceRefresh = 0.f;
	Refresh();
}

void UDAVillageTellsSubsystem::Refresh()
{
	const UDAVillageHealthSettings* Settings = GetDefault<UDAVillageHealthSettings>();
	if (!State.IsValid())
	{
		State = ADAVillageHealthState::Find(GetWorld());
	}
	if (!Settings->bEnabled || !State.IsValid())
	{
		ClearMarkers();
		ClearCrows();
		return;
	}

	TArray<FDAVillageHealth> Villages;
	State->GetVillages(Villages);
	TMap<FName, const FDAVillageHealth*> ByRegion;
	for (const FDAVillageHealth& Village : Villages)
	{
		ByRegion.Add(Village.Region, &Village);
	}

	// Smoke, smithy, workshop and mill levels.
	Anchors.RemoveAll([](const TWeakObjectPtr<ADAVillageTellAnchor>& Anchor) { return !Anchor.IsValid(); });
	for (const TWeakObjectPtr<ADAVillageTellAnchor>& Anchor : Anchors)
	{
		if (Anchor->GetTellKind() == EDAVillageTellKind::Bell)
		{
			continue;
		}
		const FDAVillageHealth* const* Found = ByRegion.Find(Anchor->GetSettlementRegion());
		Anchor->ApplyIntensity(Found ? DAVillageTellsPrivate::LevelFor(**Found, Anchor->GetTellKind()) : 0.f);
	}

	// The bell: once for each death since this screen last looked (nothing on first sight).
	for (const FDAVillageHealth& Village : Villages)
	{
		const int32 Tolls = Bells.Observe(Village.Region, Village.DeadTotal, Settings->MaxTolls);
		if (Tolls <= 0)
		{
			continue;
		}
		for (const TWeakObjectPtr<ADAVillageTellAnchor>& Anchor : Anchors)
		{
			if (Anchor->GetTellKind() == EDAVillageTellKind::Bell && Anchor->GetSettlementRegion() == Village.Region)
			{
				Anchor->Toll(Tolls, Settings->TollIntervalSeconds);
			}
		}
	}

	UpdateMarkers(Villages);
	UpdateCrows(Villages);
}

FVector UDAVillageTellsSubsystem::GroundAt(const FVector& Near) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DAVillageMarkerGround), false);
	const FVector Start = Near + FVector(0.f, 0.f, 3000.f);
	const FVector End = Near - FVector(0.f, 0.f, 3000.f);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) && !Cast<APawn>(Hit.GetActor()))
	{
		return Hit.ImpactPoint;
	}
	return Near;
}

void UDAVillageTellsSubsystem::UpdateMarkers(const TArray<FDAVillageHealth>& Villages)
{
	UWorld* World = GetWorld();
	TSet<FString> Wanted;
	for (const FDAVillageHealth& Village : Villages)
	{
		for (const FDAVillageMarker& Marker : Village.Markers)
		{
			const FString Id = DAVillageTellsPrivate::MarkerId(Village.Region, Marker);
			Wanted.Add(Id);
			FSpawnedMarker* Existing = Markers.Find(Id);
			if (Existing && Existing->Actor.IsValid() && Existing->Location.Equals(Marker.Location, 1.f))
			{
				continue;
			}
			// Crosses stand on the ground (the grey-box cube is centred, so lift it half its height); rings and ash lie flat;
			// the plea pole is 3 m tall.
			const float Lift = Marker.Kind == EDAVillageMarkerKind::SaltRing || Marker.Kind == EDAVillageMarkerKind::Scorched ? 2.f
				: Marker.Kind == EDAVillageMarkerKind::PleaBanner ? 150.f : 70.f;
			const FVector Spot = GroundAt(Marker.Location) + FVector(0.f, 0.f, Lift);
			if (Existing && Existing->Actor.IsValid())
			{
				Existing->Actor->SetActorLocation(Spot);
				Existing->Location = Marker.Location;
				continue;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Params.ObjectFlags |= RF_Transient;
			ADAVillageMarkerActor* Spawned = World->SpawnActor<ADAVillageMarkerActor>(Spot, FRotator::ZeroRotator, Params);
			if (!Spawned)
			{
				continue;
			}
			Spawned->InitMarker(Marker.Kind);
			FSpawnedMarker& Entry = Markers.FindOrAdd(Id);
			Entry.Actor = Spawned;
			Entry.Location = Marker.Location;
		}
	}
	for (auto It = Markers.CreateIterator(); It; ++It)
	{
		if (!Wanted.Contains(It.Key()) || !It.Value().Actor.IsValid())
		{
			if (It.Value().Actor.IsValid())
			{
				It.Value().Actor->Destroy();
			}
			It.RemoveCurrent();
		}
	}
}

void UDAVillageTellsSubsystem::UpdateCrows(const TArray<FDAVillageHealth>& Villages)
{
	UDAAmbientWildlifeSubsystem* Wildlife = GetWorld()->GetSubsystem<UDAAmbientWildlifeSubsystem>();
	if (!Wildlife)
	{
		return;
	}
	const UDAVillageHealthSettings* Settings = GetDefault<UDAVillageHealthSettings>();
	TMap<FName, const ADASettlement*> Settlements;
	for (TActorIterator<ADASettlement> It(GetWorld()); It; ++It)
	{
		Settlements.Add(It->GetRegion(), *It);
	}
	TArray<FDACrowAttractor> Attractors;
	for (const FDAVillageHealth& Village : Villages)
	{
		const float Distress = Village.GetDistress();
		const ADASettlement* const* Settlement = Settlements.Find(Village.Region);
		if (Distress < Settings->CrowDistressThreshold || !Settlement || !*Settlement)
		{
			continue;
		}
		Attractors.Emplace((*Settlement)->GetActorLocation(), (*Settlement)->GetRadius(), Distress);
	}
	FDACrowRules CrowRules;
	CrowRules.CalmDensity = Settings->CalmCrowDensity;
	CrowRules.PeakDensity = Settings->PeakCrowDensity;
	CrowRules.RangeCm = Settings->CrowRangeCm;
	Wildlife->SetCrowAttractors(Attractors, CrowRules);
	bPushedCrows = true;
}

void UDAVillageTellsSubsystem::ClearMarkers()
{
	for (TPair<FString, FSpawnedMarker>& Pair : Markers)
	{
		if (Pair.Value.Actor.IsValid())
		{
			Pair.Value.Actor->Destroy();
		}
	}
	Markers.Reset();
}

void UDAVillageTellsSubsystem::ClearCrows()
{
	if (!bPushedCrows)
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (UDAAmbientWildlifeSubsystem* Wildlife = World->GetSubsystem<UDAAmbientWildlifeSubsystem>())
		{
			Wildlife->ClearCrowAttractors();
		}
	}
	bPushedCrows = false;
}
