// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Crafting/DACraftingStation.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Crafting/DACraftingSettings.h"
#include "Crafting/DACraftingTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Loop/DALoopEvents.h"
#include "Net/UnrealNetwork.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillCatalogSubsystem.h"
#include "Skills/DASkillComponent.h"

#define LOCTEXT_NAMESPACE "DACraftingStation"

namespace DACraftingStationPrivate
{
	const FDARecipeRule* FindRule(FName RecipeId)
	{
		return UDACraftingSettings::Get().Recipes.FindByPredicate([RecipeId](const FDARecipeRule& Rule) { return Rule.RecipeId == RecipeId; });
	}

	const ADACraftingStation* FindNearest(const AActor& Body, TFunctionRef<bool(const FGameplayTag&)> Serves)
	{
		const UWorld* World = Body.GetWorld();
		if (!World)
		{
			return nullptr;
		}
		const FVector Where = Body.GetActorLocation();
		const ADACraftingStation* Best = nullptr;
		double BestDistSq = TNumericLimits<double>::Max();
		// Stations are few and this runs twice per craft, so a plain iteration is cheaper than keeping a registry.
		for (TActorIterator<ADACraftingStation> It(const_cast<UWorld*>(World)); It; ++It)
		{
			const ADACraftingStation* Station = *It;
			if (!IsValid(Station) || !Serves(Station->GetStationTag()))
			{
				continue;
			}
			const double DistSq = FVector::DistSquared(Where, Station->GetActorLocation());
			if (DistSq <= FMath::Square(static_cast<double>(Station->GetServerCraftRange())) && DistSq < BestDistSq)
			{
				Best = Station;
				BestDistSq = DistSq;
			}
		}
		return Best;
	}
}

ADACraftingStation::ADACraftingStation()
{
	PrimaryActorTick.bCanEverTick = false;
	// Usually placed in the level, but a Blueprint spawned at runtime must exist on clients too. Nothing changes after
	// spawn, so it sleeps after the first send.
	bReplicates = true;
	NetDormancy = DORM_Initial;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	// An engine shape until a Blueprint gives it a real mesh, so a freshly placed one is visible and the
	// interaction prompt (a visibility sweep) can find it.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (PlaceholderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(PlaceholderMesh.Object);
	}
	StationTag = DACraftingTags::Station_Workbench;
}

void ADACraftingStation::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADACraftingStation, StationTag);
}

FText ADACraftingStation::GetStationName() const
{
	if (!DisplayName.IsEmpty())
	{
		return DisplayName;
	}
	if (const FDACraftingStationInfo* Info = FDACraftingRules::FindStationInfo(StationTag); Info && !Info->DisplayName.IsEmpty())
	{
		return Info->DisplayName;
	}
	FString Name = StationTag.IsValid() ? StationTag.GetTagName().ToString() : FString(TEXT("Station"));
	int32 Dot = INDEX_NONE;
	if (Name.FindLastChar(TEXT('.'), Dot))
	{
		Name.RightChopInline(Dot + 1);
	}
	return FText::FromString(Name);
}

FText ADACraftingStation::GetInteractionPrompt(const APawn* Interactor) const
{
	return FText::Format(LOCTEXT("Prompt", "Use {0}"), GetStationName());
}

void ADACraftingStation::OnInteractLocal(APawn* Interactor)
{
	FDALoopClientEvents::OnOpenStation().Broadcast(this, Interactor);
}

// ---- FDACraftingRules ----

FGameplayTag FDACraftingRules::GetRequiredStation(const UDARecipeDefinition& Recipe)
{
	if (const FDARecipeRule* Rule = DACraftingStationPrivate::FindRule(Recipe.GetRecipeId()); Rule && Rule->bOverrideStation)
	{
		return Rule->StationTag;
	}
	for (const FGameplayTag& Tag : Recipe.RecipeTags)
	{
		if (Tag.MatchesTag(DACraftingTags::Station) && Tag != DACraftingTags::Station.GetTag())
		{
			return Tag;
		}
	}
	return GetPresetStation(Recipe.GetRecipeId());
}

