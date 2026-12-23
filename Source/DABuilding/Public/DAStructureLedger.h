// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureParts.h"
#include "DAStructureTypes.h"
#include "DAStructureLedger.generated.h"

/** How much may be built. Starting guesses until a full town and a castle have been measured. */
USTRUCT()
struct DABUILDING_API FDAStructureLimits
{
	GENERATED_BODY()

	/** Structures on one zone server. */
	UPROPERTY(EditAnywhere, Category = "Limits", meta = (ClampMin = "1"))
	int32 MaxStructures = 20000;

	/** Pieces on one zone server, all structures together. */
	UPROPERTY(EditAnywhere, Category = "Limits", meta = (ClampMin = "1"))
	int32 MaxPartsOnServer = 150000;

	/** Pieces in one structure, for a purpose not listed below. Never more than FDAPartList::MaxPieces, here or below. */
	UPROPERTY(EditAnywhere, Category = "Limits", meta = (ClampMin = "1"))
	int32 MaxPartsPerStructure = 200;

	/** Pieces in one structure by purpose. */
	UPROPERTY(EditAnywhere, Category = "Limits")
	TMap<FName, int32> MaxPartsByPurpose = { { FName(TEXT("Homestead")), 500 }, { FName(TEXT("Castle")), 3000 }, { FName(TEXT("Keep")), 1500 } };

	/** Largest half width or depth of a plot, cm. 7500 = a 150 m castle. */
	UPROPERTY(EditAnywhere, Category = "Limits", meta = (ClampMin = "100"))
	double MaxPlotHalfExtent = 7500.0;

	/** Smallest, cm. */
	UPROPERTY(EditAnywhere, Category = "Limits", meta = (ClampMin = "10"))
	double MinPlotHalfExtent = 50.0;

	int32 GetMaxParts(FName Purpose) const;
};

/** One structure as the server keeps and saves it. */
struct FDAStructureRecord
{
	FDAStructureView View;
	/** Lowest build order first. Empty = the whole-house shape, or a plot nothing stands on yet. */
	TArray<FDAStructurePart> Parts;
};

/** A plot on the ground: middle, yaw and half size. */
struct DABUILDING_API FDAFootprint
{
	FVector2D Middle = FVector2D::ZeroVector;
	FVector2D HalfExtent = FVector2D::ZeroVector;
	double YawDegrees = 0.0;

	FDAFootprint() = default;
	FDAFootprint(const FTransform& Transform, const FVector2D& InHalfExtent);

	/** Overlap by more than a centimetre. Plots may share an edge. */
	bool Overlaps(const FDAFootprint& Other) const;
	double GetRadius() const { return HalfExtent.Size(); }
};

/**
 * Every structure in the world and every rule about changing one. Plain data: no world, no actors, no clock of its own
 * (the caller passes world time in). UDAStructureSubsystem owns the only live one.
 */
class DABUILDING_API FDAStructureLedger
{
public:
	/** Bounds on saved text and lists, shared with the reader. */
	static constexpr int32 MaxOwnerKeyLength = 128;
	static constexpr int32 MaxBillLines = 16;
	static constexpr int32 MaxBillCount = 1000000;
	/** Furthest a structure may stand from the origin, cm (100 km). */
	static constexpr double MaxCoordinate = 1.0e7;

	FDAStructureLimits Limits;
	FDAPartRules PartRules;

	EDAStructureResult RequestStructure(const FDAStructureRequest& Request, double Now, FDAStructureId& OutId);
	EDAStructureResult SetProgress(FDAStructureId Id, float NewProgress, double Now);
	EDAStructureResult DeliverMaterials(FDAStructureId Id, const TArray<FDAItemAmount>& Offered, double Now, TArray<FDAItemAmount>& OutAccepted);
	EDAStructureResult SetState(FDAStructureId Id, EDAStructureState NewState, double Now);
	EDAStructureResult ChangeIntegrity(FDAStructureId Id, float Delta, double Now);
	EDAStructureResult SetOwner(FDAStructureId Id, EDAStructureOwnerKind OwnerKind, const FString& OwnerKey);
	/** Ruined or Staked only. */
	EDAStructureResult Clear(FDAStructureId Id);
	/** While Staked only. Pieces must be valid for the plot; their order in the list does not matter. */
	EDAStructureResult SetParts(FDAStructureId Id, const TArray<FDAStructurePart>& Parts, FString* OutReason = nullptr);

