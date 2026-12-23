// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "Engine/DataAsset.h"
#include "DAGraphicsPresets.generated.h"

class UGameUserSettings;

/** How a picture drawn below screen resolution is brought up to it. Also decides the anti-aliasing. */
UENUM(BlueprintType)
enum class EDAUpscaler : uint8
{
	/** The engine's older temporal upscaling. Softer, but the cheapest: for weak and integrated graphics. */
	Temporal,
	/** The engine's Temporal Super Resolution. Sharper, costs more. */
	TSR UMETA(DisplayName = "TSR"),
	/** AMD FSR. Needs AMD's FSR plugin in the project; without it TSR is used instead. */
	FSR UMETA(DisplayName = "FSR"),
};

/** One level per engine quality group: 0 Low, 1 Medium, 2 High, 3 Epic, 4 Cinematic. */
USTRUCT(BlueprintType)
struct DAUI_API FDAGraphicsLevels
{
	GENERATED_BODY()

	static constexpr int32 Num = 10;
	using FArray = TStaticArray<int32, Num>;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0", ClampMax = "4"))
	int32 ViewDistance = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0", ClampMax = "4"))
	int32 Shadows = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0", ClampMax = "4"))
	int32 Textures = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0", ClampMax = "4"))
	int32 Effects = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0", ClampMax = "4"))
	int32 AntiAliasing = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0", ClampMax = "4"))
	int32 PostProcess = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0", ClampMax = "4"))
	int32 Foliage = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0", ClampMax = "4"))
	int32 Shading = 2;

	/** Low and Medium leave Lumen off in the engine's own quality levels; High and up turn it on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0", ClampMax = "4"))
	int32 GlobalIllumination = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality", meta = (ClampMin = "0", ClampMax = "4"))
	int32 Reflections = 2;

	/** The levels in the order above, which is also the order of the rows on the settings screen. Clamped to 0..4. */
	FArray ToArray() const;
};

USTRUCT(BlueprintType)
struct DAUI_API FDAGraphicsPreset
{
	GENERATED_BODY()

	/** Fixed name that Slower Cards refers to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preset")
	FName Id;

	/** What players read on the settings screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preset")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preset")
	FDAGraphicsLevels Levels;

	/** Share of the screen's resolution the world is drawn at before upscaling. Lower is faster and softer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preset", meta = (ClampMin = "50.0", ClampMax = "100.0", Units = "Percent"))
	float ScreenPercentage = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preset")
	EDAUpscaler Upscaler = EDAUpscaler::TSR;

	/** Keep the savings under Project Settings > DarkAge Performance on (da.Perf.Enabled). Off only makes sense for screenshots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preset")
	bool bPerformanceSavings = true;

	/** Auto-detect picks this preset only with at least this much memory on the graphics card. An "8 GB" card reports a little less than 8. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auto-detect", meta = (ClampMin = "0.0"))
	float MinVideoMemoryGB = 0.f;

	/** ... and at least this much main memory. Windows reports a little less than what is fitted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auto-detect", meta = (ClampMin = "0.0"))
	float MinMemoryGB = 0.f;

	/** ... and at least this many processor cores (real ones, not threads). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auto-detect", meta = (ClampMin = "0"))
	int32 MinCores = 0;
};

/** Memory alone overrates old cards (a GTX 1080 has as much as an RTX 2080), so these cap what auto-detect picks for them. */
USTRUCT(BlueprintType)
struct DAUI_API FDASlowerCard
{
	GENERATED_BODY()

	/** Part of the card's name. * stands for anything, ? for one character. A space is added after the name, so "*RX 5?? *" is the RX 580 but not the RX 5700. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auto-detect")
	FString NamePattern;

	/** Id of the best preset to pick for it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auto-detect")
	FName HighestPreset;
};

/** What auto-detect looks at. */
struct DAUI_API FDAHardware
{
	FString GpuName;
	/** Memory on the graphics card itself. 0 = unknown. */
	float VideoMemoryGB = 0.f;
	float MemoryGB = 0.f;
	int32 Cores = 0;

	static FDAHardware Read();
};

/** Everything a preset sets, as edited on the settings screen. */
struct DAUI_API FDAGraphicsChoices
{
	FDAGraphicsLevels::FArray Levels{InPlace, 0};
	float ScreenPercentage = 100.f;
	EDAUpscaler Upscaler = EDAUpscaler::TSR;
	bool bPerformanceSavings = true;

	/** Hands the choices to the engine and the saved prefs. The caller still applies and saves the engine's settings. */
	void Apply(UGameUserSettings& Settings) const;

	static FDAGraphicsChoices ReadCurrent(const UGameUserSettings& Settings);
};

/**
 * The graphics presets and how one is picked for a computer. To retune: Content Browser > Miscellaneous > Data Asset >
 * DAGraphicsPresets, saved as the asset named in Project Settings > DarkAge UI > Graphics. A new asset starts with the
 * values below, which are also used while there is no asset.
 */
UCLASS(BlueprintType)
class DAUI_API UDAGraphicsPresets : public UDataAsset
{
	GENERATED_BODY()

public:
	UDAGraphicsPresets();

	/** Lightest first. The settings screen steps through them in this order; add or remove as you like. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presets", meta = (TitleProperty = "DisplayName"))
	TArray<FDAGraphicsPreset> Presets;

	/** Frame limits offered, in frames per second. 0 = unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presets")
	TArray<float> FrameLimits;

	/** Pick a preset for the computer the first time the game starts. Off = the engine's defaults until the player chooses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auto-detect")
	bool bDetectOnFirstLaunch = true;

	/** Picked when the graphics card does not say how much memory it has. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auto-detect")
	FName UnknownCardPreset;

	/** When several fit, the lowest preset counts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Auto-detect", meta = (TitleProperty = "NamePattern"))
	TArray<FDASlowerCard> SlowerCards;

	/** Console variable that turns the FSR plugin on. FSR is only offered where it exists. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FSR")
	FString FsrEnableVariable = TEXT("r.FidelityFX.FSR.Enabled");

	/** The plugin ignores the render scale and uses fixed steps instead: the closest one is set here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FSR")
	FString FsrQualityVariable = TEXT("r.FidelityFX.FSR.QualityMode");

	/** The asset from Project Settings, or the built-in values. */
	static const UDAGraphicsPresets& Get();

	/** The best preset the hardware meets, or INDEX_NONE if there are no presets. */
	int32 PickFor(const FDAHardware& Hardware) const;

	/** The preset with exactly these choices, or INDEX_NONE (shown as Custom). */
	int32 Find(const FDAGraphicsChoices& Choices) const;

	FDAGraphicsChoices ChoicesOf(int32 Index) const;

	bool IsUpscalerAvailable(EDAUpscaler Upscaler) const;

	/** FSR's quality mode closest to a render scale: 0 full, 1 = 67%, 2 = 59%, 3 = 50%. */
	static int32 FsrQualityMode(float ScreenPercentage);

private:
	int32 IndexOf(FName Id) const;
};
