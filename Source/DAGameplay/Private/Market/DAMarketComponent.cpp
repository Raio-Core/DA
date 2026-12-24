// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Market/DAMarketComponent.h"
#include "DAGameplay.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Items/DAInventory.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Market/DAMarketAccount.h"
#include "Market/DAMarketRegionVolume.h"
#include "Market/DAMarketSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Persistence/DAPersistenceSubsystem.h"

namespace DAMarketComponentPrivate
{
	/**
	 * A player's account for the market: their inventory and wallet components, changed on the server through
	 * the components' own server-only calls so replication and change events fire as usual.
	 */
	class FPlayerMarketAccount : public FDAMarketAccount
	{
	public:
		FPlayerMarketAccount(const FDATraderId& InTraderId, UDAInventoryComponent& InInventory, UDAWalletComponent& InWallet, const FDAItemCatalog& InCatalog)
			: TraderId(InTraderId), Inventory(InInventory), Wallet(InWallet), Catalog(InCatalog)
		{
		}

		virtual FDATraderId GetTraderId() const override { return TraderId; }
		// The book and its claims keep goods without their wear, so a worn item listed and taken back would come back mended.
		virtual int32 CountItem(FName ItemId) const override { return Inventory.CountUnwornItem(ItemId); }
		virtual EDAInventoryResult CanAddItem(FName ItemId, int32 Count) const override { return Inventory.GetInventory().CanAddItem(Catalog, ItemId, Count); }
		virtual EDAInventoryResult AddItem(FName ItemId, int32 Count) override { return Inventory.AddItem(ItemId, Count); }
		virtual EDAInventoryResult AddMarkedItem(FName ItemId, const FDAItemProvenance& Mark) override
		{
			FDAInventorySlot Item(ItemId, 1);
			Item.Provenance = Mark;
			FDAInventory Bag = Inventory.GetInventory();
			const EDAInventoryResult Added = Bag.AddStack(Catalog, Item);
			return Added == EDAInventoryResult::Success ? Inventory.CommitServerInventory(Bag) : Added;
		}
		virtual EDAInventoryResult RemoveItem(FName ItemId, int32 Count, TArray<FDAItemProvenance>& OutMarks) override
		{
			FDAInventory Bag = Inventory.GetInventory();
			TArray<FDAItemProvenance> Marks;
			EDAInventoryResult Result = Bag.RemoveUnwornItem(ItemId, Count, &Marks);
			if (Result == EDAInventoryResult::Success)
			{
				Result = Inventory.CommitServerInventory(Bag);
			}
			if (Result == EDAInventoryResult::Success)
			{
				OutMarks.Append(Marks);
			}
			return Result;
		}
		virtual int64 GetCoins() const override { return Wallet.GetCoins(); }
		virtual int64 GetCoinRoom() const override { return Wallet.GetPurse().GetRoom(); }
		virtual bool AddCoins(int64 Amount) override { return Wallet.AddCoins(Amount); }
		virtual bool RemoveCoins(int64 Amount) override { return Wallet.RemoveCoins(Amount); }

	private:
		FDATraderId TraderId;
		UDAInventoryComponent& Inventory;
		UDAWalletComponent& Wallet;
		const FDAItemCatalog& Catalog;
	};
}

UDAMarketComponent::UDAMarketComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAMarketComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDAMarketComponent, CurrentRegionId, COND_OwnerOnly);
}

void UDAMarketComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!HasServerAuthority())
	{
		return;
	}

	RequestTokens = RequestBurst;
	LastTokenRefillTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	if (UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this))
	{
		TradeHandle = Markets->OnTradeExecuted.AddUObject(this, &UDAMarketComponent::HandleTradeExecuted);
	}
	if (APlayerState* PlayerState = Cast<APlayerState>(GetOwner()))
	{
		PlayerState->OnPawnSet.AddDynamic(this, &UDAMarketComponent::HandlePawnSet);
		RefreshRegionFromPawn(PlayerState->GetPawn());
	}
}

void UDAMarketComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (TradeHandle.IsValid())
	{
		if (UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this))
		{
			Markets->OnTradeExecuted.Remove(TradeHandle);
		}
		TradeHandle.Reset();
	}
	if (APlayerState* PlayerState = Cast<APlayerState>(GetOwner()))
	{
		PlayerState->OnPawnSet.RemoveDynamic(this, &UDAMarketComponent::HandlePawnSet);
	}
	Super::EndPlay(EndPlayReason);
}

bool UDAMarketComponent::HasServerAuthority() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

FDATraderId UDAMarketComponent::GetTraderId() const
{
	return MakeTraderId(Cast<APlayerState>(GetOwner()));
}

FDATraderId UDAMarketComponent::MakeTraderId(const APlayerState* PlayerState)
{
	if (!PlayerState)
	{
		return FDATraderId();
	}
	// The online unique ID is stable across sessions, so orders and claims find their owner after a relog.
	const FUniqueNetIdRepl& UniqueId = PlayerState->GetUniqueId();
	if (UniqueId.IsValid())
	{
		return FDATraderId::Player(FName(*UniqueId.ToString()));
	}
	// No online ID (offline standalone): fall back to the session player ID. Not stable across sessions,
	// so the persistence layer never saves anything keyed by it (see FDATraderId::IsPersistable).
	return FDATraderId::SessionFallback(PlayerState->GetPlayerId());
}

UDAInventoryComponent* UDAMarketComponent::GetInventoryComponent() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UDAInventoryComponent>() : nullptr;
}

UDAWalletComponent* UDAMarketComponent::GetWalletComponent() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UDAWalletComponent>() : nullptr;
}

// ---- Region ----

void UDAMarketComponent::SetCurrentRegion(FName RegionId)
{
	if (!HasServerAuthority() || CurrentRegionId == RegionId)
	{
		return;
	}
	CurrentRegionId = RegionId;
	OnRegionChanged.Broadcast(CurrentRegionId);

	// Anything that settled while the player was away is handed over on arrival.
	if (!CurrentRegionId.IsNone())
	{
		CollectIntoBags(false);
	}
}

void UDAMarketComponent::LeaveRegion(FName RegionId)
{
	if (HasServerAuthority() && CurrentRegionId == RegionId)
	{
		SetCurrentRegion(NAME_None);
	}
}

void UDAMarketComponent::OnRep_CurrentRegion()
{
	OnRegionChanged.Broadcast(CurrentRegionId);
}

void UDAMarketComponent::HandlePawnSet(APlayerState* Player, APawn* NewPawn, APawn* OldPawn)
{
	if (HasServerAuthority())
	{
		RefreshRegionFromPawn(NewPawn);
	}
}

void UDAMarketComponent::RefreshRegionFromPawn(APawn* Pawn)
{
	// A pawn spawned inside a volume may overlap it before it has a player state, so re-check on possession.
	FName Found = NAME_None;
	if (Pawn)
	{
		TArray<AActor*> Volumes;
		Pawn->GetOverlappingActors(Volumes, ADAMarketRegionVolume::StaticClass());
		for (const AActor* Actor : Volumes)
		{
			const ADAMarketRegionVolume* Volume = Cast<ADAMarketRegionVolume>(Actor);
			if (Volume && !Volume->GetRegionId().IsNone())
			{
				Found = Volume->GetRegionId();
				break;
			}
		}
	}
	SetCurrentRegion(Found);
}

// ---- Server checks ----

bool UDAMarketComponent::ConsumeRequestToken()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	const double Elapsed = FMath::Max(0.0, Now - LastTokenRefillTime);
	LastTokenRefillTime = Now;
	RequestTokens = FMath::Min(RequestBurst, RequestTokens + static_cast<float>(Elapsed) * RequestsPerSecond);
	if (RequestTokens < 1.f)
	{
		return false;
	}
	RequestTokens -= 1.f;
	return true;
}

