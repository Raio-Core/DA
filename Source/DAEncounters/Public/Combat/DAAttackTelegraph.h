// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DAAttackShape.h"
#include "DAAttackTelegraph.generated.h"

class UAnimMontage;

/**
 * "This is about to land here": replicated to every client when an enemy starts an attack, so they can draw the warning.
 * The hit is decided by the server from this same origin, facing and shape when WindupSeconds have passed; nothing the
 * client does with it can change who is hit.
 */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDAAttackTelegraph
{
	GENERATED_BODY()

	/** Counts up with every telegraph. A changed serial is how clients notice a new one, even for the same attack twice in a row. */
	UPROPERTY(BlueprintReadOnly, Category = "Telegraph")
	int32 Serial = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Telegraph")
	FName AttackName;

	UPROPERTY(BlueprintReadOnly, Category = "Telegraph")
	FDAAttackShape Shape;

	UPROPERTY(BlueprintReadOnly, Category = "Telegraph")
	FVector Origin = FVector::ZeroVector;

	/** Flat unit direction the shape points. */
	UPROPERTY(BlueprintReadOnly, Category = "Telegraph")
	FVector Forward = FVector::ForwardVector;

	UPROPERTY(BlueprintReadOnly, Category = "Telegraph", meta = (Units = "s"))
	float WindupSeconds = 1.f;

	/** Cosmetic swing or slam animation for the enemy to play. */
	UPROPERTY(BlueprintReadOnly, Category = "Telegraph")
	TSoftObjectPtr<UAnimMontage> Montage;

	bool IsActive() const { return Serial > 0; }
};
