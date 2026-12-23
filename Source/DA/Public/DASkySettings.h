// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DASkyLight.h"
#include "Engine/DeveloperSettings.h"
#include "DASkySettings.generated.h"

/**
 * Project Settings > Game > DarkAge Sky. Saved to Config/DefaultGame.ini.
 * How bright the sun and moon are and how thick the fog is. Read every frame, so changes show while playing in the editor.
 * What kinds of weather look like is under DarkAge World Environment; the night and Rootrot moods are on the mood director
 * in the level.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Sky"))
class DA_API UDASkySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Sky", meta = (ShowOnlyInnerProperties))
	FDASkyLightRules Light;
};
