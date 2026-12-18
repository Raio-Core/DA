// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIMinimapTypes.h"
#include "Engine/DeveloperSettings.h"
#include "DAUISettings.generated.h"

class UDAUIMinimap;
class UDAUITheme;
class UTexture2D;

/** Project Settings > Game > DarkAge UI. Which theme to use, how the map screen maps the world onto its picture, and the HUD minimap. */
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

	/** Show the minimap on the HUD. Players can still hide their own with N. */
	UPROPERTY(Config, EditAnywhere, Category = "Minimap")
	bool bMinimapEnabled = true;

	/** The minimap widget class; set a Blueprint subclass here to change its colours and sizes. Unset uses the C++ class. */
	UPROPERTY(Config, EditAnywhere, Category = "Minimap")
	TSoftClassPtr<UDAUIMinimap> MinimapClass;

	/** What is drawn under the markers. Scene Capture needs no art; Map Texture uses the picture above. */
	UPROPERTY(Config, EditAnywhere, Category = "Minimap")
	EDAMinimapBackground MinimapBackground = EDAMinimapBackground::SceneCapture;

	/** Scene Capture: texture size in pixels. 512 is sharp at the default minimap size. */
	UPROPERTY(Config, EditAnywhere, Category = "Minimap", meta = (ClampMin = "64", ClampMax = "2048"))
	int32 MinimapCaptureResolution = 512;

	/** Scene Capture: seconds between pictures. Lower is smoother and costs more. */
	UPROPERTY(Config, EditAnywhere, Category = "Minimap", meta = (ClampMin = "0.02", Units = "s"))
	float MinimapCaptureInterval = 0.1f;

	/** Scene Capture: how high above the player the camera floats. Must clear the tallest hills nearby. */
	UPROPERTY(Config, EditAnywhere, Category = "Minimap", meta = (ClampMin = "1000.0", Units = "cm"))
	float MinimapCaptureHeight = 50000.f;

	/** Scene Capture: on draws the lit scene (dark at night); off draws plain surface colours, readable at any hour. */
	UPROPERTY(Config, EditAnywhere, Category = "Minimap")
	bool bMinimapCaptureLit = false;

	/** Distance from the player to the minimap's edge before any zoom, and how far zoom can go each way. */
	UPROPERTY(Config, EditAnywhere, Category = "Minimap", meta = (ClampMin = "100.0", Units = "cm"))
	float MinimapDefaultRadius = 6000.f;
	UPROPERTY(Config, EditAnywhere, Category = "Minimap", meta = (ClampMin = "100.0", Units = "cm"))
	float MinimapMinRadius = 1500.f;
	UPROPERTY(Config, EditAnywhere, Category = "Minimap", meta = (ClampMin = "100.0", Units = "cm"))
	float MinimapMaxRadius = 30000.f;

	/**
	 * Draw other players as dots. Off by default, like the map screen: in open PvP a minimap that shows players is a
	 * radar. NPCs, animals and enemies are always drawn.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Minimap")
	bool bMinimapShowOtherPlayers = false;
};
