// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Market/DAMarketTypes.h"
#include "DAMarketRegionDefinition.generated.h"

/**
 * One market region: its name and its rules (fees, tax, limits). The server makes one market per region asset.
 * The region ID is the asset name (for example "MarketRegion_Heartland"); do not rename a shipped region,
 * same rule as items. Put these under Content/DarkAge/Market/.
 */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDAMarketRegionDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Primary asset type registered in DefaultGame.ini. */
	static const FPrimaryAssetType RegionAssetType;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UFUNCTION(BlueprintPure, Category = "Market")
	FName GetRegionId() const { return GetFName(); }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Market|Display")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Market")
	FDAMarketTuning Tuning;
};
