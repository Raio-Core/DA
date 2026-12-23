// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DANpcRoutine.h"
#include "DANpcRoutineSettings.generated.h"

/**
 * Project Settings > Game > DarkAge NPCs: how NPCs spend their day. Saved to Config/DefaultGame.ini.
 * Read on every simulation step, so a change shows in a running game at once.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge NPCs"))
class DASIMULATION_API UDANpcRoutineSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDANpcRoutineSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Daily Routines", meta = (ShowOnlyInnerProperties))
	FDANpcRoutineRules Routines;
};
