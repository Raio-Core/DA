// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Animation/DASmoothBodies.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/CharacterMovementComponent.h"

void FDASmoothBodies::ApplyMeshPerformance(USkeletalMeshComponent& Mesh, bool bUpdateRateOptimizations, bool bOnlyAnimateWhenSeen,
	float DrawDistance, int32 MinLOD, bool bCastShadow, bool bFixedBounds)
{
	Mesh.bEnableUpdateRateOptimizations = bUpdateRateOptimizations;
	if (bUpdateRateOptimizations)
	{
		// The parameters are made when the mesh first needs them; set them now if they exist, and on creation if not.
		Mesh.OnAnimUpdateRateParamsCreated.BindLambda([](FAnimUpdateRateParameters* Params)
		{
			if (Params)
			{
				Params->bInterpolateSkippedFrames = true;
			}
		});
		if (Mesh.AnimUpdateRateParams)
		{
			Mesh.AnimUpdateRateParams->bInterpolateSkippedFrames = true;
		}
	}
	Mesh.VisibilityBasedAnimTickOption = bOnlyAnimateWhenSeen
		? EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered
		: EVisibilityBasedAnimTickOption::AlwaysTickPose;
	Mesh.LDMaxDrawDistance = DrawDistance;
	Mesh.SetCachedMaxDrawDistance(DrawDistance);
	if (MinLOD > 0)
	{
		Mesh.bOverrideMinLod = true;
		Mesh.OverrideMinLOD(MinLOD);
	}
	Mesh.SetCastShadow(bCastShadow);
	Mesh.bComponentUseFixedSkelBounds = bFixedBounds;
	Mesh.SetGenerateOverlapEvents(false);
}

void FDASmoothBodies::SmoothReplicatedMovement(UCharacterMovementComponent& Movement, float NetUpdateFrequency)
{
	const float Gap = 1.f / FMath::Max(1.f, NetUpdateFrequency);
	Movement.NetworkSmoothingMode = ENetworkSmoothingMode::Exponential;
	Movement.NetworkSimulatedSmoothLocationTime = FMath::Clamp(Gap * 1.5f, 0.1f, 0.5f);
	Movement.NetworkSimulatedSmoothRotationTime = FMath::Clamp(Gap * 1.2f, 0.05f, 0.4f);
	Movement.ListenServerNetworkSimulatedSmoothLocationTime = Movement.NetworkSimulatedSmoothLocationTime;
	Movement.ListenServerNetworkSimulatedSmoothRotationTime = Movement.NetworkSimulatedSmoothRotationTime;
}

bool FDASmoothBodies::CanPlayOn(const UAnimSequenceBase* Clip, const USkeletalMesh* Mesh)
{
	const USkeleton* ClipSkeleton = Clip ? Clip->GetSkeleton() : nullptr;
	const USkeleton* MeshSkeleton = Mesh ? Mesh->GetSkeleton() : nullptr;
	if (!ClipSkeleton || !MeshSkeleton)
	{
		return false;
	}
	if (ClipSkeleton == MeshSkeleton)
	{
		return true;
	}
	auto Lists = [](const USkeleton* Owner, const USkeleton* Other)
	{
		const FSoftObjectPath OtherPath(Other);
		for (const TSoftObjectPtr<USkeleton>& Compatible : Owner->GetCompatibleSkeletons())
		{
			if (Compatible.ToSoftObjectPath() == OtherPath)
			{
				return true;
			}
		}
		return false;
	};
	return Lists(MeshSkeleton, ClipSkeleton) || Lists(ClipSkeleton, MeshSkeleton);
}
