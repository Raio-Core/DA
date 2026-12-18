// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "Items/DAItemTypes.h"
#include "Items/DARecipeDefinition.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DALivelihoodTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Every code preset item and recipe, in a throwaway package, standing in for UDAItemCatalogSubsystem. */
	class FPresetCatalog : public FDAItemCatalog
	{
	public:
		FPresetCatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DALivelihoodTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
			for (const FName Id : DAItemPresets::GetItemIds())
			{
				Items.Add(Id, TStrongObjectPtr<UDAItemDefinition>(DAItemPresets::CreateItem(Id, Package.Get())));
			}
			for (const FName Id : DAItemPresets::GetRecipeIds())
			{
				Recipes.Add(Id, TStrongObjectPtr<UDARecipeDefinition>(DAItemPresets::CreateRecipe(Id, Package.Get())));
			}
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override
		{
			const TStrongObjectPtr<UDARecipeDefinition>* Found = Recipes.Find(RecipeId);
			return Found ? Found->Get() : nullptr;
		}

		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
		TMap<FName, TStrongObjectPtr<UDARecipeDefinition>> Recipes;
	};
}

#endif
