// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAInfamyComponent.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UDAInfamyComponent::UDAInfamyComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAInfamyComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Everyone sees the tier and the bounty flag; that is all clients ever get.
	DOREPLIFETIME(UDAInfamyComponent, Tier);
	DOREPLIFETIME(UDAInfamyComponent, bHasBounty);
}

void UDAInfamyComponent::SetServerState(EDAInfamyTier NewTier, bool bNewHasBounty)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}
	if (Tier == NewTier && bHasBounty == bNewHasBounty)
	{
		return;
	}
	Tier = NewTier;
	bHasBounty = bNewHasBounty;
	// Listen servers and the dedicated server's own listeners get no OnRep.
	OnNameplateChanged.Broadcast(Tier, bHasBounty);
}

void UDAInfamyComponent::OnRep_Nameplate()
{
	OnNameplateChanged.Broadcast(Tier, bHasBounty);
}
