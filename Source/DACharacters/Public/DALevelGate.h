// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DALevelGate.generated.h"

class UBoxComponent;

/**
 * A walk-through gate to another level. Place it in a map, pick the destination, size the box over the gateway.
 * The server takes everybody to the destination when a player walks into the box. Clients never ask for travel.
 */
UCLASS(Blueprintable)
class DACHARACTERS_API ADALevelGate : public AActor
{
	GENERATED_BODY()

public:
	ADALevelGate();

	/** The level to load, e.g. the first real level. Must be in the packaged maps list. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gate")
	TSoftObjectPtr<UWorld> DestinationLevel;

	/** Seconds the gate stays quiet after the level starts, so arriving at a gate doesn't bounce you straight back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gate", meta = (ClampMin = "0.0", Units = "s"))
	float ArmDelaySeconds = 3.f;

	/** Server only: true once the gate has started a trip, so two players entering together travel once. */
	bool HasTriggered() const { return bTriggered; }

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, Category = "Gate")
	TObjectPtr<UBoxComponent> Box;

	bool bTriggered = false;
	double ArmedAtSeconds = 0.0;
};
