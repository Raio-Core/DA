// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DAWildlifeSettings.generated.h"

/** What animal bodies cost to draw and animate. Read when a body takes its look. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDACreaturePerformance
{
	GENERATED_BODY()

	/** Distant animals animate at a lower rate (Update Rate Optimizations). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Performance")
	bool bUpdateRateOptimizations = true;

	/** Skip bone updates for animals no camera can see. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Performance")
	bool bOnlyAnimateWhenSeen = true;

	/** Animals farther than this from the camera are not drawn. 0 = no limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Performance", meta = (ClampMin = "0.0", Units = "cm"))
	float DrawDistance = 9000.f;

	/** Never use detail levels finer than this (0 = full detail up close). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Performance", meta = (ClampMin = "0", ClampMax = "7"))
	int32 MinLOD = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Performance")
	bool bCastShadows = true;

	/** Use the mesh's fixed bounds instead of recomputing them every frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Performance")
	bool bFixedBounds = true;
};

/** Crows and other birds that sit about and scatter. Pure scenery: each player's screen has its own, nothing is sent. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDAAmbientBirdRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds")
	bool bEnabled = true;

	/** Most birds around one player at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "0", UIMax = "100"))
	int32 MaxBirds = 24;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "1"))
	int32 FlockSizeMin = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "1"))
	int32 FlockSizeMax = 7;

	/** Flocks settle on the ground this far from the player (random in range): out of the way, but in view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "0.0", Units = "cm"))
	float SpawnDistanceMin = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "0.0", Units = "cm"))
	float SpawnDistanceMax = 4500.f;

	/** How far apart birds of one flock sit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "0.0", Units = "cm"))
	float FlockRadius = 350.f;

	/** Birds farther than this from the player are removed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "0.0", Units = "cm"))
	float DespawnDistance = 7000.f;

	/** A player (or any pawn) this close makes the whole flock take off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "0.0", Units = "cm"))
	float ScareRadius = 800.f;

	/** Grounded birds fly off on their own after this long (random in range), to land somewhere else. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "0.0", Units = "s"))
	float GroundedSecondsMin = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "0.0", Units = "s"))
	float GroundedSecondsMax = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "10.0", Units = "cm/s"))
	float FlySpeed = 900.f;

	/** Cruising height above the ground while flying. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "0.0", Units = "cm"))
	float FlyHeight = 1800.f;

	/** Grounded birds walk or hop this far between pecks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "0.0", Units = "cm"))
	float StrollDistance = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "1.0", Units = "cm/s"))
	float WalkSpeed = 60.f;

	/** Seconds between checks for flocks to add or remove. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "0.1", Units = "s"))
	float CheckInterval = 2.f;

	/** Birds farther than this are not drawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds", meta = (ClampMin = "0.0", Units = "cm"))
	float DrawDistance = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambient Birds")
	bool bCastShadows = false;
};

/**
 * Project Settings > Game > DarkAge Wildlife. Saved to Config/DefaultGame.ini. Which animal wears which mesh and clips
 * is data: Content/DarkAge/Data/CreatureLooks.json.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Wildlife"))
class DAENCOUNTERS_API UDAWildlifeSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAWildlifeSettings();

	/** Give animals (and any enemy without a Blueprint look) the mesh and clips from CreatureLooks.json. */
	UPROPERTY(Config, EditAnywhere, Category = "Animal Bodies")
	bool bCreatureLooksEnabled = true;

	UPROPERTY(Config, EditAnywhere, Category = "Animal Bodies", meta = (ShowOnlyInnerProperties))
	FDACreaturePerformance Performance;

	UPROPERTY(Config, EditAnywhere, Category = "Ambient Birds", meta = (ShowOnlyInnerProperties))
	FDAAmbientBirdRules Birds;
};
