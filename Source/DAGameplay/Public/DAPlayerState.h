// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "AbilitySystemInterface.h"
#include "DAPlayerState.generated.h"

class UDAAbilitySystemComponent;
class UDAAttributeSet;

/**
 * Owns the player's Ability System Component so abilities, effects and attributes survive pawn death and respawn.
 * Replication mode is Mixed: full effect info to the owner, minimal to everyone else.
 */
UCLASS()
class DAGAMEPLAY_API ADAPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ADAPlayerState();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintPure, Category = "Abilities")
	UDAAbilitySystemComponent* GetDAAbilitySystemComponent() const { return AbilitySystemComponent; }

	UFUNCTION(BlueprintPure, Category = "Abilities")
	UDAAttributeSet* GetAttributeSet() const { return AttributeSet; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UDAAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UDAAttributeSet> AttributeSet;
};
