// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Economy/DACaravansAndWorkOrders.h"
#include "Economy/DACaravanSubsystem.h"
#include "Engine/World.h"
#include "Math/RandomStream.h"

float FDACaravanAndWorkOrderLogic::ComputeEffectiveAmbushChance(const float BanditThreat, const int32 GuardCount)
{
	const float ClampedThreat = FMath::Clamp(BanditThreat, 0.f, 1.0f);
	const float GuardMitigation = FMath::Max(0, GuardCount) * 0.15f;
	return FMath::Clamp(ClampedThreat - GuardMitigation, 0.f, 0.95f);
}

bool FDACaravanAndWorkOrderLogic::AdvanceCaravan(FDACaravanContract& Caravan, const float StepProgress,
	const float BanditThreat, FRandomStream& Stream, int64& OutPayoutOrSalvageCoin)
{
	OutPayoutOrSalvageCoin = 0;
	if (Caravan.bAmbushed || Caravan.bCompleted || StepProgress <= 0.f)
	{
		return false;
	}

	Caravan.Progress = FMath::Clamp(Caravan.Progress + StepProgress, 0.f, 1.0f);
	if (Caravan.Progress >= 1.0f)
	{
		Caravan.bCompleted = true;
		// Safe arrival yields cargo value + 15% trade margin.
		OutPayoutOrSalvageCoin = Caravan.CargoValueCoin + (Caravan.CargoValueCoin * 15) / 100;
		return true;
	}

	const float AmbushChance = ComputeEffectiveAmbushChance(BanditThreat, Caravan.GuardCount);
	if (AmbushChance > 0.f && Stream.FRand() < AmbushChance)
	{
		Caravan.bAmbushed = true;
		OutPayoutOrSalvageCoin = Caravan.CargoValueCoin / 2;
		return true;
	}
	return false;
}

bool FDACaravanAndWorkOrderLogic::ClaimWorkOrder(FDAPlayerWorkOrder& Order, const FString& CrafterName)
{
	if (Order.Status != EDAWorkOrderStatus::Open || CrafterName.IsEmpty()
		|| Order.IssuerName.Equals(CrafterName, ESearchCase::IgnoreCase))
	{
		return false;
	}
	Order.CrafterName = CrafterName;
	Order.Status = EDAWorkOrderStatus::Claimed;
	return true;
}

bool FDACaravanAndWorkOrderLogic::FulfillWorkOrder(FDAPlayerWorkOrder& Order, const FString& CrafterName,
	int64& OutReleasedCoin)
{
	OutReleasedCoin = 0;
	if (Order.Status != EDAWorkOrderStatus::Claimed
		|| !Order.CrafterName.Equals(CrafterName, ESearchCase::IgnoreCase))
	{
		return false;
	}
	Order.Status = EDAWorkOrderStatus::Fulfilled;
	OutReleasedCoin = Order.EscrowedRewardCoin;
	return true;
}

bool FDACaravanAndWorkOrderLogic::CancelWorkOrder(FDAPlayerWorkOrder& Order, const FString& IssuerName,
	int64& OutRefundedCoin)
{
	OutRefundedCoin = 0;
	if (Order.Status != EDAWorkOrderStatus::Open
		|| !Order.IssuerName.Equals(IssuerName, ESearchCase::IgnoreCase))
	{
		return false;
	}
	Order.Status = EDAWorkOrderStatus::Cancelled;
	OutRefundedCoin = Order.EscrowedRewardCoin;
	return true;
}

UDACaravanSubsystem* UDACaravanSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	return World ? World->GetSubsystem<UDACaravanSubsystem>() : nullptr;
}

bool UDACaravanSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->GetNetMode() < NM_Client;
	}
	return false;
}

bool UDACaravanSubsystem::HasServerAuthority() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() < NM_Client;
}

