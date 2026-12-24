// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureParts.h"
#include "DAStructureTypes.h"
#include "DABuildPlan.generated.h"

struct FDAStructureRecord;

/** What stands in the row of cells behind a house. */
UENUM(BlueprintType)
enum class EDABuildBackRow : uint8
{
	/** Nothing: the plot is left open. */
	None,
	/** A fenced yard with a gap to walk through, and a back door. */
	Yard,
	/** A low room under a sloping roof against the back wall. A house of one storey gets a yard instead. */
	LeanTo,
};

/** One piece of a template laid out by hand. Cells are counted from the middle of the plot; Z is the storey, 0 at the ground. */
USTRUCT(BlueprintType)
struct DABUILDING_API FDABuildTemplatePiece
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Piece")
	EDAPartKind Kind = EDAPartKind::Foundation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Piece")
	EDAPartMaterial Material = EDAPartMaterial::Timber;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Piece")
	FIntVector Cell = FIntVector::ZeroValue;

	/** 0 = front (+X), 1 = +Y, 2 = back, 3 = -Y. For a roof this is its low side, for stairs their foot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Piece", meta = (ClampMin = "0", ClampMax = "3"))
	int32 Turn = 0;
};

/**
 * A kind of building NPCs know how to put up. Each one built from it differs a little: width, storeys, windows, which side the
 * door is on. Fill in Pieces to lay one out by hand instead.
 */
USTRUCT(BlueprintType)
struct DABUILDING_API FDABuildTemplate
{
	GENERATED_BODY()

	/** Unique. Faction and settlement settings refer to it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template")
	FName Id;

	/** Saved with the building: Home, Workshop... Limits per purpose are in DarkAge Building. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template")
	FName Purpose = TEXT("Home");

	/** How often it is picked beside the others. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Who builds it", meta = (ClampMin = "0.0"))
	float Weight = 1.f;

	/** Only for owners in these trades (Smith, Farmer...). Empty = anyone, and the town itself. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Who builds it")
	TArray<FName> OwnerRoles;

	/** Only for owners with at least this much coin. It is not spent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Who builds it", meta = (ClampMin = "0"))
	int64 MinOwnerCoins = 0;

	/** Only in towns of at least this many people. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Who builds it", meta = (ClampMin = "0"))
	int32 MinTownPeople = 0;

	/** Cells across the front, 3 m each. A house is always two cells deep, under one ridge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "1", ClampMax = "20"))
	int32 MinWidth = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "1", ClampMax = "20"))
	int32 MaxWidth = 3;

	/** Upper storeys need a width of 3 or more, for the stairs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "1", ClampMax = "6"))
	int32 MinStoreys = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "1", ClampMax = "6"))
	int32 MaxStoreys = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	EDABuildBackRow BackRow = EDABuildBackRow::None;

	/** Share of the outer walls that have a window. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WindowShare = 0.35f;

	/** Laid out by hand, in the order they go up. Replaces everything under Shape, and keeps its own materials. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "By hand")
	TArray<FDABuildTemplatePiece> Pieces;
};

/** What a generated building is made of. */
struct DABUILDING_API FDABuildMaterials
{
	EDAPartMaterial Foundation = EDAPartMaterial::Stone;
	EDAPartMaterial GroundWalls = EDAPartMaterial::Timber;
	EDAPartMaterial UpperWalls = EDAPartMaterial::Timber;
	EDAPartMaterial Roof = EDAPartMaterial::Thatch;
};

/**
 * Turns templates into pieces, and works out which materials the next pieces need. Pure: the same template, materials and seed
 * always give the same building. The front of a building is +X.
 */
struct DABUILDING_API FDABuildPlans
{
	/**
	 * The pieces, in the order they go up: at every point what stands so far holds itself up. False, with nothing in OutParts,
	 * if the building does not fit the plot, breaks the piece rules or has more than MaxPieces.
	 */
	static bool MakeParts(const FDABuildTemplate& Template, const FDABuildMaterials& Materials, int32 Seed, const FVector2D& PlotHalfExtent,
		const FDAPartRules& Rules, int32 MaxPieces, TArray<FDAStructurePart>& OutParts, FString* OutReason = nullptr);

	/**
	 * What to bring to a site today so that its pieces stand up to TargetProgress (0 to 1), or as far as Store reaches. Pieces
	 * are paid for in the order they go up: if the next one cannot be, nothing after it is. Empty = nothing can be brought.
	 */
	static TArray<FDAItemAmount> PickDelivery(const FDAStructureRecord& Site, const FDAPartRules& Rules, float TargetProgress, const TMap<FName, int32>& Store);

	/** Share of the bill that Store covers, 0 to 1. 1 for an empty bill. */
	static float GetCovered(const TArray<FDAItemAmount>& Bill, const TMap<FName, int32>& Store);
};
