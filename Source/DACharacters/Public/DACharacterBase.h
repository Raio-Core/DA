// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "DACharacterBase.generated.h"

class UDAAbilitySystemComponent;
class UDAAttributeSet;
class UGameplayAbility;
class UGameplayEffect;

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

	/** Binds actor info to the player state's ASC. Runs on server (possession) and owning/simulated clients. */
	virtual void InitAbilitySystem();

	/** Server: Health hit zero. */
	virtual void HandleOutOfHealth(AActor* DamageInstigator, float DamageTaken);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastOnDeath();

	void ServerRespawn();

	TWeakObjectPtr<UDAAbilitySystemComponent> AbilitySystemComponent;

private:
	FDelegateHandle OutOfHealthHandle;
	FTimerHandle RespawnTimer;
};
