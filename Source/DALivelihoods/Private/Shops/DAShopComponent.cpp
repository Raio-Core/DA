// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Shops/DAShopComponent.h"
#include "DALivelihoodSettings.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "Shops/DAShopSubsystem.h"

UDAShopComponent::UDAShopComponent()
{
	SetIsReplicatedByDefault(true);
}

bool UDAShopComponent::PassRateLimit()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (Now - LastRequestTime < GetDefault<UDALivelihoodSettings>()->ShopRequestInterval)
	{
		return false;
	}
	LastRequestTime = Now;
	return true;
}

void UDAShopComponent::RequestShop(FDANpcId Npc)
{
	Server_Shop(Npc);
}

void UDAShopComponent::RequestBuy(FDANpcId Npc, FName ItemId, int32 Count, int64 MaxTotal, const FGuid& Copy)
{
	Server_Buy(Npc, ItemId, Count, MaxTotal, Copy);
}

void UDAShopComponent::RequestSell(FDANpcId Npc, FName ItemId, int32 Count, int64 MinTotal, const FGuid& Copy)
{
	Server_Sell(Npc, ItemId, Count, MinTotal, Copy);
}

void UDAShopComponent::RequestHaggle(FDANpcId Npc)
{
	Server_Haggle(Npc);
}

void UDAShopComponent::Server_Haggle_Implementation(FDANpcId Npc)
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	UDAShopSubsystem* Shops = UDAShopSubsystem::Get(this);
	if (!Player || !Shops)
	{
		return;
	}
	const EDAShopResult Result = PassRateLimit() ? Shops->Haggle(*Player, Npc) : EDAShopResult::TooFrequent;
	SendResult(Npc, NAME_None, Result, 0);
	if (Result == EDAShopResult::Ok)
	{
		Shops->SendFreshView(*Player, Npc);
	}
}

void UDAShopComponent::Server_Shop_Implementation(FDANpcId Npc)
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	UDAShopSubsystem* Shops = UDAShopSubsystem::Get(this);
	if (!Player || !Shops)
	{
		return;
	}
	if (!PassRateLimit())
	{
		SendResult(Npc, NAME_None, EDAShopResult::TooFrequent, 0);
		return;
	}
	FDAShopView View;
	const EDAShopResult Result = Shops->BuildView(*Player, Npc, View);
	if (Result == EDAShopResult::Ok)
	{
		SendView(View);
	}
	else
	{
		SendResult(Npc, NAME_None, Result, 0);
	}
}

void UDAShopComponent::Server_Buy_Implementation(FDANpcId Npc, FName ItemId, int32 Count, int64 MaxTotal, const FGuid& Copy)
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	UDAShopSubsystem* Shops = UDAShopSubsystem::Get(this);
	if (!Player || !Shops)
	{
		return;
	}
	if (!PassRateLimit())
	{
		SendResult(Npc, ItemId, EDAShopResult::TooFrequent, 0);
		return;
	}
	int64 Total = 0;
	const EDAShopResult Result = Shops->Buy(*Player, Npc, ItemId, Count, MaxTotal, Copy, Total);
	SendResult(Npc, ItemId, Result, Total);
	Shops->SendFreshView(*Player, Npc);
}

void UDAShopComponent::Server_Sell_Implementation(FDANpcId Npc, FName ItemId, int32 Count, int64 MinTotal, const FGuid& Copy)
{
	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	UDAShopSubsystem* Shops = UDAShopSubsystem::Get(this);
	if (!Player || !Shops)
	{
		return;
	}
	if (!PassRateLimit())
	{
		SendResult(Npc, ItemId, EDAShopResult::TooFrequent, 0);
		return;
	}
	int64 Total = 0;
	const EDAShopResult Result = Shops->Sell(*Player, Npc, ItemId, Count, MinTotal, Copy, Total);
	SendResult(Npc, ItemId, Result, Total);
	Shops->SendFreshView(*Player, Npc);
}

void UDAShopComponent::Client_View_Implementation(const FDAShopView& View)
{
	LastView = View;
	OnShopViewReceived.Broadcast(View);
}

void UDAShopComponent::Client_Result_Implementation(FDANpcId Npc, FName ItemId, EDAShopResult Result, int64 Total)
{
	OnShopResult.Broadcast(Npc, ItemId, Result, Total);
}
