// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Towns/DANpcBuilders.h"
#include "Towns/DATownPlots.h"
#include "Towns/DATownTypes.h"
#include "DATownSettings.generated.h"

/** Project Settings > Game > DarkAge Towns. The server reads them at begin play. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Towns"))
class DALIVELIHOODS_API UDATownSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Off = no daily count. Towns still remember that they were founded. */
	UPROPERTY(Config, EditAnywhere, Category = "Towns")
	bool bTownLedgerEnabled = true;

	/** On = a town whose people all died is founded again when the server starts, as if new. For test worlds. */
	UPROPERTY(Config, EditAnywhere, Category = "Towns")
	bool bRefillEmptyTowns = false;

	/** Real seconds between looks at the world clock. The count itself happens once per world day. */
	UPROPERTY(Config, EditAnywhere, Category = "Towns", meta = (ClampMin = "1.0", Units = "s"))
	float CheckRealSeconds = 15.f;

	UPROPERTY(Config, EditAnywhere, Category = "Towns", meta = (ShowOnlyInnerProperties))
	FDATownRules Rules;

	/** On = towns raise, board up and lose buildings of their own after each daily count. The placed houses never change. */
	UPROPERTY(Config, EditAnywhere, Category = "Growth")
	bool bTownsBuild = true;

	UPROPERTY(Config, EditAnywhere, Category = "Growth", meta = (ShowOnlyInnerProperties))
	FDATownPlotRules PlotRules;

	/** Most the ground may rise or fall across a plot. Keep it under the house's footing depth (DarkAge Building). */
	UPROPERTY(Config, EditAnywhere, Category = "Growth", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxPlotSlope = 140.f;

	/** What NPCs build, who for and with what. Each DA Settlement can switch building off, or limit it, for itself. */
	UPROPERTY(Config, EditAnywhere, Category = "NPC building", meta = (ShowOnlyInnerProperties))
	FDANpcBuildRules NpcBuilding;
};
