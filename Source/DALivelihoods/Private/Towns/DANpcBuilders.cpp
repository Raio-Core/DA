// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DANpcBuilders.h"
#include "Algo/BinarySearch.h"
#include "DANpcArchetypePresets.h"
#include "Math/RandomStream.h"

namespace DANpcBuildersPrivate
{
	const FDANpcRecord* FindNpc(const TArray<FDANpcRecord>& Npcs, FDANpcId Id)
	{
		// The simulation keeps its records in ID order and never removes one.
		const int32 Index = Algo::LowerBoundBy(Npcs, Id.Value, [](const FDANpcRecord& Npc) { return Npc.Id.Value; });
		return Npcs.IsValidIndex(Index) && Npcs[Index].Id == Id ? &Npcs[Index] : nullptr;
	}

	bool Suits(const FDABuildTemplate& Template, const FDATownState& Town, const FDANpcBuildOwner& Owner, const TArray<FName>& Allowed)
	{
		return (Allowed.IsEmpty() || Allowed.Contains(Template.Id))
			&& (Template.OwnerRoles.IsEmpty() || Template.OwnerRoles.Contains(Owner.Role))
			&& Owner.Coins >= Template.MinOwnerCoins
			&& Town.Latest.People >= Template.MinTownPeople;
	}

	/** How much of a full day's haul this country gives. */
	float GetYield(bool bSurveyed, float LandShare, const FDANpcBuildRules& Rules)
	{
		return bSurveyed ? FMath::Clamp(LandShare / FMath::Max(0.01f, Rules.GoodLandShare), FMath::Clamp(Rules.PoorLandYield, 0.f, 1.f), 1.f) : 1.f;
	}
}

FDANpcBuildRules::FDANpcBuildRules()
{
	FDABuildTemplate& Hut = Templates.AddDefaulted_GetRef();
	Hut.Id = TEXT("Hut");
	Hut.Weight = 1.f;
	Hut.MinWidth = 1;
	Hut.MaxWidth = 2;
	Hut.WindowShare = 0.15f;

	FDABuildTemplate& Cottage = Templates.AddDefaulted_GetRef();
	Cottage.Id = TEXT("Cottage");
	Cottage.Weight = 3.f;

	FDABuildTemplate& Farmstead = Templates.AddDefaulted_GetRef();
	Farmstead.Id = TEXT("Farmstead");
	Farmstead.Weight = 3.f;
	Farmstead.OwnerRoles = {TEXT("Farmer"), TEXT("Labourer")};
	Farmstead.BackRow = EDABuildBackRow::Yard;

	FDABuildTemplate& Workshop = Templates.AddDefaulted_GetRef();
	Workshop.Id = TEXT("Workshop");
	Workshop.Purpose = TEXT("Workshop");
	Workshop.Weight = 4.f;
	Workshop.OwnerRoles = {TEXT("Carpenter"), TEXT("Smith"), TEXT("Tanner"), TEXT("Cook")};
	Workshop.MinWidth = 3;
	Workshop.BackRow = EDABuildBackRow::Yard;
	Workshop.WindowShare = 0.5f;

	FDABuildTemplate& TownHouse = Templates.AddDefaulted_GetRef();
	TownHouse.Id = TEXT("TownHouse");
	TownHouse.Weight = 4.f;
	TownHouse.MinOwnerCoins = 400;
	TownHouse.MinWidth = 3;
	TownHouse.MinStoreys = 2;
	TownHouse.MaxStoreys = 2;
	TownHouse.BackRow = EDABuildBackRow::LeanTo;
	TownHouse.WindowShare = 0.5f;

	const auto AddFaction = [this](const TCHAR* FactionId, EDANpcWallChoice Walls, EDANpcRoofChoice Roof) -> FDAFactionBuildStyle&
	{
		FDAFactionBuildStyle& Style = Factions.AddDefaulted_GetRef();
		Style.FactionId = FactionId;
		Style.Walls = Walls;
		Style.Roof = Roof;
		return Style;
	};
	// Each reference is used before the next faction is added, which may move the list.
	AddFaction(TEXT("Faction_EmberCrown"), EDANpcWallChoice::FromLand, EDANpcRoofChoice::FromLand).TemplateWeights.Add(TEXT("TownHouse"), 1.5f);
	FDAFactionBuildStyle& Barrow = AddFaction(TEXT("Faction_Wyrdkin"), EDANpcWallChoice::StoneBelow, EDANpcRoofChoice::Thatch);
	Barrow.TemplateWeights.Add(TEXT("TownHouse"), 0.f);
	Barrow.TemplateWeights.Add(TEXT("Hut"), 2.f);
	AddFaction(TEXT("Faction_GreyCloister"), EDANpcWallChoice::StoneBelow, EDANpcRoofChoice::Slate);
	FDAFactionBuildStyle& Saltgrass = AddFaction(TEXT("Faction_SteppeHosts"), EDANpcWallChoice::Timber, EDANpcRoofChoice::Thatch);
	Saltgrass.TemplateWeights.Add(TEXT("Farmstead"), 2.f);
	Saltgrass.TemplateWeights.Add(TEXT("TownHouse"), 0.5f);
	AddFaction(TEXT("Faction_IronholdClans"), EDANpcWallChoice::Stone, EDANpcRoofChoice::Slate);
}

