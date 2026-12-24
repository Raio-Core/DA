// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "SimulationNpc/DANpcBodyErrands.h"
#include "DANpcActivities.generated.h"

class UAnimSequenceBase;
class UStaticMesh;

/**
 * What a body does once it reaches its errand's spot: the clips it loops standing there (chopping, digging, chatting)
 * and an optional prop in its hand. One entry of the Activities section of Content/DarkAge/Data/NpcLooks.json.
 */
USTRUCT()
struct DASIMULATION_API FDANpcActivityJson
{
	GENERATED_BODY()

/** Which errand this is for: "Work" (default), "Gather", "Market", "Home", "Wander", "Tavern", "Pray" or "Festival". */
	UPROPERTY() FString Errand = TEXT("Work");
	/** The NPC's trade ("Labourer", "Smith"...). Empty = anyone on this errand without a trade-specific entry. */
	UPROPERTY() FString Role;
	/** Several entries can fit one NPC: each NPC keeps one of them, picked by weight from its ID. */
	UPROPERTY() int32 Weight = 1;
	/** Looped one after another with a cross-fade, in random order. List a clip twice to play it more often. */
	UPROPERTY() TArray<FString> Clips;
	/** Static mesh held while doing this (a hammer, a pickaxe, a spoon). Empty = hands free. */
	UPROPERTY() FString Prop;
	/** Bone or socket the prop is attached to. */
	UPROPERTY() FString Socket = TEXT("hand_r");
	/** Prop placement relative to the socket. */
	UPROPERTY() FVector PropLocation = FVector::ZeroVector;
	UPROPERTY() FRotator PropRotation = FRotator::ZeroRotator;
	UPROPERTY() FVector PropScale = FVector::OneVector;
};

USTRUCT()
struct DASIMULATION_API FDANpcActivityFileJson
{
	GENERATED_BODY()

	UPROPERTY() TArray<FDANpcActivityJson> Activities;
};

/** An activity with paths resolved. */
struct DASIMULATION_API FDANpcActivity
{
	EDANpcBodyErrand Errand = EDANpcBodyErrand::Work;
	/** NAME_None = any trade. */
	FName Role;
	int32 Weight = 1;
	TArray<TSoftObjectPtr<UAnimSequenceBase>> Clips;
	TSoftObjectPtr<UStaticMesh> Prop;
	FName Socket = TEXT("hand_r");
	FTransform PropTransform = FTransform::Identity;
};

/** Work loops and props per errand and trade: reading the data file and the pure rule that picks one. */
struct DASIMULATION_API FDANpcActivities
{
	/** Reads the Activities section of NpcLooks.json text. False (and OutError) if it is not the expected shape. */
	static bool ParseJson(const FString& Json, TArray<FDANpcActivity>& Out, FString& OutError);

	/** Activities from the data file (read once and cached). */
	static const TArray<FDANpcActivity>& Get();

	/** Drops the cached file so the next Get reads it again (tests, hot reload). */
	static void ResetCache();

	/**
	 * The activity for one NPC on one errand: entries for this errand and its trade first, else entries for the errand
	 * with no trade; among those, a weighted pick from NpcId (the same on every machine, and the same every shift).
	 * Null = nothing to do there: the body just uses its idles.
	 */
	static const FDANpcActivity* Resolve(const TArray<FDANpcActivity>& Activities, int64 NpcId, EDANpcBodyErrand Errand, FName Role);
};
