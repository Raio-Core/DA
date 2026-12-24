// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Art/DASpentArtSettings.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "DASpentArtSubsystem.generated.h"

class AActor;
class UMaterialInterface;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Shows a spent look while a gather node is worked out or a chest stands open: a stump, rubble, stubble, an open chest,
 * a dug hole (UDASpentArtSettings). Watches each matching actor's replicated state a few times a second and swaps back
 * when it regrows or refills.
 *
 * Looks only, on clients and listen servers in game and play-in-editor; a dedicated server skips it. The live look is
 * hidden, never removed, and the spent mesh is a transient child with no collision, so the prompt ("Tree (spent)"),
 * collision, the server and saving are unchanged. A Blueprint that swaps its own look in OnChargesChanged or
 * OnTreasureStateChanged is left alone.
 */
UCLASS()
class UDASpentArtSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Starts watching this actor if a row fits. Safe to call twice. True if it is watched. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|Art")
	bool Watch(AActor* Actor);

	/** Checks every watched actor now instead of waiting for the next check. For tests and the admin tools. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|Art")
	void CheckNow();

	int32 GetWatchedCount() const { return Watched.Num(); }
	/** Watched actors showing their spent look right now. */
	int32 GetSpentCount() const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FResolvedRow
	{
		FDASpentArt Row;
		TWeakObjectPtr<UClass> ActorClass;
		TWeakObjectPtr<UStaticMesh> Mesh;
		TArray<TWeakObjectPtr<UMaterialInterface>> Materials;
		TWeakObjectPtr<UObject> Effect;
		TWeakObjectPtr<USoundBase> Sound;
		int32 ClassDepth = 0;
	};

	struct FWatched
	{
		TWeakObjectPtr<AActor> Actor;
		int32 Row = INDEX_NONE;
		bool bSpent = false;
		/** False until the first check: a node already spent when the player arrives shows its stump without a crash. */
		bool bChecked = false;
		TWeakObjectPtr<UStaticMeshComponent> SpentLook;
		/** Live looks this system hid, shown again when the actor regrows. */
		TArray<TWeakObjectPtr<UStaticMeshComponent>> Hidden;
	};

	void ResolveRows();
	int32 FindRow(const AActor& Actor) const;
	void WatchNextTick(AActor* Actor);
	void SetSpent(FWatched& Entry, bool bSpent, bool bMoment);
	UStaticMeshComponent* MakeSpentLook(AActor& Actor, const FResolvedRow& Resolved) const;
	void PlayMoment(AActor& Actor, const FResolvedRow& Resolved) const;

	TArray<FResolvedRow> Rows;
	TArray<FWatched> Watched;
	/** Keeps the loaded classes, meshes, effects and sounds alive for as long as the world runs. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> KeepLoaded;
	TSet<TWeakObjectPtr<AActor>> Seen;
	FDelegateHandle SpawnHandle;
	FTimerHandle CheckTimer;
	float MomentDistance = 5000.f;
	bool bActive = false;
};
