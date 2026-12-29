// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAVillageHealthTypes.generated.h"

/**
 * Village health: how a settlement is doing, read from the server simulation and shown in the world (chimney smoke,
 * the smithy, the mill, the parish bell, white crosses, salt rings, crows) instead of in a UI panel.
 * Everything in this file is plain data and pure rules, so it is unit-testable without a world.
 * See Docs/TDD/17-Village-Health-Tells.md.
 */

/** A thing placed in the world to mark trouble at a settlement. Cosmetic; clients spawn them. */
UENUM(BlueprintType)
enum class EDAVillageMarkerKind : uint8
{
	/** A white cross by a well the server says is fouled. No well simulation exists yet; server code sets these. */
	FouledWell,
	/** A white cross on a field whose crop rotted unharvested. */
	BlightedPlot,
	/** A ring of salt on the settlement's edge, on the side the Rootrot is pressing from. */
	SaltRing,
	/** A rag tied to a pole at the gate: the village is asking passers-by for help (village plight). */
	PleaBanner,
	/** A scorched house where raiders struck lately (village plight). */
	Scorched,
};

/** One marker, as clients see it. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAVillageMarker
{
	GENERATED_BODY()

	FDAVillageMarker() = default;
	FDAVillageMarker(EDAVillageMarkerKind InKind, FName InKey, const FVector& InLocation)
		: Kind(InKind), Key(InKey), Location(InLocation)
	{
	}

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Village Health")
	EDAVillageMarkerKind Kind = EDAVillageMarkerKind::BlightedPlot;

	/** Stable name within its settlement (the plot or well key), so clients keep the same marker across updates. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Village Health")
	FName Key;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Village Health")
	FVector Location = FVector::ZeroVector;

	bool operator==(const FDAVillageMarker& O) const { return Kind == O.Kind && Key == O.Key && Location.Equals(O.Location, 1.f); }
	bool operator!=(const FDAVillageMarker& O) const { return !(*this == O); }
};

/**
 * One settlement's health as it is replicated: levels are stored 0-255 to keep each update a few bytes.
 * Read them with the Get* functions (0 to 1). Written only by the server (UDAVillageHealthSubsystem).
 */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAVillageHealth
{
	GENERATED_BODY()

	/** The settlement's region (ADASettlement::GetRegion). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Village Health")
	FName Region;

	/** Hearth smoke: people at home with food in the pot. 0 for an empty village. */
	UPROPERTY()
	uint8 Hearth = 0;

	/** Smithy smoke and ringing: how much of the time the settlement's smiths are at work. */
	UPROPERTY()
	uint8 Smithy = 0;

	/** Every workshop trade (carpenter, smith, tanner, cook) at work. For workshop chimneys and yard noise. */
	UPROPERTY()
	uint8 Workshop = 0;

	/** Mill wheel and threshing: grain held per person, and fields in growth. */
	UPROPERTY()
	uint8 Mill = 0;

	/** Hungry and starving people. */
	UPROPERTY()
	uint8 Hunger = 0;

	/** Violence and theft the village knows of (its own memories, so rumour counts too). */
	UPROPERTY()
	uint8 Crime = 0;

	/** Rootrot creatures near the settlement. */
	UPROPERTY()
	uint8 Rootrot = 0;

	/** Everything wrong at once: what draws the crows. */
	UPROPERTY()
	uint8 Distress = 0;

	/** Living people who call the region home. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Village Health")
	int32 Living = 0;

	/**
	 * Everyone of the region who has ever died. Only ever grows (NPC records are never removed), so clients toll the bell
	 * once for each rise. Saturates at 65535.
	 */
	UPROPERTY()
	uint16 DeadTotal = 0;

	/** Deaths within the recent window (FDAVillageHealthRules::RecentWorldHours). */
	UPROPERTY()
	uint8 RecentDeaths = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Village Health")
	TArray<FDAVillageMarker> Markers;

	static float ToUnit(uint8 Value) { return static_cast<float>(Value) / 255.f; }
	static uint8 FromUnit(float Value) { return static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(Value, 0.f, 1.f) * 255.f)); }

	float GetHearth() const { return ToUnit(Hearth); }
	float GetSmithy() const { return ToUnit(Smithy); }
	float GetWorkshop() const { return ToUnit(Workshop); }
	float GetMill() const { return ToUnit(Mill); }
	float GetHunger() const { return ToUnit(Hunger); }
	float GetCrime() const { return ToUnit(Crime); }
	float GetRootrot() const { return ToUnit(Rootrot); }
	float GetDistress() const { return ToUnit(Distress); }
	/** Nobody lives here any more, but people did. */
	bool IsAbandoned() const { return Living == 0 && DeadTotal > 0; }

	bool operator==(const FDAVillageHealth& O) const
	{
		return Region == O.Region && Hearth == O.Hearth && Smithy == O.Smithy && Workshop == O.Workshop && Mill == O.Mill
			&& Hunger == O.Hunger && Crime == O.Crime && Rootrot == O.Rootrot && Distress == O.Distress && Living == O.Living
			&& DeadTotal == O.DeadTotal && RecentDeaths == O.RecentDeaths && Markers == O.Markers;
	}
	bool operator!=(const FDAVillageHealth& O) const { return !(*this == O); }
};

