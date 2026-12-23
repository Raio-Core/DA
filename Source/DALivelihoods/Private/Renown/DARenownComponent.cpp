// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Renown/DARenownComponent.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "Renown/DARenownSubsystem.h"

UDARenownComponent::UDARenownComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDARenownComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDARenownComponent, OwnView, COND_OwnerOnly);
	DOREPLIFETIME(UDARenownComponent, Title);
}

void UDARenownComponent::OnRep_State()
{
	OnRenownChanged.Broadcast();
}

bool UDARenownComponent::SetServerState(const FDARenownOwnView& NewView, const FText& NewTitle)
{
	const bool bNewTitle = !Title.EqualTo(NewTitle);
	const bool bNewView = !(OwnView == NewView);
	if (bNewView)
	{
		OwnView = NewView;
	}
	if (bNewTitle)
	{
		Title = NewTitle;
	}
	if (bNewView || bNewTitle)
	{
		OnRenownChanged.Broadcast();
	}
	return bNewTitle;
}

void UDARenownComponent::RequestAmnesty(int64 MaxCoins)
{
	Server_Amnesty(MaxCoins);
}

void UDARenownComponent::Server_Amnesty_Implementation(int64 MaxCoins)
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	UDARenownSubsystem* Renown = UDARenownSubsystem::Get(this);
	const UWorld* World = GetWorld();
	constexpr double MinInterval = 0.5;
	if (!Player || !Renown || !World || World->GetTimeSeconds() - LastRequestTime < MinInterval)
	{
		return;
	}
	LastRequestTime = World->GetTimeSeconds();
	Renown->PayAmnesty(*Player, MaxCoins);
}
