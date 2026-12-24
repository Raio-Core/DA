// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAConsumable.h"
#include "Items/DAItemTypes.h"
#include "Items/DAEquipment.h"
#include "Items/DARepair.h"
#include "Market/DAMarketTypes.h"
#include "Infamy/DAInfamyTypes.h"
#include "Infamy/DABountyBoard.h"

/**
 * Text for the screens, as pure functions so they can be unit tested without a world.
 * Nothing here decides gameplay: it only words what the server already decided.
 */
namespace DAUIFormat
{
	/** Coin is stored as whole pennies. The display split below is a UI choice, not a game rule. */
	constexpr int64 PencePerShilling = 12;
	constexpr int64 ShillingsPerPound = 20;

	/** "<pound sign>3 4s 2d". Zero parts are left out, zero coin is "0d". Negative amounts show a leading minus. */
	DAUI_API FText Coins(int64 Pence);

	/** Parses a price typed by the player: a lone "250" is pence; otherwise space-separated parts such as "3l 4s 2d" or "<pound sign>3 4s 2d" (any order, parts optional, "p" or "d" for pence). False on junk, overflow or anything over the purse cap. */
	DAUI_API bool ParseCoins(const FString& Text, int64& OutPence);

	DAUI_API FText InventoryResult(EDAInventoryResult Result);
	/** What using the item does, e.g. "Heals 35. Treats bleeding, burns, poison." Empty when it cannot be used. */
	DAUI_API FText Consumable(const FDAConsumableStats& Stats);
	DAUI_API FText EquipmentResult(EDAEquipmentResult Result);
	DAUI_API FText RepairResult(EDARepairResult Result);
	DAUI_API FText MarketResult(EDAMarketResult Result);
	DAUI_API FText InfamyTier(EDAInfamyTier Tier);
	DAUI_API FText PostBountyResult(EDAPostBountyResult Result);
}
