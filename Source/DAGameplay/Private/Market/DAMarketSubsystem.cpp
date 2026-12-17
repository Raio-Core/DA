// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Market/DAMarketSubsystem.h"
#include "DAGameplay.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Market/DAMarketAccount.h"
#include "Market/DAMarketRegionDefinition.h"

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
		LoadRegionDefinitions();
	}
}

void UDAMarketSubsystem::Deinitialize()
{
	Markets.Reset();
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
	return Market;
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
	const FDAItemCatalog* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Catalog)
	{
		Out.Result = EDAMarketResult::UnknownItem;
		return Out;
	}

	TArray<FDAMarketFill> Fills;
	Out = Market->PlaceOrder(*Catalog, Account, Request, &Fills);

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
	return Market ? Market->CancelOrder(Trader, OrderId) : EDAMarketResult::UnknownRegion;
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
	return Market->Collect(Account);
}
