// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Hire/DAHireRules.h"
#include "DALivelihoodSettings.generated.h"

/** Project Settings > Game > DarkAge Livelihoods. Tuning only; the rules are C++. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Livelihoods"))
class DALIVELIHOODS_API UDALivelihoodSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// ---- Perishables ----

	/** Food and herbs go off over world time (see UDAItemDefinition::SpoilsAfterWorldHours). */
	UPROPERTY(Config, EditAnywhere, Category = "Perishables")
	bool bPerishablesEnabled = true;

	/** Real seconds between perishables passes. Spoilage is in world hours; this is only how often it is checked. */
	UPROPERTY(Config, EditAnywhere, Category = "Perishables", meta = (ClampMin = "1.0", Units = "s"))
	float PerishablesCheckSeconds = 10.f;

	/**
	 * NPC stock spoils too. Off until NPC archetypes eat what they hold before it turns, or towns starve their own
	 * larders. Turning it on also makes spoilage a real sink in the NPC economy.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Perishables")
	bool bSpoilNpcStock = false;

	/** World seconds per real second when the NPC simulation is not running (test maps). Matches the simulation's default. */
	UPROPERTY(Config, EditAnywhere, Category = "Perishables", meta = (ClampMin = "0.1"))
	float FallbackTimeRatio = 4.f;

	// ---- Hirelings ----

	UPROPERTY(Config, EditAnywhere, Category = "Hirelings")
	bool bHiringEnabled = true;

	/** Real seconds between contract passes (labour, expiry, deaths). */
	UPROPERTY(Config, EditAnywhere, Category = "Hirelings", meta = (ClampMin = "1.0", Units = "s"))
	float HireCheckSeconds = 15.f;

	UPROPERTY(Config, EditAnywhere, Category = "Hirelings", meta = (ClampMin = "0.0", Units = "s"))
	float HireRequestInterval = 0.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Hirelings")
	FDAHireRules Hire = FDAHireRules::MakeDefault();
};
