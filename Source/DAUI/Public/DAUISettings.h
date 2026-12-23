// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DAUISettings.generated.h"

class UDAUITheme;
class UDAUIPartyFrame;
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

	// ---- Talking ----

	/** The talk window closes when the player walks this far from the NPC. */
	UPROPERTY(Config, EditAnywhere, Category = "Talking", meta = (ClampMin = "100.0", Units = "cm"))
	float TalkWalkAwayDistance = 600.f;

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
