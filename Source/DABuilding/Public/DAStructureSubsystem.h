// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureLedger.h"
#include "DAStructureTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAStructureSubsystem.generated.h"

class ADAStructureActor;

/**
 * Every structure in the world, whoever owns it. Server only: never created on a client, and nothing here can be reached
 * from an RPC (players build through UDAPlayerBuildSubsystem, which checks them first). Saved as the "DAStructures" world section. Showing structures to players happens inside this module, so
 * callers only change records.
 */
UCLASS()
class DABUILDING_API UDAStructureSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Null on clients. */
	static UDAStructureSubsystem* GetServer(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** True once saved structures are loaded (or saving is off). Every change before that answers NotReady. */
	bool IsReady() const;

	/** Safe to repeat: a known CallerKey returns AlreadyExists with its id. */
	EDAStructureResult RequestStructure(const FDAStructureRequest& Request, FDAStructureId& OutId);

	/** Empty bill only. Never goes down. Above 0 starts Building; 1 makes it Standing. */
	EDAStructureResult SetProgress(FDAStructureId Id, float NewProgress);

	/** Counts at most what the bill still needs. OutAccepted is what the caller must take from the giver. */
	EDAStructureResult DeliverMaterials(FDAStructureId Id, const TArray<FDAItemAmount>& Offered, TArray<FDAItemAmount>& OutAccepted);

	/** Checked against the moves listed on EDAStructureState. */
	EDAStructureResult SetState(FDAStructureId Id, EDAStructureState NewState);

	/** Negative = damage, positive = repair. Reaching 0 makes it a ruin. */
	EDAStructureResult ChangeIntegrity(FDAStructureId Id, float Delta, FName Cause);
	EDAStructureResult SetOwner(FDAStructureId Id, EDAStructureOwnerKind OwnerKind, const FString& OwnerKey);

	/** Ruined, or Staked with nothing built. Removes the record, frees CallerKey and retires the id. */
	EDAStructureResult ClearStructure(FDAStructureId Id);

	/** Gives a staked structure its pieces. Checked, saved, and sent to every nearby player. */
	EDAStructureResult SetParts(FDAStructureId Id, const TArray<FDAStructurePart>& Parts, FString* OutReason = nullptr);

	/** Building by hand, one piece at a time: see FDAStructureLedger. Only the pieces that changed are sent and redrawn. */
	EDAStructureResult AddPart(FDAStructureId Id, const FDAStructurePart& NewPart, EDAPartProblem* OutProblem = nullptr);
	EDAStructureResult RemovePart(FDAStructureId Id, uint32 PackedPart, EDAPartProblem* OutProblem = nullptr);

	/** UTC unix seconds. 0 = no upkeep. The rules for player plots are UDAPlayerBuildSubsystem's. */
	EDAStructureResult SetUpkeepPaidUntil(FDAStructureId Id, int64 PaidUntil);
	void AdvanceUpkeepClock(int64 Now, int64 MaxGap);

	bool Find(FDAStructureId Id, FDAStructureView& OutView) const;
	bool FindByKey(FName CallerKey, FDAStructureView& OutView) const;
	void GetInRegion(FName Region, TArray<FDAStructureView>& OutViews) const;

	/** Is the plot free of other structures and registered keep-clear areas (roads, fields, the starting town)? */
	bool IsFootprintClear(const FTransform& Transform, const FVector2D& HalfExtent, FName* OutBlocker = nullptr) const;

	/** Call again with the same key to move or resize it. Not saved: register at begin play. */
	void RegisterKeepClear(FName Key, const FTransform& Transform, const FVector2D& HalfExtent);

	/**
	 * Hands over the clock that StakedAt and StateChangedAt are read from, in world seconds. The simulation should install
	 * its own saved clock at begin play: the fallback counts from 0 again after every restart.
	 */
	void SetWorldClock(TFunction<double()> InClock) { WorldClock = MoveTemp(InClock); }
	double GetWorldSeconds() const;

	const FDAStructureLedger& GetLedger() const { return Ledger; }

	/** A structure appeared or changed. For a new one OldState equals its state. Not sent for structures loaded from the save. */
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnStructureChanged, const FDAStructureView& /*View*/, EDAStructureState /*OldState*/);
	FOnStructureChanged OnStructureChanged;

private:
	/** Runs a change on the ledger if saving allows it, then shows and announces the result. */
	EDAStructureResult Change(FDAStructureId Id, TFunctionRef<EDAStructureResult()> Apply, bool bNewParts = false);
	void Show(const FDAStructureRecord& Record, bool bNewParts = false);

	FDAStructureLedger Ledger;
	TMap<FDAStructureId, TWeakObjectPtr<ADAStructureActor>> Actors;
	TFunction<double()> WorldClock;
	/** The saved section could not be read. It is kept as it is, and nothing may be built over it. */
	bool bLoadRefused = false;
};
