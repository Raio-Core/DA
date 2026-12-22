// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dice/DADndWorldInteractions.h"
#include "Engine/DeveloperSettings.h"
#include "DAWorldDiceSettings.generated.h"

/**
 * Project Settings > Game > DarkAge World Dice. Saved to Config/DefaultGame.ini.
 * Private to DAGameplay (its DeveloperSettings dependency is private); other modules use FDAWorldDiceRules::Get().
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge World Dice"))
class UDAWorldDiceSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "World Dice", meta = (ShowOnlyInnerProperties))
	FDAWorldDiceRules Rules;
};
