// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DAUISettings.generated.h"

class UDAUITheme;
class UTexture2D;
class USoundClass;
class USoundMix;

/** Project Settings > Game > DarkAge UI. Which theme to use and how the map screen maps the world onto its picture. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge UI"))
class DAUI_API UDAUISettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAUISettings();

	virtual FName GetCategoryName() const override { return FName(TEXT("Game")); }

	/** The look of the screens. Unset or missing uses the plain built-in look. */
	UPROPERTY(Config, EditAnywhere, Category = "Theme", meta = (AllowedClasses = "/Script/DAUI.DAUITheme"))
	TSoftObjectPtr<UDAUITheme> Theme;

	/** Picture drawn behind the map. Unset draws a flat parchment colour. */
	UPROPERTY(Config, EditAnywhere, Category = "Map")
	TSoftObjectPtr<UTexture2D> MapTexture;

	/** World X/Y (cm) at the bottom-left corner of the map picture. */
	UPROPERTY(Config, EditAnywhere, Category = "Map")
	FVector2D WorldMin = FVector2D(-100000.0, -100000.0);

	/** World X/Y (cm) at the top-right corner of the map picture. X is north (up), Y is east (right). */
	UPROPERTY(Config, EditAnywhere, Category = "Map")
	FVector2D WorldMax = FVector2D(100000.0, 100000.0);

	/**
	 * Sound mix the settings screen pushes to set volumes. With no mix, only Master works (it scales the whole game).
	 * Each class below is optional; a slider whose class is unset still saves its value but changes nothing.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TSoftObjectPtr<USoundMix> VolumeMix;

	/** If set, Master uses this class through the mix instead of scaling the whole game. */
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TSoftObjectPtr<USoundClass> MasterClass;
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TSoftObjectPtr<USoundClass> MusicClass;
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TSoftObjectPtr<USoundClass> EffectsClass;
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TSoftObjectPtr<USoundClass> AmbientClass;
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TSoftObjectPtr<USoundClass> VoiceClass;
};
