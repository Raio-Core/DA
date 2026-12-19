// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Wildlife/DACreatureBodyComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DAEncounters.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInterface.h"
#include "Wildlife/DACreatureLooks.h"
#include "Wildlife/DAWildlifeSettings.h"

UDACreatureBodyComponent::UDACreatureBodyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	// Ten checks a second is plenty to switch between idle, walk and run.
	PrimaryComponentTick.TickInterval = 0.1f;
}

ACharacter* UDACreatureBodyComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

bool UDACreatureBodyComponent::ApplyLook(FName CreatureId, uint32 Seed)
{
	const UDAWildlifeSettings* Settings = GetDefault<UDAWildlifeSettings>();
	ACharacter* Character = GetCharacter();
	if (bHasLook || !Settings->bCreatureLooksEnabled || !Character || CreatureId.IsNone())
	{
		return bHasLook;
	}
	USkeletalMeshComponent* Body = Character->GetMesh();
	if (!Body || Body->GetSkeletalMeshAsset())
	{
		return false; // A Blueprint look is already there.
	}
	const FDACreatureLook* Look = FDACreatureLooks::Pick(FDACreatureLooks::Get(), CreatureId, Seed);
	if (!Look)
	{
		return false;
	}
	USkeletalMesh* MeshAsset = Look->Mesh.LoadSynchronous();
	if (!MeshAsset)
	{
		UE_LOG(LogDAEncounters, Warning, TEXT("%s: creature mesh %s did not load (is the pack in Content?)."), *Character->GetName(), *Look->Mesh.ToString());
		return false;
	}
	bHasLook = true;

	if (Look->CapsuleRadius > 0.f && Look->CapsuleHalfHeight > 0.f)
	{
		Character->GetCapsuleComponent()->SetCapsuleSize(Look->CapsuleRadius, FMath::Max(Look->CapsuleRadius, Look->CapsuleHalfHeight));
	}
	Body->SetSkeletalMesh(MeshAsset);
	Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, Look->MeshHeight), FRotator(0.f, Look->MeshYaw, 0.f));
	Body->SetRelativeScale3D(FVector(Look->Scale));
	for (int32 Slot = 0; Slot < Look->Materials.Num(); ++Slot)
	{
		if (UMaterialInterface* Material = Look->Materials[Slot].LoadSynchronous())
		{
			Body->SetMaterial(Slot, Material);
		}
	}

	const FDACreaturePerformance& Perf = Settings->Performance;
	Body->bEnableUpdateRateOptimizations = Perf.bUpdateRateOptimizations;
	Body->VisibilityBasedAnimTickOption = Perf.bOnlyAnimateWhenSeen
		? EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered
		: EVisibilityBasedAnimTickOption::AlwaysTickPose;
	Body->LDMaxDrawDistance = Perf.DrawDistance;
	Body->SetCachedMaxDrawDistance(Perf.DrawDistance);
	if (Perf.MinLOD > 0)
	{
		Body->bOverrideMinLod = true;
		Body->SetMinLOD(Perf.MinLOD);
	}
	Body->SetCastShadow(Perf.bCastShadows);
	Body->bComponentUseFixedSkelBounds = Perf.bFixedBounds;
	Body->SetGenerateOverlapEvents(false);

	// A dedicated server draws nothing: it needs the mesh for the capsule and bones, never the clips.
	bAnimate = Character->GetNetMode() != NM_DedicatedServer;
	if (bAnimate)
	{
		for (const TSoftObjectPtr<UAnimSequenceBase>& Idle : Look->IdleAnims)
		{
			if (UAnimSequenceBase* Clip = Idle.LoadSynchronous())
			{
				IdleAnims.Add(Clip);
			}
		}
		WalkAnim = Look->WalkAnim.LoadSynchronous();
		RunAnim = Look->RunAnim.LoadSynchronous();
		DeathAnim = Look->DeathAnim.LoadSynchronous();
		for (const TPair<FName, TSoftObjectPtr<UAnimSequenceBase>>& Attack : Look->AttackAnims)
		{
			if (UAnimSequenceBase* Clip = Attack.Value.LoadSynchronous())
			{
				AttackAnims.Add(Attack.Key, Clip);
			}
		}
		WalkAnimSpeed = Look->WalkAnimSpeed;
		RunAnimSpeed = Look->RunAnimSpeed;
		IdleRoll = Seed;
		bAnimate = IdleAnims.Num() > 0 || WalkAnim;
	}
	if (bAnimate)
	{
		Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		SetComponentTickEnabled(true);
		UpdateLocomotion();
	}
	return true;
}

