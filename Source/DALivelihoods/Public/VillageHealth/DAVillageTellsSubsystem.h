// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "VillageHealth/DAVillageHealth.h"
#include "VillageHealth/DAVillageHealthTypes.h"
#include "DAVillageTellsSubsystem.generated.h"

class ADAVillageHealthState;
class ADAVillageMarkerActor;
class ADAVillageTellAnchor;

/**
 * Client half of village health: shows each settlement's replicated health in the world. Every ClientRefreshSeconds it
 * drives placed ADAVillageTellAnchor actors (smoke, mill, bell), spawns and removes white crosses and salt rings, and
 * tells UDAAmbientWildlifeSubsystem where crows should gather. Runs wherever there is a screen (client, listen server,
 * standalone), never on a dedicated server. Purely cosmetic: it sends nothing to the server.
 */
UCLASS()
class DALIVELIHOODS_API UDAVillageTellsSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAVillageTellsSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	void RegisterAnchor(ADAVillageTellAnchor* Anchor);
	void UnregisterAnchor(ADAVillageTellAnchor* Anchor);

	/** Refreshes everything now (debug). */
	void Refresh();

	int32 NumMarkers() const { return Markers.Num(); }

private:
	struct FSpawnedMarker
	{
		TWeakObjectPtr<ADAVillageMarkerActor> Actor;
		FVector Location = FVector::ZeroVector;
	};

	void UpdateMarkers(const TArray<FDAVillageHealth>& Villages);
	void UpdateCrows(const TArray<FDAVillageHealth>& Villages);
	void ClearMarkers();
	void ClearCrows();
	FVector GroundAt(const FVector& Near) const;

	TArray<TWeakObjectPtr<ADAVillageTellAnchor>> Anchors;
	TWeakObjectPtr<ADAVillageHealthState> State;
	/** Region|Key|Kind -> spawned marker. */
	TMap<FString, FSpawnedMarker> Markers;
	FDAVillageBellTracker Bells;
	float SecondsSinceRefresh = 0.f;
	bool bPushedCrows = false;
};
