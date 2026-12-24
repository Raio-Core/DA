// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Forensics/DAForensicsReading.h"
#include "DAForensicsSettings.generated.h"

/**
 * Project Settings > Game > DarkAge Forensics. Saved to Config/DefaultGame.ini.
 * Private to DAGameplay (its DeveloperSettings dependency is private); other modules use UDADeathSiteSubsystem.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Forensics"))
class UDAForensicsSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Read sites from all the factors (skill, age, weather, ground, traffic, light, the killer). Off = the old single precision. */
	UPROPERTY(Config, EditAnywhere, Category = "Forensics")
	bool bUseFactorReading = true;

	/** The skill that reads sites and is trained by inspecting them ("Check.Track"). None = nobody gets better. */
	UPROPERTY(Config, EditAnywhere, Category = "Forensics")
	FName TrackingSkillId = TEXT("Skill_Tracking");

	/** Seconds before a death in which a hit counts the hitter as one of the attackers. */
	UPROPERTY(Config, EditAnywhere, Category = "Forensics", meta = (ClampMin = "1.0", Units = "s"))
	float AttackerWindowSeconds = 30.f;

	/** Real seconds between looks at the weather and the people passing each site. */
	UPROPERTY(Config, EditAnywhere, Category = "Forensics", meta = (ClampMin = "1.0", Units = "s"))
	float ExposureSampleSeconds = 5.f;

	/** World hours a site keeps collecting weather and traffic (older sites are past reading anyway). */
	UPROPERTY(Config, EditAnywhere, Category = "Forensics", meta = (ClampMin = "0.5", Units = "Hours"))
	float ExposureMaxAgeHours = 12.f;

	/** Show trail signs to good trackers. */
	UPROPERTY(Config, EditAnywhere, Category = "Forensics")
	bool bTrailSigns = true;

	/** Every tracking weight, threshold and table. */
	UPROPERTY(Config, EditAnywhere, Category = "Forensics", meta = (ShowOnlyInnerProperties))
	FDATrackingTuning Tuning;

	static const UDAForensicsSettings& Get() { return *GetDefault<UDAForensicsSettings>(); }
};