int64 UDACaravanSubsystem::ServerLaunchCaravan(const FName OriginRegionId, const FName DestinationRegionId,
	const FString& OwnerName, const int64 CargoValueCoin, const int32 GuardCount)
{
	if (!HasServerAuthority() || OriginRegionId.IsNone() || DestinationRegionId.IsNone()
		|| OwnerName.IsEmpty() || CargoValueCoin <= 0)
	{
		return 0;
	}
	FDACaravanContract& C = Caravans.AddDefaulted_GetRef();
	C.CaravanId = NextCaravanId++;
	C.OriginRegionId = OriginRegionId;
	C.DestinationRegionId = DestinationRegionId;
	C.OwnerName = OwnerName;
	C.CargoValueCoin = CargoValueCoin;
	C.GuardCount = FMath::Max(0, GuardCount);
	return C.CaravanId;
}

void UDACaravanSubsystem::ServerTickCaravans(const float StepProgress, const float BanditThreat)
{
	if (!HasServerAuthority() || StepProgress <= 0.f)
	{
		return;
	}
	for (FDACaravanContract& C : Caravans)
	{
		if (!C.bAmbushed && !C.bCompleted)
		{
			++RollCounter;
			FRandomStream Stream(static_cast<int32>(RollCounter * 0x9E3779B9u ^ GFrameCounter));
			int64 UnusedPayout = 0;
			FDACaravanAndWorkOrderLogic::AdvanceCaravan(C, StepProgress, BanditThreat, Stream, UnusedPayout);
		}
	}
}

int64 UDACaravanSubsystem::ServerPostWorkOrder(const FString& IssuerName, const FName ItemId,
	const int32 Quantity, const int64 EscrowedRewardCoin)
{
	if (!HasServerAuthority() || IssuerName.IsEmpty() || ItemId.IsNone() || Quantity <= 0 || EscrowedRewardCoin <= 0)
	{
		return 0;
	}
	FDAPlayerWorkOrder& Order = WorkOrders.AddDefaulted_GetRef();
	Order.OrderId = NextOrderId++;
	Order.IssuerName = IssuerName;
	Order.ItemId = ItemId;
	Order.Quantity = Quantity;
	Order.EscrowedRewardCoin = EscrowedRewardCoin;
	Order.Status = EDAWorkOrderStatus::Open;
	return Order.OrderId;
}

bool UDACaravanSubsystem::ServerClaimWorkOrder(const int64 OrderId, const FString& CrafterName)
{
	if (!HasServerAuthority())
	{
		return false;
	}
	for (FDAPlayerWorkOrder& Order : WorkOrders)
	{
		if (Order.OrderId == OrderId)
		{
			return FDACaravanAndWorkOrderLogic::ClaimWorkOrder(Order, CrafterName);
		}
	}
	return false;
}

bool UDACaravanSubsystem::ServerFulfillWorkOrder(const int64 OrderId, const FString& CrafterName, int64& OutReleasedCoin)
{
	OutReleasedCoin = 0;
	if (!HasServerAuthority())
	{
		return false;
	}
	for (FDAPlayerWorkOrder& Order : WorkOrders)
	{
		if (Order.OrderId == OrderId)
		{
			return FDACaravanAndWorkOrderLogic::FulfillWorkOrder(Order, CrafterName, OutReleasedCoin);
		}
	}
	return false;
}

bool UDACaravanSubsystem::ServerCancelWorkOrder(const int64 OrderId, const FString& IssuerName, int64& OutRefundedCoin)
{
	OutRefundedCoin = 0;
	if (!HasServerAuthority())
	{
		return false;
	}
	for (FDAPlayerWorkOrder& Order : WorkOrders)
	{
		if (Order.OrderId == OrderId)
		{
			return FDACaravanAndWorkOrderLogic::CancelWorkOrder(Order, IssuerName, OutRefundedCoin);
		}
	}
	return false;
}

TArray<FDACaravanContract> UDACaravanSubsystem::GetActiveCaravans() const
{
	TArray<FDACaravanContract> Out;
	for (const FDACaravanContract& C : Caravans)
	{
		if (!C.bAmbushed && !C.bCompleted)
		{
			Out.Add(C);
		}
	}
	return Out;
}

TArray<FDAPlayerWorkOrder> UDACaravanSubsystem::GetOpenWorkOrders() const
{
	TArray<FDAPlayerWorkOrder> Out;
	for (const FDAPlayerWorkOrder& Order : WorkOrders)
	{
		if (Order.Status == EDAWorkOrderStatus::Open)
		{
			Out.Add(Order);
		}
	}
	return Out;
}