EDAMarketResult UDAMarketComponent::CheckRegion(FName RegionId) const
{
	if (RegionId.IsNone() || RegionId != CurrentRegionId)
	{
		return EDAMarketResult::WrongRegion;
	}
	const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	if (!Markets || !Markets->HasRegion(RegionId))
	{
		return EDAMarketResult::UnknownRegion;
	}
	// Nothing may move in or out of this player's bags until their saved record is loaded: a collect into the
	// empty starting inventory would be overwritten by the load, and a record that failed to load is never saved.
	if (!UDAPersistenceSubsystem::IsPlayerReadyToTrade(Cast<APlayerState>(GetOwner())))
	{
		return EDAMarketResult::MarketClosed;
	}
	return EDAMarketResult::Success;
}

void UDAMarketComponent::RejectRequest(const TCHAR* What, EDAMarketResult Reason)
{
	UE_LOG(LogDAGameplay, Verbose, TEXT("%s: market %s rejected (%s)"), *GetNameSafe(GetOwner()), What, *UEnum::GetValueAsString(Reason));
	ClientRequestRejected(Reason);
}

void UDAMarketComponent::CollectIntoBags(bool bReportNothing)
{
	UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	UDAInventoryComponent* Inventory = GetInventoryComponent();
	UDAWalletComponent* Wallet = GetWalletComponent();
	const FDAItemCatalog* Catalog = UDAItemCatalogSubsystem::Get(this);
	const FDATraderId Trader = GetTraderId();
	if (!Markets || !Inventory || !Wallet || !Catalog || !Trader.IsValid() || CurrentRegionId.IsNone())
	{
		return;
	}
	if (!UDAPersistenceSubsystem::IsPlayerReadyToTrade(Cast<APlayerState>(GetOwner())))
	{
		return; // Claims keep waiting in the market until the player's record is loaded.
	}

	DAMarketComponentPrivate::FPlayerMarketAccount Account(Trader, *Inventory, *Wallet, *Catalog);
	const FDAMarketCollectResult Result = Markets->Collect(CurrentRegionId, Account);
	if (Result.Result == EDAMarketResult::Success || bReportNothing)
	{
		OnCollected.Broadcast(Result);
		ClientCollected(Result);
	}
}

void UDAMarketComponent::HandleTradeExecuted(FName RegionId, const FDAMarketFill& Fill)
{
	const FDATraderId Trader = GetTraderId();
	const bool bBuyer = Fill.Buyer == Trader;
	const bool bSeller = Fill.Seller == Trader;
	if (!Trader.IsValid() || (!bBuyer && !bSeller))
	{
		return;
	}

	// Never tell a player who was on the other side.
	FDAMarketFill Notice = Fill;
	if (!bBuyer)
	{
		Notice.Buyer = FDATraderId();
	}
	if (!bSeller)
	{
		Notice.Seller = FDATraderId();
	}
	OnTrade.Broadcast(Notice);
	ClientTrade(Notice);

	if (RegionId == CurrentRegionId)
	{
		CollectIntoBags(false);
	}
}

// ---- Client requests ----

void UDAMarketComponent::RequestPlaceOrder(FName RegionId, const FPrimaryAssetId& ItemId, EDAMarketSide Side, int64 UnitPrice, int32 Quantity)
{
	ServerPlaceOrder(RegionId, ItemId, Side, UnitPrice, Quantity);
}

void UDAMarketComponent::RequestCancelOrder(FName RegionId, int64 OrderId)
{
	ServerCancelOrder(RegionId, OrderId);
}

void UDAMarketComponent::RequestCollect(FName RegionId)
{
	ServerCollect(RegionId);
}

void UDAMarketComponent::RequestItemSummary(FName RegionId, const FPrimaryAssetId& ItemId)
{
	ServerItemSummary(RegionId, ItemId);
}

void UDAMarketComponent::RequestListings(FName RegionId, int32 Offset)
{
	ServerListings(RegionId, Offset);
}

void UDAMarketComponent::RequestMyOrders(FName RegionId)
{
	ServerMyOrders(RegionId);
}

// ---- Server RPC handlers: the client sent intent only; every value is re-checked here ----

