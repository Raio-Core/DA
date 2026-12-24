// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"

class AActor;
class ADAPlayerState;
class APawn;

/**
 * Client-side hooks between world actors and the screens that use them. A crafting station, a merchant or a dead
 * player's remains broadcasts here from IDAInteractable::OnInteractLocal; the UI module listens and opens its window.
 * This keeps DAGameplay free of any UI dependency.
 *
 * Local only. Nothing here changes game state: the windows send their own validated server requests.
 * Listeners must ignore actors from another world (several PIE worlds share these statics).
 */
struct DAGAMEPLAY_API FDALoopClientEvents
{
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnOpen, AActor* /*Target*/, APawn* /*Interactor*/);

	/** A crafting station (ADACraftingStation) was used. */
	static FOnOpen& OnOpenStation();

	/** A merchant (ADAMerchant) was used. */
	static FOnOpen& OnOpenMerchant();

	/** A loot container (ADALootContainer) was searched. */
	static FOnOpen& OnOpenLoot();

	/** A town bank vault (ADABankVault) was used. */
	static FOnOpen& OnOpenBank();
};

/** The server's side: things a player did that systems outside the one that did them may care about. */
struct DAGAMEPLAY_API FDALoopServerEvents
{
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnPlayerSold, ADAPlayerState& /*Player*/);

	/**
	 * A player was paid for goods over a counter: a merchant's or an NPC shopkeeper's. Market orders have their own event
	 * (UDAMarketSubsystem::OnTradeExecuted). Filter by the player's world.
	 */
	static FOnPlayerSold& OnPlayerSold();
};
