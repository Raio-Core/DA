// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Lays a swimmer's body forward in the water. There is no swimming animation, so the running one plays on a body that
 * lies down: the arms pull and the legs kick. A swimmer who stops treads water upright.
 */
struct DACHARACTERS_API FDASwimPose
{
	/** 0 upright, 1 lying forward: what the body should move towards. */
	static float TargetLean(bool bSwimming, double HorizontalSpeed, double MaxSwimSpeed);

	/** The mesh's place on its capsule at Lean, turned about the shoulders so that these stay at the surface. */
	static FTransform MeshTransform(const FVector& UprightLocation, const FQuat& UprightRotation, float Lean);
};