void UDACreatureBodyComponent::Play(UAnimSequenceBase* Clip, bool bLoop, float Rate, bool bRandomStart)
{
	ACharacter* Character = GetCharacter();
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	if (!Body || !Clip)
	{
		return;
	}
	CurrentClip = Clip;
	Body->PlayAnimation(Clip, bLoop);
	if (UAnimSingleNodeInstance* Node = Body->GetSingleNodeInstance())
	{
		Node->SetPlayRate(Rate);
		if (bRandomStart)
		{
			// Animals of a herd don't breathe and step in unison.
			Node->SetPosition(FMath::FRand() * Clip->GetPlayLength(), false);
		}
	}
}

bool UDACreatureBodyComponent::PlayAttack(FName AttackName)
{
	if (!bAnimate || bDead)
	{
		return false;
	}
	TObjectPtr<UAnimSequenceBase>* Found = AttackAnims.Find(AttackName);
	if (!Found)
	{
		Found = AttackAnims.Find(TEXT("*"));
	}
	if (!Found || !*Found)
	{
		return false;
	}
	Play(*Found, false, 1.f, false);
	bInAction = true;
	ClipEndsAt = GetWorld()->GetTimeSeconds() + (*Found)->GetPlayLength();
	return true;
}

bool UDACreatureBodyComponent::PlayDeath()
{
	if (!bAnimate || !DeathAnim)
	{
		return false;
	}
	bDead = true;
	Play(DeathAnim, false, 1.f, false);
	SetComponentTickEnabled(false);
	return true;
}

void UDACreatureBodyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bAnimate && !bDead)
	{
		UpdateLocomotion();
	}
}

void UDACreatureBodyComponent::UpdateLocomotion()
{
	ACharacter* Character = GetCharacter();
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	if (!Body)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (bInAction)
	{
		if (Now < ClipEndsAt)
		{
			return;
		}
		bInAction = false;
		CurrentClip = nullptr;
	}

	const float Speed = Character->GetVelocity().Size2D();
	if (WalkAnim && Speed > IdleSpeedThreshold)
	{
		const bool bRun = RunAnim && Speed > 0.5f * (WalkAnimSpeed + RunAnimSpeed);
		UAnimSequenceBase* Wanted = bRun ? RunAnim.Get() : WalkAnim.Get();
		const float Rate = FMath::Clamp(Speed / (bRun ? RunAnimSpeed : WalkAnimSpeed), MinAnimPlayRate, FMath::Max(MinAnimPlayRate, MaxAnimPlayRate));
		if (Wanted != CurrentClip)
		{
			Play(Wanted, true, Rate, true);
		}
		else if (UAnimSingleNodeInstance* Node = Body->GetSingleNodeInstance())
		{
			Node->SetPlayRate(Rate);
		}
		return;
	}

	// Standing: play idles one after another, a different one each time where there are several.
	const bool bPlayingIdle = CurrentClip && IdleAnims.Contains(CurrentClip);
	if (IdleAnims.Num() == 0)
	{
		if (WalkAnim && CurrentClip != WalkAnim)
		{
			Play(WalkAnim, true, 0.f, true); // Frozen mid-stride beats a T-pose.
		}
		return;
	}
	if (!bPlayingIdle || Now >= ClipEndsAt)
	{
		IdleRoll = IdleRoll * 1664525u + 1013904223u;
		UAnimSequenceBase* Next = IdleAnims[(IdleRoll >> 8) % static_cast<uint32>(IdleAnims.Num())];
		const bool bFirst = !bPlayingIdle;
		Play(Next, true, 1.f, bFirst);
		ClipEndsAt = Now + Next->GetPlayLength();
	}
}
