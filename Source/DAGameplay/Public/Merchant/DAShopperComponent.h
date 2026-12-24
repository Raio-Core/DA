// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UObject/Interface.h"
#include "Merchant/DAMerchantTypes.h"
#include "Misc/Guid.h"
#include "DAShopperComponent.generated.h"

class ADAPlayerState;
class APawn;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UDAMerchantTrader : public UInterface
{
	GENERATED_BODY()
};

/**
 * A merchant: anything a player can buy from and sell to. Implemented by ADAMerchant (DALivelihoods) and later by the
 * NPC shopkeepers, so the trade window and UDAShopperComponent never need to know which.
 *
 * Reads (name, lines, purse) work on clients from replicated state and carry no authority. The Server* calls run only
 * on the server, after UDAShopperComponent has checked the player is alive, in range, ready to trade and not spamming;
 * the implementation re-checks its own rules and moves items and coin all or nothing.
 */
class DAGAMEPLAY_API IDAMerchantTrader
{
	GENERATED_BODY()

public:
	/** Shown as the trade window's title. */
	virtual FText GetTraderName() const { return FText::GetEmpty(); }

	/** The lines as this machine sees them. Indices are what buy and sell requests name. */
	virtual TArray<FDAMerchantLine> GetTraderLines() const { return TArray<FDAMerchantLine>(); }

	/** Coin the merchant can pay out right now. */
	virtual int64 GetTraderCoins() const { return 0; }

	/** Most units one request may move. */
	virtual int32 GetTraderMaxUnitsPerTrade() const { return 100; }

	/**
	 * Server: Player buys Count of line LineIndex at ExpectedUnitPrice each. OutTotal is the coin paid on Ok.
	 * Copy names one marked copy on the shelf (its mark's InstanceId, Count 1); an invalid ID buys plain goods.
	 */
	virtual EDAMerchantResult ServerPlayerBuys(ADAPlayerState& Player, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, const FGuid& Copy, int64& OutTotal)
	{
		OutTotal = 0;
		return EDAMerchantResult::InvalidMerchant;
	}

	/** Server: Player sells Count of line LineIndex at ExpectedUnitPrice each. OutTotal is the coin received on Ok. Copy as above, from the player's bag. */
	virtual EDAMerchantResult ServerPlayerSells(ADAPlayerState& Player, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, const FGuid& Copy, int64& OutTotal)
	{
		OutTotal = 0;
		return EDAMerchantResult::InvalidMerchant;
	}

	/** How close, in cm, the server requires the player's body to be. */
	virtual float GetServerTradeRange() const { return 400.f; }
};

/** What one trade did, for the owning client's window and toasts. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMerchantTradeReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	TObjectPtr<AActor> Merchant = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	int32 LineIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	int32 Count = 0;

	/** True for the player buying, false for selling. */
	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	bool bPlayerBought = false;

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	EDAMerchantResult Result = EDAMerchantResult::InvalidMerchant;

	/** Coin that changed hands (0 unless Ok). */
	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	int64 Total = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnMerchantTrade, const FDAMerchantTradeReport&, Report);

/**
 * A player's channel for trading with merchants. Lives on ADAPlayerState, because a Server RPC can only go through an
 * actor the client owns.
 *
 * Authority: the client sends the merchant, a line index, a count, the unit price its screen showed and, for a crafted
 * copy, its mark's ID. Never an item: the server finds the copy itself, or refuses.
 * The server checks the merchant is real, the player's body is alive and in range (from the pawn the server knows),
 * their saved state is loaded, and a rate limit; the merchant then decides everything from its own state.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDAShopperComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAShopperComponent();

	/** The shopper component of the player controlling Pawn (local client or server), or null. */
	static UDAShopperComponent* FindFor(const APawn* Pawn);

	/** Copy is the InstanceId of one marked copy on the shelf (Count 1). An invalid (default) ID buys plain goods. */
	UFUNCTION(BlueprintCallable, Category = "Merchant|Requests", meta = (AutoCreateRefTerm = "Copy"))
	void RequestBuy(AActor* Merchant, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, const FGuid& Copy);

	/** Copy is the InstanceId of one marked copy in the bag (Count 1). An invalid (default) ID sells plain goods. */
	UFUNCTION(BlueprintCallable, Category = "Merchant|Requests", meta = (AutoCreateRefTerm = "Copy"))
	void RequestSell(AActor* Merchant, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, const FGuid& Copy);

	/** Server: the checks and the trade behind a request. For server callers and tests. */
	FDAMerchantTradeReport ServerTrade(AActor* Merchant, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, bool bPlayerBuys, const FGuid& Copy = FGuid());

	/** Every answer to this player's requests. Fires on the owning client (and the server for a listen host). */
	UPROPERTY(BlueprintAssignable, Category = "Merchant")
	FDAOnMerchantTrade OnTrade;

	/** Smallest gap between two requests, in seconds. */
	UPROPERTY(EditDefaultsOnly, Category = "Merchant", meta = (ClampMin = "0.0", Units = "s"))
	float MinRequestInterval = 0.15f;

private:
	UFUNCTION(Server, Reliable)
	void Server_Trade(AActor* Merchant, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, bool bPlayerBuys, const FGuid& Copy);

	/** Reliable: a trade the player made must always be reported. Requests are rate limited, so this cannot flood. */
	UFUNCTION(Client, Reliable)
	void Client_TradeResult(const FDAMerchantTradeReport& Report);

	void Request(AActor* Merchant, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, bool bPlayerBuys, const FGuid& Copy);

	double LastRequestTime = -1.0e9;
};
