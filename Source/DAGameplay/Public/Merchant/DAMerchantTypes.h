// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemProvenance.h"
#include "DAMerchantTypes.generated.h"

/** The answer to a merchant request. Anything but Ok left every purse, bag and shelf exactly as it was. */
UENUM(BlueprintType)
enum class EDAMerchantResult : uint8
{
	Ok,
	/** The line index is not on this merchant's list. */
	InvalidLine,
	/** Zero, negative, or more than one trade may move. */
	BadCount,
	/** The merchant does not sell that line. */
	NotForSale,
	/** The merchant does not buy that line. */
	NotWanted,
	/** The merchant does not have that many. */
	OutOfStock,
	/** The merchant's shelf for that item is full. */
	StockFull,
	/** The player cannot pay. */
	CannotAfford,
	/** The merchant's purse is too thin to pay for that. */
	MerchantCannotAfford,
	/** The player's bag has no room (slots or weight). */
	NoRoom,
	/** The player does not carry that many. */
	MissingItems,
	/** The player's purse cannot take that much more coin. */
	PurseFull,
	/** The price is not what the player's screen showed (it changed, or the request is stale). Look again. */
	PriceChanged,
	/** The merchant is gone, or the request named something that is not a merchant. */
	InvalidMerchant,
	/** The player's body is too far from the merchant (measured by the server). */
	OutOfRange,
	/** The player is dead or has no body. */
	NotAlive,
	/** Requests are coming too fast. */
	TooFrequent,
	/** The player's saved state is still loading, or could not be loaded, so they cannot trade yet. */
	NotReady,
};

/**
 * One line on a merchant's list: an item, what the merchant pays for it, what it charges, and its shelf.
 * BuyPrice must stay below SellPrice, so nobody can make coin by selling to and buying from the same merchant.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMerchantLine
{
	GENERATED_BODY()

	FDAMerchantLine() = default;
	FDAMerchantLine(FName InItemId, int64 InBuyPrice, int64 InSellPrice, int32 InStock, int32 InMaxStock, int32 InRestockTo = 0, float InRestockPerWorldHour = 0.f)
		: ItemId(InItemId), BuyPrice(InBuyPrice), SellPrice(InSellPrice), Stock(InStock), MaxStock(InMaxStock)
		, RestockTo(InRestockTo), RestockPerWorldHour(InRestockPerWorldHour)
	{
	}

	/** The item, by ID (the asset or preset name, e.g. "Item_Log"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant")
	FName ItemId;

	/** Coin the merchant pays the player for one unit. 0 = does not buy it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "0"))
	int64 BuyPrice = 0;

	/** Coin the player pays for one unit. 0 = does not sell it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "0"))
	int64 SellPrice = 0;

	/** Units on the shelf now (the starting stock in the editor). Only the server changes it after BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "0"))
	int32 Stock = 0;

	/** The merchant stops buying once the shelf holds this many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "0"))
	int32 MaxStock = 20;

	/** Goods the merchant gets from elsewhere: the shelf slowly refills up to this many. 0 = only what players sell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "0"))
	int32 RestockTo = 0;

	/** Units per world hour (the simulation clock) while the shelf is below RestockTo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "0.0"))
	float RestockPerWorldHour = 0.f;

	/**
	 * Marks of the crafted copies on the shelf, each one unit of Stock; the rest of Stock is plain goods. Each is bought
	 * and sold on its own, by its mark's InstanceId, at the line's price for its quality (FDAQualityEffects). Server-written.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Merchant")
	TArray<FDAItemProvenance> Marks;

	/** Units on the shelf that are not marked copies. */
	int32 GetPlainStock() const { return FMath::Max(0, Stock - Marks.Num()); }

	/** The marked copy on the shelf with this InstanceId, or null. */
	const FDAItemProvenance* FindMark(const FGuid& InstanceId) const
	{
		return !InstanceId.IsValid() ? nullptr : Marks.FindByPredicate([&InstanceId](const FDAItemProvenance& Mark) { return Mark.InstanceId == InstanceId; });
	}

	/** Fraction of the next restocked unit. Server bookkeeping; saved, not edited. */
	double RestockProgress = 0.0;
};

/** How a merchant's purse behaves. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMerchantPurseRules
{
	GENERATED_BODY()

	/** Coin in the purse the first time the merchant opens (no save yet). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "0"))
	int64 StartingCoins = 300;

	/**
	 * The merchant's trade elsewhere: coin added per world hour while the purse is below IncomeCap. This is the loop's
	 * only coin source besides what players already hold, so keep it small. 0 = a closed economy.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "0.0"))
	float IncomePerWorldHour = 20.f;

	/** Income stops once the purse holds this much. Coin players pay in is kept even above it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "0"))
	int64 IncomeCap = 400;

	/** Most units one request may move. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "1", ClampMax = "1000"))
	int32 MaxUnitsPerTrade = 100;
};

/** A merchant's whole server state: the shelves and the purse. Plain data, so the rules run and save without a world. */
struct DAGAMEPLAY_API FDAMerchantState
{
	TArray<FDAMerchantLine> Lines;
	int64 Coins = 0;
	/** Fraction of the next coin of income. */
	double IncomeProgress = 0.0;
};
