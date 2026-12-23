// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Stalls/DAStallTypes.h"
#include "DAEconomySettings.generated.h"

class ADAMarketStall;
class UStaticMesh;

/** Project Settings > Game > DarkAge Economy. The server reads them as it goes, so changes in the editor apply at once. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Economy"))
class DALIVELIHOODS_API UDAEconomySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAEconomySettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Off = no buying, selling or listing at stalls. Goods and coin already there are kept. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls")
	bool bStallsEnabled = true;

	/** Stall counts, sellers, listing limits and duration, fees and tax. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls", meta = (ShowOnlyInnerProperties))
	FDAStallRules Stalls;

	/** How close to a stall a player must be to trade. Measured by the server. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls|Use", meta = (ClampMin = "100.0", Units = "cm"))
	float StallRangeCm = 600.f;

	/** Rows sent for one page of a search. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls|Use", meta = (ClampMin = "1", ClampMax = "50"))
	int32 PageSize = 12;

	/** Shortest time between two requests from one player. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls|Use", meta = (ClampMin = "0.0", Units = "s"))
	float RequestInterval = 0.2f;

	/** On = a stall also shows what is for sale in other towns. Buying still means going there. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls|Use")
	bool bBrowseOtherTowns = true;

	/** Real seconds between looks at what has run out and at towns still missing stalls. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls|Use", meta = (ClampMin = "1.0", Units = "s"))
	float CheckRealSeconds = 10.f;

	/** On = towns put up their stalls around the market square by themselves. Stalls placed in the level by hand count first. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls|Placing")
	bool bPlaceStallsInTowns = true;

	/** A town's stalls go up when a player first comes this near. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls|Placing", meta = (ClampMin = "1000.0", Units = "cm"))
	float PlaceWithinCm = 25000.f;

	/** Room each stall is given along the row. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls|Placing", meta = (ClampMin = "150.0", Units = "cm"))
	float StallSpacingCm = 450.f;

	/** Most the ground may rise or fall under a stall. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls|Placing", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxStallSlopeCm = 60.f;

	/** The stall actor to put up; a Blueprint child can add goods, awnings and sounds. Empty = the plain C++ one. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls|Placing")
	TSoftClassPtr<ADAMarketStall> StallClass;

	/** Looks, taken in turn. Ones that are not installed are skipped; with none a plain block is shown. */
	UPROPERTY(Config, EditAnywhere, Category = "Market stalls|Placing")
	TArray<TSoftObjectPtr<UStaticMesh>> StallMeshes;
};
