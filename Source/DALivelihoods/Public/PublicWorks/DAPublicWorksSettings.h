// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "PublicWorks/DAPublicWorksTypes.h"
#include "World/DAWorldTime.h"
#include "DAPublicWorksSettings.generated.h"

/** Project Settings > Game > DarkAge Public Works. Tuning only; the rules are C++ (FDAPublicWorks). */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Public Works"))
class DALIVELIHOODS_API UDAPublicWorksSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Off = placed sites stay as they are: no wear, no floods, no contributions. */
	UPROPERTY(Config, EditAnywhere, Category = "Public Works")
	bool bPublicWorksEnabled = true;

	/** Real seconds between passes. Wear and floods are per world day; this is only how often the server checks. */
	UPROPERTY(Config, EditAnywhere, Category = "Public Works", meta = (ClampMin = "1.0", Units = "s"))
	float PassRealSeconds = 10.f;

	/** Season used when the level has no world environment actor (test maps). */
	UPROPERTY(Config, EditAnywhere, Category = "Public Works")
	EDASeason SeasonWithoutEnvironment = EDASeason::Spring;

	/** Shortest time between one player's contributions. */
	UPROPERTY(Config, EditAnywhere, Category = "Public Works", meta = (ClampMin = "0.0", Units = "s"))
	float RequestIntervalSeconds = 0.25f;

	/** A player must stand this close to the site (its ContributeRadius wins when larger). */
	UPROPERTY(Config, EditAnywhere, Category = "Public Works", meta = (ClampMin = "0.0", Units = "cm"))
	float DefaultContributeRangeCm = 800.f;

	UPROPERTY(Config, EditAnywhere, Category = "Public Works", meta = (ShowOnlyInnerProperties))
	FDAPublicWorksRules Rules;
};