void UDAMarketComponent::ServerPlaceOrder_Implementation(FName RegionId, const FPrimaryAssetId& ItemId, EDAMarketSide Side, int64 UnitPrice, int32 Quantity)
{
	if (!ConsumeRequestToken())
	{
		return RejectRequest(TEXT("place"), EDAMarketResult::RateLimited);
	}
	const EDAMarketResult RegionCheck = CheckRegion(RegionId);
	if (RegionCheck != EDAMarketResult::Success)
	{
		return RejectRequest(TEXT("place"), RegionCheck);
	}
	if (ItemId.PrimaryAssetType != UDAItemDefinition::ItemAssetType)
	{
		return RejectRequest(TEXT("place"), EDAMarketResult::UnknownItem);
	}

	UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	UDAInventoryComponent* Inventory = GetInventoryComponent();
	UDAWalletComponent* Wallet = GetWalletComponent();
	const FDAItemCatalog* Catalog = UDAItemCatalogSubsystem::Get(this);
	const FDATraderId Trader = GetTraderId();
	if (!Markets || !Inventory || !Wallet || !Catalog)
	{
		return RejectRequest(TEXT("place"), EDAMarketResult::NoAuthority);
	}
	if (!Trader.IsValid())
	{
		return RejectRequest(TEXT("place"), EDAMarketResult::InvalidTrader);
	}

	FDAMarketOrderRequest Request;
	Request.ItemId = ItemId.PrimaryAssetName;
	Request.Side = Side;
	Request.UnitPrice = UnitPrice;
	Request.Quantity = Quantity;

	DAMarketComponentPrivate::FPlayerMarketAccount Account(Trader, *Inventory, *Wallet, *Catalog);
	const FDAMarketPlaceResult Result = Markets->PlaceOrder(RegionId, Account, Request);
	if (!Result.Succeeded())
	{
		return RejectRequest(TEXT("place"), Result.Result);
	}
	OnOrderPlaced.Broadcast(Result);
	ClientOrderPlaced(Result);

	// Trades from this order were delivered by HandleTradeExecuted; this picks up anything else waiting.
	CollectIntoBags(false);
}

void UDAMarketComponent::ServerCancelOrder_Implementation(FName RegionId, int64 OrderId)
{
	if (!ConsumeRequestToken())
	{
		return RejectRequest(TEXT("cancel"), EDAMarketResult::RateLimited);
	}
	const EDAMarketResult RegionCheck = CheckRegion(RegionId);
	if (RegionCheck != EDAMarketResult::Success)
	{
		return RejectRequest(TEXT("cancel"), RegionCheck);
	}
	UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	const FDATraderId Trader = GetTraderId();
	if (!Markets || !Trader.IsValid())
	{
		return RejectRequest(TEXT("cancel"), EDAMarketResult::InvalidTrader);
	}

	const EDAMarketResult Result = Markets->CancelOrder(RegionId, Trader, OrderId);
	if (Result != EDAMarketResult::Success)
	{
		return RejectRequest(TEXT("cancel"), Result);
	}
	CollectIntoBags(true);
}

void UDAMarketComponent::ServerCollect_Implementation(FName RegionId)
{
	if (!ConsumeRequestToken())
	{
		return RejectRequest(TEXT("collect"), EDAMarketResult::RateLimited);
	}
	const EDAMarketResult RegionCheck = CheckRegion(RegionId);
	if (RegionCheck != EDAMarketResult::Success)
	{
		return RejectRequest(TEXT("collect"), RegionCheck);
	}
	CollectIntoBags(true);
}

void UDAMarketComponent::ServerItemSummary_Implementation(FName RegionId, const FPrimaryAssetId& ItemId)
{
	if (!ConsumeRequestToken())
	{
		return RejectRequest(TEXT("summary"), EDAMarketResult::RateLimited);
	}
	const EDAMarketResult RegionCheck = CheckRegion(RegionId);
	if (RegionCheck != EDAMarketResult::Success)
	{
		return RejectRequest(TEXT("summary"), RegionCheck);
	}
	if (ItemId.PrimaryAssetType != UDAItemDefinition::ItemAssetType)
	{
		return RejectRequest(TEXT("summary"), EDAMarketResult::UnknownItem);
	}
	const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	const FDARegionalMarket* Market = Markets ? Markets->FindMarket(RegionId) : nullptr;
	if (!Market)
	{
		return RejectRequest(TEXT("summary"), EDAMarketResult::UnknownRegion);
	}
	const FDAMarketItemSummary Summary = Market->GetItemSummary(ItemId.PrimaryAssetName, SummaryDepth);
	OnItemSummary.Broadcast(Summary);
	ClientItemSummary(Summary);
}

