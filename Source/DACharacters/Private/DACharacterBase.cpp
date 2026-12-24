// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DACharacterBase.h"
#include "Abilities/DAGA_Block.h"
#include "Abilities/DAGA_Dodge.h"
#include "Abilities/DAGA_Heal.h"
#include "Abilities/DAGA_MeleeAttack.h"
#include "Animation/AnimMontage.h"
#include "Combat/DACombatCues.h"
#include "Combat/DACombatRecorderSubsystem.h"
#include "Combat/DACombatTuning.h"
#include "Combat/DARespawnShrine.h"
#include "Combat/DAReviveRules.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Effects/DAGameplayEffects.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogDACharacter, Log, All);

namespace
{
	/** Seconds between server checks on a downed player and their helper. */
	constexpr float DownedTickSeconds = 0.2f;
}

ADACharacterBase::ADACharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;

	ReviveShape = CreateDefaultSubobject<USphereComponent>(TEXT("ReviveShape"));
	ReviveShape->SetupAttachment(GetCapsuleComponent());
	ReviveShape->InitSphereRadius(90.f);
	ReviveShape->SetCollisionResponseToAllChannels(ECR_Ignore);
	ReviveShape->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	ReviveShape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ReviveShape->SetGenerateOverlapEvents(false);
	ReviveShape->SetCanEverAffectNavigation(false);

	CombatCues = CreateDefaultSubobject<UDACombatCueComponent>(TEXT("CombatCues"));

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
		SetDowned(false);
		GetWorldTimerManager().ClearTimer(DownedBleedoutTimer);
		ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Dead, 0, EGameplayTagReplicationState::TagOnly);
		ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Downed, 0, EGameplayTagReplicationState::TagOnly);
		ASC->SetLooseGameplayTagCount(DAGameplayTags::State_PostureBroken, 0, EGameplayTagReplicationState::TagOnly);
		ASC->ServerClearStagger();
		ASC->GrantAbilities(StartupAbilities);
		ASC->ApplyDefaultAttributes(DefaultAttributesEffect);
		ASC->StartStaminaRegen();

		ASC->OnExecuted.Remove(ExecutedHandle);
		ExecutedHandle = ASC->OnExecuted.AddUObject(this, &ADACharacterBase::ServerExecuteDowned);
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
	CombatCues->BindAbilities(ASC);
	StopListeningForStagger();
	AbilitySystemComponent = ASC;
	StaggerTagHandle = ASC->RegisterGameplayTagEvent(DAGameplayTags::State_Staggered, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &ADACharacterBase::OnStaggerTagChanged);
	GuardBrokenTagHandle = ASC->RegisterGameplayTagEvent(DAGameplayTags::State_GuardBroken, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &ADACharacterBase::OnGuardBrokenTagChanged);
}

void ADACharacterBase::StopListeningForStagger()
{
	UDAAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (ASC && StaggerTagHandle.IsValid())
	{
		ASC->UnregisterGameplayTagEvent(StaggerTagHandle, DAGameplayTags::State_Staggered, EGameplayTagEventType::NewOrRemoved);
	}
	if (ASC && GuardBrokenTagHandle.IsValid())
	{
		ASC->UnregisterGameplayTagEvent(GuardBrokenTagHandle, DAGameplayTags::State_GuardBroken, EGameplayTagEventType::NewOrRemoved);
	}
	StaggerTagHandle.Reset();
	GuardBrokenTagHandle.Reset();
}

void ADACharacterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UDAAttributeSet* Attributes = GetAttributeSet())
	{
		Attributes->OnOutOfHealth.Remove(OutOfHealthHandle);
		Attributes->OnPostureBroken.Remove(PostureBrokenHandle);
	}
	if (UDAAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
	{
		ASC->OnExecuted.Remove(ExecutedHandle);
	}
	StopListeningForStagger();
	GetWorldTimerManager().ClearTimer(RespawnTimer);
	GetWorldTimerManager().ClearTimer(DownedBleedoutTimer);
	GetWorldTimerManager().ClearTimer(PostureBreakTimer);
	GetWorldTimerManager().ClearTimer(DownedTickTimer);
	Super::EndPlay(EndPlayReason);
}

void ADACharacterBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADACharacterBase, DownedState);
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
		const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get(CombatTuning);
		UE_LOG(LogDACharacter, Log, TEXT("%s downed (by %s) for %.1fs"), *GetName(), *GetNameSafe(DamageInstigator), Tuning.DownedDurationSeconds);
		if (UDACombatRecorderSubsystem* Recorder = UDACombatRecorderSubsystem::GetServer(this))
		{
			Recorder->MarkDowned(*this); // The replay ends here, not after a bleedout spent lying still.
		}
		ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Downed, 1, EGameplayTagReplicationState::TagOnly);
		ASC->CancelAllAbilities();
		ASC->ServerClearStagger();

		TWeakObjectPtr<AActor> WeakInstigator(DamageInstigator);
		FTimerDelegate BleedoutDelegate;
		BleedoutDelegate.BindWeakLambda(this, [this, WeakInstigator]()
		{
			OnDownedBleedoutExpired(WeakInstigator.Get());
		});
		GetWorldTimerManager().SetTimer(DownedBleedoutTimer, BleedoutDelegate, FMath::Max(1.f, Tuning.DownedDurationSeconds), false);
		SetDowned(true);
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

	if (UDACombatRecorderSubsystem* Recorder = UDACombatRecorderSubsystem::GetServer(this))
	{
		Recorder->NotifyDied(*this, DamageInstigator, IsDowned());
	}
	SetDowned(false);
	GetWorldTimerManager().ClearTimer(DownedBleedoutTimer);
	GetWorldTimerManager().ClearTimer(PostureBreakTimer);
	ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Downed, 0, EGameplayTagReplicationState::TagOnly);
	ASC->SetLooseGameplayTagCount(DAGameplayTags::State_PostureBroken, 0, EGameplayTagReplicationState::TagOnly);

	UE_LOG(LogDACharacter, Log, TEXT("%s died (killed by %s)"), *GetName(), *GetNameSafe(DamageInstigator));
	ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Dead, 1, EGameplayTagReplicationState::TagOnly);
	ASC->CancelAllAbilities();
	ASC->ServerClearStagger();

	// TODO(Permadeath): UDADeathWardSubsystem::TryConsumeWard goes here, before the drops. After NoWard or Failed the character is
	// gone for good, and ServerRespawn below must not run.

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

	SetDowned(false);
	GetWorldTimerManager().ClearTimer(DownedBleedoutTimer);
	ASC->SetLooseGameplayTagCount(DAGameplayTags::State_Downed, 0, EGameplayTagReplicationState::TagOnly);

	if (UDAAttributeSet* Attributes = const_cast<UDAAttributeSet*>(GetAttributeSet()))
	{
		const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get(CombatTuning);
		const float ReviveHP = FDACombatRules::ComputeReviveHealth(Attributes->GetMaxHealth(), Tuning);
		Attributes->SetHealth(ReviveHP);
		Attributes->SetPosture(Attributes->GetMaxPosture());
	}
	UE_LOG(LogDACharacter, Log, TEXT("%s revived by %s"), *GetName(), *GetNameSafe(Reviver));
}

// ---- Helping a downed player up ----

void ADACharacterBase::SetDowned(bool bNewDowned)
{
	if (!bNewDowned)
	{
		StopRevive();
		GetWorldTimerManager().ClearTimer(DownedTickTimer);
	}
	DownedState = FDADownedState();
	DownedState.bDowned = bNewDowned;
	if (bNewDowned)
	{
		GetWorldTimerManager().SetTimer(DownedTickTimer, this, &ADACharacterBase::TickDowned, DownedTickSeconds, true);
		TickDowned();
	}
	OnRep_DownedState();
}

void ADACharacterBase::OnRep_DownedState()
{
	const ECollisionEnabled::Type Wanted = DownedState.bDowned ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision;
	if (ReviveShape->GetCollisionEnabled() != Wanted)
	{
		ReviveShape->SetCollisionEnabled(Wanted);
	}
}

bool ADACharacterBase::IsBusyForRevive() const
{
	const UDAAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	return !ASC
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead)
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_Downed)
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_PostureBroken)
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_Staggered)
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_GuardBroken)
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_Attacking)
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_Blocking)
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dodging);
}

FText ADACharacterBase::GetInteractionPrompt(const APawn* Interactor) const
{
	const ADACharacterBase* Candidate = Cast<ADACharacterBase>(Interactor);
	if (!DownedState.bDowned || !Candidate || Candidate == this || Candidate->IsDead() || Candidate->IsDowned())
	{
		return FText::GetEmpty();
	}
	const APlayerState* PS = GetPlayerState();
	const FText Name = FText::FromString(PS ? PS->GetPlayerName() : GetName());
	if (DownedState.bBeingHelped)
	{
		return FText::Format(NSLOCTEXT("DACharacters", "RevivingPrompt", "Helping {0} up: {1}%"), Name, FText::AsNumber(DownedState.RevivePercent));
	}
	return FText::Format(NSLOCTEXT("DACharacters", "RevivePrompt", "Help {0} up ({1}s left)"), Name, FText::AsNumber(DownedState.BleedoutSeconds));
}

