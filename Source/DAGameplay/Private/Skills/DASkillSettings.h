// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Skills/DASkillTypes.h"
#include "DASkillSettings.generated.h"

/**
 * Project Settings > Game > DarkAge Skills. Saved to Config/DefaultGame.ini.
 * Private to DAGameplay (its DeveloperSettings dependency is private); other modules use UDASkillComponent.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Skills"))
class UDASkillSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Turns skill gains off (levels already earned still apply). Rust pauses too, but the days still count once back on. */
	UPROPERTY(Config, EditAnywhere, Category = "Skills")
	bool bSkillGainsEnabled = true;

	/** The curve, mastery, rust, the optional total cap and the anti-farming rules. */
	UPROPERTY(Config, EditAnywhere, Category = "Skills", meta = (ShowOnlyInnerProperties))
	FDASkillRules Rules;

	/** Most lock changes a player may send per minute. Extra requests are dropped. */
	UPROPERTY(Config, EditAnywhere, Category = "Skills", meta = (ClampMin = "1"))
	int32 MaxLockRequestsPerMinute = 30;

	static const UDASkillSettings& Get() { return *GetDefault<UDASkillSettings>(); }
};
