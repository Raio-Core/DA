// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Items/DAItemTypes.h"
#include "World/DAWorldTime.h"
#include "DAFarmTypes.generated.h"

/**
 * Who works a farm site. Village sites are worked by the region's field workers (farmers and labourers by default);
 * household sites belong to one NPC home and are worked by that household: the owner, their spouse, parents and children.
 */
UENUM(BlueprintType)
enum class EDAFarmOwnership : uint8
{
	Village,
	Household,
};

/** Where a plot is in its year. */
UENUM(BlueprintType)
enum class EDACropState : uint8
{
	/** Empty ground, waiting for someone to sow it in a sowing season. */
	Fallow,
	Growing,
	/** Ready to harvest. Rots back to Fallow if nobody harvests it in time. */
	Ripe,
};

/** One crop the world can grow. Yields are shared item definitions, so NPC and player harvests are the same items. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDACropSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	FName CropId;

	/** Item a harvest gives. Must exist in the item catalog. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	FName YieldItem;

	/** Units a fully tended plot gives. A neglected plot gives fewer (see FDAFarmRules::MinCareYield). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "1"))
	int32 BaseYield = 6;

	/** Sim hours from sowing to ripe for a well tended plot. 4 sim hours pass per real hour at the default ratio. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "1.0"))
	float GrowSimHours = 24.f * 6.f;

	/** Seasons it can be sown in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	bool bSowInSpring = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	bool bSowInSummer = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	bool bSowInAutumn = false;

	/** Hardy crops keep growing through winter; everything else stands still until spring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	bool bGrowsInWinter = false;

	/**
	 * A village working, not a crop: an ore seam or a woodlot that field hands open in any season, winter included.
	 * Once opened it is worked out over GrowSimHours with no tending, gives its full BaseYield, and waits (it never rots)
	 * until someone carries the yield home. The NPC economy's own small supply of ore and timber; players remain the main one.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	bool bWorkedYearRound = false;

	/** Item a worker must carry to open or work the site (a pickaxe for a seam, an axe for a woodlot). None = bare hands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	FName RequiredTool;

	/**
	 * Loads a worker brings home before RequiredTool wears out and is used up, so field hands buy new tools from the smith
	 * and the coin they earn from ore goes back to the forge. Counted per worker on the server, not saved. 0 = never.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0"))
	int32 ToolWearsOutAfter = 0;

	bool CanSowIn(EDASeason Season) const
	{
		if (bWorkedYearRound)
		{
			return true;
		}
		switch (Season)
		{
		case EDASeason::Spring: return bSowInSpring;
		case EDASeason::Summer: return bSowInSummer;
		case EDASeason::Autumn: return bSowInAutumn;
		case EDASeason::Winter: return false;
		}
		return false;
	}
};

/** One kind of farm animal. Animals are plain data inside a pen; no actor is spawned for them by this code. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAAnimalSpec
{
	GENERATED_BODY()

	/** Chicken, Pig, Goat... A pen marker's stock names these. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	FName Kind;

	/** What a grown, fed animal gives over time (eggs, milk, wool). None = nothing until slaughter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	FName ProduceItem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0"))
	int32 ProduceCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "1.0"))
	float ProduceEverySimHours = 24.f;

	/** Sim hours from birth to grown. Young animals eat but give nothing and are never slaughtered. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0"))
	float MatureSimHours = 24.f * 10.f;

	/** What slaughtering a grown animal gives. Empty = it is never slaughtered (hens are kept for eggs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	TArray<FDAItemAmount> SlaughterYield;

	/** Feed points eaten per sim day. Feed points come from feed items (FDAFarmRules::FeedItems). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0"))
	float FeedPerSimDay = 1.f;

	/**
	 * Share of its feed an animal finds for itself outside winter (hens scratching for worms and spilt grain). The trough
	 * covers the rest, and an empty trough still starves it: foraging stretches feed, it never replaces it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float ForageShare = 0.f;

	/** The same in winter, when there is less to find (barn sweepings, spilt grain). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float WinterForageShare = 0.f;

	/** An animal with nothing to eat for this long dies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "1.0"))
	float StarveDeathSimHours = 24.f * 4.f;

	/** With two or more grown, fed animals of the kind and room in the pen, one young is born this often. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0"))
	float BreedEverySimHours = 24.f * 8.f;
};

/** An item animals can eat, and how many feed points one unit is worth. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAFeedItem
{
	GENERATED_BODY()

	FDAFeedItem() = default;
	FDAFeedItem(FName InItem, float InPoints) : Item(InItem), FeedPoints(InPoints) {}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	FName Item;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.1"))
	float FeedPoints = 1.f;
};

/** Every farming number. Blueprints and config tune these; the server code reads them. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAFarmRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	TArray<FDACropSpec> Crops;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	TArray<FDAAnimalSpec> Animals;

	/** Items NPCs put in pens as feed, best first. They feed from their own stock, so a household pays for its animals. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	TArray<FDAFeedItem> FeedItems;

	/** Archetype roles (from DANpcArchetypePresets) that work village fields and pens. Households work their own sites whatever their role. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming")
	TArray<FName> FieldWorkerRoles;

	/** NPCs only work sites in their home region within this distance of their home, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0"))
	float WorkRadius = 20000.f;

	/** A household plot or pen with no owner binds to the living NPC whose home is nearest, within this distance (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0"))
	float OwnerSearchRadius = 3000.f;

	/** Sim hours one farm job takes an NPC: they do at most one per this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.1"))
	float SimHoursPerJob = 2.f;

	/** How fast a plot's care (weeding, watering) wears off, per sim hour. Tending sets it back to 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0"))
	float CareDecayPerSimHour = 1.f / 24.f;

	/** Plots below this care get tended. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TendBelowCare = 0.6f;

	/** Growth speed of a plot nobody tends, as a share of full speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinCareGrowth = 0.4f;

	/** Yield of a plot ripened with no care at all, as a share of BaseYield. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinCareYield = 0.5f;

	/** A ripe crop left this long rots and the plot goes fallow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "1.0"))
	float RipeRotSimHours = 24.f * 3.f;

	/** Feed points a pen holds per animal. NPCs top it up when it drops below half. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0"))
	float FeedStorePerAnimal = 3.f;

	/**
	 * Field workers fill a neighbour's household pen when its trough runs low, from food they can spare: they keep at
	 * least this many food units for themselves. Most homes (cooks, smiths, soldiers) never hold grain of their own.
	 * Negative = neighbours never feed each other's animals.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "-1"))
	int32 NeighbourFeedKeepsFood = 6;

	/** A household slaughters a grown animal when its food in hand drops below this many meals (or the pen is full). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0"))
	int32 SlaughterWhenMealsBelow = 2;

	/**
	 * Share of a pen's capacity kept over the lean half of the year. From autumn a pen above it is slaughtered down to it,
	 * oldest first, and breeding stops at it until spring, so the feed store lasts the winter. A breeding pair is always
	 * kept, and kinds with no SlaughterYield are never slaughtered. 1 = pens stay full all year.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farming", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WinterFlockShare = 0.65f;

	/** The built-in crops, workings, animals and feeds: wheat, turnips, cabbages; an iron seam and a woodlot; chickens, pigs, goats. */
	static FDAFarmRules MakeDefaults();

	const FDACropSpec* FindCrop(FName CropId) const;
	const FDAAnimalSpec* FindAnimal(FName Kind) const;
	float FeedPointsOf(FName Item) const;
	/** Animals a pen of this capacity breeds up to in Season: all of it in spring and summer, WinterFlockShare of it after. */
	int32 FlockLimit(int32 Capacity, EDASeason Season) const;
	/** True when a pen should be slaughtered to make room: at capacity in spring and summer, over FlockLimit after. */
	bool IsOverstocked(int32 AnimalCount, int32 Capacity, EDASeason Season) const;
	bool IsFieldWorkerRole(FName Role) const { return FieldWorkerRoles.Contains(Role); }
};

