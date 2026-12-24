// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemTypes.h"
#include "DAStructureTypes.generated.h"

/** Never reused, even after a ruin is cleared. 0 = none. */
USTRUCT(BlueprintType)
struct DABUILDING_API FDAStructureId
{
	GENERATED_BODY()

	FDAStructureId() = default;
	explicit FDAStructureId(int64 InValue) : Value(InValue) {}

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Structure")
	int64 Value = 0;

	bool IsValid() const { return Value > 0; }
	bool operator==(const FDAStructureId& Other) const { return Value == Other.Value; }
	bool operator!=(const FDAStructureId& Other) const { return Value != Other.Value; }
	friend uint32 GetTypeHash(const FDAStructureId& Id) { return GetTypeHash(Id.Value); }
};

/**
 * Allowed moves:
 *   Staked > Building > Standing, by progress or deliveries.
 *   Building <> Derelict (abandoned half-built, then resumed) and Standing <> Derelict. Progress is always kept.
 *   Derelict > Ruined, or any built state > Ruined when Integrity reaches 0.
 *   Ruined > cleared, and Staked > cleared (nothing was built yet).
 */
UENUM(BlueprintType)
enum class EDAStructureState : uint8
{
	Staked,
	Building,
	Standing,
	/** Boarded up and empty. */
	Derelict,
	Ruined,
};

UENUM(BlueprintType)
enum class EDAStructureOwnerKind : uint8
{
	None,
	Household,
	Town,
	Guild,
	Player,
};

UENUM(BlueprintType)
enum class EDAStructureResult : uint8
{
	Ok,
	/** CallerKey is known; the existing structure's id is returned and nothing changed. */
	AlreadyExists,
	UnknownStructure,
	BadRequest,
	NotClear,
	Protected,
	BadStateChange,
	LimitReached,
	/** The world save is not loaded yet, or was refused. Ask again later; never treat this as "no buildings". */
	NotReady,
};

/** What a caller asks for: a building of some purpose on a plot. How it looks is decided here, never by the caller. */
USTRUCT(BlueprintType)
struct DABUILDING_API FDAStructureRequest
{
	GENERATED_BODY()

	/** Unique and saved, e.g. "Region_X_Plot07". Freed when the structure is cleared. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	FName CallerKey;

	/** Home, Granary, Mill, Workshop, Wall, Keep... an open list of names. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	FName Purpose;

	/** NPC region (FDANpcRecord::HomeRegion). None outside a settlement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	FName Region;

	/** ADATerritoryVolume id. None outside a territory. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	FName TerritoryId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	EDAStructureOwnerKind OwnerKind = EDAStructureOwnerKind::None;

	/** Household: the head's FDANpcId as text. Town: the region. Guild: FDAGuildId as text. Player: FDAPlayerKey. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	FString OwnerKey;

	/** Ground position and yaw. Pitch, roll and scale are ignored. The front of the building faces local +X. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	FTransform Transform = FTransform::Identity;

	/** Half depth (X) and half width (Y) of the plot, cm. The shape always fits inside. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	FVector2D PlotHalfExtent = FVector2D(800.0, 800.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	FName Style;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	int64 Seed = 0;

	/** Empty = paced by SetProgress; no materials are counted as spent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	TArray<FDAItemAmount> Bill;

	/** Nobody may change, damage or clear it (the hand-made starting town). Needs bStartStanding. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	bool bProtected = false;

	/** Skip straight to Standing, for buildings that exist when the world is founded. Counts no materials as delivered. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Structure")
	bool bStartStanding = false;
};

/** Read-only copy for callers. */
USTRUCT(BlueprintType)
struct DABUILDING_API FDAStructureView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Structure")
	FDAStructureId Id;

	UPROPERTY(BlueprintReadOnly, Category = "Structure")
	FDAStructureRequest Request;

	UPROPERTY(BlueprintReadOnly, Category = "Structure")
	EDAStructureState State = EDAStructureState::Staked;

	/** 0 to 1: set by the caller with an empty bill, otherwise the share of the bill delivered. */
	UPROPERTY(BlueprintReadOnly, Category = "Structure")
	float Progress = 0.f;

	/** 0 to 100. */
	UPROPERTY(BlueprintReadOnly, Category = "Structure")
	float Integrity = 100.f;

	/** What has been delivered. Who gave it stays in the public works ledger, not here. */
	UPROPERTY(BlueprintReadOnly, Category = "Structure")
	TArray<FDAItemAmount> Delivered;

	/** World time, in world seconds. */
	UPROPERTY(BlueprintReadOnly, Category = "Structure")
	double StakedAt = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Structure")
	double StateChangedAt = 0.0;

	/**
	 * Player plots: upkeep is paid up to here, UTC unix seconds. 0 = no upkeep. Real time, like guild territory.
	 * Guild Keeps: the deadline to claim the region, or for a ruin when it is cleared. 0 = none.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Structure")
	int64 UpkeepPaidUntil = 0;
};

/** What a building piece is. Saved as a number: add new kinds at the end, never reorder. */
UENUM(BlueprintType)
enum class EDAPartKind : uint8
{
	/** Fills a cell at ground level. */
	Foundation,
	Floor,
	/** Wall, Window, Doorway, Fence and Battlement stand on the cell edge that Turn names. */
	Wall,
	Window,
	Doorway,
	Fence,
	Battlement,
	/** Middle of the cell. */
	Pillar,
	Stairs,
	Roof,
	Count UMETA(Hidden),
};

/** What a piece is made of: sets how far it can reach without support, and its cost. Saved as a number. */
UENUM(BlueprintType)
enum class EDAPartMaterial : uint8
{
	Thatch,
	Timber,
	Stone,
	Count UMETA(Hidden),
};

/**
 * One piece of a building, 9 bytes saved. Cells are counted from the middle of the plot; Z is the storey, 0 at the ground.
 * Turn 0 = +X edge, 1 = +Y, 2 = -X, 3 = -Y (and the facing, for pieces in the middle of the cell).
 */
USTRUCT()
struct DABUILDING_API FDAStructurePart
{
	GENERATED_BODY()

	UPROPERTY()
	EDAPartKind Kind = EDAPartKind::Foundation;

	UPROPERTY()
	EDAPartMaterial Material = EDAPartMaterial::Timber;

	UPROPERTY()
	uint8 Turn = 0;

	UPROPERTY()
	int8 X = 0;

	UPROPERTY()
	int8 Y = 0;

	UPROPERTY()
	int8 Z = 0;

	/** 0 to 100. */
	UPROPERTY()
	uint8 Health = 100;

	/** Pieces go up in this order as Progress grows. */
	UPROPERTY()
	uint16 BuildOrder = 0;
};
