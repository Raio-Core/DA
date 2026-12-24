// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "World/DAWorldTime.h"
#include "DAFishing.generated.h"

/** The kind of water a line is cast into. */
UENUM(BlueprintType)
enum class EDAFishingWater : uint8
{
	River,
	Lake,
	Sea,
};

/** Where an angler is with their line. */
UENUM(BlueprintType)
enum class EDAAnglerPhase : uint8
{
	/** The line is out and nothing has taken it. */
	Waiting,
	/** A fish has the bait: strike now. */
	Bite,
};

/** One kind of fish. */
struct DALIVELIHOODS_API FDAFishSpecies
{
	FName SpeciesId;
	/** Named when it is landed: "You land a brown trout." */
	FText Caught;
	FName ItemId;
	int32 MinCount = 1;
	int32 MaxCount = 1;
	/** How common it is in each water; 0 = never there. */
	float River = 0.f;
	float Lake = 0.f;
	float Sea = 0.f;
	/** Times as common at dawn and dusk, at night, and in its season. */
	float LowSun = 1.f;
	float Night = 1.f;
	float InSeason = 1.f;
	/** The season it runs in; unset = no season. */
	TOptional<EDASeason> Season;
	/** Fishing level needed to have a chance of it. */
	int32 SkillLevel = 0;
	/** What landing one teaches: the suffix of a Gather activity. */
	const TCHAR* Activity = TEXT("FishSmall");

	float GetCommonness(EDAFishingWater Water) const;
};

/** What the sky is doing over the water. */
struct DALIVELIHOODS_API FDAFishingConditions
{
	EDADayPhase Phase = EDADayPhase::Day;
	EDASeason Season = EDASeason::Summer;
	float Rain = 0.f;
	float Lightning = 0.f;
};

/** A spot's stock of fish. */
struct DALIVELIHOODS_API FDAFishStock
{
	double Fish = 0.0;
	double AsOfHours = 0.0;
};

/** Fishing rules as pure functions over plain data. */
struct DALIVELIHOODS_API FDAFishingLogic
{
	/** Every fish, common ones first. */
	static const TArray<FDAFishSpecies>& GetSpecies();

	/** How eagerly fish bite, 1 = an ordinary day. Best at low sun and in soft rain, worst in winter and in thunder. */
	static float Eagerness(const FDAFishingConditions& Conditions);

	/** Seconds until a bite. Roll is 0..1; ToolSpeed is how good the rod is (1 = plain). */
	static float SecondsToBite(const FDAFishingConditions& Conditions, float ToolSpeed, float Roll);

	/** The fish on the hook, or null if no fish lives there. Roll is 0..1. */
	static const FDAFishSpecies* PickSpecies(EDAFishingWater Water, const FDAFishingConditions& Conditions, float SkillLevel, float Roll);

	/** Brings the stock up to NowHours. */
	static void Restock(FDAFishStock& Stock, double MaxFish, double HoursPerFish, double NowHours);
};
