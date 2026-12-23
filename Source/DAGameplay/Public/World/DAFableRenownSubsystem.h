// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/DAFableRenownAndCraftQuality.h"
#include "DAFableRenownSubsystem.generated.h"

class APlayerState;

/**
 * Server-authoritative subsystem tracking Fable-style morality, renown, earned titles,
 * and D&D d20 craft quality rolls.
 */
UCLASS()
class DAGAMEPLAY_API UDAFableRenownSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAFableRenownSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Renown")
	void ServerRecordDeed(const APlayerState* Player, float MoralityDelta, float RenownGain, FName DeedTag = NAME_None);

	UFUNCTION(BlueprintPure, Category = "DA|Renown")
	FDAFableReputation GetPlayerReputation(const APlayerState* Player) const;

	UFUNCTION(BlueprintPure, Category = "DA|Renown")
	float GetMerchantPriceMultiplier(const APlayerState* Player) const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Crafting")
	FDACraftQualityResult ServerRollCraftQuality(int32 CrafterSkillMod, int32 RecipeDC, const FString& CrafterName);

private:
	bool HasServerAuthority() const;

	TMap<TWeakObjectPtr<const APlayerState>, FDAFableReputation> ReputationsByPlayer;
	uint32 CraftRollCounter = 0;
};
