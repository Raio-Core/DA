// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "DAUIWeatherSettings.generated.h"

/** When the chat tips about cold and wet appear. */
UENUM(BlueprintType)
enum class EDAWeatherTipFrequency : uint8
{
	Never,
	/** Once on this computer, then never again. */
	FirstTimeOnly,
	/** Once each time the player enters a world. */
	EveryLogin,
};

/** One of the small weather signs. */
USTRUCT(BlueprintType)
struct DAUI_API FDAUIWeatherSign
{
	GENERATED_BODY()

	FDAUIWeatherSign() = default;
	explicit FDAUIWeatherSign(const FLinearColor& InColor) : Color(InColor) {}

	UPROPERTY(EditAnywhere, Category = "Sign")
	bool bShow = true;

	/** Your own picture, tinted by Color. Empty draws a simple shape (snowflake, drop, flame). */
	UPROPERTY(EditAnywhere, Category = "Sign")
	FSlateBrush Icon;

	/** The cold sign uses the meter's colours instead. */
	UPROPERTY(EditAnywhere, Category = "Sign")
	FLinearColor Color = FLinearColor::White;

	/** Moves just this sign, in pixels before UI scale, on top of its place in the row. */
	UPROPERTY(EditAnywhere, Category = "Sign")
	FVector2D Nudge = FVector2D::ZeroVector;
};

/** Project Settings > DarkAge UI > Weather: how the HUD tells a player they are cold, wet or warming up. Read every frame, so edits show while playing. */
USTRUCT(BlueprintType)
struct DAUI_API FDAUIWeatherSettings
{
	GENERATED_BODY()

	/** Turns off everything below. */
	UPROPERTY(EditAnywhere, Category = "Weather")
	bool bShowWeatherSigns = true;

	// ---- Where ----

	/** Offsets below are measured from the right end of the stamina bar. Off = from ScreenAnchor. */
	UPROPERTY(EditAnywhere, Category = "Weather")
	bool bBesideStaminaBar = true;

	/** A point on the screen, 0..1 (0,0 = top left, 1,1 = bottom right). */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "!bBesideStaminaBar"))
	FVector2D ScreenAnchor = FVector2D(0.5, 0.9);

	/** Centre-left of the first icon, pixels before UI scale. */
	UPROPERTY(EditAnywhere, Category = "Weather")
	FVector2D IconOffset = FVector2D(10.0, -6.0);

	/** From one icon to the next. (32, 0) is a row to the right, (0, -32) a column upwards. Only signs that are on take a place. */
	UPROPERTY(EditAnywhere, Category = "Weather")
	FVector2D IconStep = FVector2D(32.0, 0.0);

	UPROPERTY(EditAnywhere, Category = "Weather", meta = (ClampMin = "8.0", UIMax = "96.0"))
	float IconSize = 26.f;

	/** The dark disc behind each icon. */
	UPROPERTY(EditAnywhere, Category = "Weather")
	FLinearColor IconBackground = FLinearColor(0.035f, 0.024f, 0.016f, 0.75f);

	UPROPERTY(EditAnywhere, Category = "Weather")
	FDAUIWeatherSign ColdSign;

	UPROPERTY(EditAnywhere, Category = "Weather")
	FDAUIWeatherSign WetSign = FDAUIWeatherSign(FLinearColor(0.30f, 0.55f, 0.95f));

	/** Shown while a hot meal or a fire is warming the player. */
	UPROPERTY(EditAnywhere, Category = "Weather")
	FDAUIWeatherSign HotSign = FDAUIWeatherSign(FLinearColor(1.0f, 0.50f, 0.15f));

	/** A fire only shows the hot sign while there is cold or wet to drive out, so it is not on in every town. */
	UPROPERTY(EditAnywhere, Category = "Weather")
	bool bFireNeedsColdOrWet = true;

	/** Wetness (0..1) at which the wet sign appears. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float WetAt = 0.12f;

	// ---- Exposure meter: fills as cold builds ----

	UPROPERTY(EditAnywhere, Category = "Weather")
	bool bShowMeter = true;

	/** Top left of the meter, from the same point as the icons. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowMeter"))
	FVector2D MeterOffset = FVector2D(10.0, 12.0);

	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowMeter"))
	FVector2D MeterSize = FVector2D(110.0, 6.0);

	/** Cold (0..1) at which the cold sign and the meter appear. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float ChillyAt = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Weather", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float ColdAt = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Weather", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float FreezingAt = 0.75f;

	UPROPERTY(EditAnywhere, Category = "Weather")
	FLinearColor ChillyColor = FLinearColor(0.70f, 0.85f, 0.95f);

	UPROPERTY(EditAnywhere, Category = "Weather")
	FLinearColor ColdColor = FLinearColor(0.35f, 0.70f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "Weather")
	FLinearColor FreezingColor = FLinearColor(0.75f, 0.45f, 1.0f);

	/** Marks on the meter where Cold and Freezing begin. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowMeter"))
	bool bShowMeterMarks = true;

	/** "Chilly", "Cold" or "Freezing" under the meter. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowMeter"))
	bool bShowMeterLabel = true;

	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowMeter && bShowMeterLabel", ClampMin = "6", UIMax = "24"))
	int32 MeterFontSize = 10;

	// ---- Breath frost on the screen edges ----

	UPROPERTY(EditAnywhere, Category = "Weather")
	bool bShowFrost = true;

	/** Cold (0..1) at which frost starts to show. It is thickest at 1. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowFrost", ClampMin = "0.0", ClampMax = "0.99"))
	float FrostAt = 0.35f;

	/** How solid the frost is at the very edge when fully cold. 0 = none, 1 = opaque. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowFrost", ClampMin = "0.0", ClampMax = "1.0"))
	float FrostIntensity = 0.45f;

	/** How far it reaches in when fully cold, as a share of the screen's shorter side. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowFrost", ClampMin = "0.01", ClampMax = "0.5"))
	float FrostReach = 0.16f;

	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowFrost"))
	FLinearColor FrostColor = FLinearColor(0.82f, 0.92f, 1.0f);

	/** Ice needles growing in from the edges, in small fans. 0 = soft frost only. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowFrost", ClampMin = "0", ClampMax = "600"))
	int32 FrostNeedles = 210;

	/** Your own full-screen picture or UI material, tinted by Frost Color. Set, it replaces the built-in frost and needles. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowFrost"))
	FSlateBrush FrostPicture;

	/** Seconds from one breath to the next. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowFrost", ClampMin = "0.5", UIMax = "10.0", Units = "s"))
	float BreathSeconds = 4.f;

	/** How much the frost swells and fades with each breath. 0 = steady, 1 = gone between breaths. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (EditCondition = "bShowFrost", ClampMin = "0.0", ClampMax = "1.0"))
	float BreathStrength = 0.45f;

	// ---- Chat tips ----

	UPROPERTY(EditAnywhere, Category = "Weather")
	EDAWeatherTipFrequency TipFrequency = EDAWeatherTipFrequency::FirstTimeOnly;

	/** Sent to chat, to this player only, when the cold sign first appears. Empty = no tip. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (MultiLine = true))
	FText ColdTip = NSLOCTEXT("DAUIWeather", "ColdTip", "You are getting cold. Cold lowers your stamina and slows its return. A fire, warm clothes or a hot meal will help.");

	/** The same for the wet sign. */
	UPROPERTY(EditAnywhere, Category = "Weather", meta = (MultiLine = true))
	FText WetTip = NSLOCTEXT("DAUIWeather", "WetTip", "You are getting wet. Being wet slows your stamina and makes the cold bite harder. Find a roof, and dry off by a fire.");
};
