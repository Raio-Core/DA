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

/** Why a single piece may not be placed or taken down. */
enum class EDAPartProblem : uint8
{
	None,
	/** Unknown kind, material, turn or health. */
	BadPiece,
	/** On a storey it cannot be on. */
	BadStorey,
	OutsidePlot,
	/** Another piece is in the same place. */
	Taken,
	/** Nothing holds it up. */
	NoSupport,
	/** Taking it down would leave other pieces in the air. */
	HoldsOthers,
	/** No such piece. */
	NotFound,
};

/** Numbers for building piece by piece. */
USTRUCT()
struct DABUILDING_API FDAPartRules
{
	GENERATED_BODY()

	/** Width and depth of a cell, cm. Matches the 3 m walls of the medieval house kit. */
	UPROPERTY(EditAnywhere, Category = "Parts", meta = (ClampMin = "50"))
	float CellSize = 300.f;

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

	/** Is this piece sound and inside the plot, whatever else is there? */
	static EDAPartProblem CheckPlace(const FDAStructurePart& Part, const FVector2D& PlotHalfExtent, const FDAPartRules& Rules);

	/** May this piece be added to these? Looks at the new piece only: the others are not judged again. */
	static EDAPartProblem CheckAdd(const TArray<FDAStructurePart>& Parts, const FDAStructurePart& NewPart, const FVector2D& PlotHalfExtent, const FDAPartRules& Rules);

	/** May this piece be taken away without another one losing its support? */
	static EDAPartProblem CheckRemove(const TArray<FDAStructurePart>& Parts, int32 Index, const FDAPartRules& Rules);

	/** Lowest build order first, keeping the given order where it is equal. */
	static void SortByBuildOrder(TArray<FDAStructurePart>& Parts);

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
