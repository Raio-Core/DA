// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcArchetypePresets.h"
#include "DANpcArchetype.h"

namespace DANpcArchetypePresetsPrivate
{
	const TCHAR* const FactionShort[] = {TEXT("EmberCrown"), TEXT("Wyrdkin"), TEXT("GreyCloister"), TEXT("SteppeHosts"), TEXT("FreeCompanies"),
		TEXT("Netwardens"), TEXT("IronholdClans"), TEXT("Rootwise"), TEXT("LastWard"), TEXT("Wellkeepers")};
	const TCHAR* const Roles[] = {TEXT("Carpenter"), TEXT("Smith"), TEXT("Tanner"), TEXT("Cook"), TEXT("Soldier"), TEXT("Labourer"), TEXT("Farmer")};

	FPrimaryAssetId ItemAsset(const TCHAR* ItemId) { return FPrimaryAssetId(FPrimaryAssetType(TEXT("DAItem")), FName(ItemId)); }
	FPrimaryAssetId RecipeAsset(const TCHAR* RecipeId) { return FPrimaryAssetId(FPrimaryAssetType(TEXT("DARecipe")), FName(RecipeId)); }

	FDANpcConsumable Food(const TCHAR* ItemId, float Restore)
	{
		FDANpcConsumable Out;
		Out.Item = ItemAsset(ItemId);
		Out.Need = EDANeed::Hunger;
		Out.Restore = Restore;
		return Out;
	}

	FDANpcTradeGood Good(const TCHAR* ItemId, int32 KeepStock, int32 BuyUpTo, int64 BasePrice)
	{
		FDANpcTradeGood Out;
		Out.Item = ItemAsset(ItemId);
		Out.KeepStock = KeepStock;
		Out.BuyUpTo = BuyUpTo;
		Out.BasePrice = BasePrice;
		return Out;
	}

	FDANpcPriceHint Hint(const TCHAR* ItemId, int64 BasePrice)
	{
		FDANpcPriceHint Out;
		Out.Item = ItemAsset(ItemId);
		Out.BasePrice = BasePrice;
		return Out;
	}

	bool Parse(FName Id, FString& OutFaction, FString& OutRole)
	{
		FString Text = Id.ToString();
		if (!Text.RemoveFromStart(TEXT("Archetype_")))
		{
			return false;
		}
		return Text.Split(TEXT("_"), &OutFaction, &OutRole);
	}

