// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Wildlife/DACreatureBodyComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/DALocomotionAnimInstance.h"
#include "Animation/DASmoothBodies.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DAEncounters.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Wildlife/DACreatureLooks.h"
#include "Wildlife/DAWildlifeSettings.h"

namespace DACreatureBodyPrivate
{
	/** A missing pack touches every enemy that spawns: say so once per asset, not once per enemy. */
	bool FirstReport(const FString& Path)
	{
		static TSet<FString> Reported;
		bool bAlready = false;
		Reported.Add(Path, &bAlready);
		return !bAlready;
	}

	constexpr float ToppledPitch = 80.f;
}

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
	bPropBody = Look->Mesh.IsNull(); // The moving roots: all props, no skeletal mesh.
	if (!bPropBody && !FPackageName::DoesPackageExist(Look->Mesh.GetLongPackageName()))
	{
		return false; // The pack isn't on this machine.
	}
	USkeletalMesh* MeshAsset = Look->Mesh.LoadSynchronous();
	if (!MeshAsset && !bPropBody)
	{
		return false;
	}
	bHasLook = true;

	if (Look->CapsuleRadius > 0.f && Look->CapsuleHalfHeight > 0.f)
	{
		Character->GetCapsuleComponent()->SetCapsuleSize(Look->CapsuleRadius, FMath::Max(Look->CapsuleRadius, Look->CapsuleHalfHeight));
	}
	if (MeshAsset)
	{
		Body->SetSkeletalMesh(MeshAsset);
	}
	Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, Look->MeshHeight), FRotator(0.f, Look->MeshYaw, 0.f));
	Body->SetRelativeScale3D(FVector(Look->Scale));
	// Movement smoothing on other machines puts the mesh back at this cached offset: without it, bodies float and face sideways there.
	Character->CacheInitialMeshOffset(Body->GetRelativeLocation(), Body->GetRelativeRotation());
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
	AddOutfitAndProps(*Look, Perf);
	if (bPropBody)
	{
		bAnimate = false;
		return true;
	}
	FDALocomotionSet Set;
	for (const TSoftObjectPtr<UAnimSequenceBase>& Idle : Look->IdleAnims)
	{
		if (UAnimSequenceBase* Clip = LoadClip(Idle, MeshAsset))
		{
			Set.Idles.Add(Clip);
		}
	}
	Set.Walk = LoadClip(Look->WalkAnim, MeshAsset);
	Set.Run = LoadClip(Look->RunAnim, MeshAsset);
	Set.WalkSpeed = Look->WalkAnimSpeed;
	Set.RunSpeed = Look->RunAnimSpeed;
	DeathAnim = LoadClip(Look->DeathAnim, MeshAsset);
	for (const TPair<FName, TSoftObjectPtr<UAnimSequenceBase>>& Attack : Look->AttackAnims)
	{
		if (UAnimSequenceBase* Clip = LoadClip(Attack.Value, MeshAsset))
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

UAnimSequenceBase* UDACreatureBodyComponent::LoadClip(const TSoftObjectPtr<UAnimSequenceBase>& Ref, const USkeletalMesh* Body) const
{
	if (Ref.IsNull())
	{
		return nullptr;
	}
	UAnimSequenceBase* Clip = Ref.LoadSynchronous();
	if (Clip && FDASmoothBodies::CanPlayOn(Clip, Body))
	{
		return Clip;
	}
	if (DACreatureBodyPrivate::FirstReport(Ref.ToString() + GetPathNameSafe(Body)))
	{
		UE_LOG(LogDAEncounters, Warning, TEXT("Creature clip %s %s %s; skipped."), *Ref.ToString(),
			Clip ? TEXT("is on a skeleton not linked to (run scripts/editor/link_enemy_skeletons.py)") : TEXT("did not load for"), *GetNameSafe(Body));
	}
	return nullptr;
}

void UDACreatureBodyComponent::AddOutfitAndProps(const FDACreatureLook& Look, const FDACreaturePerformance& Perf)
{
	ACharacter* Character = GetCharacter();
	USkeletalMeshComponent* Body = Character->GetMesh();
	for (const TSoftObjectPtr<USkeletalMesh>& Ref : Look.Outfit)
	{
		USkeletalMesh* Piece = Ref.LoadSynchronous();
		if (!Piece)
		{
			if (DACreatureBodyPrivate::FirstReport(Ref.ToString()))
			{
				UE_LOG(LogDAEncounters, Warning, TEXT("Creature outfit piece %s did not load (is the pack in Content?)."), *Ref.ToString());
			}
			continue;
		}
		USkeletalMeshComponent* Cloth = NewObject<USkeletalMeshComponent>(Character, NAME_None, RF_Transient);
		Cloth->SetupAttachment(Body);
		Cloth->SetSkeletalMesh(Piece);
		Cloth->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// Follows the body's pose and bounds, so it needs no update rate settings of its own.
		Cloth->SetLeaderPoseComponent(Body);
		Cloth->bUseBoundsFromLeaderPoseComponent = true;
		Cloth->bDisableClothSimulation = true;
		FDASmoothBodies::ApplyMeshPerformance(*Cloth, /*bUpdateRateOptimizations*/ false, Perf.bOnlyAnimateWhenSeen, Perf.DrawDistance,
			Perf.MinLOD, Perf.bCastShadows, Perf.bFixedBounds);
		Cloth->RegisterComponent();
		Worn.Add(Cloth);
	}
	for (const FDACreatureProp& Prop : Look.Props)
	{
		UStaticMesh* PropMesh = Prop.Mesh.LoadSynchronous();
		const bool bSocketFound = Prop.Socket.IsNone() || Body->DoesSocketExist(Prop.Socket);
		if (!PropMesh || !bSocketFound)
		{
			if (DACreatureBodyPrivate::FirstReport(Prop.Mesh.ToString() + Prop.Socket.ToString()))
			{
				UE_LOG(LogDAEncounters, Warning, TEXT("Creature prop %s %s (%s)."), *Prop.Mesh.ToString(),
					PropMesh ? TEXT("has no such bone or socket to hang from") : TEXT("did not load; is the pack in Content?"), *Prop.Socket.ToString());
			}
			continue;
		}
		UStaticMeshComponent* Held = NewObject<UStaticMeshComponent>(Character, NAME_None, RF_Transient);
		Held->SetupAttachment(Body, Prop.Socket);
		Held->SetStaticMesh(PropMesh);
		Held->SetRelativeTransform(Prop.GetRelativeTransform(PropMesh->GetBoundingBox()));
		// The telegraph decides what an attack hits, never the weapon model.
		Held->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Held->SetGenerateOverlapEvents(false);
		Held->SetCanEverAffectNavigation(false);
		Held->SetCastShadow(Perf.bCastShadows);
		if (Perf.DrawDistance > 0.f)
		{
			Held->SetCachedMaxDrawDistance(Perf.DrawDistance);
		}
		Held->RegisterComponent();
		Worn.Add(Held);
	}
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
	if (bPropBody && bHasLook)
	{
		if (ACharacter* Character = GetCharacter())
		{
			USkeletalMeshComponent* Body = Character->GetMesh();
			Body->AddLocalRotation(FRotator(DACreatureBodyPrivate::ToppledPitch, 0.f, 0.f));
			Character->CacheInitialMeshOffset(Body->GetRelativeLocation(), Body->GetRelativeRotation());
		}
		return true;
	}
	UDALocomotionAnimInstance* Anim = bAnimate ? GetAnim() : nullptr;
	if (!Anim || !DeathAnim)
	{
		return false;
	}
	Anim->PlayAction(DeathAnim, /*bHold*/ true);
	return true;
}