/** Every village-health number. Project Settings > DarkAge Village Health tunes these; the server code reads them. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAVillageHealthRules
{
	GENERATED_BODY()

	/** A living NPC whose Hunger need is below this counts as hungry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HungryBelow = 0.3f;

	/** Living people for full hearth smoke. Smaller places smoke less. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "1"))
	int32 HearthFullPopulation = 8;

	/** Hearth smoke left in a village where everyone is starving (empty pots, a little fire for warmth). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StarvingHearth = 0.15f;

	/** Grain units held per living person for a full mill. Grain items are the farm crops' yield items. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "0.1"))
	float GrainPerPersonFull = 4.f;

	/** Share of the mill level that comes from grain in store; the rest from fields in growth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MillStoreShare = 0.7f;

	/** World hours a death, crime or rotted field counts as recent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "1.0", Units = "Hours"))
	float RecentWorldHours = 72.f;

	/** Recent deaths for full death distress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "1"))
	int32 DeathsForFull = 3;

	/** Distinct recent crimes the village knows of for full crime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "1"))
	int32 CrimesForFull = 4;

	/** A memory must be at least this sure to count as a known crime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CrimeMinConfidence = 0.3f;

	/** Living Rootrot creatures nearby for full Rootrot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "1"))
	int32 RootrotForFull = 6;

	/** Rootrot creatures count when within the settlement radius times this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "1.0"))
	float RootrotRadiusScale = 2.5f;

	/** A salt ring goes down on the settlement's edge once Rootrot reaches this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SaltRingAtRootrot = 0.34f;

	/** Distress weights. They are normalised, so only their ratios matter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health|Distress", meta = (ClampMin = "0.0"))
	float HungerWeight = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health|Distress", meta = (ClampMin = "0.0"))
	float DeathWeight = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health|Distress", meta = (ClampMin = "0.0"))
	float CrimeWeight = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health|Distress", meta = (ClampMin = "0.0"))
	float RootrotWeight = 0.25f;

	/** Distress of a village whose people are all dead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health|Distress", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AbandonedDistress = 0.8f;

	/**
	 * How far each pass moves the work levels (hearth, smithy, workshop, mill) toward what it sees, 0 to 1. NPC work flips
	 * on and off between passes; smoothing keeps smoke from flickering. 1 = no smoothing. Distress levels are not smoothed.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float ActivitySmoothing = 0.3f;

	/** Most markers one settlement shows. Salt rings first, then wells, then fields. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Village Health", meta = (ClampMin = "0", UIMax = "32"))
	int32 MaxMarkers = 8;
};

/** What the server counted for one settlement in a pass. Plain data; filled by FDAVillageHealthMath::GatherNpcs and the subsystem. */
struct DALIVELIHOODS_API FDAVillageHealthInputs
{
	int32 Living = 0;
	int32 Hungry = 0;
	int32 Starving = 0;
	/** Sum of living people's Hunger need (1 = fed). */
	float FedSum = 0.f;
	/** Carpenters, smiths, tanners and cooks, and how many of them are working right now. */
	int32 Crafters = 0;
	int32 CraftersWorking = 0;
	int32 Smiths = 0;
	int32 SmithsWorking = 0;
	/** Grain units in living people's bags. */
	int32 GrainHeld = 0;
	int32 Plots = 0;
	/** Plots growing or ripe. */
	int32 PlotsInGrowth = 0;
	int32 DeadTotal = 0;
	int32 DeadRecent = 0;
	/** Distinct recent Killed, Assaulted and Robbed facts that living locals remember. */
	int32 CrimesRecent = 0;
	int32 RootrotNearby = 0;
};
