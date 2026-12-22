// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Animation/DALocomotionAnimInstance.h"
#include "AnimationRuntime.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimSequenceBase.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Pawn.h"

namespace DALocomotionPrivate
{
	uint32 Next(uint32& Roll)
	{
		Roll = Roll * 1664525u + 1013904223u;
		return Roll >> 8;
	}

	float Unit(uint32& Roll)
	{
		return static_cast<float>(Next(Roll) & 0xFFFF) / 65535.f;
	}

	float Length(const UAnimSequenceBase* Clip)
	{
		return Clip ? FMath::Max(0.01f, Clip->GetPlayLength()) : 1.f;
	}

	float Wrap(float Time, float Len)
	{
		return Len > 0.f ? FMath::Fmod(FMath::Fmod(Time, Len) + Len, Len) : 0.f;
	}

	float Approach(float Value, float Target, float DeltaSeconds, float Seconds)
	{
		return Seconds <= 0.f ? Target : FMath::FInterpConstantTo(Value, Target, DeltaSeconds, 1.f / Seconds);
	}
}

// ---- Game thread ----

void UDALocomotionAnimInstance::SetLocomotion(const FDALocomotionSet& InSet, uint32 Seed)
{
	using namespace DALocomotionPrivate;
	Set = InSet;
	Set.Idles.RemoveAll([](const TObjectPtr<UAnimSequenceBase>& Clip) { return Clip == nullptr; });
	Roll = Seed | 1u;
	Phase = Unit(Roll);
	ActiveIdleSlot = 0;
	IdleClip[0] = PickStandClip(nullptr);
	IdleClip[1] = nullptr;
	IdleTime[0] = IdleClip[0] ? Unit(Roll) * Length(IdleClip[0]) : 0.f;
	IdleWeight[0] = 1.f;
	IdleWeight[1] = 0.f;
	SmoothedSpeed = 0.f;
	MoveWeight = 0.f;
	bMoving = false;
}

void UDALocomotionAnimInstance::SetStandingClips(const TArray<UAnimSequenceBase*>& Clips)
{
	using namespace DALocomotionPrivate;
	TArray<TObjectPtr<UAnimSequenceBase>> NewClips;
	for (UAnimSequenceBase* Clip : Clips)
	{
		if (Clip)
		{
			NewClips.Add(Clip);
		}
	}
	if (NewClips == StandingClips)
	{
		return;
	}
	StandingClips = MoveTemp(NewClips);
	// Fade from whatever is playing into the new pool now, starting somewhere in the clip so neighbours aren't in step.
	if (UAnimSequenceBase* Clip = PickStandClip(nullptr))
	{
		CrossFadeTo(Clip, StandingClips.Num() > 0 ? Unit(Roll) * Length(Clip) : 0.f);
	}
}

UAnimSequenceBase* UDALocomotionAnimInstance::PickStandClip(const UAnimSequenceBase* Avoid)
{
	using namespace DALocomotionPrivate;
	const TArray<TObjectPtr<UAnimSequenceBase>>& Pool = StandPool();
	if (Pool.Num() == 0)
	{
		return nullptr;
	}
	int32 Index = static_cast<int32>(Next(Roll) % static_cast<uint32>(Pool.Num()));
	if (Pool.Num() > 1 && Pool[Index] == Avoid)
	{
		Index = (Index + 1) % Pool.Num();
	}
	return Pool[Index];
}

void UDALocomotionAnimInstance::CrossFadeTo(UAnimSequenceBase* Clip, float StartTime)
{
	const int32 Other = 1 - ActiveIdleSlot;
	IdleClip[Other] = Clip;
	IdleTime[Other] = StartTime;
	IdleWeight[Other] = 0.f;
	ActiveIdleSlot = Other;
}

void UDALocomotionAnimInstance::PlayAction(UAnimSequenceBase* Clip, bool bHold, float PlayRate)
{
	if (!Clip)
	{
		return;
	}
	Action.Clip = Clip;
	Action.Time = 0.f;
	Action.Rate = FMath::Max(0.05f, PlayRate);
	Action.bHold = bHold;
	ActionClipRef = Clip;
	// Keep the current weight so a new attack straight after another doesn't snap.
}

void UDALocomotionAnimInstance::SetLookTarget(const AActor* Target)
{
	LookTarget = Target;
}

void UDALocomotionAnimInstance::SetLookAtLimits(const FDALookAtLimits& InLimits)
{
	LookLimits = InLimits;
}