const FDAFactionBuildStyle* FDANpcBuildRules::FindFaction(FName FactionId) const
{
	return Factions.FindByPredicate([FactionId](const FDAFactionBuildStyle& Style) { return Style.FactionId == FactionId; });
}

FName FDANpcBuilders::LogItem()
{
	return TEXT("Item_Log");
}

FName FDANpcBuilders::PlankItem()
{
	return TEXT("Item_Plank");
}

FName FDANpcBuilders::StoneItem()
{
	return TEXT("Item_Stone");
}

int32 FDANpcBuilders::GetSiteLimit(bool bTownBuilds, int32 TownLimit, FName FactionId, int32 SitesHere, int32 SitesInWorld, const FDANpcBuildRules& Rules)
{
	const FDAFactionBuildStyle* Style = Rules.FindFaction(FactionId);
	if (!bTownBuilds || (Style && !Style->bBuilds))
	{
		return 0;
	}
	const int32 Limit = TownLimit >= 0 ? TownLimit : Rules.MaxBuildsPerTown;
	if (Rules.MaxBuildsInWorld < 0)
	{
		return Limit;
	}
	const int32 Room = SitesHere + FMath::Max(0, Rules.MaxBuildsInWorld - SitesInWorld);
	return Limit < 0 ? Room : FMath::Min(Limit, Room);
}

FDABuildMaterials FDANpcBuilders::PickMaterials(const FDATownLand& Land, const FDAFactionBuildStyle* Style, const FDANpcBuildRules& Rules)
{
	const bool bStony = Land.bSurveyed && Land.Stone >= Rules.StonyLandShare && Land.Stone > Land.Woodland;
	const EDANpcWallChoice Walls = Style ? Style->Walls : EDANpcWallChoice::FromLand;
	const EDANpcRoofChoice Roof = Style ? Style->Roof : EDANpcRoofChoice::FromLand;
	const bool bStoneWalls = Walls == EDANpcWallChoice::Stone || (Walls == EDANpcWallChoice::FromLand && bStony);

	FDABuildMaterials Out;
	Out.GroundWalls = bStoneWalls || Walls == EDANpcWallChoice::StoneBelow ? EDAPartMaterial::Stone : EDAPartMaterial::Timber;
	Out.UpperWalls = bStoneWalls ? EDAPartMaterial::Stone : EDAPartMaterial::Timber;
	Out.Roof = Roof == EDANpcRoofChoice::Slate || (Roof == EDANpcRoofChoice::FromLand && bStony) ? EDAPartMaterial::Stone : EDAPartMaterial::Thatch;
	// Timber walls in country with no stone at all stand on timber too.
	Out.Foundation = Out.GroundWalls == EDAPartMaterial::Timber && Land.bSurveyed && Land.Stone <= 0.f ? EDAPartMaterial::Timber : EDAPartMaterial::Stone;
	return Out;
}

bool FDANpcBuilders::MakePlan(const FDATownState& Town, const FDANpcBuildOwner& Owner, const TArray<FName>& Allowed, int32 Seed, const FVector2D& PlotHalfExtent,
	const FDAPartRules& PartRules, const FDAStructureLimits& Limits, const FDANpcBuildRules& Rules, FDANpcBuildPlan& OutPlan)
{
	OutPlan = FDANpcBuildPlan();
	const FDAFactionBuildStyle* Style = Rules.FindFaction(Town.FactionId);
	const FDABuildMaterials Materials = PickMaterials(Town.Land, Style, Rules);

	struct FChoice
	{
		const FDABuildTemplate* Template = nullptr;
		float Weight = 0.f;
	};
	TArray<FChoice> Choices;
	float TotalWeight = 0.f;
	for (const FDABuildTemplate& Template : Rules.Templates)
	{
		const float* Liking = Style ? Style->TemplateWeights.Find(Template.Id) : nullptr;
		const float Weight = Template.Weight * (Liking ? *Liking : 1.f);
		if (Weight > 0.f && DANpcBuildersPrivate::Suits(Template, Town, Owner, Allowed))
		{
			Choices.Add({&Template, Weight});
			TotalWeight += Weight;
		}
	}

	FRandomStream Random(Seed);
	while (Choices.Num() > 0)
	{
		float Roll = Random.FRand() * TotalWeight;
		int32 Picked = 0;
		while (Picked < Choices.Num() - 1 && Roll >= Choices[Picked].Weight)
		{
			Roll -= Choices[Picked].Weight;
			++Picked;
		}
		const FDABuildTemplate& Template = *Choices[Picked].Template;
		const FName Purpose = Template.Purpose.IsNone() ? FName(TEXT("Home")) : Template.Purpose;
		// A number of its own: with the one that picked the template, every building of a template would come out alike.
		const int32 ShapeSeed = static_cast<int32>(Random.GetUnsignedInt());
		if (FDABuildPlans::MakeParts(Template, Materials, ShapeSeed, PlotHalfExtent, PartRules, FMath::Min(Rules.MaxPieces, Limits.GetMaxParts(Purpose)), OutPlan.Parts))
		{
			OutPlan.TemplateId = Template.Id;
			OutPlan.Purpose = Purpose;
			if (Rules.bUseMaterials)
			{
				FDAStructureParts::MakeBill(OutPlan.Parts, PartRules, OutPlan.Bill);
			}
			return true;
		}
		TotalWeight -= Choices[Picked].Weight;
		Choices.RemoveAt(Picked);
	}
	return false;
}

