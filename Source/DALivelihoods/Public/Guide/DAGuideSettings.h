// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DAGuideSettings.generated.h"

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
};
