// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Items/DAItemTypes.h"
#include "DAPublicWorksTypes.generated.h"

/**
 * Public works: bridges, fords, watermills, wells and salt trenches that belong to nobody and that anyone can mend.
 * See Docs/TDD/17-Public-Works.md. Everything here is plain data; the rules live in FDAPublicWorks.
 */

/** What kind of work a site is. Picks the starting bill and tuning (FDAPublicWorkDefinitionData::MakePreset) and its effect. */
UENUM(BlueprintType)
enum class EDAPublicWorkKind : uint8
{
	/** Stone or timber bridge. Broken = the crossing is closed (the site's blocker comes on). */
	Bridge,
	/** Paved ford with stepping stones. Same effect as a bridge; cheaper, washes out more often. */
	Ford,
	/** Watermill. Working = the region's households get more bread from their grain, so bread is cheaper there. */
	Watermill,
	/** Village well. Broken = the region's water is fouled and its villagers feel unsafe. */
	Well,
	/** Roadside salt trench. Working = the Rootrot is held back in the region. */
	SaltTrench,
	/** Anything else designers place; no built-in effect beyond its data (price effects, conversion). */
	Other,
};

/**
 * Where a work stands. Effects run while Working (full strength) or Damaged (part strength); Broken and Repairing do nothing.
 * A broken work only comes back by finishing a repair: contributions never lift it part of the way.
 */
UENUM(BlueprintType)
enum class EDAPublicWorkCondition : uint8
{
	/** Below the broken line and nobody has started on it. */
	Broken,
	/** Below the broken line, with materials or coin pledged toward the repair. */
	Repairing,
	/** Standing but worn or hurt. Still works, weaker. Topping it up restores it. */
	Damaged,
	Working,
};

/** Why a work lost integrity. */
UENUM(BlueprintType)
enum class EDAPublicWorkDamageCause : uint8
{
	None,
	/** Everyday wear, faster in winter. */
	Wear,
	Flood,
	/** Bandits, the Rootrot or anyone else hitting it outside a siege. */
	Raid,
	/** The territory it stands in fell to a siege. */
	Siege,
	Admin,
	/** A player broke it on purpose outside a siege (see FDAPublicWorksSabotage). */
	Sabotage,
};

/** What a public works request came to. Everything but Ok changed nothing. */
UENUM(BlueprintType)
enum class EDAPublicWorksResult : uint8
{
	Ok,
	Disabled,
	UnknownWork,
	/** The work needs nothing right now (no repair open, or this round is already covered). */
	NothingNeeded,
	/** The item is not on this work's repair bill, or that line is already covered. */
	NotNeeded,
	InvalidCount,
	MissingItems,
	CannotAfford,
	OutOfRange,
	/** Saving is on and this player's coin and bags are not saved yet, so a contribution could be lost or doubled. */
	NotSaved,
	TooFrequent,
	ServerError,
};

DALIVELIHOODS_API const TCHAR* LexToString(EDAPublicWorkCondition Condition);
DALIVELIHOODS_API const TCHAR* LexToString(EDAPublicWorksResult Result);