FGameplayTag FDACraftingRules::GetPresetStation(FName RecipeId)
{
	struct FEntry
	{
		const TCHAR* Recipe;
		int32 Station; // 0 hearth, 1 tannery, 2 workbench, 3 forge, 4 alchemist, 5 prison workshop
	};
	static const FEntry Entries[] = {
		{TEXT("Recipe_CookMeat"), 0}, {TEXT("Recipe_BakeBread"), 0}, {TEXT("Recipe_Bandage"), 0}, {TEXT("Recipe_HealingPoultice"), 4},
		{TEXT("Recipe_TanHide"), 1}, {TEXT("Recipe_TanBlightedHide"), 1}, {TEXT("Recipe_RetanLeathers"), 1},
		{TEXT("Recipe_SawPlanks"), 2}, {TEXT("Recipe_FletchArrows"), 2}, {TEXT("Recipe_Spear"), 2}, {TEXT("Recipe_Bow"), 2},
		{TEXT("Recipe_WarBow"), 2}, {TEXT("Recipe_WoodShield"), 2},
		{TEXT("Recipe_Staff"), 2}, {TEXT("Recipe_LeatherJerkin"), 2}, {TEXT("Recipe_SurveySheet"), 2},
		{TEXT("Recipe_SmeltBrokenWeapons"), 3}, {TEXT("Recipe_SmeltSplitMail"), 3},
		{TEXT("Recipe_SmeltIron"), 3}, {TEXT("Recipe_Dagger"), 3}, {TEXT("Recipe_Sword"), 3}, {TEXT("Recipe_Axe"), 3},
		{TEXT("Recipe_Pickaxe"), 3}, {TEXT("Recipe_MailShirt"), 3}, {TEXT("Recipe_PlateCuirass"), 3},
		{TEXT("Recipe_IronShield"), 3}, {TEXT("Recipe_Greataxe"), 3}, {TEXT("Recipe_SteelSword"), 3}, {TEXT("Recipe_SteelPlate"), 3},
		{TEXT("Recipe_RoastFish"), 0}, {TEXT("Recipe_SmokeFish"), 0}, {TEXT("Recipe_FishingRod"), 2},
		// Seasoned and master recipes.
		{TEXT("Recipe_RaisedPie"), 0}, {TEXT("Recipe_MoonwortSalve"), 4}, {TEXT("Recipe_FeastPlatter"), 0}, {TEXT("Recipe_MandrakeDraught"), 4},
		{TEXT("Recipe_OakTanHide"), 1}, {TEXT("Recipe_BoilLeather"), 1},
		{TEXT("Recipe_BlackOakPlanks"), 2}, {TEXT("Recipe_BlackOakShield"), 2}, {TEXT("Recipe_BlackOakSpear"), 2}, {TEXT("Recipe_YewStaves"), 2}, {TEXT("Recipe_MasterLongbow"), 2}, {TEXT("Recipe_OakTannedCoat"), 2}, {TEXT("Recipe_BoiledHarness"), 2},
		{TEXT("Recipe_FineSteel"), 3}, {TEXT("Recipe_FineSteelSword"), 3}, {TEXT("Recipe_PaleIngot"), 3}, {TEXT("Recipe_PaleSword"), 3}, {TEXT("Recipe_PalePlate"), 3},
		{TEXT("Recipe_PrisonShiv"), 5}, {TEXT("Recipe_LoadedDice"), 5}, {TEXT("Recipe_BonePick"), 5},
	};
	for (const FEntry& Entry : Entries)
	{
		if (RecipeId == FName(Entry.Recipe))
		{
			switch (Entry.Station)
			{
			case 0: return DACraftingTags::Station_Hearth;
			case 1: return DACraftingTags::Station_Tannery;
			case 2: return DACraftingTags::Station_Workbench;
			case 4: return DACraftingTags::Station_Alchemy;
			case 5: return DACraftingTags::Station_Workbench_Prison;
			default: return DACraftingTags::Station_Forge;
			}
		}
	}
	return FGameplayTag();
}

bool FDACraftingRules::StationServes(const FGameplayTag& StationTag, const FGameplayTag& Required)
{
	return !Required.IsValid() || (StationTag.IsValid() && StationTag.MatchesTag(Required));
}

bool FDACraftingRules::IsMadeAt(const FGameplayTag& StationTag, const UDARecipeDefinition& Recipe)
{
	if (StationServes(StationTag, GetRequiredStation(Recipe)))
	{
		return true;
	}
	const FDACraftingStationInfo* Info = FindStationInfo(StationTag);
	return Info && Info->ExtraRecipes.Contains(Recipe.GetRecipeId());
}

const ADACraftingStation* FDACraftingRules::FindStationInReach(const AActor& Body, const UDARecipeDefinition& Recipe)
{
	return DACraftingStationPrivate::FindNearest(Body, [&Recipe](const FGameplayTag& StationTag) { return IsMadeAt(StationTag, Recipe); });
}

const ADACraftingStation* FDACraftingRules::FindStationInReach(const AActor& Body, const FGameplayTag& Required)
{
	return DACraftingStationPrivate::FindNearest(Body, [&Required](const FGameplayTag& StationTag) { return StationServes(StationTag, Required); });
}

bool FDACraftingRules::CanCraftHere(const AActor* Body, const UDARecipeDefinition& Recipe)
{
	if (!GetRequiredStation(Recipe).IsValid())
	{
		return true;
	}
	return Body && FindStationInReach(*Body, Recipe) != nullptr;
}

