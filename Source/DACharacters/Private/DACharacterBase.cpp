// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DACharacterBase.h"
#include "Abilities/DAGA_Block.h"
#include "Abilities/DAGA_Dodge.h"
#include "Abilities/DAGA_Heal.h"
#include "Abilities/DAGA_MeleeAttack.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Combat/DACombatTuning.h"
#include "Combat/DARespawnShrine.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Effects/DAGameplayEffects.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogDACharacter, Log, All);

ADACharacterBase::ADACharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;

	StartupAbilities.Add(UDAGA_MeleeAttack::StaticClass());
	StartupAbilities.Add(UDAGA_HeavyAttack::StaticClass());
	StartupAbilities.Add(UDAGA_Block::StaticClass());
	StartupAbilities.Add(UDAGA_Dodge::StaticClass());
	StartupAbilities.Add(UDAGA_Heal::StaticClass());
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

bool ADACharacterBase::IsDowned() const
{
	return AbilitySystemComponent.IsValid() && AbilitySystemComponent->HasMatchingGameplayTag(DAGameplayTags::State_Downed);
}

void ADACharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	InitAbilitySystem();
	if (UDAAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
	{
		// A fresh pawn is alive: clear death/downed/stun from a previous life and restore starting values.
		ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Dead, 0, EGameplayTagReplicationState::TagOnly);
		ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Downed, 0, EGameplayTagReplicationState::TagOnly);
		ASC->SetLooseGameplayTagCount(DAGameplayTags::State_PostureBroken, 0, EGameplayTagReplicationState::TagOnly);
		ASC->GrantAbilities(StartupAbilities);
		ASC->ApplyDefaultAttributes(DefaultAttributesEffect);
		ASC->StartStaminaRegen();

		if (const UDAAttributeSet* Attributes = ASC->GetSet<UDAAttributeSet>())
		{
			Attributes->OnOutOfHealth.Remove(OutOfHealthHandle);
			OutOfHealthHandle = Attributes->OnOutOfHealth.AddUObject(this, &ADACharacterBase::HandleOutOfHealth);
			Attributes->OnPostureBroken.Remove(PostureBrokenHandle);
			PostureBrokenHandle = Attributes->OnPostureBroken.AddUObject(this, &ADACharacterBase::HandlePostureBroken);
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
		Attributes->OnPostureBroken.Remove(PostureBrokenHandle);
	}
	GetWorldTimerManager().ClearTimer(RespawnTimer);
	GetWorldTimerManager().ClearTimer(DownedBleedoutTimer);
	GetWorldTimerManager().ClearTimer(PostureBreakTimer);
	Super::EndPlay(EndPlayReason);
}

void ADACharacterBase::HandleOutOfHealth(AActor* DamageInstigator, float DamageTaken)
{
	UDAAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!HasAuthority() || !ASC || IsDead())
	{
		return;
	}

	if (bEnableDownedState && !IsDowned())
	{
		const FDACombatTuningSettings Tuning = CombatTuning ? CombatTuning->Settings : FDACombatTuningSettings();
		UE_LOG(LogDACharacter, Log, TEXT("%s downed (by %s) for %.1fs"), *GetName(), *GetNameSafe(DamageInstigator), Tuning.DownedDurationSeconds);
		ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Downed, 1, EGameplayTagReplicationState::TagOnly);
		ASC->CancelAllAbilities();

		TWeakObjectPtr<AActor> WeakInstigator(DamageInstigator);
		FTimerDelegate BleedoutDelegate;
		BleedoutDelegate.BindWeakLambda(this, [this, WeakInstigator]()
		{
			OnDownedBleedoutExpired(WeakInstigator.Get());
		});
		GetWorldTimerManager().SetTimer(DownedBleedoutTimer, BleedoutDelegate, FMath::Max(1.f, Tuning.DownedDurationSeconds), false);
		return;
	}

	Die(DamageInstigator);
}

void ADACharacterBase::Die(AActor* DamageInstigator)
{
	UDAAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!HasAuthority() || !ASC || IsDead())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(DownedBleedoutTimer);
	GetWorldTimerManager().ClearTimer(PostureBreakTimer);
	ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Downed, 0, EGameplayTagReplicationState::TagOnly);
	ASC->SetLooseGameplayTagCount(DAGameplayTags::State_PostureBroken, 0, EGameplayTagReplicationState::TagOnly);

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

void ADACharacterBase::OnDownedBleedoutExpired(AActor* OriginalInstigator)
{
	if (HasAuthority() && IsDowned() && !IsDead())
	{
		Die(OriginalInstigator);
	}
}

