// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "SimulationNpc/DASimulationNpc.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DANpcArchetype.h"
#include "DANpcSimulationSubsystem.h"
#include "DASimulationSettings.h"
#include "DAPlayerState.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "Zones/DAZoneRiskSubsystem.h"

FDAOnNpcTalkNative ADASimulationNpc::OnTalkNative;

ADASimulationNpc::ADASimulationNpc()
{
	bReplicates = true;
	SetNetUpdateFrequency(10.f);
	SetMinNetUpdateFrequency(5.f);

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	// Same proportions as the template characters, so mannequin-sized meshes stand on the floor facing forward.
	// A Blueprint subclass can move these for a pack whose meshes are built differently.
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));
	// Far-off bodies skip bone updates when nobody can see them.
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	// No controller drives these yet; this lets them fall to the ground and stand on it.
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);

	AbilitySystemComponent = CreateDefaultSubobject<UDAAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	// No owning client, so the owner-only detail of Mixed would never be sent anywhere.
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
	AttributeSet = CreateDefaultSubobject<UDAAttributeSet>(TEXT("AttributeSet"));
}

void ADASimulationNpc::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADASimulationNpc, NpcId);
	DOREPLIFETIME(ADASimulationNpc, HomeRegion);
	DOREPLIFETIME(ADASimulationNpc, Title);
	DOREPLIFETIME(ADASimulationNpc, Archetype);
	DOREPLIFETIME(ADASimulationNpc, bCanTalk);
	DOREPLIFETIME(ADASimulationNpc, bDead);
}

UAbilitySystemComponent* ADASimulationNpc::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ADASimulationNpc::InitFromRecord(const FDANpcRecord& Record, const UDANpcArchetype* InArchetype, const FText& InTitle)
{
	NpcId = Record.Id;
	HomeRegion = Record.HomeRegion;
	Archetype = InArchetype;
	Title = InTitle;
}

void ADASimulationNpc::BeginPlay()
{
	Super::BeginPlay();
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	ApplyVisuals();
	if (HasAuthority())
	{
		if (Archetype && Archetype->DefaultAttributesEffect)
		{
			AbilitySystemComponent->ApplyDefaultAttributes(Archetype->DefaultAttributesEffect);
		}
		AttributeSet->OnOutOfHealth.AddUObject(this, &ADASimulationNpc::HandleOutOfHealth);
	}
}

void ADASimulationNpc::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	AttributeSet->OnOutOfHealth.RemoveAll(this);
	Super::EndPlay(EndPlayReason);
}

void ADASimulationNpc::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || bDead || !NpcId.IsValid())
	{
		return;
	}
	// The NPC can die in the simulation (hunger, old age) while this body stands here.
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FDANpcRecord* Record = Sim ? Sim->GetSimulation().FindNpc(NpcId) : nullptr;
	if (!Record || !Record->IsAlive())
	{
		BeginDeath();
	}
}

void ADASimulationNpc::HandleOutOfHealth(AActor* DamageInstigator, float DamageTaken)
{
	if (bDead)
	{
		return;
	}
	// The record dies too, for good, and the neighbours remember who did it.
	if (UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this))
	{
		const ADAPlayerState* Killer = UDAZoneRiskSubsystem::ResolvePlayerState(DamageInstigator);
		Sim->KillNpcBy(NpcId, Sim->GetPlayerPerson(Killer), GetActorLocation());
	}
	BeginDeath();
}

void ADASimulationNpc::BeginDeath()
{
	bDead = true;
	OnRep_Dead();
	SetLifeSpan(DeathLingerSeconds);
}

void ADASimulationNpc::OnRep_Dead()
{
	if (!bDead)
	{
		return;
	}
	// The body stops blocking but keeps its floor: movement is off, so it stays where it fell.
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OnDeathCosmetic();
}

void ADASimulationNpc::OnRep_Archetype()
{
	ApplyVisuals();
}

void ADASimulationNpc::ApplyVisuals()
{
	// The archetype's own look wins. Code-preset archetypes have none, and are null on clients anyway, so those NPCs
	// get a project default picked from the replicated ID: the same look on the server and every client.
	TSoftObjectPtr<USkeletalMesh> MeshRef;
	TSoftClassPtr<UAnimInstance> AnimRef;
	if (Archetype && !Archetype->Mesh.IsNull())
	{
		MeshRef = Archetype->Mesh;
		AnimRef = Archetype->AnimClass;
	}
	else if (const FDANpcBodyLook* Look = GetDefault<UDASimulationSettings>()->PickDefaultBodyLook(NpcId.Value))
	{
		MeshRef = Look->Mesh;
		AnimRef = Look->AnimClass;
	}
	if (USkeletalMesh* MeshAsset = MeshRef.LoadSynchronous())
	{
		GetMesh()->SetSkeletalMesh(MeshAsset);
	}
	if (UClass* AnimClass = AnimRef.LoadSynchronous())
	{
		GetMesh()->SetAnimInstanceClass(AnimClass);
	}
}

float ADASimulationNpc::GetHealthFraction() const
{
	const float MaxHealth = AttributeSet->GetMaxHealth();
	return MaxHealth > 0.f ? AttributeSet->GetHealth() / MaxHealth : 0.f;
}

FText ADASimulationNpc::GetInteractionPrompt(const APawn* Interactor) const
{
	if (!bCanTalk || bDead || Title.IsEmpty())
	{
		return FText::GetEmpty();
	}
	return FText::Format(NSLOCTEXT("DASimulation", "NpcTalkPrompt", "Talk to {0}"), Title);
}

void ADASimulationNpc::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADASimulationNpc::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	if (!bCanTalk || bDead)
	{
		return EDAInteractResult::NotAvailable;
	}
	OnTalkNative.Broadcast(Player, NpcId);
	return EDAInteractResult::Ok;
}
