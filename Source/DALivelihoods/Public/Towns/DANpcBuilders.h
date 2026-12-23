// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DABuildPlan.h"
#include "DANpcTypes.h"
#include "DAStructureLedger.h"
#include "Towns/DATownTypes.h"
#include "DANpcBuilders.generated.h"

/** What NPCs make the walls of. */
UENUM(BlueprintType)
enum class EDANpcWallChoice : uint8
{
	/** Stone in stony country, timber elsewhere. */
	FromLand,
	Timber,
	Stone,
	/** Stone at the ground, timber above. The same as Stone for a house of one storey. */
	StoneBelow,
};

UENUM(BlueprintType)
enum class EDANpcRoofChoice : uint8
{
	/** Slate in stony country, thatch elsewhere. */
	FromLand,
	Thatch,
	Slate,
};

/** How one faction's people like to build. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAFactionBuildStyle
{
	GENERATED_BODY()

	/** As on the settlement, e.g. Faction_Wyrdkin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	FName FactionId;

	/** Off = this faction's towns put up nothing new. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	bool bBuilds = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	EDANpcWallChoice Walls = EDANpcWallChoice::FromLand;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	EDANpcRoofChoice Roof = EDANpcRoofChoice::FromLand;

	/** Template ID to a number its weight is multiplied by. Not listed = 1, 0 = never built. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Style")
	TMap<FName, float> TemplateWeights;
};

/** How NPCs build: what they know how to put up, who owns it and where the materials come from. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDANpcBuildRules
{
	GENERATED_BODY()

	FDANpcBuildRules();

	/** On = houses go up piece by piece from the templates below. Off = the plain houses towns built before, for nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	bool bBuildFromTemplates = true;

	/** Buildings one town may have under way at once. -1 = as many as it has crews for, 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "-1"))
	int32 MaxBuildsPerTown = 2;

	/** Buildings under way in all towns together. -1 = no limit. Work already begun goes on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "-1"))
	int32 MaxBuildsInWorld = 60;

	/** Regions where NPCs never put up anything new. The starting town stays as its picture shows it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<FName> TownsThatNeverBuild = {TEXT("Region_town_06")};

	/** Most pieces in one NPC building. The limits in DarkAge Building hold as well. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "1"))
	int32 MaxPieces = 150;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (TitleProperty = "Id"))
	TArray<FDABuildTemplate> Templates;

	/** Factions not listed build whatever the land gives, with every template at its own weight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (TitleProperty = "FactionId"))
	TArray<FDAFactionBuildStyle> Factions;

	/** On = a resident claims each new plot, the richest without one first, and heirs inherit it. Off = the town owns them all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Owners")
	bool bResidentsClaimPlots = true;

	/** On = pieces are paid for from the town's store. Off = buildings cost nothing and are paced by days and crews alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Materials")
	bool bUseMaterials = true;

	/** Share of a building's materials that must be in store before a plot is staked for it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Materials", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StoreShareToStart = 0.5f;

	/** On = builders fell timber and quarry stone for the town's store each day. Off = only what something else puts there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Materials")
	bool bBuildersGather = true;

	/** What one builder brings in on a day in good country. The same as a hired labourer's day. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Materials", meta = (ClampMin = "0.0"))
	float LogsPerBuilderDay = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Materials", meta = (ClampMin = "0.0"))
	float StonePerBuilderDay = 5.f;

	/** Share of the land around that must be woodland, or stony, for a full day's haul. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Materials", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float GoodLandShare = 0.4f;

	/** The least a day brings, as a share of a full one: even bare country has a little, carted from further off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Materials", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PoorLandYield = 0.2f;

	/** Builders stop gathering an item when the store holds this many. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Materials", meta = (ClampMin = "0"))
	int32 StoreRoom = 200;

	/** Planks sawn from one log. The saw recipe gives 2. 0 = nobody saws. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Materials", meta = (ClampMin = "0"))
	int32 PlanksPerLog = 2;

	/** Towns at least this stony, and more stony than wooded, count as stony country for walls and roofs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Materials", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StonyLandShare = 0.25f;

	const FDAFactionBuildStyle* FindFaction(FName FactionId) const;
};

/** Who a building is for. No NPC = the town itself. */
struct DALIVELIHOODS_API FDANpcBuildOwner
{
	FDANpcId Npc;
	FName Role;
	int64 Coins = 0;
};

/** A building chosen and drawn up, ready to stake. */
struct DALIVELIHOODS_API FDANpcBuildPlan
{
	FName TemplateId;
	FName Purpose;
	TArray<FDAStructurePart> Parts;
	/** Empty if it costs nothing. */
	TArray<FDAItemAmount> Bill;
};

/** The rules of NPC building. Pure: no world, and the same input always gives the same answer. */
struct DALIVELIHOODS_API FDANpcBuilders
{
	/** Items the store's builders work with, as DarkAge Building prices pieces by default. */
	static FName LogItem();
	static FName PlankItem();
	static FName StoneItem();

	/**
	 * How many buildings a town may have under way today; -1 = as many as it has crews for. TownLimit is the settlement's own
	 * number, -1 = the rules'. SitesInWorld includes SitesHere.
	 */
	static int32 GetSiteLimit(bool bTownBuilds, int32 TownLimit, FName FactionId, int32 SitesHere, int32 SitesInWorld, const FDANpcBuildRules& Rules);

	static FDABuildMaterials PickMaterials(const FDATownLand& Land, const FDAFactionBuildStyle* Style, const FDANpcBuildRules& Rules);

	/**
	 * Picks a template that suits the owner, town and faction, and draws it up. A template that cannot be built on the plot is
	 * passed over for the next. Allowed limits the choice to those IDs; empty = all. False if nothing suits.
	 */
	static bool MakePlan(const FDATownState& Town, const FDANpcBuildOwner& Owner, const TArray<FName>& Allowed, int32 Seed, const FVector2D& PlotHalfExtent,
		const FDAPartRules& PartRules, const FDAStructureLimits& Limits, const FDANpcBuildRules& Rules, FDANpcBuildPlan& OutPlan);

	/** A day's felling and quarrying by the town's builders, into its store. */
	static void Gather(const FDATownState& Town, int32 Builders, const FDANpcBuildRules& Rules, TMap<FName, int32>& Store);

	/** Saws logs until the store has PlanksWanted, or no logs are left. */
	static void Saw(int32 PlanksWanted, const FDANpcBuildRules& Rules, TMap<FName, int32>& Store);

	/** The richest living resident of the town with no plot in the household. Taken lists who has one. No NPC if there is nobody. */
	static FDANpcBuildOwner PickClaimant(const TArray<FDANpcRecord>& Npcs, FName TownRegion, const TSet<FDANpcId>& Taken);

	/** Who has a dead owner's house now: the widow or widower, else the eldest child, living here with no plot. No NPC = the town. */
	static FDANpcId PickHeir(const TArray<FDANpcRecord>& Npcs, const FDANpcRecord& Dead, const TSet<FDANpcId>& Taken);

	/** An owner as the building record keeps it, and back. */
	static FString ToOwnerKey(FDANpcId Npc);
	static FDANpcId FromOwnerKey(const FString& OwnerKey);
};