const FDACraftingStationInfo* FDACraftingRules::FindStationInfo(const FGameplayTag& StationTag)
{
	const FDACraftingStationInfo* Best = nullptr;
	for (const FDACraftingStationInfo& Info : UDACraftingSettings::Get().Stations)
	{
		// Both are ancestors of StationTag, so the one that matches the other is the closer of the two.
		if (Info.StationTag.IsValid() && StationTag.MatchesTag(Info.StationTag) && (!Best || Info.StationTag.MatchesTag(Best->StationTag)))
		{
			Best = &Info;
		}
	}
	return Best;
}

bool FDACraftingRules::IsPrisonRecipe(const UDARecipeDefinition& Recipe)
{
	return GetRequiredStation(Recipe) == DACraftingTags::Station_Workbench_Prison.GetTag();
}

bool FDACraftingRules::IsEnabled(const UDARecipeDefinition& Recipe)
{
	const FDARecipeRule* Rule = DACraftingStationPrivate::FindRule(Recipe.GetRecipeId());
	return !Rule || Rule->bEnabled;
}

FDACraftSkillGate FDACraftingRules::GetSkillGate(const UDARecipeDefinition& Recipe)
{
	FDACraftSkillGate Gate;
	if (UDACraftingSettings::Get().bEnforceSkillGates)
	{
		const FDARecipeRule* Rule = DACraftingStationPrivate::FindRule(Recipe.GetRecipeId());
		const bool bOverride = Rule && Rule->bOverrideSkill;
		Gate.Skill = bOverride ? Rule->RequiredSkill : Recipe.RequiredSkill;
		Gate.Level = Gate.Skill.IsNone() ? 0 : (bOverride ? Rule->RequiredSkillLevel : Recipe.RequiredSkillLevel);
	}
	return Gate;
}

const FDACraftQualityRules& FDACraftingRules::GetQualityRules()
{
	return UDACraftingSettings::Get().Quality;
}

FName FDACraftingRules::GetCraftSkill(const UObject* WorldContext, const UDARecipeDefinition& Recipe)
{
	const FDACraftSkillGate Gate = GetSkillGate(Recipe);
	if (!Gate.Skill.IsNone())
	{
		return Gate.Skill;
	}
	const UDASkillCatalogSubsystem* Skills = UDASkillCatalogSubsystem::Get(WorldContext);
	if (!Skills)
	{
		return NAME_None;
	}
	const TArray<FDASkillCatalog::FMatch> Matches = Skills->GetCatalog().FindMatches(DASkillActivities::ForRecipe(Recipe));
	return Matches.IsEmpty() ? FName() : Matches[0].Spec->SkillId;
}

bool FDACraftingRules::RollsQuality(const FDAItemCatalog& Catalog, const UDARecipeDefinition& Recipe)
{
	const FDACraftQualityRules& Rules = GetQualityRules();
	if (!Rules.bRollQuality || !Rules.bGearOnly)
	{
		return Rules.bRollQuality;
	}
	return Recipe.Outputs.ContainsByPredicate([&Catalog](const FDAItemAmount& Output)
	{
		const UDAItemDefinition* Item = Catalog.FindItemDefinition(Output.GetItemId());
		return Item && Item->MaxStack <= 1;
	});
}

FDACraftQualityCheck FDACraftingRules::GetQualityCheck(const AActor* Player, const AActor* Body, const UDARecipeDefinition& Recipe)
{
	const FDACraftQualityRules& Rules = GetQualityRules();
	const FDARecipeRule* Rule = DACraftingStationPrivate::FindRule(Recipe.GetRecipeId());
	const FName Skill = GetCraftSkill(Player, Recipe);
	const UDASkillComponent* Skills = UDASkillComponent::FindFor(Player);
	const float Level = Skills && !Skill.IsNone() ? Skills->GetEffectiveSkillLevel(Skill) : 1.f;
	// Hand work gets nothing from a station that happens to be near.
	const ADACraftingStation* Station = Body && GetRequiredStation(Recipe).IsValid() ? FindStationInReach(*Body, Recipe) : nullptr;

	FDACraftQualityCheck Check;
	Check.Modifier = FDACraftQuality::ModifierFor(Rules, Level, Station ? Station->GetQualityBonus() : 0);
	Check.Difficulty = FDACraftQuality::DifficultyFor(Rules, GetSkillGate(Recipe).Level, Recipe.CraftSeconds,
		Rule && Rule->QualityDifficulty > 0 ? Rule->QualityDifficulty : Recipe.QualityDifficulty);
	return Check;
}

#undef LOCTEXT_NAMESPACE
