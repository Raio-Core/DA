// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DACharacterBase.h"
#include "Abilities/DAGA_Dodge.h"
#include "Abilities/DAGA_MeleeAttack.h"
#include "Components/CapsuleComponent.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Effects/DAGameplayEffects.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogDACharacter, Log, All);

ADACharacterBase::ADACharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;

	StartupAbilities.Add(UDAGA_MeleeAttack::StaticClass());
	StartupAbilities.Add(UDAGA_Dodge::StaticClass());
	DefaultAttributesEffect = UDAGE_PlayerDefaultAttributes::StaticClass();
}

void ADACharacterBase::BeginPlay()
{
	Super::BeginPlay();
}

UAbilitySystemComponent* ADACharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent.Get();
}

const UDAAttributeSet* ADACharacterBase::GetAttributeSet() const
{
	return AbilitySystemComponent.IsValid() ? AbilitySystemComponent->GetSet<UDAAttributeSet>() : nullptr;
}

bool ADACharacterBase::IsDead() const
{
	return AbilitySystemComponent.IsValid() && AbilitySystemComponent->HasMatchingGameplayTag(DAGameplayTags::State_Dead);
}

void ADACharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	InitAbilitySystem();
	if (UDAAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
	{
		// A fresh pawn is alive: clear death from a previous life and restore starting values.
		ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Dead, 0, EGameplayTagReplicationState::TagOnly);
		ASC->GrantAbilities(StartupAbilities);
		ASC->ApplyDefaultAttributes(DefaultAttributesEffect);
		ASC->StartStaminaRegen();

		if (const UDAAttributeSet* Attributes = ASC->GetSet<UDAAttributeSet>())
		{
			Attributes->OnOutOfHealth.Remove(OutOfHealthHandle);
			OutOfHealthHandle = Attributes->OnOutOfHealth.AddUObject(this, &ADACharacterBase::HandleOutOfHealth);
		}
	}
}

void ADACharacterBase::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	InitAbilitySystem();
}

void ADACharacterBase::InitAbilitySystem()
{
	ADAPlayerState* PS = GetPlayerState<ADAPlayerState>();
	if (!PS)
	{
		return;
	}
	UDAAbilitySystemComponent* ASC = PS->GetDAAbilitySystemComponent();
	ASC->InitAbilityActorInfo(PS, this);
	AbilitySystemComponent = ASC;
}

void ADACharacterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UDAAttributeSet* Attributes = GetAttributeSet())
	{
		Attributes->OnOutOfHealth.Remove(OutOfHealthHandle);
	}
	GetWorldTimerManager().ClearTimer(RespawnTimer);
	Super::EndPlay(EndPlayReason);
}

void ADACharacterBase::HandleOutOfHealth(AActor* DamageInstigator, float DamageTaken)
{
	UDAAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!HasAuthority() || !ASC || IsDead())
	{
		return;
	}

	UE_LOG(LogDACharacter, Log, TEXT("%s died (killed by %s)"), *GetName(), *GetNameSafe(DamageInstigator));
	ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Dead, 1, EGameplayTagReplicationState::TagOnly);
	ASC->CancelAllAbilities();

	// Zone-tier death drops (server only) and the player-death event. Tether gear never drops.
	if (ADAPlayerState* PS = GetPlayerState<ADAPlayerState>())
	{
		if (UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this))
		{
			Zones->HandlePlayerDeath(PS, DamageInstigator, GetActorLocation());
		}
	}
	MulticastOnDeath();

	GetWorldTimerManager().SetTimer(RespawnTimer, this, &ADACharacterBase::ServerRespawn, RespawnDelay, false);
}

void ADACharacterBase::MulticastOnDeath_Implementation()
{
	GetCharacterMovement()->DisableMovement();
	GetCharacterMovement()->StopMovementImmediately();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (GetNetMode() != NM_DedicatedServer)
	{
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetSimulatePhysics(true);
	}
}

void ADACharacterBase::ServerRespawn()
{
	AController* OwningController = GetController();
	AGameModeBase* GameMode = GetWorld()->GetAuthGameMode();
	if (!OwningController || !GameMode)
	{
		return;
	}
	UE_LOG(LogDACharacter, Log, TEXT("Respawning %s"), *GetNameSafe(OwningController));
	OwningController->UnPossess();
	Destroy();
	GameMode->RestartPlayer(OwningController);
}

bool ADACharacterBase::CanCharacterJump() const
{
	return !IsDead() && CanJump();
}

void ADACharacterBase::HasJumped()
{
}