	void Build(UDANpcArchetype& A, const FString& Faction, const FString& Role)
	{
		A.FactionId = FName(*(TEXT("Faction_") + Faction));
		A.InventorySlots = 16;
		// Everyone eats. Raw meat only when desperate: it is listed last and restores little.
		// Farm food (bread, eggs, milk, vegetables) comes before salt meat so stores are kept; raw grain only beats raw meat.
		A.Consumables = {Food(TEXT("Item_CookedMeat"), 0.6f), Food(TEXT("Item_Bread"), 0.55f), Food(TEXT("Item_Egg"), 0.3f),
			Food(TEXT("Item_GoatMilk"), 0.3f), Food(TEXT("Item_Cabbage"), 0.35f), Food(TEXT("Item_Turnip"), 0.3f), Food(TEXT("Item_SaltedMeat"), 0.5f),
			Food(TEXT("Item_Grain"), 0.15f), Food(TEXT("Item_RawMeat"), 0.25f)};
		A.StartingItems = {FDAItemAmount(TEXT("Item_SaltedMeat"), 3)};

		FDANpcTradePolicy& Trade = A.TradePolicy;
		Trade.bTrades = true;
		Trade.StartingCoins = 300;
		Trade.CoinReserve = 20;
		Trade.Goods = {Good(TEXT("Item_CookedMeat"), 2, 4, 6), Good(TEXT("Item_SaltedMeat"), 2, 4, 8)};
		// Everyone buys the food the market actually has and sells what they grow or make beyond their own needs, so farm
		// food reaches the smith and the soldier. Without it each NPC bought only meat and starved beside full stores.
		Trade.bTradeForNeeds = true;
		Trade.MaxFoodListed = 3;
		// What farm food is worth to everyone, so a turnip is priced like a turnip and not at the default.
		// Ore and logs from the village workings too, at what the smith and the carpenter pay, so a field hand's load sells.
		Trade.PriceHints = {Hint(TEXT("Item_Grain"), 1), Hint(TEXT("Item_Turnip"), 1), Hint(TEXT("Item_Cabbage"), 2), Hint(TEXT("Item_Egg"), 1),
			Hint(TEXT("Item_GoatMilk"), 2), Hint(TEXT("Item_Bread"), 3), Hint(TEXT("Item_IronOre"), 6), Hint(TEXT("Item_Log"), 4)};

		if (Role == TEXT("Carpenter"))
		{
			A.RoleTitle = NSLOCTEXT("DASimulation", "RoleCarpenter", "carpenter");
			// A day or so of materials to start with; after that they buy inputs at the market like anyone.
			A.StartingItems.Append({FDAItemAmount(TEXT("Item_Log"), 6), FDAItemAmount(TEXT("Item_Bone"), 3)});
			A.WorkRecipes = {RecipeAsset(TEXT("Recipe_SawPlanks")), RecipeAsset(TEXT("Recipe_FletchArrows"))};
			A.StopWorkAtHeld = 4;
			Trade.Goods.Append({Good(TEXT("Item_Log"), 4, 10, 4), Good(TEXT("Item_Bone"), 2, 6, 2), Good(TEXT("Item_Plank"), 2, 0, 3), Good(TEXT("Item_Arrow"), 0, 0, 1)});
		}
		else if (Role == TEXT("Smith"))
		{
			A.RoleTitle = NSLOCTEXT("DASimulation", "RoleSmith", "smith");
			// A smith knows the worth of what hangs at their belt.
			A.Vigilance = 0.2f;
			// A day or so of materials to start with; after that they buy inputs at the market like anyone.
			A.StartingItems.Append({FDAItemAmount(TEXT("Item_IronOre"), 8)});
			Trade.StartingCoins = 600;
			A.WorkRecipes = {RecipeAsset(TEXT("Recipe_SmeltIron")), RecipeAsset(TEXT("Recipe_Pickaxe")), RecipeAsset(TEXT("Recipe_Dagger")),
				RecipeAsset(TEXT("Recipe_Axe")), RecipeAsset(TEXT("Recipe_Spear")), RecipeAsset(TEXT("Recipe_Sword"))};
			// Forges to order, not to a heap: a few of each on the rack, then more as they sell.
			A.StopWorkAtHeld = 3;
			Trade.Goods.Append({Good(TEXT("Item_IronOre"), 4, 12, 6), Good(TEXT("Item_Plank"), 2, 4, 3), Good(TEXT("Item_Leather"), 1, 3, 12),
				Good(TEXT("Item_IronIngot"), 3, 0, 14), Good(TEXT("Item_Dagger"), 0, 0, 40), Good(TEXT("Item_Sword"), 0, 0, 110),
				Good(TEXT("Item_Axe"), 0, 0, 70), Good(TEXT("Item_Spear"), 0, 0, 55), Good(TEXT("Item_Pickaxe"), 0, 0, 60)});
		}
		else if (Role == TEXT("Tanner"))
		{
			A.RoleTitle = NSLOCTEXT("DASimulation", "RoleTanner", "tanner");
			// A day or so of materials to start with; after that they buy inputs at the market like anyone.
			A.StartingItems.Append({FDAItemAmount(TEXT("Item_Hide"), 6)});
			A.WorkRecipes = {RecipeAsset(TEXT("Recipe_TanHide")), RecipeAsset(TEXT("Recipe_LeatherJerkin"))};
			Trade.Goods.Append({Good(TEXT("Item_Hide"), 4, 10, 6), Good(TEXT("Item_Sinew"), 2, 6, 2), Good(TEXT("Item_Fur"), 0, 0, 18),
				Good(TEXT("Item_Leather"), 4, 0, 12), Good(TEXT("Item_LeatherJerkin"), 0, 0, 90)});
		}
		else if (Role == TEXT("Cook"))
		{
			A.RoleTitle = NSLOCTEXT("DASimulation", "RoleCook", "cook");
			// A day or so of materials to start with; after that they buy inputs at the market like anyone.
			A.StartingItems.Append({FDAItemAmount(TEXT("Item_RawMeat"), 6), FDAItemAmount(TEXT("Item_Salt"), 2)});
			A.WorkRecipes = {RecipeAsset(TEXT("Recipe_CookMeat")), RecipeAsset(TEXT("Recipe_SaltMeat")), RecipeAsset(TEXT("Recipe_BakeBread"))};
			Trade.Goods = {Good(TEXT("Item_RawMeat"), 4, 12, 3), Good(TEXT("Item_Salt"), 2, 6, 2),
				Good(TEXT("Item_CookedMeat"), 3, 0, 6), Good(TEXT("Item_SaltedMeat"), 3, 0, 8)};
		}
		else if (Role == TEXT("Farmer"))
		{
			// The fields are the farmer's work: no shift blocks, which would keep them from farm jobs all day.
			A.bWorksShifts = false;
			// Works village fields and pens (DALivelihoods farming); sells what the household does not eat.
			A.RoleTitle = NSLOCTEXT("DASimulation", "RoleFarmer", "farmer");
			A.Vigilance = -0.2f;
			Trade.StartingCoins = 80;
			A.StartingItems.Add(FDAItemAmount(TEXT("Item_Grain"), 6));
			// Harvests are sold through trading for needs (with PriceHints), so the household keeps a store and lists only
			// MaxFoodListed of each food at a time.
		}
		else if (Role == TEXT("Soldier"))
		{
			A.RoleTitle = NSLOCTEXT("DASimulation", "RoleSoldier", "soldier");
			// Watching people is the job.
			A.Vigilance = 0.8f;
			// The watch: soldiers stand guard from early morning into the evening.
			A.ShiftStartHour = 6.f;
			A.ShiftEndHour = 20.f;
			A.StartingItems.Add(FDAItemAmount(TEXT("Item_Spear"), 1));
			Trade.StartingCoins = 150;
		}
		else
		{
			A.RoleTitle = NSLOCTEXT("DASimulation", "RoleLabourer", "labourer");
			A.Vigilance = -0.3f;
			// Labourers are village field hands (FDAFarmRules::FieldWorkerRoles): their work is farm jobs, not shift blocks.
			A.bWorksShifts = false;
			Trade.StartingCoins = 60;
			// They also work the village iron seam and woodlot, which wear their tools out: a new one comes from the smith.
			A.StartingItems.Append({FDAItemAmount(TEXT("Item_Pickaxe"), 1), FDAItemAmount(TEXT("Item_Axe"), 1)});
			// Room for the tools and a load of ore and logs on top of the household's food and feed.
			A.InventorySlots = 20;
			Trade.Goods.Append({Good(TEXT("Item_Pickaxe"), 1, 1, 60), Good(TEXT("Item_Axe"), 1, 1, 70)});
		}
		// Crafters keep a shop: players buy their surplus and sell them their inputs, face to face, at the NPC's own prices.
		if (Role == TEXT("Carpenter") || Role == TEXT("Smith") || Role == TEXT("Tanner") || Role == TEXT("Cook"))
		{
			A.Shop.bKeepsShop = true;
		}
		if (Role == TEXT("Cook"))
		{
			// The cookhouse fire is kept late.
			A.Shop.OpenHour = 5.f;
			A.Shop.CloseHour = 23.f;
		}
		else if (Role == TEXT("Smith"))
		{
			// Arms are dear and the smith knows it.
			A.Shop.MarkupPercent = 140;
		}
		A.DisplayName = FText::FromString(FString::Printf(TEXT("%s %s"), *Faction, *Role));
	}
}

