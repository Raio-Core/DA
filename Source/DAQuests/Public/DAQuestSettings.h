// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DADialogue.h"
#include "DAQuestRules.h"
#include "Engine/DeveloperSettings.h"
#include "DAQuestSettings.generated.h"

/** Project Settings > Game > DarkAge Quests. Tuning only; the rules are C++ (FDAQuestGenerator, FDAQuestLogic). */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Quests"))
class DAQUESTS_API UDAQuestSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Quests")
	FDAQuestRules Rules;

	/** What NPCs say. Fixed templates only; nothing is generated at runtime. */
	UPROPERTY(Config, EditAnywhere, Category = "Dialogue")
	FDADialogueTemplates Dialogue;

	/** Real seconds between board refreshes and quest checks. */
	UPROPERTY(Config, EditAnywhere, Category = "Quests", meta = (ClampMin = "1.0", Units = "s"))
	float RefreshSeconds = 30.f;

	/** Quests off without removing anything, e.g. for combat test maps. */
	UPROPERTY(Config, EditAnywhere, Category = "Quests")
	bool bQuestsEnabled = true;

	/**
	 * Hunt quests ask for what lives near the town: enemies from spawn regions named like the town's region or within
	 * NearbyHostileRadiusCm of its people's homes. A region listed in Rules.RegionHostiles keeps its list.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Quests|Hunt")
	bool bHostilesFromNearbySpawns = true;

	UPROPERTY(Config, EditAnywhere, Category = "Quests|Hunt", meta = (ClampMin = "0", Units = "cm", EditCondition = "bHostilesFromNearbySpawns"))
	float NearbyHostileRadiusCm = 40000.f;

	/** At most this many kinds of enemy in one hunt quest, so the quest text stays readable. */
	UPROPERTY(Config, EditAnywhere, Category = "Quests|Hunt", meta = (ClampMin = "1", EditCondition = "bHostilesFromNearbySpawns"))
	int32 MaxHuntKinds = 4;

	/** Player must be within this many cm of the giver's home to turn in. 0 = no proximity check. */
	UPROPERTY(Config, EditAnywhere, Category = "Quests", meta = (ClampMin = "0", Units = "cm"))
	float TurnInRadiusCm = 0.f;
};
