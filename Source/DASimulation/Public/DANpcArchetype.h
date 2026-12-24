// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DANpcTypes.h"
#include "Items/DAItemTypes.h"
#include "DANpcArchetype.generated.h"

class UAnimInstance;
class UGameplayEffect;
class USkeletalMesh;

/** How one need behaves for an archetype. All rates are per simulation hour. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANeedRule
{
	GENERATED_BODY()

	FDANeedRule() = default;
	FDANeedRule(float InDecayPerSimHour, float InStartValue, float InActBelow)
		: DecayPerSimHour(InDecayPerSimHour), StartValue(InStartValue), ActBelow(InActBelow)
	{
	}

	/** How much the need drops each sim hour (0..1 scale). 1/24 empties it in one sim day. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Need", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float DecayPerSimHour = 1.f / 24.f;

	/** Level a new NPC starts at. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Need", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StartValue = 1.f;

	/** Below this the NPC acts on the need (eats, goes home to rest). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Need", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ActBelow = 0.4f;
};

/** An item this archetype eats or uses to restore a need. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcConsumable
{
	GENERATED_BODY()

	/** Shared item definition, by ID. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable", meta = (AllowedTypes = "DAItem"))
	FPrimaryAssetId Item;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable")
	EDANeed Need = EDANeed::Hunger;

	/** How much one item restores (0..1 scale). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Restore = 0.5f;

	FName GetItemId() const { return Item.PrimaryAssetName; }
};

/**
 * One item an NPC trades on the regional market. The NPC holds max(KeepStock, BuyUpTo) for itself and sells
 * anything above that; it buys up to BuyUpTo. BasePrice is the price it falls back on when the book is empty, and anchors how far it will go:
 * it never sells below BasePrice x MinSellPercent or buys above BasePrice x MaxBuyPercent, so one thin book can't
 * send it broke or make it give goods away.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcTradeGood
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade", meta = (AllowedTypes = "DAItem"))
	FPrimaryAssetId Item;

	/** Units the NPC holds back for itself (food it will eat, inputs it will craft with). 0 = sell everything. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade", meta = (ClampMin = "0", UIMin = "0"))
	int32 KeepStock = 0;

	/** Stock the NPC tries to hold by buying. 0 = never buys this item. Must be 0 or above KeepStock. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade", meta = (ClampMin = "0", UIMin = "0"))
	int32 BuyUpTo = 0;

	/** Price in coin when nobody has set one. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade", meta = (ClampMin = "1", UIMin = "1"))
	int64 BasePrice = 10;

	/** Never sells below this share of BasePrice. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade", meta = (ClampMin = "1", ClampMax = "1000", Units = "Percent"))
	int32 MinSellPercent = 60;

	/** Never buys above this share of BasePrice. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade", meta = (ClampMin = "1", ClampMax = "1000", Units = "Percent"))
	int32 MaxBuyPercent = 150;

	FName GetItemId() const { return Item.PrimaryAssetName; }
};

/** What an item is worth to an archetype that trades for its needs, before the market says otherwise. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcPriceHint
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade", meta = (AllowedTypes = "DAItem"))
	FPrimaryAssetId Item;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade", meta = (ClampMin = "1", UIMin = "1"))
	int64 BasePrice = 10;

	FName GetItemId() const { return Item.PrimaryAssetName; }
};

/** How an archetype takes part in the regional markets. Off unless bTrades is set. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcTradePolicy
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade")
	bool bTrades = false;

	/**
	 * Coin a new NPC starts with. This is new money (a one-time faucet), so keep it small; after that NPCs only
	 * move coin that already exists.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade", meta = (ClampMin = "0", UIMin = "0"))
	int64 StartingCoins = 0;

	/** Coin the NPC never spends on buying, so it can still pay listing fees. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade", meta = (ClampMin = "0", UIMin = "0"))
	int64 CoinReserve = 0;

	/** Sim hours between market visits. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade", meta = (ClampMin = "0.1", UIMin = "0.1", Units = "Hours"))
	float TradeIntervalSimHours = 1.f;

	/** Most units in one order. Keeps one NPC from flooding a book. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxUnitsPerOrder = 20;

	/** Fixed trading rules per item. An item listed here is traded only by its entry, even with bTradeForNeeds on. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade")
	TArray<FDANpcTradeGood> Goods;

	// ---- Trading for needs (FDANpcTrader::BuildNeedGoods) ----

	/**
	 * Also trade for the NPC's own life, with no list to keep up: buy the food it eats and the inputs its work
	 * recipes use when it runs short, and sell whatever else it holds (crafted goods, harvests, loot) beyond what it
	 * keeps. Items in Goods keep their fixed entry.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade|Needs")
	bool bTradeForNeeds = false;

	/** Food to keep on hand, in sim hours of the need it restores. 24 = a day's eating. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade|Needs", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "Hours"))
	float FoodStockSimHours = 24.f;

	/** Inputs to keep for this many crafts of each work recipe. Inputs it makes itself are kept but never bought. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade|Needs", meta = (ClampMin = "0", UIMin = "0"))
	int32 CraftsToStock = 2;

	/** Units of every other item held back from sale (the archetype's StartingItems are always kept as its kit). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade|Needs", meta = (ClampMin = "0", UIMin = "0"))
	int32 KeepOtherItems = 0;

	/** What an item is worth to this NPC when PriceHints don't name it and no trade has set a price. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade|Needs", meta = (ClampMin = "1", UIMin = "1"))
	int64 DefaultBasePrice = 10;

	/** Base prices by item for trading for needs. Recent trades move the NPC's price inside the history band around these. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade|Needs")
	TArray<FDANpcPriceHint> PriceHints;

	/** Recent trades are believed only down to this share of the base price, so dumping can't make NPCs give goods away. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade|Needs", meta = (ClampMin = "1", ClampMax = "1000", Units = "Percent"))
	int32 HistoryMinPercent = 50;

	/** Recent trades are believed only up to this share of the base price, so a few dear trades can't make NPCs overpay. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade|Needs", meta = (ClampMin = "1", ClampMax = "1000", Units = "Percent"))
	int32 HistoryMaxPercent = 200;

	/** Lowest sell price for anything it crafts, as a share of what the inputs cost at today's prices. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade|Needs", meta = (ClampMin = "1", ClampMax = "1000", Units = "Percent"))
	int32 CraftProfitPercent = 120;

	/** Highest food price, as a share of its price, when the NPC is hungry and has nothing to eat. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade|Needs", meta = (ClampMin = "1", ClampMax = "1000", Units = "Percent"))
	int32 HungryBuyPercent = 250;

	/**
	 * Most units of one food it eats that it keeps listed for sale when trading for needs. The rest stays in its pack for
	 * hungry neighbours (FDANpcSharing). 0 = no cap. The code presets use 3.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade|Needs", meta = (ClampMin = "0", UIMin = "0"))
	int32 MaxFoodListed = 0;

	/** Most coin one visit may put into buy orders. 0 = no cap beyond CoinReserve. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trade|Needs", meta = (ClampMin = "0", UIMin = "0"))
	int64 MaxCoinsPerVisit = 0;

	/** The base price for ItemId: its hint, or DefaultBasePrice. */
	int64 GetBasePrice(FName ItemId) const;
};