void ADACharacterBase::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADACharacterBase::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	ADACharacterBase* Candidate = Cast<ADACharacterBase>(&Pawn);
	if (!HasAuthority() || !Candidate || Candidate == this)
	{
		return EDAInteractResult::InvalidTarget;
	}
	if (Helper.Get() == Candidate)
	{
		return EDAInteractResult::Ok; // Already on it; pressing again doesn't start over.
	}
	const UDAAttributeSet* CandidateAttributes = Candidate->GetAttributeSet();
	if (!IsDowned() || IsDead() || Helper.IsValid() || Candidate->IsBusyForRevive() || !CandidateAttributes)
	{
		return EDAInteractResult::NotAvailable;
	}

	Helper = Candidate;
	ReviveElapsed = 0.f;
	HelperHealthBefore = CandidateAttributes->GetHealth();
	GetWorldTimerManager().PauseTimer(DownedBleedoutTimer);
	DownedState.bBeingHelped = true;
	DownedState.RevivePercent = 0;
	UE_LOG(LogDACharacter, Log, TEXT("%s is helping %s up"), *Candidate->GetName(), *GetName());
	return EDAInteractResult::Ok;
}

void ADACharacterBase::TickDowned()
{
	DownedState.BleedoutSeconds = static_cast<uint8>(FMath::Clamp(
		FMath::CeilToInt(GetWorldTimerManager().GetTimerRemaining(DownedBleedoutTimer)), 0, 255));

	if (!DownedState.bBeingHelped)
	{
		return;
	}
	ADACharacterBase* CurrentHelper = Helper.Get();
	const UDAAttributeSet* HelperAttributes = CurrentHelper ? CurrentHelper->GetAttributeSet() : nullptr;
	if (!HelperAttributes)
	{
		StopRevive(); // Logged off or gone.
		return;
	}

	const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get(CombatTuning);
	FDAReviveCheck Check;
	Check.bVictimStillDowned = IsDowned() && !IsDead();
	Check.bHelperBusy = CurrentHelper->IsBusyForRevive();
	Check.HelperHealth = HelperAttributes->GetHealth();
	Check.HelperHealthBefore = HelperHealthBefore;
	Check.Distance = FVector::Dist(CurrentHelper->GetActorLocation(), GetActorLocation());
	Check.MaxDistance = Tuning.ReviveMaxDistance;
	if (!FDAReviveRules::ShouldContinue(Check))
	{
		StopRevive();
		return;
	}

	HelperHealthBefore = Check.HelperHealth;
	ReviveElapsed += DownedTickSeconds;
	const int32 Percent = FDAReviveRules::ProgressPercent(ReviveElapsed, Tuning.ReviveDurationSeconds);
	DownedState.RevivePercent = static_cast<uint8>(Percent);
	if (Percent >= 100)
	{
		ServerRevive(CurrentHelper);
	}
}

void ADACharacterBase::StopRevive()
{
	if (!DownedState.bBeingHelped)
	{
		return;
	}
	Helper.Reset();
	ReviveElapsed = 0.f;
	DownedState.bBeingHelped = false;
	DownedState.RevivePercent = 0;
	GetWorldTimerManager().UnPauseTimer(DownedBleedoutTimer); // Bleeding again, from where it stopped.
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

	const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get(CombatTuning);
	ASC->SetLooseGameplayTagCount(DAGameplayTags::State_PostureBroken, 1, EGameplayTagReplicationState::TagOnly);
	ASC->CancelAllAbilities();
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

void ADACharacterBase::OnStaggerTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const bool bStaggered = NewCount > 0;
	const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get(CombatTuning);
	PlayStagger(bStaggered, Tuning.ParryStaggerMontage, Tuning.ParryStaggerSound);
	OnParryStaggerChanged(bStaggered);
}

void ADACharacterBase::OnGuardBrokenTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const bool bGuardBroken = NewCount > 0;
	const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get(CombatTuning);
	PlayStagger(bGuardBroken, Tuning.GuardBreakMontage, Tuning.GuardBreakSound);
	OnGuardBrokenChanged(bGuardBroken);
}

void ADACharacterBase::PlayStagger(bool bStarted, const TSoftObjectPtr<UAnimMontage>& MontageAsset, const TSoftObjectPtr<USoundBase>& SoundAsset)
{
	UAnimMontage* Montage = MontageAsset.LoadSynchronous();
	if (bStarted)
	{
		if (Montage)
		{
			PlayAnimMontage(Montage);
		}
		if (USoundBase* Sound = SoundAsset.LoadSynchronous())
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
		}
	}
	else
	{
		if (Montage)
		{
			StopAnimMontage(Montage);
		}
		if (IsLocallyControlled())
		{
			// A guard pressed while reeling and still held comes up now. Next tick, once the lockout tags have gone too.
			GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (UDAAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
				{
					ASC->RetryRefusedInput(DAGameplayTags::Input_Block);
				}
			}));
		}
	}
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
