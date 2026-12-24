// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Loop/DAUICraftingLogic.h"
#include "DAUIWeatherSettings.h"
#include "InputCoreTypes.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DAUISettings.generated.h"

class UDAUITheme;
class UDAUIPartyFrame;
class UDAGraphicsPresets;
class UTexture2D;
class USoundClass;
class USoundMix;

UENUM(BlueprintType)
enum class EDAColorBlindMode : uint8
{
	Default,
	Deuteranopia,
	Protanopia,
	Tritanopia,
	HighContrast
};

/** Keys that work only in build mode. They are taken from the character while it is on. */
USTRUCT()
struct DAUI_API FDAUIBuildKeys
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building")
	FKey Place = EKeys::LeftMouseButton;

	/** Takes down the piece looked at, or gives up an empty plot. */
	UPROPERTY(EditAnywhere, Category = "Building")
	FKey TakeDown = EKeys::X;

	UPROPERTY(EditAnywhere, Category = "Building")
	FKey NextPiece = EKeys::MouseScrollDown;

	UPROPERTY(EditAnywhere, Category = "Building")
	FKey PreviousPiece = EKeys::MouseScrollUp;

	UPROPERTY(EditAnywhere, Category = "Building")
	FKey NextMaterial = EKeys::T;

	UPROPERTY(EditAnywhere, Category = "Building")
	FKey Turn = EKeys::R;

	UPROPERTY(EditAnywhere, Category = "Building")
	FKey PayUpkeep = EKeys::P;
};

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

	/** Graphics presets, frame limits and auto-detect rules. Unset or missing uses the built-in ones. */
	UPROPERTY(Config, EditAnywhere, Category = "Graphics", meta = (AllowedClasses = "/Script/DAUI.DAGraphicsPresets"))
	TSoftObjectPtr<UDAGraphicsPresets> GraphicsPresets;

	/** The party frame on the HUD. Set a Blueprint subclass of DAUIPartyFrame to restyle it; unset uses the C++ one. */
	UPROPERTY(Config, EditAnywhere, Category = "HUD")
	TSoftClassPtr<UDAUIPartyFrame> PartyFrameClass;

	/** While the player has someone to escort, show the next step with an arrow and the distance to it at the top of the HUD. */
	UPROPERTY(Config, EditAnywhere, Category = "HUD|Escort")
	bool bShowEscortMarker = true;

	/** Where that line sits: pixels from the top centre of the screen. */
	UPROPERTY(Config, EditAnywhere, Category = "HUD|Escort", meta = (EditCondition = "bShowEscortMarker"))
	FVector2D EscortMarkerOffset = FVector2D(0.0, 96.0);

	/** Size of its arrow in pixels. */
	UPROPERTY(Config, EditAnywhere, Category = "HUD|Escort", meta = (ClampMin = "8.0", UIMax = "64.0", EditCondition = "bShowEscortMarker"))
	float EscortArrowSize = 24.f;

	/** Picture drawn behind the map. Unset draws a flat parchment colour. */
	UPROPERTY(Config, EditAnywhere, Category = "Map")
	TSoftObjectPtr<UTexture2D> MapTexture;

	/** World X/Y (cm) at the bottom-left corner of the map picture. */
	UPROPERTY(Config, EditAnywhere, Category = "Map")
	FVector2D WorldMin = FVector2D(-100000.0, -100000.0);

	// ---- NPC nameplates ----

	/** Show names over NPC bodies. */
	UPROPERTY(Config, EditAnywhere, Category = "Nameplates")
	bool bShowNpcNameplates = true;

	/** Names show within this distance of the camera's pawn. */
	UPROPERTY(Config, EditAnywhere, Category = "Nameplates", meta = (ClampMin = "100.0", Units = "cm"))
	float NameplateRange = 1500.f;

	/** Names fade out over this last stretch of NameplateRange. */
	UPROPERTY(Config, EditAnywhere, Category = "Nameplates", meta = (ClampMin = "0.0", Units = "cm"))
	float NameplateFadeDistance = 400.f;

	/** Most names on screen at once; the nearest win. */
	UPROPERTY(Config, EditAnywhere, Category = "Nameplates", meta = (ClampMin = "1", UIMax = "60"))
	int32 MaxNameplates = 20;

	/** Height of the name above the body's origin (capsule centre). */
	UPROPERTY(Config, EditAnywhere, Category = "Nameplates", meta = (Units = "cm"))
	float NameplateHeight = 120.f;

	UPROPERTY(Config, EditAnywhere, Category = "Nameplates", meta = (ClampMin = "6", UIMax = "32"))
	int32 NameplateFontSize = 13;

	/** Hide names of bodies behind walls or terrain (one line trace per visible name, a few times a second). */
	UPROPERTY(Config, EditAnywhere, Category = "Nameplates")
	bool bNameplatesNeedLineOfSight = true;

	/** Show what an NPC says when it greets you ("Good day to you.") under its name for a few seconds. */
	UPROPERTY(Config, EditAnywhere, Category = "Nameplates")
	bool bShowNpcGreetings = true;

	// ---- Weather ----

	/** The cold, wet and warm signs, the exposure meter, frost on the screen edges and the first chat tip. What the cold does is DarkAge Weather. */
	UPROPERTY(Config, EditAnywhere, Category = "Weather", meta = (ShowOnlyInnerProperties))
	FDAUIWeatherSettings Weather;

	// ---- Talking ----

	/** The talk window closes when the player walks this far from the NPC. */
	UPROPERTY(Config, EditAnywhere, Category = "Talking", meta = (ClampMin = "100.0", Units = "cm"))
	float TalkWalkAwayDistance = 600.f;

	// ---- Crafting screen ----

	/** Which recipes a station lists when it opens. The player can switch. */
	UPROPERTY(Config, EditAnywhere, Category = "Crafting")
	EDAUICraftFilter CraftingDefaultFilter = EDAUICraftFilter::WithinSkill;

	/** "Within my skill" also lists recipes up to this many levels above the player, as something to work towards. -1 = all of them. */
	UPROPERTY(Config, EditAnywhere, Category = "Crafting", meta = (ClampMin = "-1", UIMax = "100"))
	int32 CraftingLookAheadLevels = 15;

	UPROPERTY(Config, EditAnywhere, Category = "Crafting")
	EDAUICraftSort CraftingSort = EDAUICraftSort::ReadyFirst;

	/** Size of the whole crafting window. */
	UPROPERTY(Config, EditAnywhere, Category = "Crafting", meta = (ClampMin = "300.0"))
	FVector2D CraftingWindowSize = FVector2D(900.0, 640.0);

	/** Width of the recipe list; the details take the rest. */
	UPROPERTY(Config, EditAnywhere, Category = "Crafting", meta = (ClampMin = "150.0"))
	float CraftingListWidth = 340.f;

	/** Recipe and material icons. The chosen recipe's own icon is drawn 1.75 times this size. */
	UPROPERTY(Config, EditAnywhere, Category = "Crafting", meta = (ClampMin = "8.0", UIMax = "96.0"))
	float CraftingIconSize = 32.f;

	/** Item icons in market, merchant and loot rows. */
	UPROPERTY(Config, EditAnywhere, Category = "Trading", meta = (ClampMin = "8.0", UIMax = "96.0"))
	float TradeRowIconSize = 28.f;
	// ---- Building ----

	/** Build mode itself is a player hotkey (G by default). What may be built is in Project Settings > DarkAge Building. */
	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (ShowOnlyInnerProperties))
	FDAUIBuildKeys BuildKeys;
	// ---- Death replay (what is recorded and sent is in DarkAge Combat > Death Replay) ----

	/** Play once the player is on their feet again. Off = at once, over the body. */
	UPROPERTY(Config, EditAnywhere, Category = "Death Replay")
	bool bDeathReplayOnWaking = true;

	/** 1 = as fast as it happened, 0.5 = half speed. */
	UPROPERTY(Config, EditAnywhere, Category = "Death Replay", meta = (ClampMin = "0.05", ClampMax = "4.0"))
	float DeathReplaySpeed = 0.5f;

	/** Starts this long before the first blow and skips the quiet before it. */
	UPROPERTY(Config, EditAnywhere, Category = "Death Replay", meta = (ClampMin = "0.0", Units = "s"))
	float DeathReplayLeadSeconds = 1.5f;

	/** How long the finished replay stays up before it closes itself. */
	UPROPERTY(Config, EditAnywhere, Category = "Death Replay", meta = (ClampMin = "0.0", Units = "s"))
	float DeathReplayHoldSeconds = 8.f;

	/** Show how each blow's damage was worked out: weapon, armour, criticals. Off = only what it cost. */
	UPROPERTY(Config, EditAnywhere, Category = "Death Replay")
	bool bDeathReplayShowMaths = true;

	/** End with one sentence on what would have helped, when a rule fits. */
	UPROPERTY(Config, EditAnywhere, Category = "Death Replay")
	bool bDeathReplayShowLesson = true;

	/** Close it if the player is hit while watching. */
	UPROPERTY(Config, EditAnywhere, Category = "Death Replay")
	bool bDeathReplayClosesWhenHit = true;

	/** Blows listed at once; the newest stay. */
	UPROPERTY(Config, EditAnywhere, Category = "Death Replay", meta = (ClampMin = "1", ClampMax = "20"))
	int32 DeathReplayRows = 6;

	/** Most ground the plan shows, from its middle to its edge. Blows from further away come in from the edge. */
	UPROPERTY(Config, EditAnywhere, Category = "Death Replay", meta = (ClampMin = "300.0", Units = "cm"))
	float DeathReplayViewRadius = 2500.f;

	/** Closes the replay. Escape does too. */
	UPROPERTY(Config, EditAnywhere, Category = "Death Replay")
	FKey DeathReplaySkipKey = EKeys::BackSpace;

	/** Plays it again while it is up. */
	UPROPERTY(Config, EditAnywhere, Category = "Death Replay")
	FKey DeathReplayAgainKey = EKeys::R;

	// ---- Accessibility ----

	/** Show subtitles for NPC barks and greetings. */
	UPROPERTY(Config, EditAnywhere, Category = "Accessibility")
	bool bShowBarkSubtitles = true;

	/** Colour-blind friendly palette for zone risk areas and enemy markers. */
	UPROPERTY(Config, EditAnywhere, Category = "Accessibility")
	EDAColorBlindMode ColorBlindMode = EDAColorBlindMode::Default;

	/** Scale factor applied to HUD/UI text sizes (1.0 = normal, 1.15 = large, 1.30 = extra large). */
	UPROPERTY(Config, EditAnywhere, Category = "Accessibility", meta = (ClampMin = "0.85", ClampMax = "1.50"))
	float UiTextScale = 1.0f;

	static FLinearColor GetZoneRiskColor(EDAZoneRiskTier Tier, EDAColorBlindMode Mode);
	static FLinearColor GetEnemyMarkerColor(EDAColorBlindMode Mode);

	/** World X/Y (cm) at the top-right corner of the map picture. X is north (up), Y is east (right). */
	UPROPERTY(Config, EditAnywhere, Category = "Map")
	FVector2D WorldMax = FVector2D(100000.0, 100000.0);

	/**
	 * Sound mix the settings screen pushes to set volumes. With no mix, only Master works (it scales the whole game).
	 * Each class below is optional; a volume whose class is unset still saves its value but changes nothing.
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
