// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loot/DALooterComponent.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "Loot/DALootContainer.h"

UDALooterComponent::UDALooterComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	// Needed for the RPCs; there are no replicated properties.
	SetIsReplicatedByDefault(true);
}

void UDALooterComponent::RequestTakeSlot(ADALootContainer* Container, int32 SlotIndex)
{
	ServerTakeSlot(Container, SlotIndex);
}

void UDALooterComponent::RequestTakeAll(ADALootContainer* Container)
{
	ServerTakeAll(Container);
}

EDALootResult UDALooterComponent::PreCheck(const ADALootContainer* Container)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return EDALootResult::NoAuthority;
	}
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (LastRequestTime >= 0.0 && Now - LastRequestTime < MinSecondsBetweenRequests)
	{
		return EDALootResult::TooFrequent;
	}
	LastRequestTime = Now;

	// A reference the client made up, or one to an actor that is gone, arrives as null or pending kill.
	if (!IsValid(Container))
	{
		return EDALootResult::NoContainer;
	}
	if (!Cast<ADAPlayerState>(GetOwner()))
	{
		return EDALootResult::NoAuthority;
	}
	return EDALootResult::Success;
}

EDALootResult UDALooterComponent::TakeSlot(ADALootContainer* Container, int32 SlotIndex)
{
	const EDALootResult Check = PreCheck(Container);
	if (Check != EDALootResult::Success)
	{
		return Check;
	}
	return Container->ServerTakeSlot(Cast<ADAPlayerState>(GetOwner()), SlotIndex);
}

EDALootResult UDALooterComponent::TakeAll(ADALootContainer* Container)
{
	const EDALootResult Check = PreCheck(Container);
	if (Check != EDALootResult::Success)
	{
		return Check;
	}
	return Container->ServerTakeAll(Cast<ADAPlayerState>(GetOwner()));
}

void UDALooterComponent::ServerTakeSlot_Implementation(ADALootContainer* Container, int32 SlotIndex)
{
	const EDALootResult Result = TakeSlot(Container, SlotIndex);
	if (Result != EDALootResult::Success)
	{
		Reject(TEXT("take slot"), Result);
	}
}

void UDALooterComponent::ServerTakeAll_Implementation(ADALootContainer* Container)
{
	const EDALootResult Result = TakeAll(Container);
	if (Result != EDALootResult::Success)
	{
		Reject(TEXT("take all"), Result);
	}
}

void UDALooterComponent::Reject(const TCHAR* What, EDALootResult Reason)
{
	UE_LOG(LogDAGameplay, Verbose, TEXT("%s: rejected loot %s (%s)"), *GetNameSafe(GetOwner()), What, *UEnum::GetValueAsString(Reason));
	ClientRequestRejected(Reason);
}

void UDALooterComponent::ClientRequestRejected_Implementation(EDALootResult Reason)
{
	OnRequestRejected.Broadcast(Reason);
}
