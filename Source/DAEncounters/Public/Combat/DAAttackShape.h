// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAAttackShape.generated.h"

/** The footprint of a telegraphed attack on the ground. */
UENUM(BlueprintType)
enum class EDAAttackShapeKind : uint8
{
	/** A disc around the origin: ground slams, roars. */
	Circle,
	/** A wedge in front of the origin: sweeps, bites. */
	Cone,
	/** A box in front of the origin: charges, breath. */
	Line,
};

/**
 * Where an attack will land. The shape is fixed from Origin and Forward when the telegraph starts, so a player who
 * reads the telegraph and moves out (or dodges through it) is not hit. Flat on the ground: height is ignored.
 */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDAAttackShape
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape")
	EDAAttackShapeKind Kind = EDAAttackShapeKind::Cone;

	/** Circle: radius. Cone: reach. Line: length. In cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = "10.0", Units = "cm"))
	float Reach = 250.f;

	/** Cone: full angle in degrees. Ignored by the other shapes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = "5.0", ClampMax = "360.0", Units = "deg"))
	float ConeAngleDegrees = 90.f;

	/** Line: full width. Ignored by the other shapes. In cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = "10.0", Units = "cm"))
	float LineWidth = 200.f;

	/** True if Point is inside the shape placed at Origin facing Forward (Forward need not be normalised or flat). */
	bool Contains(const FVector& Origin, const FVector& Forward, const FVector& Point) const;

	/** The furthest a point can be from Origin and still be inside. Used to size the telegraph and the candidate search. */
	float GetMaxDistance() const;
};
