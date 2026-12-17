// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TriggerVolume.h"
#include "DAMarketRegionVolume.generated.h"

/**
 * Marks the area served by one market region. On the server, a player's pawn entering it moves that
 * player's market component into the region; leaving takes them out. Players can only trade in, and
 * only see market data for, the region they stand in.
 *
 * Volumes for different regions should not overlap. If they do, the most recently entered one wins.
 */
UCLASS()
class DAGAMEPLAY_API ADAMarketRegionVolume : public ATriggerVolume
{
	GENERATED_BODY()

public:
	ADAMarketRegionVolume(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
	virtual void NotifyActorEndOverlap(AActor* OtherActor) override;

	FName GetRegionId() const { return Region.PrimaryAssetName; }

protected:
	/** The market region this volume serves. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Market", meta = (AllowedTypes = "DAMarketRegion"))
	FPrimaryAssetId Region;
};
