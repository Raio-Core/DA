// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DACombatFeedback.h"
#include "Combat/DACombatTuning.h"
#include "Engine/DeveloperSettings.h"
#include "DACombatSettings.generated.h"

/**
 * Project Settings > Game > DarkAge Combat. Saved to Config/DefaultGame.ini.
 * Private to DAGameplay (its DeveloperSettings dependency is private); everything else calls FDACombatTuningSettings::Get().
 * Server and clients must ship the same values: the client predicts movement speed and the parry window from them.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Combat"))
class UDACombatSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Combat", meta = (ShowOnlyInnerProperties))
	FDACombatTuningSettings Tuning;

	/** Hit feedback values as an asset. If it exists it replaces every value under Feedback below. */
	UPROPERTY(Config, EditAnywhere, Category = "Feedback")
	TSoftObjectPtr<UDACombatFeedbackDataAsset> FeedbackAsset =
		TSoftObjectPtr<UDACombatFeedbackDataAsset>(FSoftObjectPath(TEXT("/Game/DarkAge/Combat/DA_CombatFeedback.DA_CombatFeedback")));

	/** Effects, sounds, camera shake, hit stop and damage numbers, used while FeedbackAsset is empty or missing. None of it changes a fight. */
	UPROPERTY(Config, EditAnywhere, Category = "Feedback", meta = (ShowOnlyInnerProperties))
	FDACombatFeedbackSettings Feedback;
};
