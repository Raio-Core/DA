// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Stalls/DAStallComponent.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "Stalls/DAEconomySettings.h"
#include "Stalls/DAStallSubsystem.h"

UDAStallComponent::UDAStallComponent()
{
	SetIsReplicatedByDefault(true);
}

bool UDAStallComponent::PassRateLimit(EDAStallAction Action)
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (Now - LastRequestTime < GetDefault<UDAEconomySettings>()->RequestInterval)
	{
		Client_TooFrequent(Action);
		return false;
	}
	LastRequestTime = Now;
	return true;
}

void UDAStallComponent::Answer(const FDAStallReceipt& Receipt)
{
	Client_Receipt(Receipt);
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	const UDAStallSubsystem* Stalls = UDAStallSubsystem::Get(this);
	FDAStallPage NewPage;
	FDAStallOwnerView NewOwnerView;
	if (Player && Stalls && Stalls->BuildViews(*Player, LastQuery, NewPage, NewOwnerView) == EDAStallResult::Ok)
	{
		Client_Data(NewPage, NewOwnerView);
	}
}

// ---- Client ----

void UDAStallComponent::RequestBrowse(const FDAStallQuery& Query)
{
	Server_Browse(Query);
}

void UDAStallComponent::RequestPost(FName ItemId, int32 Quantity, int64 UnitPrice, int32 Wear)
{
	Server_Post(ItemId, Quantity, UnitPrice, Wear, FGuid());
}

void UDAStallComponent::RequestPostCopy(FName ItemId, int64 UnitPrice, const FGuid& Copy)
{
	if (Copy.IsValid())
	{
		Server_Post(ItemId, 1, UnitPrice, 0, Copy);
	}
}

void UDAStallComponent::RequestBuy(int64 ListingId, int32 Quantity)
{
	Server_Buy(ListingId, Quantity);
}

void UDAStallComponent::RequestCancel(int64 ListingId)
{
	Server_Cancel(ListingId);
}

void UDAStallComponent::RequestCollect()
{
	Server_Collect();
}

void UDAStallComponent::Client_Opened_Implementation(FName Town)
{
	OnOpened.Broadcast(Town);
}

void UDAStallComponent::Client_Data_Implementation(const FDAStallPage& NewPage, const FDAStallOwnerView& NewOwnerView)
{
	Page = NewPage;
	OwnerView = NewOwnerView;
	OnDataChanged.Broadcast();
}

void UDAStallComponent::Client_TooFrequent_Implementation(EDAStallAction Action)
{
	FDAStallReceipt Receipt;
	Receipt.Action = Action;
	Receipt.Result = EDAStallResult::TooFrequent;
	OnReceipt.Broadcast(Receipt);
}

void UDAStallComponent::Client_Receipt_Implementation(const FDAStallReceipt& Receipt)
{
	OnReceipt.Broadcast(Receipt);
}

// ---- Server ----

void UDAStallComponent::Server_Browse_Implementation(const FDAStallQuery& Query)
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	const UDAStallSubsystem* Stalls = UDAStallSubsystem::Get(this);
	if (!Player || !Stalls || !PassRateLimit(EDAStallAction::Browse))
	{
		return;
	}
	LastQuery = Query;
	FDAStallReceipt Receipt;
	FDAStallPage NewPage;
	FDAStallOwnerView NewOwnerView;
	Receipt.Result = Stalls->BuildViews(*Player, Query, NewPage, NewOwnerView);
	if (Receipt.Result == EDAStallResult::Ok)
	{
		Client_Data(NewPage, NewOwnerView);
	}
	Client_Receipt(Receipt);
}

void UDAStallComponent::Server_Post_Implementation(FName ItemId, int32 Quantity, int64 UnitPrice, int32 Wear, const FGuid& Copy)
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	UDAStallSubsystem* Stalls = UDAStallSubsystem::Get(this);
	if (Player && Stalls && PassRateLimit(EDAStallAction::Post))
	{
		Answer(Stalls->Post(*Player, ItemId, Quantity, UnitPrice, Wear, Copy));
	}
}

void UDAStallComponent::Server_Buy_Implementation(int64 ListingId, int32 Quantity)
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	UDAStallSubsystem* Stalls = UDAStallSubsystem::Get(this);
	if (Player && Stalls && PassRateLimit(EDAStallAction::Buy))
	{
		Answer(Stalls->Buy(*Player, ListingId, Quantity));
	}
}

void UDAStallComponent::Server_Cancel_Implementation(int64 ListingId)
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	UDAStallSubsystem* Stalls = UDAStallSubsystem::Get(this);
	if (Player && Stalls && PassRateLimit(EDAStallAction::Cancel))
	{
		Answer(Stalls->Cancel(*Player, ListingId));
	}
}

void UDAStallComponent::Server_Collect_Implementation()
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	UDAStallSubsystem* Stalls = UDAStallSubsystem::Get(this);
	if (Player && Stalls && PassRateLimit(EDAStallAction::Collect))
	{
		Answer(Stalls->Collect(*Player));
	}
}
