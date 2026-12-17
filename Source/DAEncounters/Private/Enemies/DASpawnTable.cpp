// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DASpawnTable.h"
#include "Loot/DADeathDrop.h"
#include "Misc/DataValidation.h"

const FPrimaryAssetType UDASpawnTable::AssetType(TEXT("DASpawnTable"));

FPrimaryAssetId UDASpawnTable::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(AssetType, GetFName());
}

#if WITH_EDITOR
EDataValidationResult UDASpawnTable::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}
	for (const FDASpawnEntry& Entry : Entries)
	{
		if (Entry.GetEnemyId().IsNone() || Entry.Enemy.PrimaryAssetType != UDASpawnTable::EnemyAssetTypeName())
		{
			Context.AddError(FText::FromString(TEXT("Every spawn entry needs a DAEnemy asset.")));
			Result = EDataValidationResult::Invalid;
		}
		if (Entry.MaxCount < Entry.MinCount)
		{
			Context.AddError(FText::FromString(TEXT("A spawn entry's MaxCount is below its MinCount.")));
			Result = EDataValidationResult::Invalid;
		}
	}
	return Result;
}
#endif

namespace
{
	FVector2D RandomPointInDisc(FDADropRandom& Random, float Radius)
	{
		// Uniform over the disc area: radius scales with the square root.
		const double U = static_cast<double>(Random.NextBelow(1000000)) / 1000000.0;
		const double V = static_cast<double>(Random.NextBelow(1000000)) / 1000000.0;
		const double R = Radius * FMath::Sqrt(U);
		const double Angle = V * UE_DOUBLE_TWO_PI;
		return FVector2D(R * FMath::Cos(Angle), R * FMath::Sin(Angle));
	}

	bool IsClearOfOthers(const FVector2D& Point, TConstArrayView<FVector2D> Others, float MinSpacing)
	{
		for (const FVector2D& Other : Others)
		{
			if (FVector2D::DistSquared(Point, Other) < FMath::Square(MinSpacing))
			{
				return false;
			}
		}
		return true;
	}

	FVector2D PickWithSpacing(FDADropRandom& Random, float Radius, float MinSpacing, TConstArrayView<FVector2D> Existing)
	{
		FVector2D Best = RandomPointInDisc(Random, Radius);
		for (int32 Attempt = 0; Attempt < 30 && !IsClearOfOthers(Best, Existing, MinSpacing); ++Attempt)
		{
			Best = RandomPointInDisc(Random, Radius);
		}
		return Best; // After 30 tries the region is crowded: accept the last point rather than fail.
	}
}

void FDASpawnPlanner::Plan(TConstArrayView<FDASpawnEntry> Entries, float Radius, float MinSpacing, uint64 Seed, TArray<FDASpawnSlot>& OutSlots)
{
	OutSlots.Reset();
	FDADropRandom Random(Seed);
	TArray<FVector2D> Placed;

	for (int32 EntryIndex = 0; EntryIndex < Entries.Num(); ++EntryIndex)
	{
		const FDASpawnEntry& Entry = Entries[EntryIndex];
		const int32 Min = FMath::Max(0, Entry.MinCount);
		const int32 Max = FMath::Max(Min, Entry.MaxCount);
		const int32 Count = Min + static_cast<int32>(Random.NextBelow(static_cast<uint32>(Max - Min + 1)));

		for (int32 N = 0; N < Count; ++N)
		{
			FDASpawnSlot Slot;
			Slot.EntryIndex = EntryIndex;
			Slot.EnemyId = Entry.GetEnemyId();
			Slot.Offset = PickWithSpacing(Random, Radius, MinSpacing, Placed);
			Slot.YawDegrees = static_cast<float>(Random.NextBelow(360));
			Placed.Add(Slot.Offset);
			OutSlots.Add(Slot);
		}
	}
}

FVector2D FDASpawnPlanner::PickOffset(float Radius, float MinSpacing, TConstArrayView<FVector2D> Existing, uint64 Seed)
{
	FDADropRandom Random(Seed);
	return PickWithSpacing(Random, Radius, MinSpacing, Existing);
}
