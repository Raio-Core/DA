// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Merchant/DAShopperComponent.h"
#include "AbilitySystemComponent.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Loop/DALoopEvents.h"
#include "Persistence/DAPersistenceSubsystem.h"

UDAShopperComponent::UDAShopperComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UDAShopperComponent* UDAShopperComponent::FindFor(const APawn* Pawn)
{
	const APlayerState* PlayerState = Pawn ? Pawn->GetPlayerState() : nullptr;
	return PlayerState ? PlayerState->FindComponentByClass<UDAShopperComponent>() : nullptr;
}

void UDAShopperComponent::RequestBuy(AActor* Merchant, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, const FGuid& Copy)
{
	Request(Merchant, LineIndex, Count, ExpectedUnitPrice, true, Copy);
}

void UDAShopperComponent::RequestSell(AActor* Merchant, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, const FGuid& Copy)
{
	Request(Merchant, LineIndex, Count, ExpectedUnitPrice, false, Copy);
}

void UDAShopperComponent::Request(AActor* Merchant, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, bool bPlayerBuys, const FGuid& Copy)
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		OnTrade.Broadcast(ServerTrade(Merchant, LineIndex, Count, ExpectedUnitPrice, bPlayerBuys, Copy));
		return;
	}
	Server_Trade(Merchant, LineIndex, Count, ExpectedUnitPrice, bPlayerBuys, Copy);
}

void UDAShopperComponent::Server_Trade_Implementation(AActor* Merchant, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, bool bPlayerBuys, const FGuid& Copy)
{
	Client_TradeResult(ServerTrade(Merchant, LineIndex, Count, ExpectedUnitPrice, bPlayerBuys, Copy));
}

void UDAShopperComponent::Client_TradeResult_Implementation(const FDAMerchantTradeReport& Report)
{
	OnTrade.Broadcast(Report);
}

FDAMerchantTradeReport UDAShopperComponent::ServerTrade(AActor* Merchant, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, bool bPlayerBuys, const FGuid& Copy)
{
	FDAMerchantTradeReport Report;
	Report.Merchant = Merchant;
	Report.LineIndex = LineIndex;
	Report.Count = Count;
	Report.bPlayerBought = bPlayerBuys;

	ADAPlayerState* Player = Cast<ADAPlayerState>(GetOwner());
	const UWorld* World = GetWorld();
	if (!Player || !World || !Player->HasAuthority())
	{
		Report.Result = EDAMerchantResult::InvalidMerchant;
		return Report;
	}

	const double Now = World->GetTimeSeconds();
	if (Now - LastRequestTime < MinRequestInterval)
	{
		Report.Result = EDAMerchantResult::TooFrequent;
		return Report;
	}
	LastRequestTime = Now;

	IDAMerchantTrader* Trader = Cast<IDAMerchantTrader>(Merchant);
	if (!IsValid(Merchant) || !Trader || Merchant->GetWorld() != World)
	{
		Report.Result = EDAMerchantResult::InvalidMerchant;
		return Report;
	}

	const APawn* Pawn = Player->GetPawn();
	const UAbilitySystemComponent* ASC = Player->GetAbilitySystemComponent();
	if (!Pawn || (ASC && ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead)))
	{
		Report.Result = EDAMerchantResult::NotAlive;
		return Report;
	}

	// Distance from the pawn the server simulates, never from anything the client reports.
	if (FVector::Dist(Pawn->GetActorLocation(), Merchant->GetActorLocation()) > Trader->GetServerTradeRange())
	{
		Report.Result = EDAMerchantResult::OutOfRange;
		return Report;
	}

	// Same gate as the regional markets: a player whose save has not loaded (or failed to) must not move coin or items
	// that the next checkpoint would not match.
	if (!UDAPersistenceSubsystem::IsPlayerReadyToTrade(Player))
	{
		Report.Result = EDAMerchantResult::NotReady;
		return Report;
	}

	int64 Total = 0;
	Report.Result = bPlayerBuys
		? Trader->ServerPlayerBuys(*Player, LineIndex, Count, ExpectedUnitPrice, Copy, Total)
		: Trader->ServerPlayerSells(*Player, LineIndex, Count, ExpectedUnitPrice, Copy, Total);
	Report.Total = Report.Result == EDAMerchantResult::Ok ? Total : 0;
	UE_LOG(LogDAGameplay, Verbose, TEXT("%s %s %d x line %d at %s: %s (%lld coin)"), *Player->GetPlayerName(), bPlayerBuys ? TEXT("bought") : TEXT("sold"),
		Count, LineIndex, *Merchant->GetName(), *UEnum::GetValueAsString(Report.Result), Report.Total);
	if (!bPlayerBuys && Report.Result == EDAMerchantResult::Ok)
	{
		FDALoopServerEvents::OnPlayerSold().Broadcast(*Player);
	}
	return Report;
}
