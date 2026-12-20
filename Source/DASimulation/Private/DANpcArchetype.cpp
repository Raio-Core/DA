// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcArchetype.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "DANpcArchetype"

const FPrimaryAssetType UDANpcArchetype::ArchetypeAssetType(TEXT("DANpcArchetype"));

UDANpcArchetype::UDANpcArchetype()
	: Hunger(1.f / 24.f, 1.f, 0.4f)
	, Rest(1.f / 16.f, 1.f, 0.25f)
	, Safety(0.f, 1.f, 0.3f)
{
}

FPrimaryAssetId UDANpcArchetype::GetPrimaryAssetId() const
{
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return Super::GetPrimaryAssetId();
	}
	return FPrimaryAssetId(ArchetypeAssetType, GetFName());
}

const FDANeedRule& UDANpcArchetype::GetNeedRule(EDANeed Need) const
{
	switch (Need)
	{
	case EDANeed::Rest:   return Rest;
	case EDANeed::Safety: return Safety;
	case EDANeed::Hunger:
	default:              return Hunger;
	}
}

int64 FDANpcTradePolicy::GetBasePrice(FName ItemId) const
{
	for (const FDANpcPriceHint& Hint : PriceHints)
	{
		if (Hint.GetItemId() == ItemId && Hint.BasePrice >= 1)
		{
			return Hint.BasePrice;
		}
	}
	return FMath::Max<int64>(1, DefaultBasePrice);
}

#if WITH_EDITOR
EDataValidationResult UDANpcArchetype::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}

	for (const FDANpcConsumable& Consumable : Consumables)
	{
		if (Consumable.GetItemId().IsNone() || Consumable.Item.PrimaryAssetType != UDAItemDefinition::ItemAssetType)
		{
			Context.AddError(LOCTEXT("BadConsumable", "Every consumable needs a DAItem."));
			Result = EDataValidationResult::Invalid;
		}
	}
	for (const FPrimaryAssetId& RecipeId : WorkRecipes)
	{
		if (!RecipeId.IsValid() || RecipeId.PrimaryAssetType != UDARecipeDefinition::RecipeAssetType)
		{
			Context.AddError(LOCTEXT("BadRecipe", "Every work recipe must be a DARecipe."));
			Result = EDataValidationResult::Invalid;
		}
	}
	for (const FDAItemAmount& Amount : StartingItems)
	{
		if (Amount.Count <= 0 || Amount.GetItemId().IsNone())
		{
			Context.AddError(LOCTEXT("BadStartingItem", "Starting items need a DAItem and a count of 1 or more."));
			Result = EDataValidationResult::Invalid;
		}
	}
	for (const FDANpcPriceHint& Hint : TradePolicy.PriceHints)
	{
		if (Hint.GetItemId().IsNone() || Hint.BasePrice < 1)
		{
			Context.AddError(LOCTEXT("BadPriceHint", "Trade price hints need a DAItem and a base price of 1 or more."));
			Result = EDataValidationResult::Invalid;
		}
	}
	if (TradePolicy.HistoryMinPercent > TradePolicy.HistoryMaxPercent)
	{
		Context.AddError(LOCTEXT("BadHistoryBand", "Trade HistoryMinPercent must not be above HistoryMaxPercent."));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE

bool UDANpcArchetype::IsShiftHour(float Hour) const
{
	if (!bWorksShifts || FMath::IsNearlyEqual(ShiftStartHour, ShiftEndHour))
	{
		return false;
	}
	// A start after the end wraps past midnight (a night watch).
	return ShiftStartHour < ShiftEndHour
		? (Hour >= ShiftStartHour && Hour < ShiftEndHour)
		: (Hour >= ShiftStartHour || Hour < ShiftEndHour);
}
