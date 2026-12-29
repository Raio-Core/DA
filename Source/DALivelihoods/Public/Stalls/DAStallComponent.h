// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Stalls/DAStallTypes.h"
#include "DAStallComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnStallOpened, FName, Town);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnStallDataChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnStallReceipt, const FDAStallReceipt&, Receipt);

/**
 * A player's side of the market stalls. Created on each player state by UDAStallSubsystem at login.
 *
 * Requests carry only what the player wants: an item and a price of their own goods, or a listing and a count. The server
 * finds which stall they stand at, looks up what the listing holds and costs, and moves the coin and goods itself.
 * After every request it sends a receipt, the player's own side again, and the page they were looking at.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DALIVELIHOODS_API UDAStallComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAStallComponent();

	/** Looks for goods. The answer arrives through OnDataChanged. */
	UFUNCTION(BlueprintCallable, Category = "Market Stalls")
	void RequestBrowse(const FDAStallQuery& Query);

	/**
	 * Puts Quantity of ItemId from the player's bags up for sale at UnitPrice each, in the town they stand in. Wear says
	 * which ones: only unmarked ones that have lost exactly that much durability (0 = as new).
	 */
	UFUNCTION(BlueprintCallable, Category = "Market Stalls")
	void RequestPost(FName ItemId, int32 Quantity, int64 UnitPrice, int32 Wear = 0);

	/** Puts one crafted copy up for sale, named by its maker's mark (FDAItemProvenance::InstanceId). It keeps its mark, quality and wear. */
	UFUNCTION(BlueprintCallable, Category = "Market Stalls")
	void RequestPostCopy(FName ItemId, int64 UnitPrice, const FGuid& Copy);

	UFUNCTION(BlueprintCallable, Category = "Market Stalls")
	void RequestBuy(int64 ListingId, int32 Quantity);

	/** Takes one of the player's listings down. The goods wait in the town they were in. */
	UFUNCTION(BlueprintCallable, Category = "Market Stalls")
	void RequestCancel(int64 ListingId);

	/** Takes what waits in the town the player stands in, as far as it fits. */
	UFUNCTION(BlueprintCallable, Category = "Market Stalls")
	void RequestCollect();

	/** The last page and own side this client was sent. */
	UFUNCTION(BlueprintPure, Category = "Market Stalls")
	const FDAStallPage& GetPage() const { return Page; }

	UFUNCTION(BlueprintPure, Category = "Market Stalls")
	const FDAStallOwnerView& GetOwnerView() const { return OwnerView; }

	/** The player used a stall: open the screen. */
	UPROPERTY(BlueprintAssignable, Category = "Market Stalls")
	FDAOnStallOpened OnOpened;

	/** GetPage or GetOwnerView changed. */
	UPROPERTY(BlueprintAssignable, Category = "Market Stalls")
	FDAOnStallDataChanged OnDataChanged;

	UPROPERTY(BlueprintAssignable, Category = "Market Stalls")
	FDAOnStallReceipt OnReceipt;

	// ---- Server only ----
	void SendOpened(FName Town) { Client_Opened(Town); }

private:
	/** True if this request may go ahead; otherwise tells the client it asked too fast. */
	bool PassRateLimit(EDAStallAction Action);
	/** Sends the receipt and, when the player is still at a stall, fresh data. */
	void Answer(const FDAStallReceipt& Receipt);

	UFUNCTION(Server, Reliable)
	void Server_Browse(const FDAStallQuery& Query);
	UFUNCTION(Server, Reliable)
	void Server_Post(FName ItemId, int32 Quantity, int64 UnitPrice, int32 Wear, const FGuid& Copy);
	UFUNCTION(Server, Reliable)
	void Server_Buy(int64 ListingId, int32 Quantity);
	UFUNCTION(Server, Reliable)
	void Server_Cancel(int64 ListingId);
	UFUNCTION(Server, Reliable)
	void Server_Collect();

	UFUNCTION(Client, Reliable)
	void Client_Opened(FName Town);
	UFUNCTION(Client, Reliable)
	void Client_Data(const FDAStallPage& NewPage, const FDAStallOwnerView& NewOwnerView);
	/** Unreliable refusals for asking too fast, so a client can't fill its own reliable buffer from our side. */
	UFUNCTION(Client, Unreliable)
	void Client_TooFrequent(EDAStallAction Action);
	UFUNCTION(Client, Reliable)
	void Client_Receipt(const FDAStallReceipt& Receipt);

	/** Server: the search to answer again after a trade. Client: unused. */
	FDAStallQuery LastQuery;
	double LastRequestTime = -1000.0;

	FDAStallPage Page;
	FDAStallOwnerView OwnerView;
};
