// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAQuestHostiles.h"
#include "Boss/DABossDefinition.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"

TArray<FName> DAQuestHostiles::Pick(FName QuestRegion, const FVector& Centre, bool bHasCentre, TConstArrayView<FDAQuestNearbySpawn> Spawns,
	float Radius, int32 MaxKinds, TFunctionRef<bool(FName)> IsHuntable)
{
	struct FCandidate
	{
		int32 Index;
		bool bNamed;
		double DistSq;
	};
	TArray<FCandidate> Candidates;
	const double RadiusSq = static_cast<double>(Radius) * Radius;
	for (int32 Index = 0; Index < Spawns.Num(); ++Index)
	{
		const FDAQuestNearbySpawn& Spawn = Spawns[Index];
		const bool bNamed = !QuestRegion.IsNone() && Spawn.RegionName == QuestRegion;
		const double DistSq = bHasCentre ? FVector::DistSquared2D(Centre, Spawn.Location) : TNumericLimits<double>::Max();
		if (bNamed || (bHasCentre && DistSq <= RadiusSq))
		{
			Candidates.Add({Index, bNamed, DistSq});
		}
	}
	// Named regions first (a designer said so), then nearest; index breaks ties so the order never depends on the sort.
	Candidates.Sort([](const FCandidate& A, const FCandidate& B)
	{
		if (A.bNamed != B.bNamed) { return A.bNamed; }
		if (A.DistSq != B.DistSq) { return A.DistSq < B.DistSq; }
		return A.Index < B.Index;
	});

	TArray<FName> Out;
	for (const FCandidate& Candidate : Candidates)
	{
		for (const FName Id : Spawns[Candidate.Index].EnemyIds)
		{
			if (Out.Num() >= MaxKinds)
			{
				return Out;
			}
			if (!Id.IsNone() && !Out.Contains(Id) && IsHuntable(Id))
			{
				Out.Add(Id);
			}
		}
	}
	return Out;
}

bool DAQuestHostiles::IsHuntableEnemy(FName EnemyId)
{
	const UDAEnemyDefinition* Def = DAEnemyPresets::FindDefinition(EnemyId);
	if (!Def || Def->IsA<UDABossDefinition>())
	{
		return false;
	}
	return !Def->IsAnimal() || Def->Animal.Temperament == EDAAnimalTemperament::Aggressive;
}