void UDALocomotionAnimInstance::UpdateLookAt(float DeltaSeconds)
{
	const APawn* Owner = TryGetPawnOwner();
	const AActor* Target = LookTarget.Get();
	const float YawScale = bMoving ? LookLimits.WalkingYawScale : 1.f;

	// Where the head wants to point: at the target's eyes if it can reach them, else straight ahead.
	FDALookAngles Desired;
	if (Owner && Target && Target != Owner)
	{
		const APawn* TargetPawn = Cast<APawn>(Target);
		const FVector TargetPoint = TargetPawn ? TargetPawn->GetPawnViewLocation() : Target->GetActorLocation();
		const FDALookAngles ToTarget = FDALookAtMath::AnglesTo(Owner->GetPawnViewLocation(), static_cast<float>(Owner->GetActorRotation().Yaw), TargetPoint);
		if (FDALookAtMath::CanReach(ToTarget, LookLimits, YawScale))
		{
			Desired = ToTarget;
		}
	}
	if (!bLookActive && Desired.IsNearlyZero())
	{
		return; // Facing front with nothing to look at: nothing to do, nothing for the proxy to apply.
	}

	LookCurrent = FDALookAtMath::StepToward(LookCurrent, Desired, LookLimits.TurnSmoothing, LookLimits.MaxTurnSpeed, DeltaSeconds);
	bLookActive = !(LookCurrent.IsNearlyZero() && Desired.IsNearlyZero());
	if (!bLookActive)
	{
		LookCurrent = FDALookAngles();
		LookHeadDelta = FQuat::Identity;
		LookEyeDelta = FQuat::Identity;
		return;
	}

	FDALookAngles Head;
	FDALookAngles Eyes;
	FDALookAtMath::Split(LookCurrent, LookLimits, YawScale, Head, Eyes);
	// Turns in the actor's frame (X forward, Z up), then into the mesh's frame, which is usually yawed -90.
	const FQuat HeadActor = FRotator(Head.Pitch, Head.Yaw, 0.f).Quaternion();
	const FQuat TotalActor = FRotator(Head.Pitch + Eyes.Pitch, Head.Yaw + Eyes.Yaw, 0.f).Quaternion();
	const FQuat EyeActor = HeadActor.Inverse() * TotalActor; // Eyes are under the head: only the extra turn.
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	const FQuat MeshInActor = Mesh ? Mesh->GetRelativeRotation().Quaternion() : FQuat::Identity;
	const FQuat ActorToMesh = MeshInActor.Inverse();
	LookHeadDelta = (ActorToMesh * HeadActor * MeshInActor).GetNormalized();
	LookEyeDelta = (ActorToMesh * EyeActor * MeshInActor).GetNormalized();
}

void UDALocomotionAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	using namespace DALocomotionPrivate;
	Layers.Reset();

	// Speed, smoothed: replicated movement arrives in steps, and the legs shouldn't.
	const APawn* Owner = TryGetPawnOwner();
	const float RawSpeed = Owner ? Owner->GetVelocity().Size2D() : 0.f;
	SmoothedSpeed = FMath::FInterpTo(SmoothedSpeed, RawSpeed, DeltaSeconds, SpeedSmoothing);

	// Start above 1.5x the threshold, stop below it: no flicker around one number.
	if (!Set.Walk)
	{
		bMoving = false;
	}
	else if (bMoving)
	{
		bMoving = SmoothedSpeed > IdleSpeedThreshold;
	}
	else
	{
		bMoving = SmoothedSpeed > IdleSpeedThreshold * 1.5f;
	}
	MoveWeight = Approach(MoveWeight, bMoving ? 1.f : 0.f, DeltaSeconds, BlendTime);

	// Walk and run share one phase, so the feet stay in step while they blend.
	const float WalkSpeed = FMath::Max(1.f, Set.WalkSpeed);
	const float RunSpeed = FMath::Max(WalkSpeed + 1.f, Set.RunSpeed);
	const float TargetRun = Set.Run ? FMath::Clamp((SmoothedSpeed - WalkSpeed) / (RunSpeed - WalkSpeed), 0.f, 1.f) : 0.f;
	RunAlpha = FMath::FInterpTo(RunAlpha, TargetRun, DeltaSeconds, 8.f);
	if (MoveWeight > 0.f && Set.Walk)
	{
		const float StrideSpeed = FMath::Lerp(WalkSpeed, RunSpeed, RunAlpha);
		// While slowing to a stop, keep stepping at the slowest rate rather than freezing mid-stride.
		const float Rate = FMath::Clamp(SmoothedSpeed / StrideSpeed, MinPlayRate, FMath::Max(MinPlayRate, MaxPlayRate)) * Set.CadenceScale;
		const float WalkLen = Length(Set.Walk);
		const float RunLen = Set.Run ? Length(Set.Run) : WalkLen;
		const float Cycle = FMath::Lerp(WalkLen, RunLen, RunAlpha) / FMath::Max(0.05f, Rate);
		Phase = FMath::Fmod(Phase + DeltaSeconds / FMath::Max(0.05f, Cycle), 1.f);
		Layers.Emplace(Set.Walk, Phase * WalkLen, MoveWeight * (1.f - RunAlpha));
		if (Set.Run && RunAlpha > 0.f)
		{
			Layers.Emplace(Set.Run, Phase * RunLen, MoveWeight * RunAlpha);
		}
	}

	// Standing: two slots cross-fading, a new random clip (idle, or work loop) each time the current one is nearly done.
	const float StandWeight = 1.f - MoveWeight;
	const TArray<TObjectPtr<UAnimSequenceBase>>& Pool = StandPool();
	if (Pool.Num() > 0)
	{
		const int32 Other = 1 - ActiveIdleSlot;
		for (int32 Slot = 0; Slot < 2; ++Slot)
		{
			if (IdleClip[Slot])
			{
				IdleTime[Slot] += DeltaSeconds;
			}
		}
		if (!IdleClip[ActiveIdleSlot])
		{
			IdleClip[ActiveIdleSlot] = PickStandClip(nullptr);
			IdleTime[ActiveIdleSlot] = 0.f;
		}
		const float ActiveLen = Length(IdleClip[ActiveIdleSlot]);
		if (Pool.Num() > 1 && IdleTime[ActiveIdleSlot] >= ActiveLen - IdleBlendTime && IdleWeight[Other] <= 0.f)
		{
			CrossFadeTo(PickStandClip(IdleClip[ActiveIdleSlot]), 0.f);
		}
		IdleWeight[ActiveIdleSlot] = Approach(IdleWeight[ActiveIdleSlot], 1.f, DeltaSeconds, IdleBlendTime);
		IdleWeight[1 - ActiveIdleSlot] = Approach(IdleWeight[1 - ActiveIdleSlot], 0.f, DeltaSeconds, IdleBlendTime);
		for (int32 Slot = 0; Slot < 2; ++Slot)
		{
			if (IdleWeight[Slot] > 0.f && IdleClip[Slot])
			{
				UAnimSequenceBase* Clip = IdleClip[Slot];
				Layers.Emplace(Clip, Wrap(IdleTime[Slot], Length(Clip)), StandWeight * IdleWeight[Slot]);
			}
		}
	}
	else if (Set.Walk && StandWeight > 0.f)
	{
		// No idle clip: stand mid-stride rather than in the bind pose.
		Layers.Emplace(Set.Walk, Phase * Length(Set.Walk), StandWeight);
	}

	// One-shot action over everything.
	if (Action.Clip)
	{
		const float Len = Length(Action.Clip);
		Action.Time += DeltaSeconds * Action.Rate;
		const bool bEnding = !Action.bHold && Action.Time >= Len - ActionBlendTime;
		Action.Weight = Approach(Action.Weight, bEnding ? 0.f : 1.f, DeltaSeconds, ActionBlendTime);
		if (bEnding && Action.Weight <= 0.f)
		{
			Action = FActionState();
			ActionClipRef = nullptr;
		}
		else
		{
			for (FDAPoseLayer& Layer : Layers)
			{
				Layer.Weight *= 1.f - Action.Weight;
			}
			Layers.Emplace(Action.Clip, FMath::Min(Action.Time, Len), Action.Weight);
		}
	}
	Layers.RemoveAll([](const FDAPoseLayer& Layer) { return Layer.Weight <= KINDA_SMALL_NUMBER || !Layer.Clip; });

	UpdateLookAt(DeltaSeconds);
}

FAnimInstanceProxy* UDALocomotionAnimInstance::CreateAnimInstanceProxy()
{
	return new FDALocomotionAnimProxy(this);
}

void UDALocomotionAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete static_cast<FDALocomotionAnimProxy*>(InProxy);
}

// ---- Proxy (may run off the game thread) ----

void FDALocomotionAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const UDALocomotionAnimInstance* Instance = Cast<UDALocomotionAnimInstance>(InAnimInstance))
	{
		Layers = Instance->GetLayers();
		Posture = Instance->GetPosture();
		bLooking = Instance->IsLooking();
		if (bLooking)
		{
			LookHeadDelta = Instance->GetLookHeadDelta();
			LookEyeDelta = Instance->GetLookEyeDelta();
			LookHeadBones = Instance->GetLookAtLimits().HeadBones;
			LookEyeBones = Instance->GetLookAtLimits().EyeBones;
		}
	}
}