void UDAMarketComponent::ServerListings_Implementation(FName RegionId, int32 Offset)
{
	if (!ConsumeRequestToken())
	{
		return RejectRequest(TEXT("listings"), EDAMarketResult::RateLimited);
	}
	const EDAMarketResult RegionCheck = CheckRegion(RegionId);
	if (RegionCheck != EDAMarketResult::Success)
	{
		return RejectRequest(TEXT("listings"), RegionCheck);
	}
	const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	const FDARegionalMarket* Market = Markets ? Markets->FindMarket(RegionId) : nullptr;
	if (!Market)
	{
		return RejectRequest(TEXT("listings"), EDAMarketResult::UnknownRegion);
	}
	const int32 SafeOffset = FMath::Max(0, Offset);
	const TArray<FDAMarketListing> Listings = Market->GetListings(SafeOffset, ListingsPageSize);
	OnListings.Broadcast(RegionId, SafeOffset, Listings);
	ClientListings(RegionId, SafeOffset, Listings);
}

void UDAMarketComponent::ServerMyOrders_Implementation(FName RegionId)
{
	if (!ConsumeRequestToken())
	{
		return RejectRequest(TEXT("my orders"), EDAMarketResult::RateLimited);
	}
	const EDAMarketResult RegionCheck = CheckRegion(RegionId);
	if (RegionCheck != EDAMarketResult::Success)
	{
		return RejectRequest(TEXT("my orders"), RegionCheck);
	}
	const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this);
	const FDARegionalMarket* Market = Markets ? Markets->FindMarket(RegionId) : nullptr;
	const FDATraderId Trader = GetTraderId();
	if (!Market || !Trader.IsValid())
	{
		return RejectRequest(TEXT("my orders"), EDAMarketResult::UnknownRegion);
	}

	TArray<FDAMarketOrder> Orders = Market->GetOrdersOf(Trader);
	if (Orders.Num() > MaxOrdersInReply)
	{
		Orders.SetNum(MaxOrdersInReply);
	}
	const FDAMarketClaims* Claims = Market->FindClaims(Trader);
	const FDAMarketClaims Waiting = Claims ? *Claims : FDAMarketClaims();
	OnMyOrders.Broadcast(RegionId, Orders, Waiting);
	ClientMyOrders(RegionId, Orders, Waiting);
}

// ---- Client RPC handlers ----

void UDAMarketComponent::ClientRequestRejected_Implementation(EDAMarketResult Reason)
{
	OnRequestRejected.Broadcast(Reason);
}

void UDAMarketComponent::ClientOrderPlaced_Implementation(const FDAMarketPlaceResult& Result)
{
	if (!HasServerAuthority())
	{
		OnOrderPlaced.Broadcast(Result);
	}
}

void UDAMarketComponent::ClientItemSummary_Implementation(const FDAMarketItemSummary& Summary)
{
	if (!HasServerAuthority())
	{
		OnItemSummary.Broadcast(Summary);
	}
}

void UDAMarketComponent::ClientListings_Implementation(FName RegionId, int32 Offset, const TArray<FDAMarketListing>& Listings)
{
	if (!HasServerAuthority())
	{
		OnListings.Broadcast(RegionId, Offset, Listings);
	}
}

void UDAMarketComponent::ClientMyOrders_Implementation(FName RegionId, const TArray<FDAMarketOrder>& Orders, const FDAMarketClaims& Claims)
{
	if (!HasServerAuthority())
	{
		OnMyOrders.Broadcast(RegionId, Orders, Claims);
	}
}

void UDAMarketComponent::ClientTrade_Implementation(const FDAMarketFill& Fill)
{
	if (!HasServerAuthority())
	{
		OnTrade.Broadcast(Fill);
	}
}

void UDAMarketComponent::ClientCollected_Implementation(const FDAMarketCollectResult& Result)
{
	if (!HasServerAuthority())
	{
		OnCollected.Broadcast(Result);
	}
}
