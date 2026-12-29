// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Market/DAMarketTypes.h"
#include "DAStallTypes.generated.h"

/**
 * Town market stalls, where players sell what they craft to each other. Plain data; the rules live in FDAStallMarket.
 * See Docs/TDD/17-Market-Stalls.md.
 */

/** How a stall request went. Anything but Ok changed nothing. */
UENUM(BlueprintType)
enum class EDAStallResult : uint8
{
	Ok,
	/** Stalls are switched off, or the server cannot trade just now (saved data missing or still loading). */
	Closed,
	/** The player is not standing at a market stall, or is dead or downed. */
	NotAtStall,
	/** The item ID is not a known item. */
	UnknownItem,
	/** Only things a player can craft may be sold at a stall. */
	NotCrafted,
	/** Food and other things that go off may not be sold (bAllowPerishables). */
	PerishableRefused,
	/** The goods are more worn than the town's stalls take (MinConditionPercent). */
	TooWorn,
	BadPrice,
	BadQuantity,
	/** The seller does not hold that many. */
	NotEnoughItems,
	/** Not enough coin for the listing fee, or for the purchase. */
	CannotAfford,
	/** The seller already has the most listings one player may have, counting every town. */
	TooManyListings,
	/** Every stall in this town is taken. */
	NoStallFree,
	/** The listing is gone: sold, taken down or run out. */
	UnknownListing,
	/** Fewer are left than the buyer asked for. */
	NotThatMany,
	/** Players cannot buy from themselves. */
	OwnListing,
	/** The listing belongs to someone else. */
	NotYours,
	/** The goods are for sale in another town. */
	WrongTown,
	/** The goods do not fit in the player's bags. */
	NoRoom,
	NothingToCollect,
	TooFrequent,
};

/** What kind of thing is for sale, worked out from the item's own data. */
UENUM(BlueprintType)
enum class EDAStallCategory : uint8
{
	/** In a search: everything. Never the category of an item. */
	All,
	Weapons,
	Armour,
	Tools,
	Food,
	/** Bandages, poultices and anything else used from the bags. */
	Remedies,
	Materials,
	Other,
};

UENUM(BlueprintType)
enum class EDAStallSort : uint8
{
	Cheapest,
	Dearest,
	Newest,
	EndingSoon,
};

/** Which request a result answers. */
UENUM(BlueprintType)
enum class EDAStallAction : uint8
{
	Browse,
	Post,
	Buy,
	Cancel,
	Collect,
};

/** One town that differs from the defaults. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAStallTownRule
{
	GENERATED_BODY()

	/** The settlement's Region, such as Region_LowerBrant. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town")
	FName Town;

	/** Stalls in this town. 0 = no market here. Below 0 = the default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town", meta = (ClampMin = "-1", ClampMax = "200"))
	int32 Stalls = -1;

	/** Tax on each sale in this town. Below 0 = the default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town", meta = (ClampMin = "-1.0", ClampMax = "100.0", Units = "Percent"))
	float SalesTaxPercent = -1.f;
};

/** Every number and switch the stall rules use. Every default is a proposal. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAStallRules
{
	GENERATED_BODY()

	// Hard limits over the settings, so price x quantity never passes a purse's cap.
	static constexpr int64 HardMaxUnitPrice = 1000000000LL;
	static constexpr int32 HardMaxQuantity = 1000000;

	/** Stalls in a town that has no line of its own in Towns. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stalls", meta = (ClampMin = "0", ClampMax = "200"))
	int32 StallsPerTown = 6;

	/** Players who can share one stall. Stalls x this = how many players can sell in a town at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stalls", meta = (ClampMin = "1", ClampMax = "100"))
	int32 SellersPerStall = 4;

	/** Towns with their own number of stalls or their own tax. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stalls", meta = (TitleProperty = "Town"))
	TArray<FDAStallTownRule> Towns;

	/** Most listings one player can have open at once, counting every town. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Listings", meta = (ClampMin = "1", ClampMax = "200"))
	int32 MaxListingsPerPlayer = 10;

	/**
	 * How long goods stay up, in world hours. At the default 4:1 clock, 168 (a world week) is 42 real hours. What is left
	 * then waits for the seller to collect.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Listings", meta = (ClampMin = "1.0", Units = "Hours"))
	float ListingWorldHours = 168.f;

	/** Most of one item in one listing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Listings", meta = (ClampMin = "1", ClampMax = "1000000"))
	int32 MaxQuantity = 1000;

	/** Highest price for one item, in pence. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Listings", meta = (ClampMin = "1", ClampMax = "1000000000"))
	int64 MaxUnitPrice = 100000000;

	/** On = only things some recipe makes can be sold. Off = anything, raw materials and trophies included. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Listings")
	bool bCraftedGoodsOnly = true;

	/** On = food and the like may be sold. It is taken down once it would have gone off, and what is left has spoiled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Listings")
	bool bAllowPerishables = true;

	/**
	 * Least durability gear must have left to be listed, as a share of its full durability. 0 = anything, broken gear
	 * included. 100 = only gear that is as new. Buyers always see the durability, and gear keeps its wear when sold,
	 * taken down or run out. Listings already up are not affected by a change.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Listings", meta = (ClampMin = "0.0", ClampMax = "100.0", Units = "Percent"))
	float MinConditionPercent = 0.f;

	/** Paid when goods go up, as a share of their full price. Not refunded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees and tax", meta = (ClampMin = "0.0", ClampMax = "100.0", Units = "Percent"))
	float ListingFeePercent = 1.f;

	/** Smallest listing fee, in pence. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees and tax", meta = (ClampMin = "0", ClampMax = "1000000000"))
	int64 MinListingFee = 1;

	/** Taken from the seller's takings on each sale and paid to the town's treasury. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees and tax", meta = (ClampMin = "0.0", ClampMax = "100.0", Units = "Percent"))
	float SalesTaxPercent = 5.f;

	/** On = listing fees go to the town's treasury too. Off = they leave the game, as a coin sink. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fees and tax")
	bool bListingFeesToTreasury = true;

	int32 GetStalls(FName Town) const;
	/** Players who can sell in Town at once. */
	int32 GetSellerRoom(FName Town) const;
	/** In basis points (100 = 1%). */
	int32 GetSalesTaxBasisPoints(FName Town) const;
	int32 GetListingFeeBasisPoints() const { return ToBasisPoints(ListingFeePercent); }

	static int32 ToBasisPoints(float Percent);
	/** The fee for goods worth Value in all. Used by the server and by the screen's quote. */
	static int64 ListingFee(int64 Value, int32 FeeBasisPoints, int64 MinFee);
};

