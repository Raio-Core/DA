// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "DACharacterBase.generated.h"

class UDAAbilitySystemComponent;
class UDAAttributeSet;
class UAnimMontage;
class UDACombatTuningDataAsset;
class UGameplayAbility;
class UGameplayEffect;
class USoundBase;

/**
 * Base for all DarkAge characters. Player characters use the ASC that lives on ADAPlayerState;
 * the server grants abilities and default attributes on possession and handles death and respawn.
 */
UCLASS()
class DACHARACTERS_API ADACharacterBase : public ACharacter, public IAbilitySystemInterface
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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Animation")
	TObjectPtr<UAnimMontage> HitReactionMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Animation")
	TObjectPtr<UAnimMontage> PostureBreakMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Animation")
	TObjectPtr<UAnimMontage> DeathMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Audio")
	TObjectPtr<USoundBase> HitSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Audio")
	TObjectPtr<USoundBase> PostureBreakSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Audio")
	TObjectPtr<USoundBase> DeathSound;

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

	UFUNCTION(BlueprintImplementableEvent, Category = "Combat|Animation")
	void OnHitReactionCosmetic();

	UFUNCTION(BlueprintImplementableEvent, Category = "Combat|Animation")
	void OnPostureBrokenCosmetic();

	UFUNCTION(BlueprintImplementableEvent, Category = "Combat|Animation")
	void OnDeathCosmetic();

	/** Binds actor info to the player state's ASC. Runs on server (possession) and owning/simulated clients. */
	virtual void InitAbilitySystem();

	/** Server: Health hit zero. */
	virtual void HandleOutOfHealth(AActor* DamageInstigator, float DamageTaken);

	/** Server: Posture hit zero. */
	virtual void HandlePostureBroken(AActor* PostureInstigator);

	/** Server: Finalize death (State.Dead, zone drop, ragdoll, respawn timer). */
	void Die(AActor* DamageInstigator);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastOnDeath();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastOnPostureBroken();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastOnHitReaction();

	void ServerRespawn();

	TWeakObjectPtr<UDAAbilitySystemComponent> AbilitySystemComponent;

private:
	void OnDownedBleedoutExpired(AActor* OriginalInstigator);
	void OnPostureBreakExpired();

	FDelegateHandle OutOfHealthHandle;
	FDelegateHandle PostureBrokenHandle;
	FTimerHandle RespawnTimer;
	FTimerHandle DownedBleedoutTimer;
	FTimerHandle PostureBreakTimer;
};
