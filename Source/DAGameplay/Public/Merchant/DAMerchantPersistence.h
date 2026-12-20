// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Merchant/DAMerchantTypes.h"

/**
 * Merchants in the world checkpoint (section "DAMerchants"), next to the players they trade with, so a crash never
 * leaves coin in both a player's purse and a merchant's. Keyed by the merchant's stable level path.
 * Only stock, restock progress and the purse are saved; prices and limits always come from the level.
 */
namespace DAMerchantPersistence
{
	inline const FName SectionId = TEXT("DAMerchants");
	constexpr uint32 SectionVersion = 1;

	DAGAMEPLAY_API void Write(const TMap<FString, FDAMerchantState>& Merchants, TArray<uint8>& OutData);

	/** False (with a reason) if the data is damaged or from an unknown version; OutMerchants is then empty. */
	DAGAMEPLAY_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, TMap<FString, FDAMerchantState>& OutMerchants, FString& OutError);
}
