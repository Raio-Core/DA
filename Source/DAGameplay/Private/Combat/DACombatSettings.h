// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DACombatHudSettings.h"
#include "Combat/DACombatTuning.h"
#include "Engine/DeveloperSettings.h"
#include "Items/DARepair.h"
#include "Permadeath/DAPermadeathSettings.h"
#include "DACombatSettings.generated.h"

/**
 * Project Settings > Game > DarkAge Combat. Saved to Config/DefaultGame.ini.
 * Private to DAGameplay (its DeveloperSettings dependency is private); everything else calls FDACombatTuningSettings::Get(),
 * FDARepairTuning::Get(), FDACombatHudSettings::Get() or UDAPermadeathSettings::Get().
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

	UPROPERTY(Config, EditAnywhere, Category = "Repair", meta = (ShowOnlyInnerProperties))
	FDARepairTuning Repair;

	UPROPERTY(Config, EditAnywhere, Category = "HUD", meta = (ShowOnlyInnerProperties))
	FDACombatHudSettings Hud;

	/** Rules of permanent death and deathwards. Empty = the built-in defaults, with permanent death off. Nothing reads it yet. */
	UPROPERTY(Config, EditAnywhere, Category = "Permadeath")
	TSoftObjectPtr<UDAPermadeathSettings> Permadeath;
};
