// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DACombatFeedback.h"
#include "Combat/DACombatTuning.h"
#include "Combat/DADeathReplay.h"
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

	/** Effects, sounds, camera shake, hit stop and damage numbers. None of it changes a fight. */
	UPROPERTY(Config, EditAnywhere, Category = "Feedback", meta = (ShowOnlyInnerProperties))
	FDACombatFeedbackSettings Feedback;

	/** What the server records of each fight and sends to a player who died. How it plays is in DarkAge UI > Death Replay. */
	UPROPERTY(Config, EditAnywhere, Category = "Death Replay", meta = (ShowOnlyInnerProperties))
	FDADeathReplaySettings DeathReplay;
};