void ADACharacterBase::ServerRevive(AActor* Reviver)
{
	UDAAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!HasAuthority() || !ASC || !IsDowned() || IsDead())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(DownedBleedoutTimer);
	ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Downed, 0, EGameplayTagReplicationState::TagOnly);

	if (UDAAttributeSet* Attributes = const_cast<UDAAttributeSet*>(GetAttributeSet()))
	{
		const FDACombatTuningSettings Tuning = CombatTuning ? CombatTuning->Settings : FDACombatTuningSettings();
		const float ReviveHP = FDACombatRules::ComputeReviveHealth(Attributes->GetMaxHealth(), Tuning);
		Attributes->SetHealth(ReviveHP);
		Attributes->SetPosture(Attributes->GetMaxPosture());
	}
	UE_LOG(LogDACharacter, Log, TEXT("%s revived by %s"), *GetName(), *GetNameSafe(Reviver));
}

void ADACharacterBase::ServerExecuteDowned(AActor* Executor)
{
	if (HasAuthority() && IsDowned() && !IsDead())
	{
		Die(Executor);
	}
}

void ADACharacterBase::HandlePostureBroken(AActor* PostureInstigator)
{
	UDAAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!HasAuthority() || !ASC || IsDead())
	{
		return;
	}

	const FDACombatTuningSettings Tuning = CombatTuning ? CombatTuning->Settings : FDACombatTuningSettings();
	ASC->SetLooseGameplayTagCount(DAGameplayTags::State_PostureBroken, 1, EGameplayTagReplicationState::TagOnly);
	ASC->CancelAllAbilities();
	MulticastOnPostureBroken();
	GetWorldTimerManager().SetTimer(PostureBreakTimer, this, &ADACharacterBase::OnPostureBreakExpired,
		FMath::Max(0.2f, Tuning.PostureBreakDurationSeconds), false);
}

void ADACharacterBase::OnPostureBreakExpired()
{
	UDAAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!HasAuthority() || !ASC)
	{
		return;
	}
	ASC->SetLooseGameplayTagCount(DAGameplayTags::State_PostureBroken, 0, EGameplayTagReplicationState::TagOnly);
	if (UDAAttributeSet* Attributes = const_cast<UDAAttributeSet*>(GetAttributeSet()))
	{
		Attributes->SetPosture(Attributes->GetMaxPosture());
	}
}

void ADACharacterBase::MulticastOnDeath_Implementation()
{
	GetCharacterMovement()->DisableMovement();
	GetCharacterMovement()->StopMovementImmediately();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (DeathSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, DeathSound, GetActorLocation());
		}
		if (DeathMontage && GetMesh() && GetMesh()->GetAnimInstance())
		{
			GetMesh()->GetAnimInstance()->Montage_Play(DeathMontage);
		}
		else
		{
			GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
			GetMesh()->SetSimulatePhysics(true);
		}
		OnDeathCosmetic();
	}
}

void ADACharacterBase::MulticastOnPostureBroken_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (PostureBreakSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PostureBreakSound, GetActorLocation());
	}
	if (PostureBreakMontage && GetMesh() && GetMesh()->GetAnimInstance())
	{
		GetMesh()->GetAnimInstance()->Montage_Play(PostureBreakMontage);
	}
	OnPostureBrokenCosmetic();
}

void ADACharacterBase::MulticastOnHitReaction_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer || IsDead())
	{
		return;
	}
	if (HitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSound, GetActorLocation());
	}
	if (HitReactionMontage && GetMesh() && GetMesh()->GetAnimInstance())
	{
		GetMesh()->GetAnimInstance()->Montage_Play(HitReactionMontage);
	}
	OnHitReactionCosmetic();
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
	ADARespawnShrine* NearestShrine = ADARespawnShrine::FindNearestShrine(GetWorld(), GetActorLocation());
	const FTransform ShrineTransform = NearestShrine ? NearestShrine->GetRespawnTransform() : FTransform::Identity;
	OwningController->UnPossess();
	Destroy();
	if (NearestShrine)
	{
		GameMode->RestartPlayerAtTransform(OwningController, ShrineTransform);
	}
	else
	{
		GameMode->RestartPlayer(OwningController);
	}
}

bool ADACharacterBase::CanCharacterJump() const
{
	return !IsDead() && !IsDowned() && CanJump();
}

void ADACharacterBase::HasJumped()
{
}
