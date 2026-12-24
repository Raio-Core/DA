// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DAPermadeathTypes.generated.h"

class AActor;

/** When a death in a zone tier is for good. */
UENUM(BlueprintType)
enum class EDAPermadeathRule : uint8
{
	/** Never. */
	Never UMETA(DisplayName = "Never"),
	/** Each death costs a life, and the one that takes the last life is for good. */
	LastLife UMETA(DisplayName = "On the last life"),
	/** Every death, however many lives are left. */
	Always UMETA(DisplayName = "Always"),
};

/**
 * One character's lives. Server only, to be saved in the player section "DALives" (Docs/TDD/20-Permadeath-And-Wards.md).
 * Not saved or used yet.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDALifeLedger
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lives")
	int32 LivesLeft = 0;

	/** UTC Unix seconds on the server clock when the next life comes back. 0 = none is on its way. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lives")
	int64 NextLifeAtUnixSeconds = 0;

	/** Permanent deaths a ward has turned aside. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lives")
	int32 TimesWarded = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lives")
	int32 Scars = 0;

	/** UTC Unix seconds until which the Order knows this character on sight. 0 = not marked. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lives")
	int64 MarkedByOrderUntilUnixSeconds = 0;

	/** UTC Unix seconds when this character died for good. 0 = alive. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lives")
	int64 DiedForGoodAtUnixSeconds = 0;

	bool IsDeadForGood() const { return DiedForGoodAtUnixSeconds != 0; }
};

/** A death about to happen, before anything has dropped. */
struct DAGAMEPLAY_API FDAIncomingDeath
{
	FVector Location = FVector::ZeroVector;
	EDAZoneRiskTier ZoneTier = EDAZoneRiskTier::Safe;
	/** Whatever the damage named: a player state, pawn, creature or nothing. */
	TWeakObjectPtr<AActor> Instigator;
};

/** What a ward made of a death. */
enum class EDAWardOutcome : uint8
{
	/** This death would not have been for good, so no ward was asked. */
	NotNeeded,
	/** For good, and no ward worn. */
	NoWard,
	/** The ward held: an ordinary death, and the ward stays on its wearer. */
	Saved,
	/** The ward was tried and failed: for good. */
	Failed,
};
