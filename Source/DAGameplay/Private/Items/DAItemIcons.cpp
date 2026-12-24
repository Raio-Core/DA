// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAItemIcons.h"
#include "DAGameplay.h"
#include "Engine/Texture2D.h"
#include "GameplayTagsManager.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace DAItemIconsPrivate
{
	FSoftObjectPath MakeTexturePath(const FDAItemIconTable& Table, const FString& Texture)
	{
		if (Table.TextureRoot.IsEmpty() || Texture.IsEmpty())
		{
			return FSoftObjectPath();
		}
		return FSoftObjectPath(FString::Printf(TEXT("%s/%s.%s"), *Table.TextureRoot, *Texture, *Texture));
	}

	const FDAItemIconRule* FindTagRule(const TArray<FDAItemIconRule>& Rules, const FGameplayTagContainer& Tags)
	{
		return Rules.FindByPredicate([&Tags](const FDAItemIconRule& Rule)
		{
			const FGameplayTag Tag = UGameplayTagsManager::Get().RequestGameplayTag(FName(*Rule.Match), /*ErrorIfNotFound*/ false);
			return Tag.IsValid() && Tags.HasTag(Tag);
		});
	}
}

bool DAItemIcons::ParseTable(const FString& Json, FDAItemIconTable& OutTable, FString& OutError)
{
	OutTable = FDAItemIconTable();
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &OutTable, 0, 0))
	{
		OutTable = FDAItemIconTable();
		OutError = TEXT("Icon data is not a JSON icon table.");
		return false;
	}
	return true;
}

FDAItemIconTable DAItemIcons::LoadProjectTable()
{
	FDAItemIconTable Table;
	const FString Path = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/ItemIcons.json");
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Path))
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Item icons: no table at %s."), *Path);
		return Table;
	}
	FString Error;
	if (!ParseTable(Json, Table, Error))
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Item icons: %s: %s"), *Path, *Error);
	}
	return Table;
}

FSoftObjectPath DAItemIcons::FindItemIcon(const FDAItemIconTable& Table, FName ItemId, const FGameplayTagContainer& ItemTags)
{
	const FString Id = ItemId.ToString();
	if (const FString* Exact = Table.Items.Find(Id))
	{
		return DAItemIconsPrivate::MakeTexturePath(Table, *Exact);
	}
	const FDAItemIconRule* Rule = Table.ItemSuffixRules.FindByPredicate(
		[&Id](const FDAItemIconRule& Candidate) { return !Candidate.Match.IsEmpty() && Id.EndsWith(Candidate.Match); });
	if (!Rule)
	{
		Rule = DAItemIconsPrivate::FindTagRule(Table.ItemTagRules, ItemTags);
	}
	return Rule ? DAItemIconsPrivate::MakeTexturePath(Table, Rule->Icon) : FSoftObjectPath();
}

FSoftObjectPath DAItemIcons::FindRecipeIcon(const FDAItemIconTable& Table, const FGameplayTagContainer& OutputTags)
{
	const FDAItemIconRule* Rule = DAItemIconsPrivate::FindTagRule(Table.RecipeOutputTagRules, OutputTags);
	return DAItemIconsPrivate::MakeTexturePath(Table, Rule ? Rule->Icon : Table.RecipeDefault);
}

void DAItemIcons::Apply(const FDAItemIconTable& Table, const TMap<FName, TObjectPtr<UDAItemDefinition>>& Items,
	const TMap<FName, TObjectPtr<UDARecipeDefinition>>& Recipes, TFunctionRef<bool(const FString& PackageName)> TextureExists)
{
	TMap<FString, bool> Known;
	int32 Missing = 0;
	const auto Usable = [&Known, &Missing, &TextureExists](const FSoftObjectPath& Path)
	{
		if (Path.IsNull())
		{
			return false;
		}
		const FString PackageName = Path.GetLongPackageName();
		if (const bool* Checked = Known.Find(PackageName))
		{
			return *Checked;
		}
		const bool bExists = TextureExists(PackageName);
		Missing += bExists ? 0 : 1;
		return Known.Add(PackageName, bExists);
	};

	int32 ItemsSet = 0;
	for (const TPair<FName, TObjectPtr<UDAItemDefinition>>& Pair : Items)
	{
		UDAItemDefinition* Def = Pair.Value;
		if (!Def || !Def->Icon.IsNull())
		{
			continue;
		}
		const FSoftObjectPath Path = FindItemIcon(Table, Pair.Key, Def->ItemTags);
		if (Usable(Path))
		{
			Def->Icon = TSoftObjectPtr<UTexture2D>(Path);
			++ItemsSet;
		}
	}

	int32 RecipesSet = 0;
	for (const TPair<FName, TObjectPtr<UDARecipeDefinition>>& Pair : Recipes)
	{
		UDARecipeDefinition* Def = Pair.Value;
		if (!Def || !Def->Icon.IsNull())
		{
			continue;
		}
		const TObjectPtr<UDAItemDefinition>* Found = Def->Outputs.IsEmpty() ? nullptr : Items.Find(Def->Outputs[0].GetItemId());
		const UDAItemDefinition* Output = Found ? Found->Get() : nullptr;
		if (Output && !Output->Icon.IsNull())
		{
			Def->Icon = Output->Icon;
			++RecipesSet;
			continue;
		}
		const FSoftObjectPath Path = FindRecipeIcon(Table, Output ? Output->ItemTags : FGameplayTagContainer());
		if (Usable(Path))
		{
			Def->Icon = TSoftObjectPtr<UTexture2D>(Path);
			++RecipesSet;
		}
	}

	UE_LOG(LogDAGameplay, Log, TEXT("Item icons: set on %d item(s) and %d recipe(s)."), ItemsSet, RecipesSet);
	if (Missing > 0)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Item icons: %d texture(s) not found under %s. Is the icon pack copied into Content?"), Missing, *Table.TextureRoot);
	}
}
