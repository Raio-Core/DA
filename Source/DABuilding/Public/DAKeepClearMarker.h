// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DAKeepClearMarker.generated.h"

class UBoxComponent;

/**
 * Place it in a level over roads, bridges, squares, quest places: no structure of any kind may be put where it lies. Size it
 * with the box; only its length, width and turn count, not its height. Blocks nothing and is not seen in the game.
 */
UCLASS(meta = (DisplayName = "DA Keep Clear Marker"))
class DABUILDING_API ADAKeepClearMarker : public AActor
{
	GENERATED_BODY()

public:
	ADAKeepClearMarker();

	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Building")
	TObjectPtr<UBoxComponent> Area;
};
