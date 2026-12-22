// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureTypes.h"
#include "DAStructureShape.generated.h"

/** What a box of the plain house is made of. One instanced mesh per look. */
UENUM()
enum class EDAShapeLook : uint8
{
	Stone,
	Timber,
	Plaster,
	Thatch,
	Count UMETA(Hidden),
};

/** One box of the plain house, in the structure's own space: ground level at Z 0, front facing +X. */
struct FDAShapeBox
{
	FVector Middle = FVector::ZeroVector;
	FVector Size = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	EDAShapeLook Look = EDAShapeLook::Timber;
};

/** What clients are told about a structure, and all the shape needs. Kept small: this is sent to every nearby player. */
USTRUCT()
struct DABUILDING_API FDAStructureLooks
{
	GENERATED_BODY()

	UPROPERTY()
	int64 Id = 0;

	UPROPERTY()
	FName Purpose;

	UPROPERTY()
	FName Style;

	UPROPERTY()
	int32 Seed = 0;

	UPROPERTY()
	EDAStructureState State = EDAStructureState::Staked;

	/** Progress in twentieths, so a slow build is not a message per plank. */
	UPROPERTY()
	uint8 ProgressStep = 0;

	/** Integrity in quarters: 4 = sound, 1 or less = badly damaged. */
	UPROPERTY()
	uint8 IntegrityStep = 4;

	/** Plot half size in whole cm. */
	UPROPERTY()
	uint16 HalfX = 0;

	UPROPERTY()
	uint16 HalfY = 0;

	/** Pieces in the list sent beside this; 0 = the plain house. Tells a client when it has the whole list. */
	UPROPERTY()
	uint16 NumParts = 0;

	static constexpr int32 ProgressSteps = 20;
	static constexpr int32 IntegritySteps = 4;

	static FDAStructureLooks From(const FDAStructureView& View, int32 InNumParts = 0);
	bool operator==(const FDAStructureLooks& Other) const;
	bool operator!=(const FDAStructureLooks& Other) const { return !(*this == Other); }
};

/** Sizes of the plain house, cm. */
USTRUCT()
struct DABUILDING_API FDAHouseShapeRules
{
	GENERATED_BODY()

	/** Bare ground kept around the house inside its plot. */
	UPROPERTY(EditAnywhere, Category = "House", meta = (ClampMin = "0"))
	double Yard = 150.0;

	/** The house uses this share of what is left, picked per house. */
	UPROPERTY(EditAnywhere, Category = "House", meta = (ClampMin = "0.3", ClampMax = "1.0"))
	double SmallestShare = 0.7;

	UPROPERTY(EditAnywhere, Category = "House", meta = (ClampMin = "200"))
	double LargestHouse = 1400.0;

	UPROPERTY(EditAnywhere, Category = "House", meta = (ClampMin = "230"))
	double LowestWall = 260.0;

	UPROPERTY(EditAnywhere, Category = "House", meta = (ClampMin = "230"))
	double HighestWall = 380.0;

	UPROPERTY(EditAnywhere, Category = "House", meta = (ClampMin = "10", ClampMax = "70"))
	double LowestPitch = 32.0;

	UPROPERTY(EditAnywhere, Category = "House", meta = (ClampMin = "10", ClampMax = "70"))
	double HighestPitch = 48.0;

	/** How far the stone footing goes into the ground, so no corner hangs in the air on a slope. */
	UPROPERTY(EditAnywhere, Category = "House", meta = (ClampMin = "0"))
	double FootingDepth = 150.0;
};

/**
 * The plain house: a timber-framed, thatched building made of boxes, drawn when a structure has no pieces of its own.
 * Pure: the same looks always give the same boxes, on the server and on every client.
 */
struct DABUILDING_API FDAStructureShape
{
	static void MakeHouse(const FDAStructureLooks& Looks, const FDAHouseShapeRules& Rules, TArray<FDAShapeBox>& OutBoxes);

	/** Stakes and lines round the whole plot, for a structure with pieces that nobody has started on. */
	static void MakePlotStakes(const FDAStructureLooks& Looks, TArray<FDAShapeBox>& OutBoxes);
};
