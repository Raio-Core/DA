// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SceneTypes.h"
#include "DAInstancedScatter.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UHierarchicalInstancedStaticMeshComponent;
class UInstancedStaticMeshComponent;

/**
 * Static level dressing (foliage, rocks, building parts) as hierarchical instanced meshes: one component per
 * mesh, material and collision combination. Filled by the editor scripts and saved with the level, so it is the same
 * on server and clients and needs no replication. Re-running a script destroys the actor and fills a new one.
 * In game its draw distances, shadows and wind are trimmed by Project Settings > DarkAge Performance > Scenery.
 */
UCLASS()
class ADAInstancedScatter : public AActor
{
	GENERATED_BODY()

public:
	ADAInstancedScatter();

	/** Adds world-space instances. Materials may be empty (use the mesh's own). CullEnd <= 0 means never cull. */
	UFUNCTION(BlueprintCallable, Category = "Scatter")
	void AddInstances(UStaticMesh* Mesh, const TArray<UMaterialInterface*>& Materials, const TArray<FTransform>& Transforms,
		bool bCollision, float CullEnd);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** What the map says, so da.Perf.Enabled 0 can put it back. */
	struct FAuthored
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Component;
		int32 CullStart = 0;
		int32 CullEnd = 0;
		float LodScale = 1.f;
		float StreamingMultiplier = 1.f;
		int32 WindDistance = 0;
		EShadowCacheInvalidationBehavior ShadowCache = EShadowCacheInvalidationBehavior::Auto;
		bool bCastShadow = true;
	};

	void ApplyPerformance();

	TArray<FAuthored> Authored;
	FDelegateHandle PerformanceHandle;
};
