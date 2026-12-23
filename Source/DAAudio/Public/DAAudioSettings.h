// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAMusic.h"
#include "Engine/DeveloperSettings.h"
#include "DAAudioSettings.generated.h"

/**
 * Project Settings > Game > DarkAge Audio. Saved to Config/DefaultGame.ini. Which sound plays when is data:
 * Content/DarkAge/Data/Audio.json.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Audio"))
class DAAUDIO_API UDAAudioSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Ambience")
	bool bAmbienceEnabled = true;

	/** The mix, before the player's own ambience slider. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambience", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float AmbienceVolume = 0.7f;

	/** How long a sound of the surroundings takes to come and go, and how far a loop overlaps itself. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambience", meta = (ClampMin = "0.1", Units = "s"))
	float AmbienceFadeSeconds = 5.f;

	/** Town sounds fade out over this distance beyond a settlement's radius. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambience", meta = (ClampMin = "0.0", Units = "cm"))
	float TownFadeDistance = 4000.f;

	/** Sounds with a direction (a crow, an owl) can be heard this far away. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambience", meta = (ClampMin = "100.0", Units = "cm"))
	float OneShotFalloff = 8000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Music")
	bool bMusicEnabled = true;

	/** The mix, before the player's own music slider. */
	UPROPERTY(Config, EditAnywhere, Category = "Music", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float MusicVolume = 0.5f;

	/** Ambience is multiplied by this while fight music plays, to leave it room. */
	UPROPERTY(Config, EditAnywhere, Category = "Music", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AmbienceInFights = 0.6f;

	UPROPERTY(Config, EditAnywhere, Category = "Music", meta = (ShowOnlyInnerProperties))
	FDAMusicRules Music;
};
