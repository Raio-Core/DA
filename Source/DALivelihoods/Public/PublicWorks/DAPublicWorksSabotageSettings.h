// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "PublicWorks/DAPublicWorksSabotage.h"
#include "DAPublicWorksSabotageSettings.generated.h"

/**
 * Project Settings > Game > DarkAge Public Works Sabotage. Every choice about sabotaging public works outside sieges:
 * which kinds exist and on which works, where it is allowed and how the law treats it (zone tier, faction land, owner
 * guild, running siege), and every weight of the contests. Tuning only; the rules are C++ (FDAPublicWorksSabotage).
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Public Works Sabotage"))
class DALIVELIHOODS_API UDAPublicWorksSabotageSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Off = nobody can sabotage a public work (sieges still damage them). Jams, poison and weakness already done still wear off. */
	UPROPERTY(Config, EditAnywhere, Category = "Sabotage")
	bool bSabotageEnabled = true;

	/** Real seconds between passes that wear off jams and poison, let villagers find hidden weakening, and refresh the works. */
	UPROPERTY(Config, EditAnywhere, Category = "Sabotage", meta = (ClampMin = "1.0", Units = "s"))
	float PassRealSeconds = 10.f;

	/** How often (real seconds) a running attempt checks the saboteur is still there. */
	UPROPERTY(Config, EditAnywhere, Category = "Sabotage", meta = (ClampMin = "0.1", Units = "s"))
	float AttemptCheckSeconds = 0.5f;

	/** Log every attempt with its odds, factor by factor (tuning). */
	UPROPERTY(Config, EditAnywhere, Category = "Sabotage")
	bool bLogOdds = false;

	UPROPERTY(Config, EditAnywhere, Category = "Sabotage", meta = (ShowOnlyInnerProperties))
	FDAPublicWorkSabotageRules Rules;
};
