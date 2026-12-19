// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Items/DAItemTypes.h"
#include "DALoopSettings.generated.h"

/** Project Settings > Game > DarkAge First Loop. Tuning for the first playable loop; the rules are C++. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge First Loop"))
class DALIVELIHOODS_API UDALoopSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDALoopSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** New characters get StarterItems and StarterCoins once (remembered in their save). */
	UPROPERTY(Config, EditAnywhere, Category = "Starter Kit")
	bool bGiveStarterKit = true;

	/** Defaults: a bearded axe (fells trees, and fights) and three roast meat. */
	UPROPERTY(Config, EditAnywhere, Category = "Starter Kit")
	TArray<FDAItemAmount> StarterItems;

	/** Wear the first starter item that fits a regular gear slot (the axe), so the first tree can be felled at once. */
	UPROPERTY(Config, EditAnywhere, Category = "Starter Kit")
	bool bWearStarterGear = true;

	/** Enough for food, not for a pickaxe: the first logs and planks pay for that. */
	UPROPERTY(Config, EditAnywhere, Category = "Starter Kit", meta = (ClampMin = "0"))
	int64 StarterCoins = 20;
};
