// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VillageHealth/DAVillageHealthTypes.h"
#include "DAVillageMarkerActor.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 * A white cross or salt ring, spawned on each screen by UDAVillageTellsSubsystem from the replicated health list. Never
 * replicated, never on a dedicated server, no collision. Meshes come from DarkAge Village Health settings; until art is
 * assigned it builds a grey-box cross from two cubes and a ring from a flat cylinder.
 */
UCLASS(NotPlaceable)
class DALIVELIHOODS_API ADAVillageMarkerActor : public AActor
{
	GENERATED_BODY()

public:
	ADAVillageMarkerActor();

	/** Sets the look for Kind. Call once after spawning. */
	void InitMarker(EDAVillageMarkerKind InKind);

	EDAVillageMarkerKind GetMarkerKind() const { return MarkerKind; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Village Marker")
	TObjectPtr<UStaticMeshComponent> MainMesh;

	/** The cross-bar of the grey-box cross; hidden once a real cross mesh is set. */
	UPROPERTY(VisibleAnywhere, Category = "Village Marker")
	TObjectPtr<UStaticMeshComponent> BarMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCube;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCylinder;

	EDAVillageMarkerKind MarkerKind = EDAVillageMarkerKind::BlightedPlot;
};
