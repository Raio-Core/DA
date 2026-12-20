// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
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
};

/** Plans where a settlement's founders live. Pure and seeded, for tests. */
struct DALIVELIHOODS_API FDASettlementPlanner
{
	/** Count home points within Radius of Centre, the same for the same Seed. */
	static TArray<FVector> PlanHomes(const FVector& Centre, float Radius, int32 Count, uint64 Seed);
};

/**
 * A village or camp of working NPCs. Place one per region in the level: on the server, if no living NPC calls
 * Region home yet (a fresh world, or one whose people all died), it founds the settlement by adding NPCs of the
 * listed roles to the simulation, with homes scattered within Radius. Families come later from the simulation.
 *
 * Seeding happens once per empty region; it never adds people to a living settlement, so it is not a respawner.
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

	UFUNCTION(BlueprintPure, Category = "Settlement|Law")
	int32 GetMarketDayInterval() const { return MarketDayInterval; }

	UFUNCTION(BlueprintPure, Category = "Settlement|Law")
	int32 GetMarketDayOffset() const { return MarketDayOffset; }

	/** Server: founds the settlement now if its region has no living NPC. Returns how many NPCs were added. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Settlement")
	int32 SeedIfEmpty();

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

	/** Idle people stroll anywhere within this share of Radius around the settlement centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement|Places", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float WanderRadiusFraction = 0.7f;

	/** Real seconds after begin play before seeding, so a saved world has restored its NPCs first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement", meta = (ClampMin = "0.0", Units = "s"))
	float SeedDelaySeconds = 2.f;

private:
	FTimerHandle SeedTimer;
};