/** Goods up for sale. Held by the server only. The goods themselves are in the listing, not in the seller's bags. */
struct DALIVELIHOODS_API FDAStallListing
{
	int64 ListingId = 0;
	FName Town;
	FDATraderId Seller;
	/** As they were called when they listed it. */
	FString SellerName;
	/** From 0. All of one seller's goods in a town are at the same stall. */
	int32 Stall = 0;
	FName ItemId;
	int32 Quantity = 0;
	/** Durability each has lost, 0 = as new. All goods in a listing are equally worn. */
	int32 Wear = 0;
	/** The maker's mark and quality of the one crafted copy for sale (Quantity is 1 then). Unset for plain goods. */
	FDAItemProvenance Mark;
	/** In pence. */
	int64 UnitPrice = 0;
	/** World hours left. Counts down only while the server runs, so nobody's goods run out while it is off. */
	double HoursLeft = 0.0;
	/** What is left at the end has gone off. */
	bool bSpoilsAtEnd = false;

	/** Mark as a list of one, or an empty list. */
	TConstArrayView<FDAItemProvenance> GetMarks() const { return TConstArrayView<FDAItemProvenance>(&Mark, Mark.IsSet() ? 1 : 0); }
};

/** A search. Every field narrows it. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAStallQuery
{
	GENERATED_BODY()

	/** None = every town. */
	UPROPERTY(BlueprintReadWrite, Category = "Stalls")
	FName Town;

	UPROPERTY(BlueprintReadWrite, Category = "Stalls")
	EDAStallCategory Category = EDAStallCategory::All;

	/** Only things made with this skill, such as Skill_Smithing. None = any. */
	UPROPERTY(BlueprintReadWrite, Category = "Stalls")
	FName SkillId;

	UPROPERTY(BlueprintReadWrite, Category = "Stalls")
	EDAStallSort Sort = EDAStallSort::Cheapest;

	/** Rows to skip. */
	UPROPERTY(BlueprintReadWrite, Category = "Stalls")
	int32 Offset = 0;
};

/** One listing as players see it. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAStallRow
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int64 ListingId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	FName Town;

	/** From 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int32 Stall = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	FString SellerName;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	FName ItemId;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int32 Quantity = 0;

	/** Durability each has lost, 0 = as new. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int32 Wear = 0;

	/** Who made it, where and how well, for a crafted copy. Its history is left out to keep pages small; the item keeps it. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	FDAItemProvenance Mark;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int64 UnitPrice = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	float HoursLeft = 0.f;

	/** The player looking is the seller. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	bool bMine = false;
};

/** One page of a search. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAStallPage
{
	GENERATED_BODY()

	/** The search this answers, with Offset as the server used it. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	FDAStallQuery Query;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	TArray<FDAStallRow> Rows;

	/** Listings that match, on every page. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int32 Total = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int32 PageSize = 0;

	/** Towns with anything for sale, by ID, for the town filter. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	TArray<FName> Towns;
};

/** The player's own side of the market, and the terms where they stand. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAStallOwnerView
{
	GENERATED_BODY()

	/** The town the player is trading in. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	FName Town;

	/** Their listings in every town, oldest first. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	TArray<FDAStallRow> Listings;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int32 MaxListings = 0;

	/** Takings and unsold goods waiting in this town. Counts only: marks stay on the server until the goods are collected. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	FDAMarketClaims Waiting;

	/** Other towns holding something of theirs. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	TArray<FName> WaitingElsewhere;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int32 ListingFeeBasisPoints = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int64 MinListingFee = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int32 SalesTaxBasisPoints = 0;

	/** How long a new listing stays up. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	float ListingWorldHours = 0.f;

	/** Players selling here now, and how many can. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int32 Sellers = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int32 SellerRoom = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	bool bCraftedGoodsOnly = true;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	float MinConditionPercent = 0.f;
};

/** The answer to one request. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAStallReceipt
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	EDAStallAction Action = EDAStallAction::Browse;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	EDAStallResult Result = EDAStallResult::Ok;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	FName ItemId;

	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int32 Quantity = 0;

	/** Post: the fee paid. Buy: the price paid. Collect: coin received. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	int64 Coins = 0;

	/** Collect: something did not fit and still waits. */
	UPROPERTY(BlueprintReadOnly, Category = "Stalls")
	bool bSomethingLeft = false;
};
