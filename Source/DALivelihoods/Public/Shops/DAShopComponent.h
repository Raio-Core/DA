// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Shops/DAShopTypes.h"
#include "DAShopComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnShopView, const FDAShopView&, Shop);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FDAOnShopResult, FDANpcId, Npc, FName, ItemId, EDAShopResult, Result, int64, Total);

/**
 * A player's side of NPC shops. Created on each player state by UDAShopSubsystem at login. Requests carry an NPC, an
 * item, a count and a price limit; the server prices the deal from the NPC's own stock and purse and moves the coin
 * and goods. The client never names a price it pays, only the most it will pay (or least it will take).
 *
 * UI: bind OnShopViewReceived (opens or refreshes the shop screen; talking to a shopkeeper sends one) and
 * OnShopResult (a line in the screen: "Bought 3 Salted meat for 27").
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DALIVELIHOODS_API UDAShopComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAShopComponent();

	/** Ask to see Npc's shop. Answer through OnShopViewReceived, or OnShopResult when refused. */
	UFUNCTION(BlueprintCallable, Category = "Shop")
	void RequestShop(FDANpcId Npc);

	/** Buy Count of ItemId from Npc, paying no more than MaxTotal in all (0 = whatever it costs now). Copy names one marked copy (Count 1), an invalid ID plain goods. */
	UFUNCTION(BlueprintCallable, Category = "Shop", meta = (AutoCreateRefTerm = "Copy"))
	void RequestBuy(FDANpcId Npc, FName ItemId, int32 Count, int64 MaxTotal, const FGuid& Copy);

	/** Sell Count of ItemId to Npc, for no less than MinTotal in all (0 = whatever they pay now). Copy as in RequestBuy, from the bag. */
	UFUNCTION(BlueprintCallable, Category = "Shop", meta = (AutoCreateRefTerm = "Copy"))
	void RequestSell(FDANpcId Npc, FName ItemId, int32 Count, int64 MinTotal, const FGuid& Copy);

	/**
	 * Try to talk Npc round: one d20 on the Haggling skill. Won, their prices are better for this player for a while
	 * (a fresh view follows). Lost, OnShopResult says HaggleLost and they won't hear more of it for a while.
	 */
	UFUNCTION(BlueprintCallable, Category = "Shop")
	void RequestHaggle(FDANpcId Npc);

	/** The last shop this client was shown. */
	UFUNCTION(BlueprintPure, Category = "Shop")
	const FDAShopView& GetLastView() const { return LastView; }

	UPROPERTY(BlueprintAssignable, Category = "Shop")
	FDAOnShopView OnShopViewReceived;

	UPROPERTY(BlueprintAssignable, Category = "Shop")
	FDAOnShopResult OnShopResult;

	// ---- Server only ----
	void SendView(const FDAShopView& View) { Client_View(View); }
	void SendResult(FDANpcId Npc, FName ItemId, EDAShopResult Result, int64 Total) { Client_Result(Npc, ItemId, Result, Total); }

private:
	bool PassRateLimit();

	UFUNCTION(Server, Reliable)
	void Server_Shop(FDANpcId Npc);

	UFUNCTION(Server, Reliable)
	void Server_Buy(FDANpcId Npc, FName ItemId, int32 Count, int64 MaxTotal, const FGuid& Copy);

	UFUNCTION(Server, Reliable)
	void Server_Sell(FDANpcId Npc, FName ItemId, int32 Count, int64 MinTotal, const FGuid& Copy);

	UFUNCTION(Server, Reliable)
	void Server_Haggle(FDANpcId Npc);

	UFUNCTION(Client, Reliable)
	void Client_View(const FDAShopView& View);

	UFUNCTION(Client, Reliable)
	void Client_Result(FDANpcId Npc, FName ItemId, EDAShopResult Result, int64 Total);

	FDAShopView LastView;
	double LastRequestTime = -1000.0;
};