bool FDALocomotionAnimProxy::Evaluate(FPoseContext& Output)
{
	float AccumulatedWeight = 0.f;
	FPoseContext Accumulated(Output);
	for (const FDAPoseLayer& Layer : Layers)
	{
		if (!Layer.Clip || Layer.Weight <= KINDA_SMALL_NUMBER)
		{
			continue;
		}
		FPoseContext Sample(Output);
		FAnimationPoseData SampleData(Sample);
		Layer.Clip->GetAnimationPose(SampleData, FAnimExtractContext(static_cast<double>(Layer.Time), false));
		if (AccumulatedWeight <= 0.f)
		{
			Accumulated.Pose = Sample.Pose;
			Accumulated.Curve = Sample.Curve;
			Accumulated.CustomAttributes = Sample.CustomAttributes;
			AccumulatedWeight = Layer.Weight;
			continue;
		}
		// Running weighted average: what's accumulated so far against this layer.
		const float WeightOfAccumulated = AccumulatedWeight / (AccumulatedWeight + Layer.Weight);
		FPoseContext Blended(Output);
		FAnimationPoseData AccumulatedData(Accumulated);
		FAnimationPoseData BlendedData(Blended);
		FAnimationRuntime::BlendTwoPosesTogether(AccumulatedData, SampleData, WeightOfAccumulated, BlendedData);
		Accumulated.Pose = Blended.Pose;
		Accumulated.Curve = Blended.Curve;
		Accumulated.CustomAttributes = Blended.CustomAttributes;
		AccumulatedWeight += Layer.Weight;
	}

	if (AccumulatedWeight <= 0.f)
	{
		Output.ResetToRefPose();
	}
	else
	{
		Output.Pose = Accumulated.Pose;
		Output.Curve = Accumulated.Curve;
		Output.CustomAttributes = Accumulated.CustomAttributes;
	}

	if (Posture.Num() > 0)
	{
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		for (const FDABoneOffset& Offset : Posture)
		{
			const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(Offset.Bone);
			if (MeshIndex == INDEX_NONE)
			{
				continue;
			}
			const FCompactPoseBoneIndex Index = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
			if (Index.IsValid())
			{
				FTransform& Local = Output.Pose[Index];
				Local.SetRotation((Local.GetRotation() * FQuat(Offset.Rotation)).GetNormalized());
			}
		}
	}

	if (bLooking)
	{
		ApplyLookAt(Output);
	}
	return true;
}

void FDALocomotionAnimProxy::ApplyLookAt(FPoseContext& Output) const
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	struct FTurn
	{
		FCompactPoseBoneIndex Index;
		FQuat Delta;
	};
	TArray<FTurn, TInlineAllocator<8>> Turns;

	auto Find = [&Bones](FName Name) -> FCompactPoseBoneIndex
	{
		const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(Name);
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	};

	// Shares over the bones this skeleton (and LOD) has, scaled to one whole turn.
	float ShareSum = 0.f;
	for (const FDALookBone& LookBone : LookHeadBones)
	{
		if (LookBone.Share > 0.f && Find(LookBone.Bone).IsValid())
		{
			ShareSum += LookBone.Share;
		}
	}
	if (ShareSum > 0.f)
	{
		for (const FDALookBone& LookBone : LookHeadBones)
		{
			const FCompactPoseBoneIndex Index = Find(LookBone.Bone);
			if (LookBone.Share > 0.f && Index.IsValid())
			{
				Turns.Add({ Index, FQuat::Slerp(FQuat::Identity, LookHeadDelta, FMath::Clamp(LookBone.Share / ShareSum, 0.f, 1.f)) });
			}
		}
	}
	if (!LookEyeDelta.Equals(FQuat::Identity, 1.e-4f))
	{
		for (const FName& EyeBone : LookEyeBones)
		{
			const FCompactPoseBoneIndex Index = Find(EyeBone);
			if (Index.IsValid())
			{
				Turns.Add({ Index, LookEyeDelta });
			}
		}
	}
	if (Turns.Num() == 0)
	{
		return;
	}

	// Each bone turns about its own joint by its delta in component space. With P the parent's component rotation
	// (before any look turn) the new local rotation is P^-1 * D * P * Local; bones below a turned bone follow it, so a
	// head under a turned neck ends up with the neck's turn plus its own.
	FCSPose<FCompactPose> ComponentPose;
	ComponentPose.InitPose(Output.Pose);
	TArray<FQuat, TInlineAllocator<8>> LocalDeltas;
	for (const FTurn& Turn : Turns)
	{
		const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Turn.Index);
		const FQuat ParentRotation = Parent.IsValid() ? ComponentPose.GetComponentSpaceTransform(Parent).GetRotation() : FQuat::Identity;
		LocalDeltas.Add(ParentRotation.Inverse() * Turn.Delta * ParentRotation);
	}
	for (int32 Index = 0; Index < Turns.Num(); ++Index)
	{
		FTransform& Local = Output.Pose[Turns[Index].Index];
		Local.SetRotation((LocalDeltas[Index] * Local.GetRotation()).GetNormalized());
	}
}
