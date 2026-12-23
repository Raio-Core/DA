// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureParts.h"
#include "DAStructureTypes.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DABuildTypes.generated.h"

class AActor;

/** What came of a player's building request. Everything but Ok changed nothing. Sent to clients: add new ones at the end. */
UENUM(BlueprintType)
enum class EDABuildResult : uint8
{
	Ok,
	/** Switched off in Project Settings, or this kind of plot or piece is not offered. */
	Disabled,
	TooFrequent,
	NotAlive,
	/** The world save or the player's own is not loaded yet. */
	NotReady,
	/** This player is not saved (no online ID), so neither would their building be. */
	NotSaved,
	NotYours,
	TooFar,

	// Staking a plot.
	TooManyPlots,
	CannotAfford,
	/** Another structure's plot, a road, a field or a keep-clear marker. */
	NotClear,
	/** Too near a settlement, shrine, resource and so on. */
	TooClose,
	WrongZone,
	GuildLand,
	/** No ground found there. */
	NoGround,
	TooSteep,
	TooWet,

	// Pieces.
	BadPiece,
	OutsidePlot,
	Taken,
	NoSupport,
	HoldsOthers,
	NoSuchPiece,
	/** Something or someone stands there. */
	InTheWay,
	/** The ground comes up through it. */
	GroundTooHigh,
	/** The ground drops away under it; a foundation is needed. */
	GroundTooLow,
	NotEnoughMaterials,
	NoRoomInBags,
	PieceLimit,
	/** Boarded up or ruined for unpaid upkeep. */
	Abandoned,

	// The plot.
	NothingToPay,
	/** Only an empty or ruined plot can be given up. */
	NotEmpty,
	/** The building record refused, for a reason that players cannot do anything about. */
	Refused,

	// Guild Keeps.
	NoGuild,
	RankTooLow,
	/** A Keep must stand wholly inside one region that guilds can claim. */
	NotGuildLand,
	/** Another guild holds this region. */
	OthersRegion,
	/** One Keep to a region. */
	HasKeep,
	/** The guild holds the region with this Keep, so it may not shrink below the lowest tier. */
	KeepNeeded,
	UnderSiege,
	NothingToRepair,
	/** This player repaired a moment ago. */
	RepairTooSoon,

	Count UMETA(Hidden),
};

/** One kind of plot players may stake. */
USTRUCT()
struct DABUILDING_API FDAPlotKind
{
	GENERATED_BODY()

	/** Also the structure's Purpose, which its piece limit goes by. Saved: do not rename. */
	UPROPERTY(EditAnywhere, Category = "Plot")
	FName Purpose = TEXT("Homestead");

	UPROPERTY(EditAnywhere, Category = "Plot")
	FText DisplayName;

	/** Half depth and half width, cm. 1600 = 32 x 32 m. */
	UPROPERTY(EditAnywhere, Category = "Plot")
	FVector2D HalfExtent = FVector2D(1600.0, 1600.0);

	/** Counted per guild for Keeps. */
	UPROPERTY(EditAnywhere, Category = "Plot", meta = (ClampMin = "0"))
	int32 MaxPerPlayer = 1;

	/** Paid once when staking, on top of the first week's upkeep. In pence. */
	UPROPERTY(EditAnywhere, Category = "Plot", meta = (ClampMin = "0"))
	int64 ClaimCoins = 0;

	/** In pence. 0 = this kind has no upkeep. Not used for Keeps: a guild pays for its region instead. */
	UPROPERTY(EditAnywhere, Category = "Plot", meta = (ClampMin = "0"))
	int64 WeeklyUpkeep = 25;

	/** Risk zones it may stand in. Empty = anywhere. */
	UPROPERTY(EditAnywhere, Category = "Plot")
	TArray<EDAZoneRiskTier> AllowedZones;

	/** May it stand on land that guilds can claim? */
	UPROPERTY(EditAnywhere, Category = "Plot")
	bool bAllowOnGuildLand = false;

	/**
	 * A guild's Keep: owned and built by the whole guild, inside a region that guilds can claim, and what a siege there breaks.
	 * Needs bAllowOnGuildLand. Rules for it: Project Settings > DarkAge Guilds > Keeps.
	 */
	UPROPERTY(EditAnywhere, Category = "Plot")
	bool bGuildKeep = false;
};

