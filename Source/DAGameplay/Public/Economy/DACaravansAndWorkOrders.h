// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DACaravansAndWorkOrders.generated.h"

UENUM(BlueprintType)
enum class EDAWorkOrderStatus : uint8
{
	Open,
	Claimed,
	Fulfilled,
	Cancelled,
};

/** A regional trade caravan carrying cargo between settlements. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACaravanContract
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|Caravan")
	int64 CaravanId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|Caravan")
	FName OriginRegionId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|Caravan")
	FName DestinationRegionId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|Caravan")
	FString OwnerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|Caravan", meta = (ClampMin = "0"))
	int64 CargoValueCoin = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|Caravan", meta = (ClampMin = "0"))
	int32 GuardCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|Caravan", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Progress = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|Caravan")
	bool bAmbushed = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|Caravan")
	bool bCompleted = false;
};

/** A player-to-player crafting/gathering work order with escrowed coin. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAPlayerWorkOrder
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|WorkOrder")
	int64 OrderId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|WorkOrder")
	FString IssuerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|WorkOrder")
	FString CrafterName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|WorkOrder")
	FName ItemId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|WorkOrder", meta = (ClampMin = "1"))
	int32 Quantity = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|WorkOrder", meta = (ClampMin = "1"))
	int64 EscrowedRewardCoin = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy|WorkOrder")
	EDAWorkOrderStatus Status = EDAWorkOrderStatus::Open;
};

/** Pure deterministic caravan ambush & work-order escrow rules. */
struct DAGAMEPLAY_API FDACaravanAndWorkOrderLogic
{
	static float ComputeEffectiveAmbushChance(float BanditThreat, int32 GuardCount);
	static bool AdvanceCaravan(FDACaravanContract& Caravan, float StepProgress, float BanditThreat,
		FRandomStream& Stream, int64& OutPayoutOrSalvageCoin);

	static bool ClaimWorkOrder(FDAPlayerWorkOrder& Order, const FString& CrafterName);
	static bool FulfillWorkOrder(FDAPlayerWorkOrder& Order, const FString& CrafterName, int64& OutReleasedCoin);
	static bool CancelWorkOrder(FDAPlayerWorkOrder& Order, const FString& IssuerName, int64& OutRefundedCoin);
};