void FDANpcBuilders::Gather(const FDATownState& Town, int32 Builders, const FDANpcBuildRules& Rules, TMap<FName, int32>& Store)
{
	if (!Rules.bBuildersGather || Builders <= 0)
	{
		return;
	}
	const auto Bring = [&Store, &Rules, Builders](FName Item, float PerBuilder, float Yield)
	{
		const int32 Held = Store.FindRef(Item);
		const int32 Brought = FMath::Min(FMath::RoundToInt32(Builders * FMath::Max(0.f, PerBuilder) * Yield), Rules.StoreRoom - Held);
		if (Brought > 0)
		{
			Store.Add(Item, Held + Brought);
		}
	};
	Bring(LogItem(), Rules.LogsPerBuilderDay, DANpcBuildersPrivate::GetYield(Town.Land.bSurveyed, Town.Land.Woodland, Rules));
	Bring(StoneItem(), Rules.StonePerBuilderDay, DANpcBuildersPrivate::GetYield(Town.Land.bSurveyed, Town.Land.Stone, Rules));
}

void FDANpcBuilders::Saw(int32 PlanksWanted, const FDANpcBuildRules& Rules, TMap<FName, int32>& Store)
{
	const int32 Missing = PlanksWanted - Store.FindRef(PlankItem());
	const int32 Logs = Store.FindRef(LogItem());
	if (Missing <= 0 || Logs <= 0 || Rules.PlanksPerLog <= 0)
	{
		return;
	}
	const int32 Sawn = FMath::Min(Logs, FMath::DivideAndRoundUp(Missing, Rules.PlanksPerLog));
	Store.Add(LogItem(), Logs - Sawn);
	Store.FindOrAdd(PlankItem()) += Sawn * Rules.PlanksPerLog;
}

FDANpcBuildOwner FDANpcBuilders::PickClaimant(const TArray<FDANpcRecord>& Npcs, FName TownRegion, const TSet<FDANpcId>& Taken)
{
	const FDANpcRecord* Best = nullptr;
	for (const FDANpcRecord& Npc : Npcs)
	{
		if (Npc.IsAlive() && Npc.HomeRegion == TownRegion && !Taken.Contains(Npc.Id) && !(Npc.Family.Spouse.IsValid() && Taken.Contains(Npc.Family.Spouse))
			&& (!Best || Npc.Coins > Best->Coins))
		{
			Best = &Npc;
		}
	}
	FDANpcBuildOwner Out;
	if (Best)
	{
		Out.Npc = Best->Id;
		Out.Role = DANpcArchetypePresets::GetRole(Best->ArchetypeId);
		Out.Coins = Best->Coins;
	}
	return Out;
}

FDANpcId FDANpcBuilders::PickHeir(const TArray<FDANpcRecord>& Npcs, const FDANpcRecord& Dead, const TSet<FDANpcId>& Taken)
{
	TArray<FDANpcId> InLine;
	InLine.Add(Dead.Family.Spouse);
	// The eldest was born first and has the lowest number.
	TArray<FDANpcId> Children = Dead.Family.Children;
	Children.Sort();
	InLine.Append(Children);
	for (const FDANpcId Id : InLine)
	{
		const FDANpcRecord* Heir = Id.IsValid() ? DANpcBuildersPrivate::FindNpc(Npcs, Id) : nullptr;
		if (Heir && Heir->IsAlive() && Heir->HomeRegion == Dead.HomeRegion && !Taken.Contains(Id))
		{
			return Id;
		}
	}
	return FDANpcId();
}

FString FDANpcBuilders::ToOwnerKey(FDANpcId Npc)
{
	return LexToString(Npc.Value);
}

FDANpcId FDANpcBuilders::FromOwnerKey(const FString& OwnerKey)
{
	const int64 Value = OwnerKey.IsNumeric() ? FCString::Atoi64(*OwnerKey) : 0;
	return Value > 0 ? FDANpcId(Value) : FDANpcId();
}
