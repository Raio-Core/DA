// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Wildlife/DACreatureBodyComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/DALocomotionAnimInstance.h"
#include "Animation/DASmoothBodies.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DAEncounters.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Wildlife/DACreatureLooks.h"
#include "Wildlife/DAWildlifeSettings.h"

UDACreatureBodyComponent::UDACreatureBodyComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

ACharacter* UDACreatureBodyComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

UDALocomotionAnimInstance* UDACreatureBodyComponent::GetAnim() const
{
	const ACharacter* Character = GetCharacter();
	return Character && Character->GetMesh() ? Cast<UDALocomotionAnimInstance>(Character->GetMesh()->GetAnimInstance()) : nullptr;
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

	// Heavier starts, stops and turns. The server's movement is what everyone sees, so this applies everywhere.
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	Movement->bRequestedMoveUseAcceleration = true;
	Movement->MaxAcceleration = Look->Acceleration;
	Movement->BrakingDecelerationWalking = Look->Braking;
	Movement->RotationRate = FRotator(0.f, Look->TurnRate, 0.f);

	const FDACreaturePerformance& Perf = Settings->Performance;
	FDASmoothBodies::ApplyMeshPerformance(*Body, Perf.bUpdateRateOptimizations, Perf.bOnlyAnimateWhenSeen, Perf.DrawDistance,
		Perf.MinLOD, Perf.bCastShadows, Perf.bFixedBounds);
	FDASmoothBodies::SmoothReplicatedMovement(*Movement, Character->GetNetUpdateFrequency());

	// A dedicated server draws nothing: it needs the mesh for the capsule and bones, never the clips.
	bAnimate = Character->GetNetMode() != NM_DedicatedServer;
	if (!bAnimate)
	{
		return true;
	}
	FDALocomotionSet Set;
	for (const TSoftObjectPtr<UAnimSequenceBase>& Idle : Look->IdleAnims)
	{
		if (UAnimSequenceBase* Clip = Idle.LoadSynchronous())
		{
			Set.Idles.Add(Clip);
		}
	}
	Set.Walk = Look->WalkAnim.LoadSynchronous();
	Set.Run = Look->RunAnim.LoadSynchronous();
	Set.WalkSpeed = Look->WalkAnimSpeed;
	Set.RunSpeed = Look->RunAnimSpeed;
	DeathAnim = Look->DeathAnim.LoadSynchronous();
	for (const TPair<FName, TSoftObjectPtr<UAnimSequenceBase>>& Attack : Look->AttackAnims)
	{
		if (UAnimSequenceBase* Clip = Attack.Value.LoadSynchronous())
		{
			AttackAnims.Add(Attack.Key, Clip);
		}
	}
	bAnimate = Set.Idles.Num() > 0 || Set.Walk;
	if (bAnimate)
	{
		Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		Body->SetAnimInstanceClass(UDALocomotionAnimInstance::StaticClass());
		if (UDALocomotionAnimInstance* Anim = GetAnim())
		{
			Anim->BlendTime = BlendTime;
			Anim->SpeedSmoothing = SpeedSmoothing;
			Anim->MinPlayRate = MinAnimPlayRate;
			Anim->MaxPlayRate = MaxAnimPlayRate;
			Anim->SetLocomotion(Set, Seed);
		}
	}
	return true;
}

bool UDACreatureBodyComponent::PlayAttack(FName AttackName)
{
	UDALocomotionAnimInstance* Anim = bAnimate ? GetAnim() : nullptr;
	if (!Anim)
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
	Anim->PlayAction(*Found);
	return true;
}

bool UDACreatureBodyComponent::PlayDeath()
{
	UDALocomotionAnimInstance* Anim = bAnimate ? GetAnim() : nullptr;
	if (!Anim || !DeathAnim)
	{
		return false;
	}
	Anim->PlayAction(DeathAnim, /*bHold*/ true);
	return true;
}
