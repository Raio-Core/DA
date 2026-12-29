// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Market/DAMarketSubsystem.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "DAGameplay.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Market/DAMarketAccount.h"
#include "Market/DAMarketRegionDefinition.h"
#include "Persistence/DASaveRecords.h"

UDAMarketSubsystem* UDAMarketSubsystem::GetServer(const UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	UDAMarketSubsystem* Subsystem = World ? World->GetSubsystem<UDAMarketSubsystem>() : nullptr;
	return (Subsystem && Subsystem->IsServerWorld()) ? Subsystem : nullptr;
}

bool UDAMarketSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UDAMarketSubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

void UDAMarketSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (IsServerWorld())
	{
		EnsureRegionsRegistered();
	}
}

void UDAMarketSubsystem::EnsureRegionsRegistered()
{
	if (bRegionsRegistered || !IsServerWorld())
	{
		return;
	}
	bRegionsRegistered = true;
	LoadRegionDefinitions();
}

void UDAMarketSubsystem::Deinitialize()
{
	Markets.Reset();
	OpenRegions.Reset();
	bRegionsRegistered = false;
	OnTradeExecuted.Clear();
	Super::Deinitialize();
}

void UDAMarketSubsystem::LoadRegionDefinitions()
{
	if (!UAssetManager::IsInitialized())
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Markets: Asset Manager is not initialized; no regions loaded."));
		return;
	}
	UAssetManager& AssetManager = UAssetManager::Get();

	TArray<FPrimaryAssetId> Ids;
	AssetManager.GetPrimaryAssetIdList(UDAMarketRegionDefinition::RegionAssetType, Ids);
	if (Ids.IsEmpty())
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Markets: no DAMarketRegion assets found."));
		return;
	}

	// Synchronous on purpose, like the item catalog: these are tiny and must exist before the first trade.
	const TSharedPtr<FStreamableHandle> Handle = AssetManager.LoadPrimaryAssets(Ids);
	if (Handle.IsValid())
	{
		Handle->WaitUntilComplete();
	}

	for (const FPrimaryAssetId& Id : Ids)
	{
		if (const UDAMarketRegionDefinition* Def = Cast<UDAMarketRegionDefinition>(AssetManager.GetPrimaryAssetObject(Id)))
		{
			RegisterRegion(Def->GetRegionId(), Def->Tuning);
		}
		else
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Markets: %s did not load."), *Id.ToString());
		}
	}
	UE_LOG(LogDAGameplay, Log, TEXT("Markets: %d regions."), Markets.Num());
}

FDARegionalMarket& UDAMarketSubsystem::RegisterRegion(FName RegionId, const FDAMarketTuning& Tuning)
{
	if (FDARegionalMarket* Existing = Markets.Find(RegionId))
	{
		Existing->SetTuning(Tuning);
		return *Existing;
	}
	FDARegionalMarket& Market = Markets.Add(RegionId);
	Market.Initialize(RegionId, Tuning);
	if (!bHoldNewRegionsClosed)
	{
		OpenRegions.Add(RegionId);
	}
	return Market;
}

void UDAMarketSubsystem::OpenRegion(FName RegionId)
{
	if (Markets.Contains(RegionId))
	{
		OpenRegions.Add(RegionId);
	}
}

bool UDAMarketSubsystem::ImportRegion(const FDAMarketSaveRecord& Record, FString* OutError)
{
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError)
		{
			*OutError = Message;
		}
		return false;
	};

	FDARegionalMarket* Existing = Markets.Find(Record.RegionId);
	if (!Existing)
	{
		return Fail(FString::Printf(TEXT("region %s is not registered"), *Record.RegionId.ToString()));
	}
	if (OpenRegions.Contains(Record.RegionId))
	{
		return Fail(FString::Printf(TEXT("region %s is already open"), *Record.RegionId.ToString()));
	}
	if (Existing->NumOpenOrders() > 0 || Existing->GetListingFeesCollected() > 0 || Existing->GetSalesTaxCollected() > 0)
	{
		return Fail(FString::Printf(TEXT("region %s has already traded"), *Record.RegionId.ToString()));
	}

	// Tuning always comes from the region asset, so designers' changes apply to saved markets.
	FDARegionalMarket Loaded;
	FString Error;
	if (!FDARegionalMarket::ImportSaveRecord(Record, Existing->GetTuning(), Loaded, &Error))
	{
		return Fail(Error);
	}
	*Existing = MoveTemp(Loaded);
	return true;
}

bool UDAMarketSubsystem::ExportRegion(FName RegionId, FDAMarketSaveRecord& Record, int32* OutSkippedOrders, int32* OutSkippedClaims) const
{
	const FDARegionalMarket* Market = Markets.Find(RegionId);
	if (!Market)
	{
		return false;
	}
	FString Error;
	if (!Market->ExportSaveRecord(Record, OutSkippedOrders, OutSkippedClaims, &Error))
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Markets: %s could not be exported for saving: %s"), *RegionId.ToString(), *Error);
		return false;
	}
	return true;
}

TArray<FName> UDAMarketSubsystem::GetRegionIds() const
{
	TArray<FName> Ids;
	Markets.GetKeys(Ids);
	return Ids;
}