/** A plot of ground: one field strip in a village, or a vegetable patch beside a house. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAFarmPlot
{
	GENERATED_BODY()

	/** Stable name of the site (the placed marker's key). Saves and markers find the plot by it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FName Key;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	EDAFarmOwnership Ownership = EDAFarmOwnership::Village;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FName Region;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FVector Location = FVector::ZeroVector;

	/** Household plots: the NPC whose home it belongs to. Passes to a living spouse or child when they die. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FDANpcId Owner;

	/** What is sown here each time. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FName CropId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	EDACropState State = EDACropState::Fallow;

	/** 0..1 from sowing to ripe. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	float Growth = 0.f;

	/** 0..1. Tending sets it to 1; it wears off. Speeds growth and raises the yield. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	float Care = 0.f;

	/** Average care over the growing season, which sets the yield. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	float CareSum = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	float CareSamples = 0.f;

	/** Sim hours the crop has stood ripe. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	float RipeHours = 0.f;

	bool operator==(const FDAFarmPlot& O) const
	{
		return Key == O.Key && Ownership == O.Ownership && Region == O.Region && Location == O.Location && Owner == O.Owner
			&& CropId == O.CropId && State == O.State && Growth == O.Growth && Care == O.Care && CareSum == O.CareSum
			&& CareSamples == O.CareSamples && RipeHours == O.RipeHours;
	}
};

/** One farm animal, as data. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAFarmAnimal
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FName Kind;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	float AgeSimHours = 0.f;

	/** Sim hours towards its next egg (or milk, wool). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	float ProduceHours = 0.f;

	/** Sim hours in a row it has had nothing to eat. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	float StarvingHours = 0.f;

	bool operator==(const FDAFarmAnimal& O) const
	{
		return Kind == O.Kind && AgeSimHours == O.AgeSimHours && ProduceHours == O.ProduceHours && StarvingHours == O.StarvingHours;
	}
};

/** A pen or coop: a chicken run, a pig sty, a goat fold. Holds its animals, their feed, and produce waiting to be collected. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAAnimalPen
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FName Key;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	EDAFarmOwnership Ownership = EDAFarmOwnership::Household;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FName Region;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FDANpcId Owner;

	/** Most animals the pen holds; breeding stops at it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	int32 Capacity = 8;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	TArray<FDAFarmAnimal> Animals;

	/** Feed points in the trough. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	float Feed = 0.f;

	/** Eggs and the like, waiting for someone to collect them. Never handed to a client directly. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	TArray<FDAItemAmount> Stored;

	/** Sim hours towards the next birth. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	float BreedHours = 0.f;

	int32 CountKind(FName Kind) const;
	int32 CountStored() const;

	bool operator==(const FDAAnimalPen& O) const
	{
		return Key == O.Key && Ownership == O.Ownership && Region == O.Region && Location == O.Location && Owner == O.Owner
			&& Capacity == O.Capacity && Animals == O.Animals && Feed == O.Feed && SameStored(O) && BreedHours == O.BreedHours;
	}

	bool SameStored(const FDAAnimalPen& O) const
	{
		if (Stored.Num() != O.Stored.Num())
		{
			return false;
		}
		for (int32 i = 0; i < Stored.Num(); ++i)
		{
			if (Stored[i].GetItemId() != O.Stored[i].GetItemId() || Stored[i].Count != O.Stored[i].Count)
			{
				return false;
			}
		}
		return true;
	}
};

UENUM(BlueprintType)
enum class EDAFarmEventType : uint8
{
	Sowed,
	Tended,
	Harvested,
	CropRotted,
	Fed,
	Collected,
	Slaughtered,
	AnimalBorn,
	AnimalDied,
	/** A household site changed hands (owner died, or it bound to a home for the first time). */
	OwnerChanged,
	/** A worker's tool wore out at a working and was used up. Subject is the tool item. */
	ToolWorn,
};

/** Something that happened on a farm in a step. Bodies, logs and rumours can be fed from these. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAFarmEvent
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	EDAFarmEventType Type = EDAFarmEventType::Sowed;

	/** Who did it (none for growth, births and deaths). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FDANpcId Npc;

	/** The plot or pen. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FName Site;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FVector Location = FVector::ZeroVector;

	/** Item harvested, collected, fed; or the animal kind. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	FName Subject;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	int32 Count = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Farming")
	double SimTime = 0.0;
};
