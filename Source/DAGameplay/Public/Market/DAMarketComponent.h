// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Market/DAMarketTypes.h"
#include "DAMarketComponent.generated.h"

class APawn;
class APlayerState;
class UDAInventoryComponent;
class UDAWalletComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnMarketRegionChanged, FName, RegionId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnMarketRequestRejected, EDAMarketResult, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnMarketOrderPlaced, const FDAMarketPlaceResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnMarketItemSummary, const FDAMarketItemSummary&, Summary);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FDAOnMarketListings, FName, RegionId, int32, Offset, const TArray<FDAMarketListing>&, Listings);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FDAOnMarketMyOrders, FName, RegionId, const TArray<FDAMarketOrder>&, Orders, const FDAMarketClaims&, Claims);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnMarketTrade, const FDAMarketFill&, Fill);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnMarketCollected, const FDAMarketCollectResult&, Result);

/**
 * A player's door to the regional markets. Lives on ADAPlayerState next to the inventory and wallet.
 *
 * Authority: clients call the Request* functions, which send Server RPCs carrying intent only (region,
 * item ID, side, price, quantity, order ID). The server checks the player is standing in that region,
 * applies a request rate limit, and hands the request to UDAMarketSubsystem, which validates everything
 * again and moves goods only through the player's own inventory and wallet on the server.
 *
 * Visibility: players get summaries of their current region only (top price levels, a paged item list,
 * their own orders and waiting claims), sent on request. Books are never replicated whole and never
 * name other traders.
 *
 * Delivery: proceeds, bought items and refunds wait as claims in the region's market and are collected
 * into the player's bags automatically whenever the player is in that region and has room.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDAMarketComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAMarketComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The market region the player is standing in, or None. Set by the server, replicated to the owner. */
	UFUNCTION(BlueprintPure, Category = "Market")
	FName GetCurrentRegion() const { return CurrentRegionId; }

	/** Server only: who this player is to the market. Invalid until the player state has an ID. */
	FDATraderId GetTraderId() const;

	/**
	 * Who a player is to the market (and to saving): their online unique ID, or a per-session fallback when they
	 * have none. The persistence layer keys saved players by this, so both always agree.
	 */
	static FDATraderId MakeTraderId(const APlayerState* PlayerState);

	// ---- Server only ----

	/** Moves the player into a region (or None). Usually called by ADAMarketRegionVolume. Collects waiting claims. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Market")
	void SetCurrentRegion(FName RegionId);

	/** Leaves RegionId if the player is in it. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Market")
	void LeaveRegion(FName RegionId);

	// ---- Client requests (sent to the server, validated there) ----

	UFUNCTION(BlueprintCallable, Category = "Market|Requests")
	void RequestPlaceOrder(FName RegionId, const FPrimaryAssetId& ItemId, EDAMarketSide Side, int64 UnitPrice, int32 Quantity);

	UFUNCTION(BlueprintCallable, Category = "Market|Requests")
	void RequestCancelOrder(FName RegionId, int64 OrderId);

	/** Collects waiting proceeds, items and refunds into the player's bags, as far as they fit. */
	UFUNCTION(BlueprintCallable, Category = "Market|Requests")
	void RequestCollect(FName RegionId);

	UFUNCTION(BlueprintCallable, Category = "Market|Requests")
	void RequestItemSummary(FName RegionId, const FPrimaryAssetId& ItemId);

	UFUNCTION(BlueprintCallable, Category = "Market|Requests")
	void RequestListings(FName RegionId, int32 Offset);

	UFUNCTION(BlueprintCallable, Category = "Market|Requests")
	void RequestMyOrders(FName RegionId);

	// ---- Events (owning client; listen-server host too) ----

	UPROPERTY(BlueprintAssignable, Category = "Market")
	FDAOnMarketRegionChanged OnRegionChanged;

	UPROPERTY(BlueprintAssignable, Category = "Market")
	FDAOnMarketRequestRejected OnRequestRejected;

	UPROPERTY(BlueprintAssignable, Category = "Market")
	FDAOnMarketOrderPlaced OnOrderPlaced;

	UPROPERTY(BlueprintAssignable, Category = "Market")
	FDAOnMarketItemSummary OnItemSummary;

	UPROPERTY(BlueprintAssignable, Category = "Market")
	FDAOnMarketListings OnListings;

	UPROPERTY(BlueprintAssignable, Category = "Market")
	FDAOnMarketMyOrders OnMyOrders;

	/** One of this player's orders traded. The other side is never named. */
	UPROPERTY(BlueprintAssignable, Category = "Market")
	FDAOnMarketTrade OnTrade;

	UPROPERTY(BlueprintAssignable, Category = "Market")
	FDAOnMarketCollected OnCollected;

