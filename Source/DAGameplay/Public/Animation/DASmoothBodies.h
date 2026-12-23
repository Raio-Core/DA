// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class UAnimSequenceBase;
class UCharacterMovementComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class USkeleton;

/** Shared settings that keep crowds of NPCs and animals cheap without making them look choppy. */
struct DAGAMEPLAY_API FDASmoothBodies
{
	/**
	 * Draw distance, LOD floor, shadows, fixed bounds, and Update Rate Optimizations with skipped frames INTERPOLATED:
	 * distant bodies still animate at a lower rate, but the frames in between are blended instead of held, which is
	 * what made far-off bodies look jerky.
	 */
	static void ApplyMeshPerformance(USkeletalMeshComponent& Mesh, bool bUpdateRateOptimizations, bool bOnlyAnimateWhenSeen,
		float DrawDistance, int32 MinLOD, bool bCastShadow, bool bFixedBounds);

	/**
	 * Smooths how other machines show a character whose position arrives NetUpdateFrequency times a second: the
	 * smoothing window is stretched to cover the gap between updates, so it glides instead of stepping.
	 */
	static void SmoothReplicatedMovement(UCharacterMovementComponent& Movement, float NetUpdateFrequency);

	/**
	 * Whether Clip can play on Mesh: same skeleton, or one of the two lists the other as a Compatible Skeleton (set on
	 * the skeleton asset in the editor; UE then remaps bones by name at runtime). Clips from another skeleton that is
	 * not marked compatible would play as garbage, so callers skip them.
	 */
	static bool CanPlayOn(const UAnimSequenceBase* Clip, const USkeletalMesh* Mesh);

	/** The same check between two skeletons. False if either is null. */
	static bool AreSkeletonsCompatible(const USkeleton* A, const USkeleton* B);
};
