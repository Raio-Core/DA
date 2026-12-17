// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Market/DAMarketRegionDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "DAMarketRegionDefinition"

const FPrimaryAssetType UDAMarketRegionDefinition::RegionAssetType(TEXT("DAMarketRegion"));

FPrimaryAssetId UDAMarketRegionDefinition::GetPrimaryAssetId() const
{
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return Super::GetPrimaryAssetId();
	}
	return FPrimaryAssetId(RegionAssetType, GetFName());
}

#if WITH_EDITOR
EDataValidationResult UDAMarketRegionDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}

	if (Tuning.ListingFeeBasisPoints < 0 || Tuning.ListingFeeBasisPoints > 10000
		|| Tuning.SalesTaxBasisPoints < 0 || Tuning.SalesTaxBasisPoints > 10000)
	{
		Context.AddError(LOCTEXT("BadBasisPoints", "Fees and tax must be between 0 and 10000 basis points."));
		Result = EDataValidationResult::Invalid;
	}
	if (Tuning.MinListingFee < 0)
	{
		Context.AddError(LOCTEXT("BadMinFee", "MinListingFee cannot be negative."));
		Result = EDataValidationResult::Invalid;
	}
	if (Tuning.MaxOrdersPerTrader < 1 || Tuning.MaxUnitPrice < 1 || Tuning.MaxOrderQuantity < 1)
	{
		Context.AddError(LOCTEXT("BadLimits", "Order limits must be at least 1."));
		Result = EDataValidationResult::Invalid;
	}
	if (DisplayName.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("NoDisplayName", "Market region has no DisplayName."));
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
