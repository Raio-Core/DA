// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "VillageHealth/DAVillageHealth.h"
#include "DANpcSimulation.h"
#include "DANpcTypes.h"
#include "Farming/DAFarmTypes.h"

namespace DAVillageHealthPrivate
{
	float Share(int32 Part, int32 OutOf)
	{
		return OutOf > 0 ? FMath::Clamp(static_cast<float>(Part) / static_cast<float>(OutOf), 0.f, 1.f) : 0.f;
	}

	int32 MarkerOrder(EDAVillageMarkerKind Kind)
	{
		switch (Kind)
		{
		case EDAVillageMarkerKind::SaltRing:     return 0;
		case EDAVillageMarkerKind::FouledWell:   return 1;
		case EDAVillageMarkerKind::BlightedPlot: return 2;
		case EDAVillageMarkerKind::PleaBanner:   return 3;
		case EDAVillageMarkerKind::Scorched:     return 4;
		}
		return 5;
	}

	bool IsCrime(EDAFactKind Kind)
	{
		return Kind == EDAFactKind::Killed || Kind == EDAFactKind::Assaulted || Kind == EDAFactKind::Robbed;
	}

	uint8 MoveToward(uint8 From, uint8 To, float Alpha)
	{
		const float Moved = FMath::Lerp(static_cast<float>(From), static_cast<float>(To), FMath::Clamp(Alpha, 0.f, 1.f));
		// Always move at least one step, so a level that is close never stalls short of its target.
		int32 Result = FMath::RoundToInt(Moved);
		if (Result == From && From != To)
		{
			Result += To > From ? 1 : -1;
		}
		return static_cast<uint8>(FMath::Clamp(Result, 0, 255));
	}
}

FDAVillageHealth FDAVillageHealthMath::Compute(FName InRegion, const FDAVillageHealthInputs& In, const FDAVillageHealthRules& Rules)
{
	using DAVillageHealthPrivate::Share;
	FDAVillageHealth Out;
	Out.Region = InRegion;
	Out.Living = FMath::Max(0, In.Living);
	Out.DeadTotal = static_cast<uint16>(FMath::Clamp(In.DeadTotal, 0, 65535));
	Out.RecentDeaths = static_cast<uint8>(FMath::Clamp(In.DeadRecent, 0, 255));

	float HungerLevel = 0.f;
	if (In.Living > 0)
	{
		const float Fed = FMath::Clamp(In.FedSum / static_cast<float>(In.Living), 0.f, 1.f);
		// The hungry share and the starving share, the starving counting double; never less than how empty the pots are on average.
		HungerLevel = FMath::Clamp(0.5f * Share(In.Hungry, In.Living) + Share(In.Starving, In.Living), 0.f, 1.f);
		const float HungryLine = FMath::Max(0.01f, Rules.HungryBelow);
		HungerLevel = FMath::Max(HungerLevel, FMath::Clamp((HungryLine - Fed) / HungryLine, 0.f, 1.f));

		const float Presence = Share(In.Living, FMath::Max(1, Rules.HearthFullPopulation));
		const float Hearth = Presence * FMath::Lerp(1.f, Rules.StarvingHearth, HungerLevel);
		Out.Hearth = FDAVillageHealth::FromUnit(Hearth);

		Out.Smithy = FDAVillageHealth::FromUnit(Share(In.SmithsWorking, In.Smiths));
		Out.Workshop = FDAVillageHealth::FromUnit(Share(In.CraftersWorking, In.Crafters));

		const float Store = FMath::Clamp(static_cast<float>(In.GrainHeld) / (static_cast<float>(In.Living) * FMath::Max(0.1f, Rules.GrainPerPersonFull)), 0.f, 1.f);
		const float Fields = Share(In.PlotsInGrowth, In.Plots);
		// No fields at all: the mill runs on the store alone.
		const float StoreShare = In.Plots > 0 ? FMath::Clamp(Rules.MillStoreShare, 0.f, 1.f) : 1.f;
		Out.Mill = FDAVillageHealth::FromUnit(StoreShare * Store + (1.f - StoreShare) * Fields);
	}
	Out.Hunger = FDAVillageHealth::FromUnit(HungerLevel);

	const float Crime = Share(In.CrimesRecent, FMath::Max(1, Rules.CrimesForFull));
	const float Rootrot = Share(In.RootrotNearby, FMath::Max(1, Rules.RootrotForFull));
	const float Deaths = Share(In.DeadRecent, FMath::Max(1, Rules.DeathsForFull));
	Out.Crime = FDAVillageHealth::FromUnit(Crime);
	Out.Rootrot = FDAVillageHealth::FromUnit(Rootrot);

	const float WeightSum = FMath::Max(0.f, Rules.HungerWeight) + FMath::Max(0.f, Rules.DeathWeight) + FMath::Max(0.f, Rules.CrimeWeight) + FMath::Max(0.f, Rules.RootrotWeight);
	float Distress = 0.f;
	if (WeightSum > KINDA_SMALL_NUMBER)
	{
		Distress = (FMath::Max(0.f, Rules.HungerWeight) * HungerLevel + FMath::Max(0.f, Rules.DeathWeight) * Deaths
			+ FMath::Max(0.f, Rules.CrimeWeight) * Crime + FMath::Max(0.f, Rules.RootrotWeight) * Rootrot) / WeightSum;
	}
	if (In.Living == 0 && In.DeadTotal > 0)
	{
		Distress = FMath::Max(Distress, Rules.AbandonedDistress);
	}
	Out.Distress = FDAVillageHealth::FromUnit(Distress);
	return Out;
}

