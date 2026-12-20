// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/DALookAt.h"
#include "DALocomotionAnimInstance.generated.h"

class UAnimSequenceBase;

/** A local rotation added to one bone after the clips are blended: a stoop, a raised chin, a lean. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDABoneOffset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	FName Bone;

	/** In the bone's own space, degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	FRotator Rotation = FRotator::ZeroRotator;
};

/** The clips one body moves with, and how fast its feet travel in each. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDALocomotionSet
{
	GENERATED_BODY()

	/** Played standing still, one after another with a cross-fade (breathe, look around, shift weight...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TArray<TObjectPtr<UAnimSequenceBase>> Idles;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TObjectPtr<UAnimSequenceBase> Walk;

	/** Empty = the walk just plays faster. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TObjectPtr<UAnimSequenceBase> Run;

	/** Speed the feet move at in Walk and Run at normal play rate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion", meta = (ClampMin = "1.0", Units = "cm/s"))
	float WalkSpeed = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion", meta = (ClampMin = "1.0", Units = "cm/s"))
	float RunSpeed = 350.f;

	/** Steps faster (>1) or slower (<1) than the speed alone asks for: shorter or longer strides. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion", meta = (ClampMin = "0.5", ClampMax = "2.0"))
	float CadenceScale = 1.f;

	/** Posture: rotations added to bones on top of every clip. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion")
	TArray<FDABoneOffset> Posture;
};

/** One clip sampled into the final pose. */
USTRUCT()
struct DAGAMEPLAY_API FDAPoseLayer
{
	GENERATED_BODY()

	FDAPoseLayer() = default;
	FDAPoseLayer(UAnimSequenceBase* InClip, float InTime, float InWeight) : Clip(InClip), Time(InTime), Weight(InWeight) {}

	UPROPERTY()
	TObjectPtr<UAnimSequenceBase> Clip;

	float Time = 0.f;
	float Weight = 0.f;
};

/** Hands the layers picked on the game thread to the pose evaluation. */
USTRUCT()
struct DAGAMEPLAY_API FDALocomotionAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FDALocomotionAnimProxy() = default;
	explicit FDALocomotionAnimProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	/** Turns the head, neck and eye bones by the look-at deltas. */
	void ApplyLookAt(FPoseContext& Output) const;

	TArray<FDAPoseLayer> Layers;
	TArray<FDABoneOffset> Posture;

	/** Look-at turn in component space, applied after posture. Identity = not looking (no cost). */
	bool bLooking = false;
	FQuat LookHeadDelta = FQuat::Identity;
	FQuat LookEyeDelta = FQuat::Identity;
	TArray<FDALookBone> LookHeadBones;
	TArray<FName> LookEyeBones;
};

/**
 * Animation for crowds without an Animation Blueprint: blends idles, walk and run by the owner's speed (walk and run
 * kept in step, so blending between them never trips), cross-fades between idles, plays one-shot actions (attacks,
 * a death that holds its last frame) over the top with a fade, and adds a per-body posture. Speed is smoothed, and
 * starting or stopping fades over BlendTime, so replicated movement that arrives in steps doesn't make the legs
 * stutter. Set it as the mesh's anim class, then call SetLocomotion.
 */
