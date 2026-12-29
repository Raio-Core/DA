// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Farming/DAFarmTypes.h"
#include "Towns/DATownTypes.h"
#include "DASettlement.generated.h"

/** How many NPCs of one working role a settlement starts with. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDASettlementRole
{
	GENERATED_BODY()

	FDASettlementRole() = default;
	FDASettlementRole(FName InRole, int32 InCount) : Role(InRole), Count(InCount) {}

	/** A role from DANpcArchetypePresets (Carpenter, Smith, Tanner, Cook, Soldier, Labourer). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	FName Role;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement", meta = (ClampMin = "0", UIMax = "30"))
	int32 Count = 1;

	/** A routine from Project Settings > DarkAge NPCs for these founders. None = the preset for their faction and trade. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	FName RoutineId;
};

/** Plans where a settlement's founders live. Pure and seeded, for tests. */
struct DALIVELIHOODS_API FDASettlementPlanner
{
	/** Count home points within Radius of Centre, the same for the same Seed. */
	static TArray<FVector> PlanHomes(const FVector& Centre, float Radius, int32 Count, uint64 Seed);

	/** The seed ADASettlement::SeedIfEmpty plans homes with, so other code can find the same homes. */
	static uint64 HomeSeed(FName SettlementRegion, FName SettlementFaction);

	/**
	 * A settlement's own farm: village fields (wheat, turnips and cabbages in turn) east of the centre, FieldsPerResident
	 * for each founder, and a household hen run of four grown hens at every HomesPerHenRun-th home. Keys are
	 * <Region>_Field<NN> and <Region>_HenRun<NN>, so a saved world matches them again. Hen runs have no owner: the farm
	 * step binds each to the nearest living home. Pure, for ADASettlement and the year test.
	 */
	static void PlanFarm(FName SettlementRegion, const FVector& Centre, const TArray<FVector>& Homes, float FieldsPerResident, int32 HomesPerHenRun,
		TArray<FDAFarmPlot>& OutPlots, TArray<FDAAnimalPen>& OutPens);

	/**
	 * A settlement's village workings, west of the centre: an iron seam (<Region>_OreSeam) if it founds a smith, and a
	 * woodlot (<Region>_Woodlot) if it founds a carpenter. Its labourers work them with their pickaxes and axes, which gives
	 * its smith ore and planks to forge tools with when no player brings any. Only a settlement founded with at least
	 * MinFieldHandsForWorkings labourers and farmers gets any. Pure, for ADASettlement and the year test.
	 */
	static constexpr int32 MinFieldHandsForWorkings = 5;
	static void PlanWorkings(FName SettlementRegion, const FVector& Centre, const TArray<FDASettlementRole>& Roles, TArray<FDAFarmPlot>& OutPlots);
};

/**
 * A village or camp of working NPCs. Place one per region in the level: on the server, if nobody has ever lived in
 * Region, it founds the settlement by adding NPCs of the listed roles to the simulation, with homes scattered within
 * Radius. Families come later from the simulation.
 *
 * Founding happens once. A town whose people have all died stays empty, through restarts too (UDATownSubsystem keeps the
 * record), so this is not a respawner. Project Settings > DarkAge Towns > bRefillEmptyTowns brings the old behaviour back.
 * It is also where war parties muster and where hirelings are found (see UDAHirelingSubsystem, UDABattleSubsystem).
 */
UCLASS(Blueprintable)
class DALIVELIHOODS_API ADASettlement : public AActor
{
	GENERATED_BODY()

public:
	ADASettlement();

	UFUNCTION(BlueprintPure, Category = "Settlement")
	FName GetRegion() const { return Region; }

	UFUNCTION(BlueprintPure, Category = "Settlement")
	FName GetFactionId() const { return FactionId; }

	UFUNCTION(BlueprintPure, Category = "Settlement")
	float GetRadius() const { return Radius; }

	/** Who the settlement was founded with, by role. */
	const TArray<FDASettlementRole>& GetRoles() const { return Roles; }

	UFUNCTION(BlueprintPure, Category = "Settlement|Law")
	int32 GetMarketDayInterval() const { return MarketDayInterval; }

	UFUNCTION(BlueprintPure, Category = "Settlement|Law")
	int32 GetMarketDayOffset() const { return MarketDayOffset; }

	/** Houses the settlement was placed with. */
	int32 GetFoundingBuildings() const;

	FVector GetMarketLocation() const { return GetActorTransform().TransformPosition(MarketArea); }
	float GetMarketAreaRadius() const { return MarketAreaRadius; }

	/**
	 * Server: founds the settlement now if nobody lives here and nobody ever has. Returns how many NPCs were added.
	 * bEvenIfFounded settles an emptied town again (admin, tests); it still never adds people to a living one.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Settlement")
	int32 SeedIfEmpty(bool bEvenIfFounded = false);

	UFUNCTION(BlueprintPure, Category = "Settlement")
	const FDATownLand& GetLand() const { return Land; }

	bool DoNpcsBuild() const { return bNpcsBuild; }
	int32 GetMaxBuilds() const { return MaxBuilds; }
	const TArray<FName>& GetBuildTemplates() const { return BuildTemplates; }

	/** Server/populator setup before FinishSpawning so BeginPlay seeds the right region and faction. */
	void ConfigureSettlement(FName InRegion, FName InFactionId) { Region = InRegion; FactionId = InFactionId; }
	/** How far the square reaches. Market stalls stand just inside its edge. Before anyone comes near. */
	void SetMarketAreaRadius(float InRadius) { MarketAreaRadius = FMath::Max(0.f, InRadius); }

