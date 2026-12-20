// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DALookAt.generated.h"

/** One bone that turns when a body looks at something, and its share of the head turn. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDALookBone
{
	GENERATED_BODY()

	FDALookBone() = default;
	FDALookBone(FName InBone, float InShare) : Bone(InBone), Share(InShare) {}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look At")
	FName Bone;

	/**
	 * Share of the head turn this bone takes. Shares are added up over the bones the skeleton actually has and scaled to
	 * a whole turn, so one list can name the bones of several skeletons (missing bones are skipped).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look At", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Share = 1.f;
};

/** How far and how fast a body turns its head and eyes toward something. Cosmetic, client side. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDALookAtLimits
{
	GENERATED_BODY()

	FDALookAtLimits();

	/** Head (neck and head bones together) turns at most this far left or right of where the body faces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look At", meta = (ClampMin = "0.0", ClampMax = "120.0", Units = "deg"))
	float MaxHeadYaw = 65.f;

	/** Head tilts at most this far up or down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look At", meta = (ClampMin = "0.0", ClampMax = "80.0", Units = "deg"))
	float MaxHeadPitch = 25.f;

	/** Eyes turn this much further than the head. Only skeletons with eye bones (EyeBones) show it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look At", meta = (ClampMin = "0.0", ClampMax = "45.0", Units = "deg"))
	float MaxEyeYaw = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look At", meta = (ClampMin = "0.0", ClampMax = "45.0", Units = "deg"))
	float MaxEyePitch = 12.f;

	/** A target further round than head + eyes can reach (plus this) is let go: the head turns back to the front. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look At", meta = (ClampMin = "0.0", ClampMax = "90.0", Units = "deg"))
	float ReleaseMargin = 15.f;

	/** While walking, the head turns at most this share of MaxHeadYaw (people watch the road). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look At", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WalkingYawScale = 0.7f;

	/** How quickly the head follows (per second, like FInterpTo). Higher = snappier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look At", meta = (ClampMin = "0.1", UIMax = "20.0"))
	float TurnSmoothing = 5.f;

	/** And never faster than this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look At", meta = (ClampMin = "1.0", Units = "deg/s"))
	float MaxTurnSpeed = 180.f;

	/**
	 * Bones that turn the head, with their share. Defaults cover the UE5 mannequin (neck_01, neck_02, head) and
	 * Character Creator rigs (CC_Base_NeckTwist01, CC_Base_Head); add the names your pack's skeleton uses.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look At")
	TArray<FDALookBone> HeadBones;

	/** Bones that take the extra eye turn. Defaults cover Character Creator and MetaHuman face rigs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look At")
	TArray<FName> EyeBones;
};

/** Yaw and pitch in degrees, relative to where a body faces. Yaw + = to its right, pitch + = up. */
struct DAGAMEPLAY_API FDALookAngles
{
	float Yaw = 0.f;
	float Pitch = 0.f;

	FDALookAngles() = default;
	FDALookAngles(float InYaw, float InPitch) : Yaw(InYaw), Pitch(InPitch) {}

	bool IsNearlyZero(float Tolerance = 0.01f) const { return FMath::Abs(Yaw) <= Tolerance && FMath::Abs(Pitch) <= Tolerance; }
};

/** The plain math behind looking at something. No actors, so it is unit tested. */
struct DAGAMEPLAY_API FDALookAtMath
{
	/** Direction from Eye to Target relative to a body facing FacingYawDegrees (world yaw). Yaw in -180..180. */
	static FDALookAngles AnglesTo(const FVector& Eye, float FacingYawDegrees, const FVector& Target);

	/** True when head and eyes together can reach Desired (with ReleaseMargin). YawScale shrinks the head's yaw. */
	static bool CanReach(const FDALookAngles& Desired, const FDALookAtLimits& Limits, float YawScale = 1.f);

	/** Splits Desired into what the head takes (up to its limits) and the rest for the eyes (up to theirs). */
	static void Split(const FDALookAngles& Desired, const FDALookAtLimits& Limits, float YawScale, FDALookAngles& OutHead, FDALookAngles& OutEyes);

	/** Moves Current toward Target: eased (Smoothing per second), capped at MaxDegreesPerSecond on each axis. */
	static FDALookAngles StepToward(const FDALookAngles& Current, const FDALookAngles& Target, float Smoothing, float MaxDegreesPerSecond, float DeltaSeconds);
};