UCLASS(Transient, NotBlueprintable)
class DAGAMEPLAY_API UDALocomotionAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Clips and posture for this body. Seed varies where idles and strides start, so neighbours don't move in step. */
	void SetLocomotion(const FDALocomotionSet& InSet, uint32 Seed);

	/** Plays Clip once over the locomotion, fading in and out. bHold keeps the last frame (death). */
	void PlayAction(UAnimSequenceBase* Clip, bool bHold = false, float PlayRate = 1.f);

	bool IsPlayingAction() const { return Action.Clip != nullptr; }

	/**
	 * Turns the head (and eyes, if the skeleton has eye bones) toward Target's eyes, within the look limits, eased.
	 * Null lets go and the head turns back to the front. Cosmetic: call it on clients only.
	 */
	void SetLookTarget(const AActor* Target);
	const AActor* GetLookTarget() const { return LookTarget.Get(); }

	/** How far and how fast the head and eyes turn, and which bones do it. */
	void SetLookAtLimits(const FDALookAtLimits& InLimits);
	const FDALookAtLimits& GetLookAtLimits() const { return LookLimits; }

	/** True while the head is turned at all (looking, or still turning back to the front). */
	bool IsLooking() const { return bLookActive; }
	const FQuat& GetLookHeadDelta() const { return LookHeadDelta; }
	const FQuat& GetLookEyeDelta() const { return LookEyeDelta; }

	/**
	 * Clips to loop while standing instead of the idles (a work loop: chopping, digging, chatting at a stall), played in
	 * random order with a cross-fade. Cross-fades in from whatever is playing now. Empty = back to the idles.
	 */
	void SetStandingClips(const TArray<UAnimSequenceBase*>& Clips);

	bool HasStandingClips() const { return StandingClips.Num() > 0; }

	/** Seconds to fade between standing and moving, and between idles. */
	float BlendTime = 0.25f;
	float IdleBlendTime = 0.5f;
	float ActionBlendTime = 0.12f;

	/** Below this (smoothed) speed the body stands. It starts walking again only above 1.5x this. */
	float IdleSpeedThreshold = 12.f;

	/** How quickly the smoothed speed follows the real one (per second). Lower = smoother, laggier. */
	float SpeedSmoothing = 6.f;

	/** Walk and run play rates are kept within these, so a crawl or a sprint never looks absurd. */
	float MinPlayRate = 0.6f;
	float MaxPlayRate = 1.7f;

	const TArray<FDAPoseLayer>& GetLayers() const { return Layers; }
	const TArray<FDABoneOffset>& GetPosture() const { return Set.Posture; }

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	struct FActionState
	{
		TObjectPtr<UAnimSequenceBase> Clip;
		float Time = 0.f;
		float Weight = 0.f;
		float Rate = 1.f;
		bool bHold = false;
	};

	UPROPERTY(Transient)
	FDALocomotionSet Set;

	UPROPERTY(Transient)
	TArray<FDAPoseLayer> Layers;

	/** Strong reference to the action clip while it plays. */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> ActionClipRef;

	FActionState Action;

	/** Game thread: eases the head toward the look target and works out the bone turns the proxy applies. */
	void UpdateLookAt(float DeltaSeconds);

	FDALookAtLimits LookLimits;
	TWeakObjectPtr<const AActor> LookTarget;
	FDALookAngles LookCurrent;
	FQuat LookHeadDelta = FQuat::Identity;
	FQuat LookEyeDelta = FQuat::Identity;
	bool bLookActive = false;

	float SmoothedSpeed = 0.f;
	float MoveWeight = 0.f;
	float RunAlpha = 0.f;
	float Phase = 0.f;
	bool bMoving = false;

	/** Work loop that replaces the idles while standing (SetStandingClips). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequenceBase>> StandingClips;

	/** The clips standing still picks from: the work loop if set, else the idles. */
	const TArray<TObjectPtr<UAnimSequenceBase>>& StandPool() const { return StandingClips.Num() > 0 ? StandingClips : Set.Idles; }

	/** Starts Clip in the slot that is not active and makes it active (the old one fades out). */
	void CrossFadeTo(UAnimSequenceBase* Clip, float StartTime);

	/** A random clip from the stand pool, not Avoid if there is another. */
	UAnimSequenceBase* PickStandClip(const UAnimSequenceBase* Avoid);

	/** Two standing slots that cross-fade (idles or the work loop). */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> IdleClip[2];
	float IdleTime[2] = { 0.f, 0.f };
	float IdleWeight[2] = { 0.f, 0.f };
	int32 ActiveIdleSlot = 0;
	uint32 Roll = 1;
};