/** A price change in the work's region while it stands. 0.85 = 15% cheaper at full strength. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkPriceEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0.25", ClampMax = "4.0"))
	float MultiplierWhenWorking = 1.f;
};

/**
 * Goods the work turns into other goods for the region's households once a world day (a mill grinding grain so the
 * same grain bakes more bread). Runs on NPC inventories through the item catalog, like a recipe. InputItem None = off.
 */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkConversion
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversion")
	FName InputItem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversion", meta = (ClampMin = "1"))
	int32 InputCount = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversion")
	FName OutputItem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversion", meta = (ClampMin = "1"))
	int32 OutputCount = 3;

	/** Most batches per world day for the whole region at full strength. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversion", meta = (ClampMin = "0"))
	int32 MaxBatchesPerWorldDay = 10;

	/** A household keeps at least this much of the input (seed corn, hen feed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversion", meta = (ClampMin = "0"))
	int32 KeepInputReserve = 6;

	bool IsEnabled() const { return !InputItem.IsNone() && !OutputItem.IsNone() && InputCount > 0 && OutputCount > 0 && MaxBatchesPerWorldDay > 0; }
};

/** One public work as designers set it. Lives on the placed ADAPublicWorkSite (or a UDAPublicWorkDefinition asset). */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkDefinitionData
{
	GENERATED_BODY()

	/** Stable ID for saves and logs ("Coldford_Bridge"). Unique per world; changing it orphans the saved state. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Work")
	FName WorkId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Work")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Work")
	EDAPublicWorkKind Kind = EDAPublicWorkKind::Bridge;

	/** The NPC region it serves (same names as FDANpcRecord::HomeRegion). Village funding and region effects key off this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Work")
	FName RegionId;

	/** Territory it stands in, if any. When a siege takes that territory the work is damaged. None = no siege damage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Work")
	FName TerritoryId;

	/** Integrity (0-100) the first time the world sees it. Most frontier works start ruined (0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Work", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float StartingIntegrity = 0.f;

	// ---- Repair ----

	/** Materials for a full repair from nothing. A round asks for the share that is missing (rounded up, at least 1 each). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair")
	TArray<FDAItemAmount> RepairBill;

	/** Coin for a full repair from nothing (wages, lime, carting). Scaled the same way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair", meta = (ClampMin = "0"))
	int64 RepairCoins = 0;

	/** Villagers of RegionId put their own spare coin and goods toward an open repair each world day. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair")
	bool bVillageFunds = true;

	// ---- Wear and floods ----

	/** Integrity lost per world day, before the season's scale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wear", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float DecayPercentPerWorldDay = 0.5f;

	/** Chance per world day of a flood in spring with clear skies; scaled by season and weather. 0 = never floods. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wear", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FloodChancePerWorldDay = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wear", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float FloodDamagePercent = 35.f;

	// ---- Effects (on top of the kind's own) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	TArray<FDAPublicWorkPriceEffect> PriceEffects;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	FDAPublicWorkConversion Conversion;

	/** True when there is something to repair it with. */
	bool HasRepairBill() const { return RepairCoins > 0 || RepairBill.Num() > 0; }

	bool Validate(FString& OutError) const;

	/** A starting bill and tuning for Kind (placeholder numbers until playtests), with WorkId and RegionId set. */
	static FDAPublicWorkDefinitionData MakePreset(EDAPublicWorkKind Kind, FName InWorkId, FName InRegionId);

	/** Fills the bill, wear and effects from the kind's preset when RepairBill is empty and RepairCoins is 0. */
	void FillFromPresetIfEmpty();
};

