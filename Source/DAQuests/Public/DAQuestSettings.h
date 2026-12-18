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

	/** Player must be within this many cm of the giver's home to turn in. 0 = no proximity check. */
	UPROPERTY(Config, EditAnywhere, Category = "Quests", meta = (ClampMin = "0", Units = "cm"))
	float TurnInRadiusCm = 0.f;
};