/**
 * How an NPC keeps a shop: players walk up and buy straight from the NPC's own stock, or sell to them out of the NPC's
 * own purse. Nothing is minted and nothing appears from nowhere: a shop can only sell what the NPC holds above the
 * stock it keeps for itself (the same line its market trading draws), and only buy what it wants with coin it has.
 * Prices start from each trade good's BasePrice (or the regional market's last price, held inside the good's band)
 * and move with the NPC's own stock, so a run on a shop makes it dearer and a glut makes it pay less.
 * Data only; the rules are FDAShopLogic in DALivelihoods.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcShopPolicy
{
	GENERATED_BODY()

	/** Players can trade with NPCs of this kind face to face. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	bool bKeepsShop = false;

	/** What the NPC asks per unit, as a share of the reference price, when it has plenty to sell. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "100", ClampMax = "1000", Units = "Percent"))
	int32 MarkupPercent = 125;

	/** The asking price climbs to this share of the marked-up price on the last unit they will part with. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "100", ClampMax = "1000", Units = "Percent"))
	int32 ScarcityPercent = 175;

	/** Units for sale at which the price no longer drops. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "1", UIMax = "100"))
	int32 PlentifulUnits = 10;

	/** The NPC buys from players (what it wants for itself or its work). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	bool bBuysFromPlayers = true;

	/** What the NPC pays per unit, as a share of the reference price, when it has none. Always below MarkupPercent. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "1", ClampMax = "100", Units = "Percent"))
	int32 BuyPercent = 70;

	/** ... falling to this share of that on the last unit it still wants. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "1", ClampMax = "100", Units = "Percent"))
	int32 GlutPercent = 50;

	/** World hour the shop opens (0..24). Equal to CloseHour means always open. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0.0", ClampMax = "24.0", Units = "Hours"))
	float OpenHour = 6.f;

	/** World hour the shop shuts. Below OpenHour means it is open past midnight. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0.0", ClampMax = "24.0", Units = "Hours"))
	float CloseHour = 21.f;

	/** Off this share for a customer the NPC remembers helping them or theirs. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0", ClampMax = "50", Units = "Percent"))
	int32 FriendDiscountPercent = 10;
};

/**
 * The rules for a kind of NPC: a baker, a miner, a guard. Records point at an archetype by ID, so a balance
 * change here applies to every NPC of that kind on the next step. Tuning lives here; logic lives in C++.
 */