TArray<FName> DANpcArchetypePresets::GetFactions()
{
	TArray<FName> Out;
	for (const TCHAR* Faction : DANpcArchetypePresetsPrivate::FactionShort)
	{
		Out.Add(FName(*(FString(TEXT("Faction_")) + Faction)));
	}
	return Out;
}

TArray<FName> DANpcArchetypePresets::GetRoles()
{
	TArray<FName> Out;
	for (const TCHAR* Role : DANpcArchetypePresetsPrivate::Roles)
	{
		Out.Add(Role);
	}
	return Out;
}

FName DANpcArchetypePresets::MakeId(FName FactionId, FName Role)
{
	FString Faction = FactionId.ToString();
	Faction.RemoveFromStart(TEXT("Faction_"));
	return FName(*FString::Printf(TEXT("Archetype_%s_%s"), *Faction, *Role.ToString()));
}

TArray<FName> DANpcArchetypePresets::GetIds()
{
	TArray<FName> Out;
	for (const FName Faction : GetFactions())
	{
		for (const FName Role : GetRoles())
		{
			Out.Add(MakeId(Faction, Role));
		}
	}
	return Out;
}

FName DANpcArchetypePresets::GetRole(FName ArchetypeId)
{
	FString Faction, Role;
	return DANpcArchetypePresetsPrivate::Parse(ArchetypeId, Faction, Role) ? FName(*Role) : NAME_None;
}

UDANpcArchetype* DANpcArchetypePresets::Create(FName Id, UObject* Outer)
{
	if (!Outer || !GetIds().Contains(Id))
	{
		return nullptr;
	}
	FString Faction, Role;
	DANpcArchetypePresetsPrivate::Parse(Id, Faction, Role);
	// The object name is the archetype ID, so callers must not create the same preset twice under one Outer.
	UDANpcArchetype* Archetype = NewObject<UDANpcArchetype>(Outer, Id, RF_Transient);
	DANpcArchetypePresetsPrivate::Build(*Archetype, Faction, Role);
	return Archetype;
}