	/**
	 * Building by hand, one finished piece at a time: on an empty staked plot, or on a standing structure that has pieces.
	 * The first piece makes the plot Standing. Not for structures with a bill, whose pieces are paid for together.
	 * OutProblem says what was wrong with the piece on BadRequest.
	 */
	EDAStructureResult AddPart(FDAStructureId Id, const FDAStructurePart& NewPart, double Now, EDAPartProblem* OutProblem = nullptr);
	/** Takes down the piece that packs to PackedPart. The last one leaves the plot Staked, so that it can be cleared. */
	EDAStructureResult RemovePart(FDAStructureId Id, uint32 PackedPart, double Now, EDAPartProblem* OutProblem = nullptr);

	/** UTC unix seconds. 0 = no upkeep. */
	EDAStructureResult SetUpkeepPaidUntil(FDAStructureId Id, int64 PaidUntil);
	/**
	 * Call often with the UTC time. If more than MaxGap seconds passed since the last call the server was off, and every plot
	 * gets that time back: nobody loses a home because they could not log in to pay.
	 */
	void AdvanceUpkeepClock(int64 Now, int64 MaxGap);
	int64 GetUpkeepClock() const { return UpkeepClock; }

	const FDAStructureRecord* Find(FDAStructureId Id) const { return Records.Find(Id); }
	const FDAStructureRecord* FindByKey(FName CallerKey) const;
	/** In id order. */
	void GetInRegion(FName Region, TArray<const FDAStructureRecord*>& OutRecords) const;
	/** Everything, in id order. */
	void GetAll(TArray<const FDAStructureRecord*>& OutRecords) const;
	int32 Num() const { return Records.Num(); }
	int32 GetNumParts() const { return NumParts; }

	bool IsFootprintClear(const FDAFootprint& Footprint, FName* OutBlocker = nullptr) const;
	void SetKeepClear(FName Key, const FDAFootprint& Footprint) { KeepClear.Add(Key, Footprint); }

	int64 GetNextId() const { return NextId; }
	/** Replaces everything with saved records, which the reader has already checked. Keep-clear areas stay. */
	void Restore(TArray<FDAStructureRecord>&& InRecords, int64 InNextId, int64 InUpkeepClock = 0);

	/** Is this request sound on its own (names, sizes, bill), whatever else stands in the world? */
	static bool IsSound(const FDAStructureRequest& Request);
	static bool IsMoveAllowed(EDAStructureState From, EDAStructureState To, float Progress);

private:
	/** Finds a record that callers may change. */
	EDAStructureResult FindForChange(FDAStructureId Id, FDAStructureRecord*& OutRecord);
	int32 GetPieceLimit(const FDAStructureRecord& Record) const;
	static void MoveTo(FDAStructureRecord& Record, EDAStructureState NewState, double Now);
	/** Building starts above 0 and ends at 1. */
	static void ApplyProgress(FDAStructureRecord& Record, float NewProgress, double Now);
	void Index(const FDAStructureRecord& Record);
	void Unindex(const FDAStructureRecord& Record);
	static void ForEachTile(const FDAFootprint& Footprint, TFunctionRef<void(const FIntPoint&)> Visit);

	TMap<FDAStructureId, FDAStructureRecord> Records;
	TMap<FName, FDAStructureId> ByKey;
	TMap<FName, TArray<FDAStructureId>> ByRegion;
	/** Structures by the 64 m ground tiles they touch. */
	TMap<FIntPoint, TArray<FDAStructureId>> ByTile;
	TMap<FName, FDAFootprint> KeepClear;
	int64 NextId = 1;
	int32 NumParts = 0;
	int64 UpkeepClock = 0;
};
