// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DARespawnShrine.generated.h"

/**
 * Placeable world shrine for player respawn after bleeding out from State.Downed (Stage 1 Combat).
 * Server queries FindNearestShrine() during ServerRespawn() and falls back to default PlayerStart if none exist.
 */
UCLASS(Blueprintable)
class DAGAMEPLAY_API ADARespawnShrine : public AActor
{
	GENERATED_BODY()

public:
	ADARespawnShrine();

	/** Returns the nearest active shrine to WorldLocation, or nullptr if none are placed. */
	static ADARespawnShrine* FindNearestShrine(const UWorld* World, const FVector& WorldLocation);

	UFUNCTION(BlueprintPure, Category = "Shrine")
	bool IsShrineActive() const { return bActive; }

	UFUNCTION(BlueprintPure, Category = "Shrine")
	FTransform GetRespawnTransform() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shrine")
	FText ShrineName;

protected:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shrine")
	bool bActive = true;

	/** Local-space offset from the shrine actor where respawned players appear. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shrine")
	FVector RespawnOffset = FVector(160.f, 0.f, 92.f);
};
