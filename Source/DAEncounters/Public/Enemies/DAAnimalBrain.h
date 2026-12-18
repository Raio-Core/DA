// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Enemies/DAEnemyLoot.h"
#include "DAAnimalBrain.generated.h"

/** How a wild animal reacts to people. */
UENUM(BlueprintType)
enum class EDAAnimalTemperament : uint8
{
	/** Runs from anyone who comes near, and from its herd's alarm. Deer, hares. */
	Skittish,
	/** Ignores people until hurt, then fights back; runs once badly wounded. Boars, bears. */
	Defensive,
	/** Hunts people like any enemy. Wolves. */
	Aggressive,
};

/** What makes an enemy a huntable animal: temperament, herd, flight and what its carcass yields. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDAWildAnimalRules
{
	GENERATED_BODY()

	/** Off for people and monsters. On: the rules below apply and the carcass can be butchered. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal")
	bool bIsAnimal = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal", meta = (EditCondition = "bIsAnimal"))
	EDAAnimalTemperament Temperament = EDAAnimalTemperament::Skittish;

	/** A player this close startles a skittish animal (cm). Sneaking up from further is the hunter's skill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal", meta = (EditCondition = "bIsAnimal", ClampMin = "100.0", Units = "cm"))
	float StartleRadius = 1500.f;

	/** How far a fleeing animal runs before it settles, measured from the threat (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal", meta = (EditCondition = "bIsAnimal", ClampMin = "200.0", Units = "cm"))
	float FleeDistance = 3500.f;

	/** Running speed (cm/s). Players sprint at about 600, so a deer outruns a man; a bow is the answer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal", meta = (EditCondition = "bIsAnimal", ClampMin = "50.0", Units = "cm/s"))
	float FleeSpeed = 750.f;

	/** Minimum seconds an animal keeps running once startled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal", meta = (EditCondition = "bIsAnimal", ClampMin = "0.0", Units = "s"))
	float MinFleeSeconds = 6.f;

	/** Grazing animals wander within this distance of their herd's centre, or their home (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal", meta = (EditCondition = "bIsAnimal", ClampMin = "0.0", Units = "cm"))
	float GrazeRadius = 800.f;

	/** Seconds between grazing steps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal", meta = (EditCondition = "bIsAnimal", ClampMin = "1.0", Units = "s"))
	float GrazeStepSeconds = 6.f;

	/** Animals of the same kind within this distance are one herd: they graze together and an alarm spreads through them (cm). 0 = loner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal", meta = (EditCondition = "bIsAnimal", ClampMin = "0.0", Units = "cm"))
	float HerdRadius = 2500.f;

	/** A defensive animal below this share of its health stops fighting and runs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal", meta = (EditCondition = "bIsAnimal", ClampMin = "0.0", ClampMax = "1.0"))
	float FleeBelowHealth = 0.25f;

	/** What the carcass yields to whoever butchers it (once). Coin here is ignored. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal", meta = (EditCondition = "bIsAnimal"))
	FDALootTable ButcheryYield;

	/** Seconds the carcass stays to be butchered. Replaces CorpseSeconds for animals. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animal", meta = (EditCondition = "bIsAnimal", ClampMin = "5.0", Units = "s"))
	float CarcassSeconds = 120.f;

	/** Empty if usable, otherwise the first problem. */
	FString Validate() const;
};

/** What the animal is doing. */
enum class EDAAnimalMood : uint8
{
	Grazing,
	Fleeing,
	/** Hand over to the ordinary enemy brain (chase and attack). */
	Fighting,
};

/** What the actor tells the animal brain each think. */
struct DAENCOUNTERS_API FDAAnimalInput
{
	double Now = 0.0;
	FVector Self = FVector::ZeroVector;
	FVector Home = FVector::ZeroVector;

	/** The nearest living player within StartleRadius, if any. */
	bool bThreatNear = false;
	FVector Threat = FVector::ZeroVector;

	/** A herd mate raised the alarm about a threat at HerdThreat, at HerdAlarmTime. */
	double HerdAlarmTime = -1.0e9;
	FVector HerdThreat = FVector::ZeroVector;

	/** When the animal last took damage, and how much health it has left (0..1). */
	double LastHurtTime = -1.0e9;
	float HealthFraction = 1.f;

	/** Average position of the herd mates in range, if there are any. */
	bool bHasHerd = false;
	FVector HerdCentre = FVector::ZeroVector;

	/** Random bits for the next grazing step. */
	uint32 Roll = 0;
};

/** What the actor should do about it. */
struct DAENCOUNTERS_API FDAAnimalDecision
{
	EDAAnimalMood Mood = EDAAnimalMood::Grazing;
	/** Walk (grazing) or run (fleeing) to Destination. */
	bool bMove = false;
	FVector Destination = FVector::ZeroVector;
	/** Just started fleeing: tell the herd. */
	bool bRaiseAlarm = false;
	/** The threat to tell the herd about. */
	FVector AlarmThreat = FVector::ZeroVector;
};

/**
 * Grazing, startling, herd alarm and flight as plain data, so the rules are tested without an actor. Aggressive
 * animals never use this; the ordinary FDAEnemyBrain hunts for them.
 *
 * Seconds-based rules use real seconds, like the enemy brain: they are moment-to-moment behaviour, not world time.
 */
class DAENCOUNTERS_API FDAAnimalBrain
{
public:
	/** How long a herd alarm stays fresh enough to set others running, in seconds. */
	static constexpr double AlarmFreshSeconds = 4.0;
	/** How long being hurt keeps a defensive animal fighting, in seconds. */
	static constexpr double AngerSeconds = 10.0;

	EDAAnimalMood GetMood() const { return Mood; }

	FDAAnimalDecision Think(const FDAWildAnimalRules& Rules, const FDAAnimalInput& Input);

	/** Grazing point Roll picks within Radius of Centre. Pure, for tests. */
	static FVector PickGrazePoint(const FVector& Centre, float Radius, uint32 Roll);

	/** Where to run from Threat: FleeDistance from it, straight away, nudged towards the herd. Pure, for tests. */
	static FVector PickFleePoint(const FVector& Self, const FVector& Threat, float FleeDistance, bool bHasHerd, const FVector& HerdCentre);

private:
	EDAAnimalMood Mood = EDAAnimalMood::Grazing;
	double FleeingSince = -1.0e9;
	FVector FleeingFrom = FVector::ZeroVector;
	double NextGrazeTime = 0.0;
};
