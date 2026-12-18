// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DAUISettings.generated.h"

class UDAUITheme;
class UDAUIPartyFrame;
class UTexture2D;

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

	/** The party frame on the HUD. Set a Blueprint subclass of DAUIPartyFrame to restyle it; unset uses the C++ one. */
	UPROPERTY(Config, EditAnywhere, Category = "HUD")
	TSoftClassPtr<UDAUIPartyFrame> PartyFrameClass;

	/** Picture drawn behind the map. Unset draws a flat parchment colour. */
	UPROPERTY(Config, EditAnywhere, Category = "Map")
	TSoftObjectPtr<UTexture2D> MapTexture;

	/** World X/Y (cm) at the bottom-left corner of the map picture. */
	UPROPERTY(Config, EditAnywhere, Category = "Map")
	FVector2D WorldMin = FVector2D(-100000.0, -100000.0);

	/** World X/Y (cm) at the top-right corner of the map picture. X is north (up), Y is east (right). */
	UPROPERTY(Config, EditAnywhere, Category = "Map")
	FVector2D WorldMax = FVector2D(100000.0, 100000.0);
};
