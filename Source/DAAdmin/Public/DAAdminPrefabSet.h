// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DAAdminPrefabSet.generated.h"

class AActor;
class UMaterialInterface;
class UStaticMesh;

/** One mesh of a prefab, placed relative to the prefab's origin (its floor centre, facing +X). */
USTRUCT(BlueprintType)
struct DAADMIN_API FDAAdminPrefabPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prefab")
	TSoftObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prefab")
	TSoftObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prefab")
	FTransform RelativeTransform;
};

/** A named prefab: either one actor class (a Blueprint you built) or a set of meshes. */
USTRUCT(BlueprintType)
struct DAADMIN_API FDAAdminPrefab
{
	GENERATED_BODY()

	/** What to type after "prefab". Lower case, no spaces. Replaces a built-in preset of the same name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prefab")
	FName Name;

	/** When set, this actor is spawned and Parts are ignored. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prefab")
	TSoftClassPtr<AActor> ActorClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prefab")
	TArray<FDAAdminPrefabPart> Parts;
};

/**
 * Prefabs for the admin prefab command, as data. Point UDAAdminBuildSettings::PrefabSet at one. Anything named here
 * replaces the built-in grey-box preset of the same name (wall, doorway, floor, pillar, stairs, ramp, room, tower).
 * Development builds only; Shipping never reads it.
 */
UCLASS(BlueprintType)
class DAADMIN_API UDAAdminPrefabSet : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prefab")
	TArray<FDAAdminPrefab> Prefabs;

	const FDAAdminPrefab* FindPrefab(FName PrefabName) const
	{
		return Prefabs.FindByPredicate([PrefabName](const FDAAdminPrefab& Prefab) { return Prefab.Name == PrefabName; });
	}
};
