// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Shops/DAHaggleBook.h"
#include "Shops/DAShopTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAShopSubsystem.generated.h"

class ADAPlayerState;
class AGameModeBase;
class APlayerController;
class APlayerState;
class UDANpcArchetype;
class UDAShopComponent;
struct FDANpcRecord;

/**
 * Server-side NPC shops. A player standing by a shopkeeper buys straight out of the NPC's own stock, paying into the
 * NPC's own purse, or sells to the NPC out of that purse. The rules are FDAShopLogic; this checks who, where and when
 * (the simulation must run, the NPC must keep a shop, be alive, be open by world time, be within reach, and not hold a
 * grudge against the player), runs the rules on copies, and commits wallet, bag and NPC together.
 *
 * Shops hold no state of their own: stock and coin are the NPC's simulation record, which is saved with the world.
 * Talking to a shopkeeper's body (ADASimulationNpc) also sends that player the shop.
 */
UCLASS()
class DALIVELIHOODS_API UDAShopSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAShopSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Npc's shop as Player sees it now. Ok also when the shop is shut (bOpen false), so the screen can show the hours. */
	EDAShopResult BuildView(ADAPlayerState& Player, FDANpcId Npc, FDAShopView& OutView) const;

	EDAShopResult Buy(ADAPlayerState& Player, FDANpcId Npc, FName ItemId, int32 Count, int64 MaxTotal, const FGuid& Copy, int64& OutTotal);
	EDAShopResult Sell(ADAPlayerState& Player, FDANpcId Npc, FName ItemId, int32 Count, int64 MinTotal, const FGuid& Copy, int64& OutTotal);

	/** Player's one d20 to better Npc's prices. Ok = won; HaggleLost and HaggleTooSoon say why not. The roll goes to the player as a notice. */
	EDAShopResult Haggle(ADAPlayerState& Player, FDANpcId Npc);

	/** Sends Player a fresh view of Npc's shop if they may still see it. */
	void SendFreshView(ADAPlayerState& Player, FDANpcId Npc) const;

	/** True if Npc keeps a shop (by its archetype). */
	bool IsShopkeeper(FDANpcId Npc) const;

	const FDAShopLedger& GetLedger() const { return Ledger; }

	/** Writes the ledger to the log. Runs on a timer; public for the console and tests. */
	void LogLedger() const;

private:
	/**
	 * Everything but stock and money: simulation, shop, alive, in reach, open, no grudge. On Ok, OutArchetype is set and
	 * OutFriend says whether the NPC remembers this player's kindness.
	 */
	EDAShopResult CheckCustomer(ADAPlayerState& Player, const FDANpcRecord& Npc, const UDANpcArchetype*& OutArchetype, bool& bOutFriend, bool bNeedOpen) const;

	/** The regional market's last price for ItemId in Region, 0 if none or when prices do not follow the market. */
	int64 MarketPrice(FName Region, FName ItemId) const;
	float WorldHour() const;
	UDAShopComponent* EnsureComponent(APlayerState* PlayerState);
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller);
	void HandleNpcTalk(ADAPlayerState& Player, FDANpcId Npc);

	/** Percent off what Npc asks (and on top of what it pays): the haggle, if any, plus the customer's renown. Below 0 = a surcharge. */
	int32 BuyPercent(const ADAPlayerState& Player, const FDANpcRecord& Npc) const;
	int32 SellPercent(const ADAPlayerState& Player, const FDANpcRecord& Npc) const;

	/** What Player has settled with Npc: a bargain, a refusal still in force, or null. */
	const FDAHaggleDeal* FindDeal(const ADAPlayerState& Player, FDANpcId Npc) const;

	FDAHaggleBook HaggleBook;
	FDAShopLedger Ledger;
	FTimerHandle LedgerTimer;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle TalkHandle;
};
