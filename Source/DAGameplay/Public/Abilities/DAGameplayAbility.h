// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "DAGameplayAbility.generated.h"

/** Base for DarkAge abilities: predicted locally, executed and validated on the server. */
UCLASS(Abstract)
class DAGAMEPLAY_API UDAGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UDAGameplayAbility();

	/** Input tag that activates this ability (see DAGameplayTags::Input_*). */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	FGameplayTag InputTag;
};
