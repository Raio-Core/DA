// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DAZoneRiskVolume.generated.h"

/**
 * Marks an area as safe, partial loot or full loot. Place it in a level and size it with the brush.
 *
 * It is a lookup shape only: it blocks and overlaps nothing, and nothing happens on entering it. The zone risk
 * subsystem asks the volumes which one covers a point when a player dies (and for UI). Where volumes overlap,
 * the higher Priority wins, so a safe town (priority 10) can sit inside the wilds (priority 0).
 */
UCLASS(meta = (DisplayName = "DA Zone Risk Volume"))
class DAGAMEPLAY_API ADAZoneRiskVolume : public AVolume
{
	GENERATED_BODY()

public:
	ADAZoneRiskVolume(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** True when Point lies inside the placed brush, or inside FallbackBoxHalfExtents when spawned without a brush. */
	bool ContainsPoint(FVector Point, float SphereRadius = 0.f, float* OutDistanceToPoint = nullptr) const;

	/** Tier and tuning for this area: the profile when set, otherwise Tier with its built-in rules. */
	UFUNCTION(BlueprintPure, Category = "Zone Risk")
	FDAZoneRiskInfo GetZoneInfo() const;

	UFUNCTION(BlueprintPure, Category = "Zone Risk")
	int32 GetPriority() const { return Priority; }

	/** Bounding box for map UI: brush bounds when placed in editor, or FallbackBoxHalfExtents when spawned at runtime. */
	FBox GetZoneBounds() const;

	/** Shared tuning. When set it overrides Tier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone Risk")
	TObjectPtr<UDAZoneRiskProfile> Profile;

	/** Used only when no Profile is set, with FDADeathDropRules::MakeDefault for that tier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone Risk", meta = (EditCondition = "Profile == nullptr"))
	EDAZoneRiskTier Tier = EDAZoneRiskTier::Partial;

	/** Higher wins where volumes overlap. On a tie the riskier tier wins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone Risk")
	int32 Priority = 0;

	/** Optional name for this one area ("Ashford Fields"). Falls back to the profile's name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone Risk")
	FText ZoneName;

	/** Optional AABB half-extents (cm) used when the volume is spawned at runtime without an editor brush. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone Risk")
	FVector FallbackBoxHalfExtents = FVector::ZeroVector;
};