protected:
	// ---- Tuning (Blueprint defaults only) ----

	/** Requests refilled per second, shared by every market request. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Market|Tuning", meta = (ClampMin = "0.1", UIMin = "0.1"))
	float RequestsPerSecond = 4.f;

	/** Most requests that can be made back to back. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Market|Tuning", meta = (ClampMin = "1", UIMin = "1"))
	float RequestBurst = 10.f;

	/** Price levels each side in an item summary (capped at FDARegionalMarket::MaxSummaryDepth). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Market|Tuning", meta = (ClampMin = "1", ClampMax = "10"))
	int32 SummaryDepth = 5;

	/** Items per listings page (capped at FDARegionalMarket::MaxListingsPerQuery). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Market|Tuning", meta = (ClampMin = "1", ClampMax = "50"))
	int32 ListingsPageSize = 25;

	/** Most of the player's own orders sent in one reply, to keep the RPC small. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Market|Tuning", meta = (ClampMin = "1", ClampMax = "200"))
	int32 MaxOrdersInReply = 100;

private:
	UFUNCTION(Server, Reliable)
	void ServerPlaceOrder(FName RegionId, const FPrimaryAssetId& ItemId, EDAMarketSide Side, int64 UnitPrice, int32 Quantity);

	UFUNCTION(Server, Reliable)
	void ServerCancelOrder(FName RegionId, int64 OrderId);

	UFUNCTION(Server, Reliable)
	void ServerCollect(FName RegionId);

	UFUNCTION(Server, Reliable)
	void ServerItemSummary(FName RegionId, const FPrimaryAssetId& ItemId);

	UFUNCTION(Server, Reliable)
	void ServerListings(FName RegionId, int32 Offset);

	UFUNCTION(Server, Reliable)
	void ServerMyOrders(FName RegionId);

	/** Unreliable so a client spamming bad requests cannot fill its own reliable buffer from our side. */
	UFUNCTION(Client, Unreliable)
	void ClientRequestRejected(EDAMarketResult Reason);

	UFUNCTION(Client, Reliable)
	void ClientOrderPlaced(const FDAMarketPlaceResult& Result);

	UFUNCTION(Client, Reliable)
	void ClientItemSummary(const FDAMarketItemSummary& Summary);

	UFUNCTION(Client, Reliable)
	void ClientListings(FName RegionId, int32 Offset, const TArray<FDAMarketListing>& Listings);

	UFUNCTION(Client, Reliable)
	void ClientMyOrders(FName RegionId, const TArray<FDAMarketOrder>& Orders, const FDAMarketClaims& Claims);

	UFUNCTION(Client, Reliable)
	void ClientTrade(const FDAMarketFill& Fill);

	UFUNCTION(Client, Reliable)
	void ClientCollected(const FDAMarketCollectResult& Result);

	UFUNCTION()
	void OnRep_CurrentRegion();

	UFUNCTION()
	void HandlePawnSet(APlayerState* Player, APawn* NewPawn, APawn* OldPawn);

	bool HasServerAuthority() const;

	/** Server: spends one request token; false (and a rejection) if the client is going too fast. */
	bool ConsumeRequestToken();

	/** Server: the request is for the region the player stands in, and that region has a market. */
	EDAMarketResult CheckRegion(FName RegionId) const;

	/** Server: rejects with a reason, logged at Verbose. */
	void RejectRequest(const TCHAR* What, EDAMarketResult Reason);

	/** Server: collects claims in the current region into the player's bags; tells the client if anything moved. */
	void CollectIntoBags(bool bReportNothing);

	/** Server: a trade happened somewhere; deliver and notify if it was ours. */
	void HandleTradeExecuted(FName RegionId, const FDAMarketFill& Fill);

	/** Server: re-reads which region volume the current pawn is standing in. */
	void RefreshRegionFromPawn(APawn* Pawn);

	UDAInventoryComponent* GetInventoryComponent() const;
	UDAWalletComponent* GetWalletComponent() const;

	UPROPERTY(ReplicatedUsing = OnRep_CurrentRegion)
	FName CurrentRegionId;

	float RequestTokens = 0.f;
	double LastTokenRefillTime = 0.0;
	FDelegateHandle TradeHandle;
};