UCLASS(BlueprintType, Const)
class DASIMULATION_API UDANpcArchetype : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Primary asset type registered in DefaultGame.ini. */
	static const FPrimaryAssetType ArchetypeAssetType;

	UDANpcArchetype();

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UFUNCTION(BlueprintPure, Category = "NPC")
	FName GetArchetypeId() const { return GetFName(); }

	const FDANeedRule& GetNeedRule(EDANeed Need) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Display")
	FText DisplayName;

	/** Culture and allegiance of NPCs of this kind, matching a naming profile's Faction (e.g. "Faction_Wyrdkin"). None = generic names. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Identity")
	FName FactionId;

	/** What they do, lower case, as it reads in a title: "tanner", "gate warden". Empty = no role in the title. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Identity")
	FText RoleTitle;

	/**
	 * How closely NPCs of this kind watch the people around them, -1 (dreamy field hand) to 1 (soldier on watch).
	 * Pickpockets face it, and a watchful bystander makes every lift nearby harder.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Identity", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float Vigilance = 0.f;

	// ---- Needs ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Needs")
	FDANeedRule Hunger;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Needs")
	FDANeedRule Rest;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Needs")
	FDANeedRule Safety;

	/** Rest recovered per sim hour while resting at home. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Needs", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float RestRecoveryPerSimHour = 1.f / 8.f;

	/** Safety recovered per sim hour while resting at home. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Needs", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float SafetyRecoveryPerSimHour = 0.25f;

	/** Resting stops once Rest and Safety are both at or above this. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Needs", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RestUntil = 0.95f;

	/**
	 * Sim hours Hunger can sit at 0 before the NPC starves to death, permanently. 0 = never starves.
	 * Off by default so a missing food chain doesn't empty a town; turn it on per archetype when the economy can feed them.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Needs", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "Hours"))
	float StarvationDeathSimHours = 0.f;

	/** Items this archetype eats or uses, in order of preference. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Needs")
	TArray<FDANpcConsumable> Consumables;

	// ---- Work ----

	/** Shared recipes this archetype works on when its needs are met, in order of preference. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Work", meta = (AllowedTypes = "DARecipe"))
	TArray<FPrimaryAssetId> WorkRecipes;

	/**
	 * Skips a work recipe while the NPC holds this many of each of its outputs unsold, so a smith with a rack of
	 * pickaxes nobody has bought forges no more and keeps its purse instead of spending it all on ore. Selling some (to a
	 * player at the shop, or a field hand whose tool wore out) starts the work again. 0 = no limit.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Work", meta = (ClampMin = "0", UIMin = "0"))
	int32 StopWorkAtHeld = 0;

	/**
	 * Multiplies a recipe's CraftSeconds. 1 = the NPC crafts at a player's real-time pace
	 * (the simulation converts the time into sim seconds with its time ratio).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Work", meta = (ClampMin = "0.01", UIMin = "0.01"))
	float WorkTimeMultiplier = 1.f;

	/**
	 * With nothing it can craft (no recipes, or no materials), the NPC still works its trade during the shift hours: it
	 * goes to its work spot and works there in blocks of ShiftBlockSimHours. Produces nothing; it is what labourers,
	 * guards and crafters waiting on materials do with their day. Crafting always comes first.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Work")
	bool bWorksShifts = true;

	/** World-clock hour the shift starts. A start later than the end makes a night shift (e.g. 20 to 6). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Work", meta = (EditCondition = "bWorksShifts", ClampMin = "0.0", ClampMax = "24.0", Units = "Hours"))
	float ShiftStartHour = 7.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Work", meta = (EditCondition = "bWorksShifts", ClampMin = "0.0", ClampMax = "24.0", Units = "Hours"))
	float ShiftEndHour = 18.f;

	/** Length of one stretch of shift work before the NPC looks again at its needs and recipes (eats, rests, crafts). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Work", meta = (EditCondition = "bWorksShifts", ClampMin = "0.1", UIMax = "8.0", Units = "Hours"))
	float ShiftBlockSimHours = 2.f;

	/**
	 * A routine from Project Settings > DarkAge NPCs for every NPC of this kind. None = the preset for their faction and
	 * trade. While a routine is followed, the shift hours above are hours on its sun-hour grid.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Routine")
	FName RoutineId;

	/** True if a world-clock hour (0..24) falls in this archetype's shift. */
	bool IsShiftHour(float Hour) const;

	// ---- Inventory ----

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Inventory", meta = (ClampMin = "1", UIMin = "1"))
	int32 InventorySlots = 12;

	/** 0 = no weight limit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Inventory", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MaxWeight = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Inventory")
	TArray<FDAItemAmount> StartingItems;

	// ---- Trade ----

	/** How this NPC buys and sells on the regional markets. Does nothing unless bTrades and the server setting are on. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Trade")
	FDANpcTradePolicy TradePolicy;

	/** Whether and how players can buy from and sell to this NPC face to face. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Shop")
	FDANpcShopPolicy Shop;

	/** Visual: skeletal mesh for actors representing NPCs of this archetype. Leave empty to use default. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Visuals")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** Visual: animation Blueprint for actors representing NPCs of this archetype. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Visuals")
	TSoftClassPtr<UAnimInstance> AnimClass;

	/** Effect applied on spawn to set starting attributes on the actor's ASC. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC|Visuals")
	TSubclassOf<UGameplayEffect> DefaultAttributesEffect;
};

/**
 * Read-only lookup from archetype IDs to archetypes, so the simulation core works the same in game
 * (UDANpcSimulationSubsystem) and in tests (transient archetypes).
 */
class DASIMULATION_API FDANpcArchetypeSource
{
public:
	virtual ~FDANpcArchetypeSource() = default;
	virtual const UDANpcArchetype* FindArchetype(FName ArchetypeId) const = 0;
};
