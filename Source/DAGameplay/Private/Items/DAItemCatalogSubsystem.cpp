// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAItemCatalogSubsystem.h"
#include "DAGameplay.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Items/DAItemDataImport.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemIcons.h"
#include "Items/DAItemPresets.h"
#include "Items/DARecipeDefinition.h"
#include "Misc/PackageName.h"

namespace DAItemCatalogPrivate
{
	template<typename DefinitionType>
	void LoadType(const FPrimaryAssetType& Type, TMap<FName, TObjectPtr<DefinitionType>>& Out)
	{
		UAssetManager& AssetManager = UAssetManager::Get();

		TArray<FPrimaryAssetId> Ids;
		AssetManager.GetPrimaryAssetIdList(Type, Ids);
		if (Ids.IsEmpty())
		{
			UE_LOG(LogDAGameplay, Log, TEXT("Item catalog: no %s assets found."), *Type.ToString());
			return;
		}

		// Synchronous on purpose: lookups must work on the first server tick. These assets are small.
		const TSharedPtr<FStreamableHandle> Handle = AssetManager.LoadPrimaryAssets(Ids);
		if (Handle.IsValid())
		{
			Handle->WaitUntilComplete();
		}

		for (const FPrimaryAssetId& Id : Ids)
		{
			if (DefinitionType* Def = Cast<DefinitionType>(AssetManager.GetPrimaryAssetObject(Id)))
			{
				Out.Add(Id.PrimaryAssetName, Def);
			}
			else
			{
				UE_LOG(LogDAGameplay, Warning, TEXT("Item catalog: %s did not load."), *Id.ToString());
			}
		}
	}
}

const UDAItemCatalogSubsystem* UDAItemCatalogSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UDAItemCatalogSubsystem>() : nullptr;
}

void UDAItemCatalogSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadAllDefinitions();
	ApplyIcons();
}

void UDAItemCatalogSubsystem::Deinitialize()
{
	Items.Reset();
	Recipes.Reset();
	Super::Deinitialize();
}

void UDAItemCatalogSubsystem::LoadAllDefinitions()
{
	if (!UAssetManager::IsInitialized())
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Item catalog: Asset Manager is not initialized; no item assets loaded, code presets only."));
		AddCodePresets();
		return;
	}

	DAItemCatalogPrivate::LoadType(UDAItemDefinition::ItemAssetType, Items);
	DAItemCatalogPrivate::LoadType(UDARecipeDefinition::RecipeAssetType, Recipes);
	AddCodePresets();

	UE_LOG(LogDAGameplay, Log, TEXT("Item catalog: %d items, %d recipes."), Items.Num(), Recipes.Num());
}

void UDAItemCatalogSubsystem::AddCodePresets()
{
	// Real assets win: a preset is only added where no asset of that name loaded.
	int32 AddedItems = 0;
	for (const FName Id : DAItemPresets::GetItemIds())
	{
		if (!Items.Contains(Id))
		{
			if (UDAItemDefinition* Def = DAItemPresets::CreateItem(Id, this))
			{
				Items.Add(Id, Def);
				++AddedItems;
			}
		}
	}
	int32 AddedRecipes = 0;
	for (const FName Id : DAItemPresets::GetRecipeIds())
	{
		if (!Recipes.Contains(Id))
		{
			if (UDARecipeDefinition* Def = DAItemPresets::CreateRecipe(Id, this))
			{
				Recipes.Add(Id, Def);
				++AddedRecipes;
			}
		}
	}
	UE_LOG(LogDAGameplay, Log, TEXT("Item catalog: added %d code preset item(s) and %d recipe(s) with no asset."), AddedItems, AddedRecipes);

	// World content (Content/DarkAge/Data/Items.json) last: an asset or a code preset with the same ID wins.
	int32 AddedData = 0;
	for (const FDAItemDataRow& Row : DAItemDataImport::LoadProjectItems())
	{
		if (!Items.Contains(Row.Id))
		{
			if (UDAItemDefinition* Def = DAItemDataImport::CreateItem(Row, this))
			{
				Items.Add(Row.Id, Def);
				++AddedData;
			}
		}
	}
	UE_LOG(LogDAGameplay, Log, TEXT("Item catalog: added %d world-content item(s)."), AddedData);
}

void UDAItemCatalogSubsystem::ApplyIcons()
{
	if (IsRunningDedicatedServer())
	{
		return;
	}
	DAItemIcons::Apply(DAItemIcons::LoadProjectTable(), Items, Recipes,
		[](const FString& PackageName) { return FPackageName::DoesPackageExist(PackageName); });
}

const UDAItemDefinition* UDAItemCatalogSubsystem::FindItemDefinition(FName ItemId) const
{
	const TObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
	return Found ? Found->Get() : nullptr;
}

const UDARecipeDefinition* UDAItemCatalogSubsystem::FindRecipeDefinition(FName RecipeId) const
{
	const TObjectPtr<UDARecipeDefinition>* Found = Recipes.Find(RecipeId);
	return Found ? Found->Get() : nullptr;
}

const UDARecipeDefinition* UDAItemCatalogSubsystem::FindRecipeProducing(FName ItemId) const
{
	if (ItemId.IsNone())
	{
		return nullptr;
	}
	const UDARecipeDefinition* Best = nullptr;
	for (const TPair<FName, TObjectPtr<UDARecipeDefinition>>& Pair : Recipes)
	{
		const UDARecipeDefinition* Recipe = Pair.Value.Get();
		if (Recipe && Recipe->IsWellFormed()
			&& Recipe->Outputs.ContainsByPredicate([ItemId](const FDAItemAmount& Output) { return Output.GetItemId() == ItemId; })
			&& (!Best || Recipe->GetRecipeId().LexicalLess(Best->GetRecipeId())))
		{
			Best = Recipe;
		}
	}
	return Best;
}

TArray<FName> UDAItemCatalogSubsystem::GetRecipeIds() const
{
	TArray<FName> Ids;
	Recipes.GetKeys(Ids);
	Ids.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	return Ids;
}
