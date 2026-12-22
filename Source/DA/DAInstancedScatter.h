// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DAInstancedScatter.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UHierarchicalInstancedStaticMeshComponent;

/**
 * Static level dressing (foliage, rocks, building parts) as hierarchical instanced meshes: one component per
 * mesh, material and collision combination. Filled by the editor scripts and saved with the level, so it is the same
 * on server and clients and needs no replication. Re-running a script destroys the actor and fills a new one.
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
};
