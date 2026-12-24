// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DASwimPose.h"

namespace DASwimPosePrivate
{
	constexpr float LeanDegrees = 68.f;
	/** Shoulders above the capsule's middle, in cm. */
	constexpr double ShoulderHeight = 45.0;
	/** Below this share of full speed the swimmer only treads water. */
	constexpr double TreadingShare = 0.15;
	constexpr double LyingShare = 0.6;
}

float FDASwimPose::TargetLean(bool bSwimming, double HorizontalSpeed, double MaxSwimSpeed)
{
	if (!bSwimming || MaxSwimSpeed <= 0.0)
	{
		return 0.f;
	}
	return static_cast<float>(FMath::SmoothStep(DASwimPosePrivate::TreadingShare, DASwimPosePrivate::LyingShare, HorizontalSpeed / MaxSwimSpeed));
}

FTransform FDASwimPose::MeshTransform(const FVector& UprightLocation, const FQuat& UprightRotation, float Lean)
{
	const FQuat Tilt = FRotator(-DASwimPosePrivate::LeanDegrees * FMath::Clamp(Lean, 0.f, 1.f), 0.f, 0.f).Quaternion();
	const FVector Shoulders(0.0, 0.0, DASwimPosePrivate::ShoulderHeight);
	return FTransform(Tilt * UprightRotation, Shoulders + Tilt.RotateVector(UprightLocation - Shoulders));
}
