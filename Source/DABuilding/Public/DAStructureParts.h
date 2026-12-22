// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureTypes.h"
#include "DAStructureParts.generated.h"

/** What one piece costs. The first entry that fits a piece's kind and material is used. */
USTRUCT()
struct DABUILDING_API FDAPartCost
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Parts")
	EDAPartKind Kind = EDAPartKind::Wall;

	UPROPERTY(EditAnywhere, Category = "Parts")
	EDAPartMaterial Material = EDAPartMaterial::Timber;

	UPROPERTY(EditAnywhere, Category = "Parts")
	TArray<FDAItemAmount> Items;
};

/** Numbers for building piece by piece. */
USTRUCT()
struct DABUILDING_API FDAPartRules
{
	GENERATED_BODY()

	/** Width and depth of a cell, cm. Matches the 4 m walls of the medieval house kit. */
	UPROPERTY(EditAnywhere, Category = "Parts", meta = (ClampMin = "50"))
	float CellSize = 400.f;

	/** Height of a storey, cm. */
	UPROPERTY(EditAnywhere, Category = "Parts", meta = (ClampMin = "50"))
	float StoreyHeight = 300.f;

	/** Highest storey a piece may stand on. */
	UPROPERTY(EditAnywhere, Category = "Parts", meta = (ClampMin = "0", ClampMax = "100"))
	int32 MaxStorey = 12;

	/** How many cells sideways a floor or roof may reach from what holds it up. */
	UPROPERTY(EditAnywhere, Category = "Parts", meta = (ClampMin = "0"))
	int32 ThatchReach = 1;

	UPROPERTY(EditAnywhere, Category = "Parts", meta = (ClampMin = "0"))
	int32 TimberReach = 2;

	UPROPERTY(EditAnywhere, Category = "Parts", meta = (ClampMin = "0"))
	int32 StoneReach = 1;

	/** Starting guesses, in logs, planks and stone. */
	UPROPERTY(EditAnywhere, Category = "Parts")
	TArray<FDAPartCost> Costs;

	/** Cost used for a kind and material with no entry above. */
	UPROPERTY(EditAnywhere, Category = "Parts")
	int32 DefaultCostCount = 2;

	int32 GetReach(EDAPartMaterial Material) const;
	static FName GetDefaultItem(EDAPartMaterial Material);
};

/** Pure rules for a list of pieces. No world, no assets. */
struct DABUILDING_API FDAStructureParts
{
	/** True if every piece is in range, inside the plot, alone in its slot, and held up. */
	static bool Validate(const TArray<FDAStructurePart>& Parts, const FVector2D& PlotHalfExtent, const FDAPartRules& Rules, FString* OutReason = nullptr);

	/**
	 * Indices of the pieces nothing holds up, in ascending order. Pieces stand on the ground, on walls or pillars of the
	 * storey below, or on a floor; floors and roofs also reach sideways as far as their material allows. Losing a piece
	 * and asking again gives what falls with it.
	 */
	static void FindUnsupported(const TArray<FDAStructurePart>& Parts, const FDAPartRules& Rules, TArray<int32>& OutIndices);

	/** Total cost, one line per item, sorted by item id. */
	static void MakeBill(const TArray<FDAStructurePart>& Parts, const FDAPartRules& Rules, TArray<FDAItemAmount>& OutBill);

	/** Two pieces with the same slot cannot both exist. A wall seen from either of its two cells has one slot. */
	static uint64 GetSlot(const FDAStructurePart& Part);

	static bool IsEdgeKind(EDAPartKind Kind);
};
