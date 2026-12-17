// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAItemDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "DAItemDefinition"

const FPrimaryAssetType UDAItemDefinition::ItemAssetType(TEXT("DAItem"));

FPrimaryAssetId UDAItemDefinition::GetPrimaryAssetId() const
{
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return Super::GetPrimaryAssetId();
	}
	return FPrimaryAssetId(ItemAssetType, GetFName());
}

#if WITH_EDITOR
EDataValidationResult UDAItemDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}

	if (MaxStack < 1)
	{
		Context.AddError(LOCTEXT("BadMaxStack", "MaxStack must be at least 1."));
		Result = EDataValidationResult::Invalid;
	}
	if (Weight < 0.f)
	{
		Context.AddError(LOCTEXT("BadWeight", "Weight cannot be negative."));
		Result = EDataValidationResult::Invalid;
	}
	if (DisplayName.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("NoDisplayName", "Item has no DisplayName."));
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
