// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DACoinPurse.generated.h"

/**
 * Coin held by a player or an NPC, as plain data: one whole number of the smallest coin.
 *
 * Coin is deliberately not an item. Markets settle large sums that would not fit in stack sizes or
 * inventory slots, receiving payment must never fail for lack of bag space, and a single 64-bit
 * number cannot overflow or round. Display (pennies, shillings, pounds) is a UI concern.
 *
 * Like FDAInventory, only server code should call the mutating functions.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACoinPurse
{
	GENERATED_BODY()

	/** Hard cap, far above any sane balance, so sums of capped prices can never overflow int64. */
	static constexpr int64 MaxCoins = 1000000000000000LL; // 10^15

	FDACoinPurse() = default;
	explicit FDACoinPurse(int64 InCoins) : Coins(FMath::Clamp<int64>(InCoins, 0, MaxCoins)) {}

	int64 GetCoins() const { return Coins; }
	bool CanAfford(int64 Amount) const { return Amount >= 0 && Coins >= Amount; }

	/** How much more this purse can take before hitting MaxCoins. */
	int64 GetRoom() const { return MaxCoins - Coins; }

	/** Adds Amount. Fails, changing nothing, if Amount is negative or the purse would pass MaxCoins. */
	bool Add(int64 Amount)
	{
		if (Amount < 0 || Amount > GetRoom())
		{
			return false;
		}
		Coins += Amount;
		return true;
	}

	/** Removes Amount. Fails, changing nothing, if Amount is negative or more than the purse holds. */
	bool Remove(int64 Amount)
	{
		if (!CanAfford(Amount))
		{
			return false;
		}
		Coins -= Amount;
		return true;
	}

	bool operator==(const FDACoinPurse& Other) const { return Coins == Other.Coins; }
	bool operator!=(const FDACoinPurse& Other) const { return Coins != Other.Coins; }

private:
	/** Private so every change goes through Add/Remove and the cap holds. Blueprints read it via UDAWalletComponent. */
	UPROPERTY(SaveGame)
	int64 Coins = 0;
};
