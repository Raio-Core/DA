// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DARecipeDefinition.h"
#include "Items/DAItemDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "DARecipeDefinition"

const FPrimaryAssetType UDARecipeDefinition::RecipeAssetType(TEXT("DARecipe"));

FPrimaryAssetId UDARecipeDefinition::GetPrimaryAssetId() const
{
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return Super::GetPrimaryAssetId();
	}
	return FPrimaryAssetId(RecipeAssetType, GetFName());
}

bool UDARecipeDefinition::IsWellFormed() const
{
	if (Inputs.IsEmpty() || Outputs.IsEmpty())
	{
		return false;
	}
	for (const TArray<FDAItemAmount>* List : { &Inputs, &Outputs })
	{
		for (const FDAItemAmount& Amount : *List)
		{
			if (Amount.Count <= 0 || Amount.GetItemId().IsNone() || Amount.Item.PrimaryAssetType != UDAItemDefinition::ItemAssetType)
			{
				return false;
			}
		}
	}
	return true;
}

#if WITH_EDITOR
EDataValidationResult UDARecipeDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}
	if (!IsWellFormed())
	{
		Context.AddError(LOCTEXT("Malformed", "Recipe needs at least one input and one output, each a DAItem with a count of 1 or more."));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
