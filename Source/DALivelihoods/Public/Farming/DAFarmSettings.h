// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Farming/DAFarmTypes.h"
#include "DAFarmSettings.generated.h"

/** Project Settings > Game > DarkAge Farming. Every farming number; the server reads them at begin play. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Farming"))
class DALIVELIHOODS_API UDAFarmSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAFarmSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Off = placed plots and pens stay as they are and no NPC farms. */
	UPROPERTY(Config, EditAnywhere, Category = "Farming")
	bool bFarmingEnabled = true;

	/** Real seconds between farm passes on the server. Each pass covers the sim time since the last one. */
	UPROPERTY(Config, EditAnywhere, Category = "Farming", meta = (ClampMin = "0.5"))
	float PassRealSeconds = 5.f;

	/** Season used when the level has no world environment actor (test maps). */
	UPROPERTY(Config, EditAnywhere, Category = "Farming")
	EDASeason SeasonWithoutEnvironment = EDASeason::Spring;

	/** Crops, animals, feed and job numbers. Empty lists fall back to the built-in ones (FDAFarmRules::MakeDefaults). */
	UPROPERTY(Config, EditAnywhere, Category = "Farming", meta = (ShowOnlyInnerProperties))
	FDAFarmRules Rules;

	/** Rules with any empty list filled from the built-ins. */
	FDAFarmRules GetEffectiveRules() const;
};
