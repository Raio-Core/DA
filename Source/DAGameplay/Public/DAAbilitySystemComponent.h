// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "DAAbilitySystemComponent.generated.h"

class UGameplayAbility;
class UGameplayEffect;

UCLASS()
class DAGAMEPLAY_API UDAAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	/** Server only. Grants abilities once; DA abilities are keyed by their InputTag. */
	void GrantAbilities(const TArray<TSubclassOf<UGameplayAbility>>& Abilities);

	/** Server only. Applies an instant effect that sets starting attribute values. */
	void ApplyDefaultAttributes(TSubclassOf<UGameplayEffect> AttributeEffect);

	/** Client or server: activate (or forward input to) abilities whose input tag matches. */
	void AbilityInputPressed(const FGameplayTag& InputTag);
	void AbilityInputReleased(const FGameplayTag& InputTag);

	bool HasGrantedStartupAbilities() const { return bStartupAbilitiesGranted; }

private:
	bool bStartupAbilitiesGranted = false;
};