void FDAVillageHealthMath::SmoothActivity(const FDAVillageHealth& Previous, FDAVillageHealth& Target, float Alpha)
{
	using DAVillageHealthPrivate::MoveToward;
	const bool bSnap = (Previous.Living == 0) != (Target.Living == 0);
	if (bSnap)
	{
		return;
	}
	Target.Hearth = MoveToward(Previous.Hearth, Target.Hearth, Alpha);
	Target.Smithy = MoveToward(Previous.Smithy, Target.Smithy, Alpha);
	Target.Workshop = MoveToward(Previous.Workshop, Target.Workshop, Alpha);
	Target.Mill = MoveToward(Previous.Mill, Target.Mill, Alpha);
}

bool FDAVillageHealthMath::IsCraftRole(FName Role)
{
	static const FName Carpenter(TEXT("Carpenter"));
	static const FName Smith(TEXT("Smith"));
	static const FName Tanner(TEXT("Tanner"));
	static const FName Cook(TEXT("Cook"));
	return Role == Carpenter || Role == Smith || Role == Tanner || Role == Cook;
}

void FDAVillageHealthMath::GatherNpcs(const FDANpcSimulation& Npcs, const TSet<FName>& GrainItems, const FDAVillageHealthRules& Rules,
	TFunctionRef<FName(FName ArchetypeId)> RoleOf, TMap<FName, FDAVillageHealthInputs>& InOut)
{
	static const FName SmithRole(TEXT("Smith"));
	const double Now = Npcs.GetSimTimeSeconds();
	const double Window = FMath::Max(1.0, static_cast<double>(Rules.RecentWorldHours)) * 3600.0;
	TMap<FName, TSet<int64>> CrimeFacts;

	for (const FDANpcRecord& Npc : Npcs.GetNpcs())
	{
		FDAVillageHealthInputs* Counts = InOut.Find(Npc.HomeRegion);
		if (!Counts)
		{
			continue;
		}
		if (!Npc.bAlive)
		{
			++Counts->DeadTotal;
			if (Now - Npc.DeathSimTime <= Window)
			{
				++Counts->DeadRecent;
			}
			continue;
		}

		++Counts->Living;
		Counts->FedSum += Npc.Needs.Hunger;
		Counts->Hungry += Npc.Needs.Hunger < Rules.HungryBelow ? 1 : 0;
		Counts->Starving += Npc.StarvingSeconds > 0.0 ? 1 : 0;

		const FName Role = RoleOf(Npc.ArchetypeId);
		if (IsCraftRole(Role))
		{
			const bool bWorking = Npc.Action == EDANpcAction::Working;
			++Counts->Crafters;
			Counts->CraftersWorking += bWorking ? 1 : 0;
			if (Role == SmithRole)
			{
				++Counts->Smiths;
				Counts->SmithsWorking += bWorking ? 1 : 0;
			}
		}

		for (const FName& GrainItem : GrainItems)
		{
			Counts->GrainHeld += Npc.Inventory.CountItem(GrainItem);
		}

		for (const FDANpcMemory& Memory : Npc.Memories)
		{
			const FDANpcFact& Fact = Memory.Fact;
			if (DAVillageHealthPrivate::IsCrime(Fact.Kind) && Memory.bKnowsRegion && Fact.Region == Npc.HomeRegion
				&& Memory.Confidence >= Rules.CrimeMinConfidence && Now - Fact.SimTime <= Window && Fact.FactId != 0)
			{
				CrimeFacts.FindOrAdd(Npc.HomeRegion).Add(Fact.FactId);
			}
		}
	}

	for (const TPair<FName, TSet<int64>>& Pair : CrimeFacts)
	{
		if (FDAVillageHealthInputs* Counts = InOut.Find(Pair.Key))
		{
			Counts->CrimesRecent += Pair.Value.Num();
		}
	}
}

void FDAVillageHealthMath::GatherPlots(const TArray<FDAFarmPlot>& Plots, TMap<FName, FDAVillageHealthInputs>& InOut)
{
	for (const FDAFarmPlot& Plot : Plots)
	{
		if (FDAVillageHealthInputs* Counts = InOut.Find(Plot.Region))
		{
			++Counts->Plots;
			Counts->PlotsInGrowth += (Plot.State == EDACropState::Growing || Plot.State == EDACropState::Ripe) ? 1 : 0;
		}
	}
}

void FDAVillageHealthMath::SelectMarkers(TArray<FDAVillageMarker>& InOut, int32 Max)
{
	InOut.Sort([](const FDAVillageMarker& A, const FDAVillageMarker& B)
	{
		const int32 OrderA = DAVillageHealthPrivate::MarkerOrder(A.Kind);
		const int32 OrderB = DAVillageHealthPrivate::MarkerOrder(B.Kind);
		if (OrderA != OrderB)
		{
			return OrderA < OrderB;
		}
		return A.Key.LexicalLess(B.Key);
	});
	const int32 Keep = FMath::Max(0, Max);
	if (InOut.Num() > Keep)
	{
		InOut.SetNum(Keep);
	}
}

FVector FDAVillageHealthMath::SaltRingSpot(const FVector& Centre, float Radius, const FVector& Toward)
{
	FVector Direction = (Toward - Centre).GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		Direction = FVector(1.f, 0.f, 0.f);
	}
	return Centre + Direction * Radius;
}

int32 FDAVillageBellTracker::Observe(FName InRegion, int32 DeadTotal, int32 MaxTolls)
{
	int32* Known = Seen.Find(InRegion);
	if (!Known)
	{
		Seen.Add(InRegion, DeadTotal);
		return 0;
	}
	const int32 Rise = DeadTotal - *Known;
	*Known = DeadTotal;
	return Rise > 0 ? FMath::Min(Rise, FMath::Max(0, MaxTolls)) : 0;
}