/** A public work definition designers can share between sites (copy it onto many wells, say). */
UCLASS(BlueprintType, Const)
class DALIVELIHOODS_API UDAPublicWorkDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	/** WorkId and RegionId here are ignored; each site sets its own. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Work", meta = (ShowOnlyInnerProperties))
	FDAPublicWorkDefinitionData Definition;
};

/** Every public works number that is not per site. Placeholder numbers until playtests. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorksRules
{
	GENERATED_BODY()

	FDAPublicWorksRules();

	/** Below this integrity a work is broken and does nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition", meta = (ClampMin = "1.0", ClampMax = "99.0"))
	float BrokenBelowPercent = 25.f;

	/** Below this (and at or above broken) a work is damaged: still works, at DamagedEffectScale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition", meta = (ClampMin = "1.0", ClampMax = "100.0"))
	float DamagedBelowPercent = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DamagedEffectScale = 0.5f;

	/** A repair round opens once at least this much integrity is missing, so a work is not nagging after every day of wear. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition", meta = (ClampMin = "1.0", ClampMax = "100.0"))
	float MinRepairPercent = 10.f;

	/** Wear scale per season: spring, summer, autumn, winter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seasons")
	TArray<float> SeasonDecayScale;

	/** Flood chance scale per season: spring (snowmelt), summer, autumn, winter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seasons")
	TArray<float> SeasonFloodScale;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seasons", meta = (ClampMin = "0.0"))
	float RainFloodScale = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seasons", meta = (ClampMin = "0.0"))
	float StormFloodScale = 3.f;

	/** Integrity lost by every work in a territory when attackers win a siege there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float SiegeDamagePercent = 40.f;

	/** Most coin the villagers of a region put toward one open repair per world day. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Villages", meta = (ClampMin = "0"))
	int64 VillageCoinPerWorldDay = 25;

	/** Most item units the villagers put toward one open repair per world day. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Villages", meta = (ClampMin = "0"))
	int32 VillageItemsPerWorldDay = 4;

	/** A villager never gives coin that would leave them below this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Villages", meta = (ClampMin = "0"))
	int64 VillageCoinReserve = 50;

	/** Safety need lost per world day by every living villager of a region whose water is fouled. 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Villages", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FouledWellSafetyPerWorldDay = 0.05f;

	/** Names kept on a work's honour board, and guilds on its guild board. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Honours", meta = (ClampMin = "1", ClampMax = "64"))
	int32 MaxContributors = 16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Honours", meta = (ClampMin = "1", ClampMax = "64"))
	int32 MaxGuildCredits = 8;

	/** Longest gap one pass catches up, in world days (a server down for a week does not run a year of floods). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catch-up", meta = (ClampMin = "1", ClampMax = "365"))
	int32 MaxCatchUpWorldDays = 30;

	/** Index by EDASeason (0 spring .. 3 winter); missing entries count as 1. */
	float DecayScaleFor(int32 SeasonIndex) const;
	float FloodScaleFor(int32 SeasonIndex) const;

	bool Validate(FString& OutError) const;
};

/** One line of an open repair: how much of an item this round asks for and how much has been given. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkLine
{
	GENERATED_BODY()

	FDAPublicWorkLine() = default;
	FDAPublicWorkLine(FName InItemId, int32 InNeeded, int32 InPledged = 0) : ItemId(InItemId), Needed(InNeeded), Pledged(InPledged) {}

	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	FName ItemId;

	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	int32 Needed = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Repair")
	int32 Pledged = 0;

	int32 Remaining() const { return FMath::Max(0, Needed - Pledged); }
	bool operator==(const FDAPublicWorkLine& Other) const { return ItemId == Other.ItemId && Needed == Other.Needed && Pledged == Other.Pledged; }
};

/** A name on a work's honour board: a player, a guild, or a village. Points are shares of a full repair (100 = one whole repair). */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkCredit
{
	GENERATED_BODY()

	/** Player key, "guild:<tag>" or "village:<region>". Never shown. */
	UPROPERTY()
	FString Key;

	UPROPERTY(BlueprintReadOnly, Category = "Honours")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Honours")
	double Points = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Honours")
	int64 Coins = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Honours")
	int64 Units = 0;

	bool operator==(const FDAPublicWorkCredit& Other) const
	{
		return Key == Other.Key && Name == Other.Name && Points == Other.Points && Coins == Other.Coins && Units == Other.Units;
	}
};

/** Who is giving. Built by the server from the connection, never from client data. */
struct DALIVELIHOODS_API FDAPublicWorkDonor
{
	FString Key;
	FString Name;
	/** Empty when not in a guild. */
	FString GuildTag;
};

/** The saved and live state of one work. Only FDAPublicWorks changes it. */
struct DALIVELIHOODS_API FDAPublicWorkState
{
	FName WorkId;
	float Integrity = 0.f;

	/** A repair round is open: Lines and CoinsNeeded say what it asks for. */
	bool bRoundOpen = false;
	TArray<FDAPublicWorkLine> Lines;
	int64 CoinsNeeded = 0;
	int64 CoinsPledged = 0;

	/** Last world day (floor of world hours / 24) wear and floods were rolled for. -1 = not yet. */
	int64 LastRolledDay = -1;