/** A piece that players may place. */
USTRUCT()
struct DABUILDING_API FDAPaletteEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Piece")
	EDAPartKind Kind = EDAPartKind::Foundation;

	UPROPERTY(EditAnywhere, Category = "Piece")
	EDAPartMaterial Material = EDAPartMaterial::Timber;
};

/** Players may not stake a plot near these actors. The class is named by its path, so any module's actors can be listed. */
USTRUCT()
struct DABUILDING_API FDANoBuildNear
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Land")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, Category = "Land")
	TSoftClassPtr<AActor> ActorClass;

	/** If set, only actors with this actor tag. */
	UPROPERTY(EditAnywhere, Category = "Land")
	FName RequiredActorTag;

	/** From the edge of the plot to the actor's origin, cm, measured flat. */
	UPROPERTY(EditAnywhere, Category = "Land", meta = (ClampMin = "0"))
	double Distance = 1000.0;
};

/** Rent for player plots. Counted in real UTC time, like guild territory, so players can plan around it. */
USTRUCT()
struct DABUILDING_API FDAUpkeepRules
{
	GENERATED_BODY()

	/** Off = nobody pays and nothing decays. Plots staked meanwhile start with a paid week when it is switched on. */
	UPROPERTY(EditAnywhere, Category = "Upkeep")
	bool bUpkeep = true;

	/** Real days in one upkeep week. Lower it to test decay. */
	UPROPERTY(EditAnywhere, Category = "Upkeep", meta = (ClampMin = "0.001"))
	double DaysPerWeek = 7.0;

	/** Whole weeks missed before the building is boarded up. An empty plot is taken back at this point. */
	UPROPERTY(EditAnywhere, Category = "Upkeep", meta = (ClampMin = "1"))
	int32 WeeksUntilDerelict = 2;

	/** Weeks missed before it falls in. Until then, paying what is owed brings it back. */
	UPROPERTY(EditAnywhere, Category = "Upkeep", meta = (ClampMin = "1"))
	int32 WeeksUntilRuined = 4;

	/** Weeks missed before the ruin is cleared and the land is free. */
	UPROPERTY(EditAnywhere, Category = "Upkeep", meta = (ClampMin = "1"))
	int32 WeeksUntilCleared = 6;

	/** How far ahead a player may pay. */
	UPROPERTY(EditAnywhere, Category = "Upkeep", meta = (ClampMin = "1"))
	int32 MaxWeeksAhead = 4;

	/** Take what is owed from the owner's purse while they are online and can afford it. */
	UPROPERTY(EditAnywhere, Category = "Upkeep")
	bool bPayAutomatically = true;

	/** Real seconds between checks. */
	UPROPERTY(EditAnywhere, Category = "Upkeep", meta = (ClampMin = "1"))
	float CheckSeconds = 60.f;

	int64 GetWeekSeconds() const;
	/** Weeks to pay to be up to date: 0 while the paid time lasts. */
	int32 GetWeeksOwed(int64 PaidUntil, int64 Now) const;
	/** Weeks one payment covers: what is owed, else one week ahead if that is allowed, else 0. */
	int32 GetWeeksToPay(int64 PaidUntil, int64 Now) const;
	/** Whole weeks that went by unpaid. */
	int32 GetWeeksMissed(int64 PaidUntil, int64 Now) const;
};

/** Everything about players building by hand. */
USTRUCT()
struct DABUILDING_API FDAPlayerBuildRules
{
	GENERATED_BODY()

