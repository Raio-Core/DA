// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Plight/DAPlightTypes.h"
#include "DAPlightSettings.generated.h"

/**
 * Project Settings > Game > DarkAge Village Plight. Tuning only; the rules are C++ (FDAPlightMath).
 * Every rule is a curve or a weight: bend them here, never in code.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Village Plight"))
class DALIVELIHOODS_API UDAVillagePlightSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Off: settlements are not stepped, no pleas go on the boards, standing and gossip stop. Saved state is kept. */
	UPROPERTY(Config, EditAnywhere, Category = "Server")
	bool bEnabled = true;

	/** Real seconds between checks. A settlement is stepped once per sim day; this is only how often the clock is read. */
	UPROPERTY(Config, EditAnywhere, Category = "Server", meta = (ClampMin = "1.0", Units = "s"))
	float PassSeconds = 10.f;

	/** A player counts as in a village (for walking past its pleas) within its radius times this. */
	UPROPERTY(Config, EditAnywhere, Category = "Server", meta = (ClampMin = "0.5"))
	float PresenceRadiusScale = 1.5f;

	/** Most NPCs one echo of a story plants a rumour in, whatever the strength says. Bounds the cost of gossip. */
	UPROPERTY(Config, EditAnywhere, Category = "Server", meta = (ClampMin = "0", UIMax = "64"))
	int32 MaxRumoursPerEcho = 12;

	/** Raid scorch marks stay this many world hours. */
	UPROPERTY(Config, EditAnywhere, Category = "Tells", meta = (ClampMin = "1.0", Units = "Hours"))
	float ScorchWorldHours = 96.f;

	/** A white cross goes up by the well once sickness pressure reaches this. */
	UPROPERTY(Config, EditAnywhere, Category = "Tells", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FouledWellAtSickness = 0.45f;

	UPROPERTY(Config, EditAnywhere, Category = "Rules")
	FDAPlightRules Rules;
};
