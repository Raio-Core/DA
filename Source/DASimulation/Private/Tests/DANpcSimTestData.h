// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

// Shared fixture for the DA.Simulation tests: items, recipes and archetypes as transient objects, plus helpers.
// Included only from test .cpp files inside WITH_DEV_AUTOMATION_TESTS.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "DANpcArchetype.h"
#include "DANpcSimulation.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DANpcSimulationTests
{
	inline constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	constexpr double Hour = 3600.0;
	constexpr double Step = 60.0;
	constexpr double Ratio = 4.0;

	inline const FName Flour(TEXT("Item_Flour"));
	inline const FName Bread(TEXT("Item_Bread"));
	inline const FName Bake(TEXT("Recipe_Bread"));
	inline const FName Baker(TEXT("Npc_Baker"));

	/** Items, recipes and archetypes as transient objects: stands in for both catalog subsystems. */
	class FTestWorldData : public FDAItemCatalog, public FDANpcArchetypeSource
	{
	public:
		FTestWorldData()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DANpcSimTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
		}

		UDAItemDefinition* AddItem(FName ItemId, int32 MaxStack)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->MaxStack = MaxStack;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
			return Def;
		}

		UDARecipeDefinition* AddRecipe(FName RecipeId, TArray<FDAItemAmount> Inputs, TArray<FDAItemAmount> Outputs, float CraftSeconds)
		{
			UDARecipeDefinition* Def = NewObject<UDARecipeDefinition>(Package.Get(), RecipeId, RF_Transient);
			Def->Inputs = MoveTemp(Inputs);
			Def->Outputs = MoveTemp(Outputs);
			Def->CraftSeconds = CraftSeconds;
			Recipes.Add(RecipeId, TStrongObjectPtr<UDARecipeDefinition>(Def));
			return Def;
		}

		UDANpcArchetype* AddArchetype(FName ArchetypeId)
		{
			UDANpcArchetype* Def = NewObject<UDANpcArchetype>(Package.Get(), ArchetypeId, RF_Transient);
			// Tests that want shift work turn it on; the rest test needs, crafting and trade on their own.
			Def->bWorksShifts = false;
			Archetypes.Add(ArchetypeId, TStrongObjectPtr<UDANpcArchetype>(Def));
			return Def;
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

		virtual const UDANpcArchetype* FindArchetype(FName ArchetypeId) const override
		{
			const TStrongObjectPtr<UDANpcArchetype>* Found = Archetypes.Find(ArchetypeId);
			return Found ? Found->Get() : nullptr;
		}

		FDANpcSimContext Context(double TimeRatio = Ratio) const { return FDANpcSimContext(*this, *this, TimeRatio); }

	private:
		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
		TMap<FName, TStrongObjectPtr<UDARecipeDefinition>> Recipes;
		TMap<FName, TStrongObjectPtr<UDANpcArchetype>> Archetypes;
	};

	/** A baker who never gets tired or scared, so only hunger and work are in play unless a test changes it. */
	inline UDANpcArchetype* AddBaker(FTestWorldData& Data)
	{
		Data.AddItem(Flour, 50);
		Data.AddItem(Bread, 20);
		Data.AddRecipe(Bake, { FDAItemAmount(Flour, 2) }, { FDAItemAmount(Bread, 1) }, 30.f);

		UDANpcArchetype* Archetype = Data.AddArchetype(Baker);
		Archetype->Hunger = FDANeedRule(0.1f, 1.f, 0.4f);
		Archetype->Rest = FDANeedRule(0.f, 1.f, 0.25f);
		Archetype->Safety = FDANeedRule(0.f, 1.f, 0.3f);
		Archetype->InventorySlots = 4;

		FDANpcConsumable BreadFood;
		BreadFood.Item = FPrimaryAssetId(UDAItemDefinition::ItemAssetType, Bread);
		BreadFood.Need = EDANeed::Hunger;
		BreadFood.Restore = 0.5f;
		Archetype->Consumables.Add(BreadFood);
		return Archetype;
	}

	inline FDANpcSpawnParams BakerParams(TArray<FDAItemAmount> Items = {})
	{
		FDANpcSpawnParams Params;
		Params.ArchetypeId = Baker;
		Params.DisplayName = TEXT("Test Baker");
		Params.HomeRegion = TEXT("Region_Heartland");
		Params.ExtraItems = MoveTemp(Items);
		return Params;
	}

	inline void RunSteps(FDANpcSimulation& Sim, const FDANpcSimContext& Context, int32 Count, TArray<FDANpcEvent>* Events = nullptr)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Sim.Step(Context, Step, Events);
		}
	}

	inline int32 CountEvents(const TArray<FDANpcEvent>& Events, EDANpcEventType Type)
	{
		int32 Count = 0;
		for (const FDANpcEvent& Event : Events)
		{
			Count += Event.Type == Type ? 1 : 0;
		}
		return Count;
	}

	inline bool SameRecord(const FDANpcRecord& A, const FDANpcRecord& B)
	{
		return A.Id == B.Id && A.ArchetypeId == B.ArchetypeId && A.Needs == B.Needs && A.Inventory.Slots == B.Inventory.Slots
			&& A.Action == B.Action && A.CurrentRecipeId == B.CurrentRecipeId && A.ActionRemainingSeconds == B.ActionRemainingSeconds
			&& A.StarvingSeconds == B.StarvingSeconds && A.bAlive == B.bAlive && A.DeathCause == B.DeathCause
			&& A.DeathSimTime == B.DeathSimTime && A.Family == B.Family && A.Memories == B.Memories;
	}
}