FDAMarketPlaceResult UDAMarketSubsystem::PlaceOrder(FName RegionId, FDAMarketAccount& Account, const FDAMarketOrderRequest& Request)
{
	FDAMarketPlaceResult Out;
	if (!IsServerWorld())
	{
		Out.Result = EDAMarketResult::NoAuthority;
		return Out;
	}
	FDARegionalMarket* Market = Markets.Find(RegionId);
	if (!Market)
	{
		Out.Result = EDAMarketResult::UnknownRegion;
		return Out;
	}
	if (!OpenRegions.Contains(RegionId))
	{
		Out.Result = EDAMarketResult::MarketClosed;
		return Out;
	}
	const FDAItemCatalog* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Catalog)
	{
		Out.Result = EDAMarketResult::UnknownItem;
		return Out;
	}

	// TODO(AntiCheat): UDAAntiCheatSubsystem::ValidateTransaction (MarketOrder) for players only; NPCs trade here too.
	TArray<FDAMarketFill> Fills;
	{
		// Journal: a player's wallet posts its own side under this reason; the market posts the rest.
		FDAEconomyReasonScope Why(DAEconomyReasons::Market);
		const int64 CoinsBefore = Account.GetCoins();
		const int64 ItemsBefore = Account.CountItem(Request.ItemId);
		const int64 FeesBefore = Market->GetListingFeesCollected() + Market->GetSalesTaxCollected();
		Out = Market->PlaceOrder(*Catalog, Account, Request, &Fills);
		PostMarketLegs(Account, Account.GetCoins() - CoinsBefore, Request.ItemId, Account.CountItem(Request.ItemId) - ItemsBefore,
			Market->GetListingFeesCollected() + Market->GetSalesTaxCollected() - FeesBefore);
	}

	// Broadcast only after the market is consistent again, so listeners can collect.
	for (const FDAMarketFill& Fill : Fills)
	{
		OnTradeExecuted.Broadcast(RegionId, Fill);
	}
	return Out;
}

EDAMarketResult UDAMarketSubsystem::CancelOrder(FName RegionId, const FDATraderId& Trader, int64 OrderId)
{
	if (!IsServerWorld())
	{
		return EDAMarketResult::NoAuthority;
	}
	FDARegionalMarket* Market = Markets.Find(RegionId);
	if (!Market)
	{
		return EDAMarketResult::UnknownRegion;
	}
	if (!OpenRegions.Contains(RegionId))
	{
		return EDAMarketResult::MarketClosed;
	}
	return Market->CancelOrder(Trader, OrderId);
}

FDAMarketCollectResult UDAMarketSubsystem::Collect(FName RegionId, FDAMarketAccount& Account)
{
	FDAMarketCollectResult Out;
	if (!IsServerWorld())
	{
		Out.Result = EDAMarketResult::NoAuthority;
		return Out;
	}
	FDARegionalMarket* Market = Markets.Find(RegionId);
	if (!Market)
	{
		Out.Result = EDAMarketResult::UnknownRegion;
		return Out;
	}
	if (!OpenRegions.Contains(RegionId))
	{
		Out.Result = EDAMarketResult::MarketClosed;
		return Out;
	}
	FDAEconomyReasonScope Why(DAEconomyReasons::Market);
	const int64 CoinsBefore = Account.GetCoins();
	Out = Market->Collect(Account);
	PostMarketLegs(Account, Account.GetCoins() - CoinsBefore, NAME_None, 0, 0);
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this))
	{
		const FName Goods = UDAEconomySubsystem::HolderForTrader(Account.GetTraderId(), true);
		for (const FDAMarketClaimItem& Item : Out.ItemsCollected)
		{
			Economy->PostItemAs(DAEconomyReasons::Market, Goods, Item.ItemId, Item.Count);
			Economy->PostItemAs(DAEconomyReasons::Market, DAEconomyHolders::MarketBooks, Item.ItemId, -Item.Count);
		}
	}
	return Out;
}

void UDAMarketSubsystem::PostMarketLegs(const FDAMarketAccount& Account, int64 CoinDelta, FName ItemId, int64 ItemDelta, int64 FeesDelta)
{
	UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this);
	if (!Economy)
	{
		return;
	}
	const FDATraderId Trader = Account.GetTraderId();
	const FName Purse = UDAEconomySubsystem::HolderForTrader(Trader, false);
	// Wallets post their own changes (UDAWalletComponent); every other account is posted here.
	if (Purse != DAEconomyHolders::PlayerWallets)
	{
		Economy->PostCoinAs(DAEconomyReasons::Market, Purse, CoinDelta);
	}
	// Everything the account paid went onto the books; fees and tax then leave the books for good.
	Economy->PostCoinAs(DAEconomyReasons::Market, DAEconomyHolders::MarketBooks, -CoinDelta);
	Economy->PostCoinAs(DAEconomyReasons::MarketFees, DAEconomyHolders::MarketBooks, -FeesDelta);
	Economy->PostCoinAs(DAEconomyReasons::MarketFees, DAEconomyHolders::World, FeesDelta);
	if (!ItemId.IsNone() && ItemDelta != 0)
	{
		Economy->PostItemAs(DAEconomyReasons::Market, UDAEconomySubsystem::HolderForTrader(Trader, true), ItemId, ItemDelta);
		Economy->PostItemAs(DAEconomyReasons::Market, DAEconomyHolders::MarketBooks, ItemId, -ItemDelta);
	}
}
