// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Economy/DAWalletComponent.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UDAWalletComponent::UDAWalletComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAWalletComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDAWalletComponent, Purse, COND_OwnerOnly);
}

bool UDAWalletComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

bool UDAWalletComponent::AddCoins(int64 Amount)
{
	if (!HasServerAuthority() || !Purse.Add(Amount))
	{
		return false;
	}
	if (Amount != 0)
	{
		OnCoinsChanged.Broadcast(Purse.GetCoins());
	}
	return true;
}

bool UDAWalletComponent::RemoveCoins(int64 Amount)
{
	if (!HasServerAuthority() || !Purse.Remove(Amount))
	{
		return false;
	}
	if (Amount != 0)
	{
		OnCoinsChanged.Broadcast(Purse.GetCoins());
	}
	return true;
}

bool UDAWalletComponent::RestoreFromSave(int64 SavedCoins)
{
	if (!HasServerAuthority() || SavedCoins < 0 || SavedCoins > FDACoinPurse::MaxCoins)
	{
		return false;
	}
	Purse = FDACoinPurse(SavedCoins);
	OnCoinsChanged.Broadcast(Purse.GetCoins());
	return true;
}

void UDAWalletComponent::OnRep_Purse()
{
	OnCoinsChanged.Broadcast(Purse.GetCoins());
}