	int32 TimesRestored = 0;
	/** Everything ever used up by finished repairs: what left the economy here. */
	int64 LifetimeCoinSunk = 0;
	int64 LifetimeUnitsSunk = 0;
	/** Everything ever carried off from open rounds by thieves. */
	int64 LifetimeCoinTaken = 0;
	int64 LifetimeUnitsTaken = 0;

	EDAPublicWorkDamageCause LastDamageCause = EDAPublicWorkDamageCause::None;
	double LastDamageWorldHours = 0.0;

	/** Highest points first, at most FDAPublicWorksRules::MaxContributors / MaxGuildCredits. */
	TArray<FDAPublicWorkCredit> Contributors;
	TArray<FDAPublicWorkCredit> GuildCredits;

	bool HasPledges() const;
	int64 PledgedUnits() const;
};

/** What a work looks like to every client: replicated on its site actor for signs, the repair board and visuals. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Work")
	EDAPublicWorkCondition Condition = EDAPublicWorkCondition::Broken;

	/** 0-100, rounded down. */
	UPROPERTY(BlueprintReadOnly, Category = "Work")
	uint8 IntegrityPercent = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Work")
	bool bRoundOpen = false;

	UPROPERTY(BlueprintReadOnly, Category = "Work")
	TArray<FDAPublicWorkLine> Lines;

	UPROPERTY(BlueprintReadOnly, Category = "Work")
	int64 CoinsNeeded = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Work")
	int64 CoinsPledged = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Work")
	int32 TimesRestored = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Work")
	EDAPublicWorkDamageCause LastDamageCause = EDAPublicWorkDamageCause::None;

	/** The top few names, for the sign by the work. */
	UPROPERTY(BlueprintReadOnly, Category = "Work")
	TArray<FString> TopContributors;

	UPROPERTY(BlueprintReadOnly, Category = "Work")
	TArray<FString> TopGuilds;

	/** Sabotage: jammed (out of action for a while) and poisoned (a fouled well). Hidden weakening never shows. */
	UPROPERTY(BlueprintReadOnly, Category = "Work")
	bool bJammed = false;

	UPROPERTY(BlueprintReadOnly, Category = "Work")
	bool bPoisoned = false;
};

/** Something that happened to a work, for logs, UI and later systems (village tells, rumours). */
enum class EDAPublicWorkEventType : uint8
{
	ConditionChanged,
	Damaged,
	RoundOpened,
	Contributed,
	Restored,
	Converted,
	/** Goods or coin pledged to an open round were carried off (sabotage). Count is how many; ItemId None = coin. */
	Plundered,
};

struct DALIVELIHOODS_API FDAPublicWorkEvent
{
	EDAPublicWorkEventType Type = EDAPublicWorkEventType::ConditionChanged;
	FName WorkId;
	EDAPublicWorkCondition OldCondition = EDAPublicWorkCondition::Broken;
	EDAPublicWorkCondition NewCondition = EDAPublicWorkCondition::Broken;
	EDAPublicWorkDamageCause Cause = EDAPublicWorkDamageCause::None;
	/** Integrity lost, for Damaged. */
	float Amount = 0.f;
	/** Donor key for Contributed. */
	FString Who;
	FName ItemId;
	/** Units (or coin when ItemId is None) for Contributed; batches for Converted. */
	int64 Count = 0;
};

/** Coin and goods that entered public works, and where they are now. In == still pledged + sunk + taken, always. */
struct DALIVELIHOODS_API FDAPublicWorksTotals
{
	int64 CoinIn = 0;
	int64 UnitsIn = 0;
	int64 CoinFromVillages = 0;
	int64 UnitsFromVillages = 0;
	int64 CoinSunk = 0;
	int64 UnitsSunk = 0;
	/** Carried off by thieves (they left public works for a player's bags). */
	int64 CoinTaken = 0;
	int64 UnitsTaken = 0;
};