	/** Off = players cannot stake, build, take down or pay. What stands stays, and upkeep stops counting. */
	UPROPERTY(EditAnywhere, Category = "Player building")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, Category = "Player building")
	TArray<FDAPlotKind> Plots;

	/** Pieces on offer, in the order they are leafed through. */
	UPROPERTY(EditAnywhere, Category = "Player building")
	TArray<FDAPaletteEntry> Palette;

	/** Off = pieces are free and give nothing back. */
	UPROPERTY(EditAnywhere, Category = "Player building")
	bool bUseMaterials = true;

	/** Share of a piece's materials handed back when it is taken down, rounded down per item. */
	UPROPERTY(EditAnywhere, Category = "Player building", meta = (ClampMin = "0", ClampMax = "1"))
	double RefundShare = 0.5;

	/** From the builder to the middle of a piece, cm. */
	UPROPERTY(EditAnywhere, Category = "Player building", meta = (ClampMin = "100"))
	double Reach = 1200.0;

	/** From the builder to the middle of a new plot, cm. */
	UPROPERTY(EditAnywhere, Category = "Player building", meta = (ClampMin = "100"))
	double StakeReach = 3000.0;

	UPROPERTY(EditAnywhere, Category = "Player building", meta = (ClampMin = "0"))
	double SecondsBetweenRequests = 0.15;

	/** Refuse players whose own save is not kept while the world is saved: next session their plot could be a stranger's. */
	UPROPERTY(EditAnywhere, Category = "Player building")
	bool bOnlySavedPlayers = true;

	UPROPERTY(EditAnywhere, Category = "Land")
	TArray<FDANoBuildNear> NoBuildNear;

	/** Most the ground may rise and fall across a plot, cm. */
	UPROPERTY(EditAnywhere, Category = "Land", meta = (ClampMin = "0"))
	double MaxPlotRise = 400.0;

	/** Refuse plots with ground below LowestGround: river beds, flood plain and shore. */
	UPROPERTY(EditAnywhere, Category = "Land")
	bool bRefuseLowGround = true;

	/** World Z, cm. 0 is the sea level of the Sundered Reach, as in survey_land.py. Rivers and lakes higher up are not caught. */
	UPROPERTY(EditAnywhere, Category = "Land", meta = (EditCondition = "bRefuseLowGround"))
	double LowestGround = 0.0;

	/** Ground may stick up this far through a piece on the ground floor, cm. */
	UPROPERTY(EditAnywhere, Category = "Land", meta = (ClampMin = "0"))
	double MaxBuried = 80.0;

	/** Ground may be this far below a ground-floor piece that has no foundation, cm. */
	UPROPERTY(EditAnywhere, Category = "Land", meta = (ClampMin = "0"))
	double MaxGap = 40.0;

	UPROPERTY(EditAnywhere, Category = "Upkeep", meta = (ShowOnlyInnerProperties))
	FDAUpkeepRules Upkeep;

	const FDAPlotKind* FindPlot(FName Purpose) const;
	bool Offers(EDAPartKind Kind, EDAPartMaterial Material) const;
	/** Is there upkeep on this kind of plot at all? */
	bool HasUpkeep(const FDAPlotKind& Kind) const { return Upkeep.bUpkeep && !Kind.bGuildKeep && Kind.WeeklyUpkeep > 0; }

	/** What taking down a piece gives back. */
	void GetRefund(const FDAStructurePart& Part, const FDAPartRules& Parts, TArray<FDAItemAmount>& OutItems) const;

	static EDABuildResult FromProblem(EDAPartProblem Problem);
};

/** What a player is told about a plot of their own, or their guild's Keep. */
USTRUCT(BlueprintType)
struct DABUILDING_API FDAPlotView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Plot")
	FDAStructureId Id;

	UPROPERTY(BlueprintReadOnly, Category = "Plot")
	FName Purpose;

	UPROPERTY(BlueprintReadOnly, Category = "Plot")
	EDAStructureState State = EDAStructureState::Staked;

	UPROPERTY(BlueprintReadOnly, Category = "Plot")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Plot")
	double Yaw = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Plot")
	FVector2D HalfExtent = FVector2D::ZeroVector;

	/** UTC unix seconds. 0 = no upkeep. */
	UPROPERTY(BlueprintReadOnly, Category = "Plot")
	int64 PaidUntil = 0;

	/** At the last check. */
	UPROPERTY(BlueprintReadOnly, Category = "Plot")
	int32 WeeksOwed = 0;

	/** The region this is the guild's Keep of. None for a plot of the player's own. */
	UPROPERTY(BlueprintReadOnly, Category = "Plot")
	FName TerritoryId;

	/** Keeps on unclaimed land: claim the region before this UTC second or it falls in. For a ruin, when it is cleared. 0 = no deadline. */
	UPROPERTY(BlueprintReadOnly, Category = "Plot")
	int64 ClaimBy = 0;

	bool IsKeep() const { return !TerritoryId.IsNone(); }

	FTransform GetTransform() const { return FTransform(FRotator(0.0, Yaw, 0.0), Location); }
};
