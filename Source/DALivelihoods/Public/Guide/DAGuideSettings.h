// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DAGuideSettings.generated.h"

class AActor;
class UDataTable;

/** Project Settings > Game > DarkAge First Hour Guide. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge First Hour Guide"))
class DALIVELIHOODS_API UDAGuideSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Off: nobody is guided. Saved progress is kept. */
	UPROPERTY(Config, EditAnywhere, Category = "Guide")
	bool bEnabled = true;

	/**
	 * Ask new players to pick a homeland as the first step. Turn this on once the character creation screen exists:
	 * until then a homeland can only be picked with a console command, and the guide would sit on a step nobody can do.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Guide")
	bool bAskForHomeland = false;

	/** How far from where they woke a player must go to have set out. */
	UPROPERTY(Config, EditAnywhere, Category = "Guide", meta = (ClampMin = "0.0", Units = "cm"))
	float SetOutDistance = 3000.f;

	/** The guide never points at anything further away than this. */
	UPROPERTY(Config, EditAnywhere, Category = "Guide", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxPointDistance = 150000.f;

	/** Real seconds between the server's looks at each guided player. */
	UPROPERTY(Config, EditAnywhere, Category = "Guide", meta = (ClampMin = "0.2", Units = "s"))
	float CheckSeconds = 1.5f;

	/** At most one passer-by this often gives a hint instead of a plain greeting. */
	UPROPERTY(Config, EditAnywhere, Category = "Guide", meta = (ClampMin = "0.0", Units = "s"))
	float PasserByHintSeconds = 45.f;

	/** One-line hints on the HUD the first time something happens (first harvest, first enemy in sight...). Once per save. */
	UPROPERTY(Config, EditAnywhere, Category = "Hints")
	bool bEventHints = true;

	/**
	 * The hints, and what heralds and trainers say. Rows are FDAGuideHintRow. Empty = Content/DarkAge/Data/GuideHints.json,
	 * which can also be imported as a data table to start from. An asset set here must be in a folder that is always cooked.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Hints", meta = (RequiredAssetDataTags = "RowStructure=/Script/DALivelihoods.DAGuideHintRow"))
	TSoftObjectPtr<UDataTable> HintTable;

	/** An enemy this close, in view and not behind anything, counts as seen. */
	UPROPERTY(Config, EditAnywhere, Category = "Hints", meta = (ClampMin = "0.0", Units = "cm"))
	float HostileSightDistance = 3000.f;

	/** A dungeon entrance this close and in view counts as seen. */
	UPROPERTY(Config, EditAnywhere, Category = "Hints", meta = (ClampMin = "0.0", Units = "cm"))
	float DungeonSightDistance = 3500.f;

	/** How far to either side of where they look a player sees, for the two distances above. */
	UPROPERTY(Config, EditAnywhere, Category = "Hints", meta = (ClampMin = "1.0", ClampMax = "180.0", Units = "deg"))
	float SightHalfAngle = 40.f;

	/** Actors that count as a dungeon entrance besides ADADungeon's own, such as a gate placed on the map. */
	UPROPERTY(Config, EditAnywhere, Category = "Hints")
	TArray<TSoftClassPtr<AActor>> DungeonEntranceClasses;

	/**
	 * Trades (or archetype names) whose people say a hint's Herald Line. No town has a herald yet, so the cook, who hears
	 * all the news, stands in.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Hints|Townspeople")
	TArray<FName> HeraldRoles = {FName(TEXT("Cook"))};

	/** Trades (or archetype names) whose people say a hint's Trainer Line. */
	UPROPERTY(Config, EditAnywhere, Category = "Hints|Townspeople")
	TArray<FName> TrainerRoles = {FName(TEXT("Soldier"))};
};
