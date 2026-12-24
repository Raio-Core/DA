// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagContainer.h"
#include "Interaction/DAInteractable.h"
#include "Interaction/DAServerInteraction.h"
#include "DACharacterBase.generated.h"

class UDAAbilitySystemComponent;
class UDAAttributeSet;
class UAnimMontage;
class UDACombatTuningDataAsset;
class UGameplayAbility;
class UGameplayEffect;
class USoundBase;
class USphereComponent;

/** What everyone needs to see of a downed player. */
USTRUCT(BlueprintType)
struct DACHARACTERS_API FDADownedState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Downed")
	bool bDowned = false;

	/** Someone is helping them up; RevivePercent is how far along that is. */
	UPROPERTY(BlueprintReadOnly, Category = "Downed")
	bool bBeingHelped = false;

	UPROPERTY(BlueprintReadOnly, Category = "Downed")
	uint8 RevivePercent = 0;

	/** Whole seconds of bleedout left. Stands still while someone is helping. */
	UPROPERTY(BlueprintReadOnly, Category = "Downed")
	uint8 BleedoutSeconds = 0;
};

/**
 * Base for all DarkAge characters. Player characters use the ASC that lives on ADAPlayerState;
 * the server grants abilities and default attributes on possession and handles death and respawn.
 *
 * A downed player can be used (E): anyone on their feet beside them can help them up. The server times it and breaks it
 * off if the helper is hit, does something else or walks away.
 */
UCLASS()
class DACHARACTERS_API ADACharacterBase : public ACharacter, public IAbilitySystemInterface, public IDAInteractable, public IDAServerInteractable
{
	GENERATED_BODY()

public:
	ADACharacterBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	UDAAbilitySystemComponent* GetDAAbilitySystemComponent() const { return AbilitySystemComponent.Get(); }
	const UDAAttributeSet* GetAttributeSet() const;

	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// IDAInteractable (client prompt)
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAServerInteractable: start helping this downed player up.
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) override;

	/** For the HUD: bleedout left and revive progress. Works on every machine. */
	UFUNCTION(BlueprintPure, Category = "Abilities")
	const FDADownedState& GetDownedState() const { return DownedState; }

	UFUNCTION(BlueprintPure, Category = "Abilities")
	bool IsDead() const;

	UFUNCTION(BlueprintPure, Category = "Abilities")
	bool IsDowned() const;

	/** Server: revives a downed character back to ReviveHealthFraction of MaxHealth and full Posture. */
	UFUNCTION(BlueprintCallable, Category = "Abilities")
	void ServerRevive(AActor* Reviver);

	/** Server: finishes off a downed character immediately into State.Dead. */
	UFUNCTION(BlueprintCallable, Category = "Abilities")
	void ServerExecuteDowned(AActor* Executor);

protected:
	virtual void BeginPlay() override;

	bool CanCharacterJump() const;
	void HasJumped();

	/** Abilities granted (once per player state) when first possessed on the server. */
	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	TArray<TSubclassOf<UGameplayAbility>> StartupAbilities;

	/** Instant effect that sets starting attributes; re-applied on every (re)spawn. */
	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	TSubclassOf<UGameplayEffect> DefaultAttributesEffect;

	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	float RespawnDelay = 5.f;

	/** When true, first lethal hit enters State.Downed (20s bleedout, revivable/executable) instead of instant death. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	bool bEnableDownedState = true;

	/** Optional combat tuning asset for downed duration, revive health fraction, and posture break stun duration. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	TObjectPtr<UDACombatTuningDataAsset> CombatTuning;

	/** Binds actor info to the player state's ASC. Runs on server (possession) and owning/simulated clients. */
	virtual void InitAbilitySystem();

	/** Server: Health hit zero. */
	virtual void HandleOutOfHealth(AActor* DamageInstigator, float DamageTaken);

	/** Server: Posture hit zero. */
	virtual void HandlePostureBroken(AActor* PostureInstigator);

	/** Cosmetic, on every machine that draws: a parry just staggered this character, or the stagger ended. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Combat")
	void OnParryStaggerChanged(bool bStaggered);

	/** Cosmetic, on every machine that draws: this character's guard just broke, or they recovered from it. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Combat")
	void OnGuardBrokenChanged(bool bGuardBroken);

	/** Server: Finalize death (State.Dead, zone drop, ragdoll, respawn timer). */
	void Die(AActor* DamageInstigator);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastOnDeath();

	void ServerRespawn();

	TWeakObjectPtr<UDAAbilitySystemComponent> AbilitySystemComponent;

private:
	void OnDownedBleedoutExpired(AActor* OriginalInstigator);
	void OnPostureBreakExpired();

	/** Every machine: State.Staggered came or went. Plays the montage and sound from the combat tuning. */
	void OnStaggerTagChanged(const FGameplayTag Tag, int32 NewCount);
	/** The same for State.GuardBroken. */
	void OnGuardBrokenTagChanged(const FGameplayTag Tag, int32 NewCount);
	/** What both share: montage and sound at the start; at the end the montage stops and a guard pressed meanwhile comes up. */
	void PlayStagger(bool bStarted, const TSoftObjectPtr<UAnimMontage>& MontageAsset, const TSoftObjectPtr<USoundBase>& SoundAsset);
	void StopListeningForStagger();

	UFUNCTION()
	void OnRep_DownedState();

	/** Server: enters or leaves the replicated downed state. Leaving it ends any revive in progress. */
	void SetDowned(bool bNewDowned);
	/** Server, while downed: checks on the helper and refreshes what clients see. */
	void TickDowned();
	void StopRevive();
	/** True if this character is doing anything that rules out helping someone up. */
	bool IsBusyForRevive() const;

	UPROPERTY(ReplicatedUsing = OnRep_DownedState)
	FDADownedState DownedState;

	/** Lets the interaction prompt's trace find a body on the ground. Only collides while downed. */
	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<USphereComponent> ReviveShape;

	/** Lets players nearby hear this character's swings, rolls and the blows it takes. */
	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<class UDACombatCueComponent> CombatCues;

	/** Server: who is helping, and how it is going. */
	TWeakObjectPtr<ADACharacterBase> Helper;
	float ReviveElapsed = 0.f;
	float HelperHealthBefore = 0.f;
	FTimerHandle DownedTickTimer;

	FDelegateHandle OutOfHealthHandle;
	FDelegateHandle PostureBrokenHandle;
	FDelegateHandle ExecutedHandle;
	FDelegateHandle StaggerTagHandle;
	FDelegateHandle GuardBrokenTagHandle;
	FTimerHandle RespawnTimer;
	FTimerHandle DownedBleedoutTimer;
	FTimerHandle PostureBreakTimer;
};
