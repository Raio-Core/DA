// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Art/DAPlaceholderArtSettings.h"
#include "DAPlaceholderArtSubsystem.generated.h"

class AActor;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Draws pack meshes over actors that still show an engine shape (UDAPlaceholderArtSettings). Runs on clients and
 * listen servers in game and play-in-editor; a dedicated server draws nothing, so it skips the work.
 *
 * Each swapped shape stays where it was, hidden, with its collision. The pack mesh is a transient child with no
 * collision, so nothing about interaction, saving or replication changes and nothing is written to the level.
 * A Blueprint that hides the shape component on its own should hide the actor instead, or the pack mesh stays up.
 */
UCLASS()
class UDAPlaceholderArtSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Swaps any engine shapes on this actor now. Safe to call twice. Returns how many were swapped. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|Art")
	int32 DressActor(AActor* Actor);

	/** Actors swapped so far, for the admin tools and tests. */
	int32 GetDressedCount() const { return DressedCount; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FResolvedPart
	{
		FDAPlaceholderPart Part;
		TWeakObjectPtr<UStaticMesh> Mesh;
		TWeakObjectPtr<UMaterialInterface> Material;
	};

	struct FResolvedSwap
	{
		FDAPlaceholderArt Art;
		TWeakObjectPtr<UClass> ActorClass;
		TWeakObjectPtr<UStaticMesh> Mesh;
		TArray<TWeakObjectPtr<UMaterialInterface>> Materials;
		TArray<FResolvedPart> Parts;
		int32 ClassDepth = 0;
	};

	void ResolveSwaps();
	const FResolvedSwap* FindSwap(const AActor& Actor) const;
	void DressNextTick(AActor* Actor);

	TArray<FResolvedSwap> Resolved;
	/** Keeps the loaded classes, meshes and materials alive for as long as the world runs. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> KeepLoaded;
	TSet<TWeakObjectPtr<AActor>> Dressed;
	FDelegateHandle SpawnHandle;
	int32 DressedCount = 0;
	bool bActive = false;
};