	/** The settlement whose region is Region in this world, or null. */
	static ADASettlement* FindByRegion(const UObject* WorldContextObject, FName Region);

	/** The nearest settlement to Location, or null. */
	static ADASettlement* FindNearest(const UObject* WorldContextObject, const FVector& Location);

protected:
	virtual void BeginPlay() override;

	/** The region name NPCs here call home. Quests, the job board and markets key off it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	FName Region = TEXT("Region_Default");

	/** A faction ID. IDs predate the display names: Faction_EmberCrown = the Hearthcrown, Faction_Wyrdkin = the Barrow Clans,
	 *  Faction_GreyCloister = the Order of the Ashen Bell, Faction_SteppeHosts = the Saltgrass Hosts, Faction_FreeCompanies = the
	 *  Coinsworn Companies; plus Faction_Netwardens, Faction_IronholdClans, Faction_Rootwise, Faction_LastWard, Faction_Wellkeepers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	FName FactionId = TEXT("Faction_EmberCrown");

	/** The town itself. Inside it someone always sees a killing, and it costs more infamy (see UDASettlementLawSubsystem). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement", meta = (ClampMin = "100.0", Units = "cm"))
	float Radius = 3000.f;

	/** Market every this many world days; a killing in town on market day costs the most infamy. 0 = no market day. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Law", meta = (ClampMin = "0", UIMax = "30"))
	int32 MarketDayInterval = 7;

	/** Which day of the cycle is market day (0-based), so neighbouring towns can hold market on different days. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Law", meta = (ClampMin = "0", UIMax = "30"))
	int32 MarketDayOffset = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	TArray<FDASettlementRole> Roles;

	// ---- Where its people's bodies go (cosmetic; the simulation itself has no positions yet) ----

	/** Workshops and yards, relative to the settlement. Drag the diamond in the viewport. Each worker has a fixed spot in it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Places", meta = (MakeEditWidget = "true"))
	FVector WorkArea = FVector(600.f, 0.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Places", meta = (ClampMin = "0.0", Units = "cm"))
	float WorkAreaRadius = 1200.f;

	/** The market square, relative to the settlement. Traders go here after a market visit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Places", meta = (MakeEditWidget = "true"))
	FVector MarketArea = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Places", meta = (ClampMin = "0.0", Units = "cm"))
	float MarketAreaRadius = 700.f;

	/** The tavern, relative to the settlement. People eat and drink here in the evening. Radius 0 = use the market square. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Places", meta = (MakeEditWidget = "true"))
	FVector TavernArea = FVector(0.f, 900.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Places", meta = (ClampMin = "0.0", Units = "cm"))
	float TavernAreaRadius = 350.f;

	/** The chapel, shrine or stone people pray at, relative to the settlement. Radius 0 = use the market square. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Places", meta = (MakeEditWidget = "true"))
	FVector PrayerArea = FVector(-900.f, 0.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Places", meta = (ClampMin = "0.0", Units = "cm"))
	float PrayerAreaRadius = 400.f;

	/** Where the town holds its feasts, relative to the settlement. Radius 0 = use the market square. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Places", meta = (MakeEditWidget = "true"))
	FVector FestivalArea = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Places", meta = (ClampMin = "0.0", Units = "cm"))
	float FestivalAreaRadius = 900.f;

	/** Idle people stroll anywhere within this share of Radius around the settlement centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Places", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float WanderRadiusFraction = 0.7f;

	/**
	 * Houses already standing here in the level. A town builds beyond this number when it does well. 0 = one per founder.
	 * They are part of the map, so they are never boarded up or lost.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement", meta = (ClampMin = "0"))
	int32 FoundingBuildings = 0;

	/** Off = nothing new goes up here, and work under way stops. Houses can still be moved back into, boarded up and fall in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Building")
	bool bNpcsBuild = true;

	/** Buildings under way here at once. -1 = the number in Project Settings > DarkAge Towns > NPC building. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Building", meta = (EditCondition = "bNpcsBuild", ClampMin = "-1"))
	int32 MaxBuilds = -1;

	/** Only these templates (their IDs in DarkAge Towns > NPC building) are built here. Empty = any. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Building", meta = (EditCondition = "bNpcsBuild"))
	TArray<FName> BuildTemplates;

	/** What the ground around gives. place_settlements.py copies it from Data/World/sundered_reach_land.json. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Land", meta = (ShowOnlyInnerProperties))
	FDATownLand Land;

	// ---- Its farm (server; registered with UDAFarmSubsystem at begin play) ----

	/** Gives the settlement village fields and hen runs from FDASettlementPlanner::PlanFarm, with no markers placed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Farm")
	bool bPlanFarm = true;

	/** Village fields per founder. Two keeps a village fed through the year in the year test with farmers and labourers working them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Farm", meta = (EditCondition = "bPlanFarm", ClampMin = "0.0", UIMax = "4.0"))
	float FieldsPerResident = 2.f;

	/** One household hen run of four hens at every this many homes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Farm", meta = (EditCondition = "bPlanFarm", ClampMin = "1", UIMax = "10"))
	int32 HomesPerHenRun = 2;

	/** Gives the settlement an iron seam and a woodlot from FDASettlementPlanner::PlanWorkings, worked by its field hands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Farm")
	bool bPlanWorkings = true;

	/** Real seconds after begin play before seeding, so a saved world has restored its NPCs first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement", meta = (ClampMin = "0.0", Units = "s"))
	float SeedDelaySeconds = 2.f;

private:
	FTimerHandle SeedTimer;
};
