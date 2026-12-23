// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Discovery/DADiscoveryComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

UDADiscoveryComponent::UDADiscoveryComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

UDADiscoveryComponent* UDADiscoveryComponent::FindFor(const APawn* Pawn)
{
	const APlayerState* PlayerState = Pawn ? Pawn->GetPlayerState() : nullptr;
	return PlayerState ? PlayerState->FindComponentByClass<UDADiscoveryComponent>() : nullptr;
}

void UDADiscoveryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDADiscoveryComponent, Entries, COND_OwnerOnly);
}

const FDADiscoveryEntry* UDADiscoveryComponent::FindEntry(FName Id) const
{
	return Entries.FindByPredicate([Id](const FDADiscoveryEntry& Entry) { return Entry.Id == Id; });
}

void UDADiscoveryComponent::SetRecord(const FDADiscoveryRecord& NewRecord, const TArray<FDADiscoveryEntry>& View)
{
	Record = NewRecord;
	Entries = View;
	OnRep_Entries();
}

void UDADiscoveryComponent::Client_Notice_Implementation(EDADiscoveryNotice Notice, FName Id, int32 Count)
{
	OnNotice.Broadcast(Notice, Id, Count);
}

void UDADiscoveryComponent::OnRep_Entries()
{
	OnJournalChanged.Broadcast();
}
