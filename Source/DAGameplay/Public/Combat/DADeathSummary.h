// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DADeathSummary.generated.h"

class UWorld;

UENUM(BlueprintType)
enum class EDARespawnTarget : uint8
{
	NearestShrine,
	GuildHall,
	ClaimedKeep
};

/**
 * Replicated to the owning player after death so the death screen can show what was lost,
 * where the remains lie, and which respawn destination is selected.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADeathSummary
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	FVector DeathLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	FVector RemainsLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	bool bHasRemains = false;

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	EDAZoneRiskTier ZoneTier = EDAZoneRiskTier::Safe;

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	int32 ItemsDroppedCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	FString KillerName;

	UPROPERTY(BlueprintReadOnly, Category = "Death")
	EDARespawnTarget PreferredRespawn = EDARespawnTarget::NearestShrine;

	FString FormatDeathText() const;
};

struct DAGAMEPLAY_API FDARespawnResolver
{
public:
	static bool ResolveTransform(
		const UWorld* World,
		const FVector& DeathLocation,
		EDARespawnTarget Target,
		const FTransform* GuildHallTransform,
		const FTransform* KeepTransform,
		FTransform& OutTransform);
};
