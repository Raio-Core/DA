// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"

/** Pure helpers for the settings screen, testable without a world or a window. */
namespace DAUISettingsLogic
{
	/** Index + Step, wrapping round both ends. Num <= 0 gives 0. */
	DAUI_API int32 Cycle(int32 Index, int32 Step, int32 Num);

	/** Index + Step, stopping at both ends. Num <= 0 gives 0. */
	DAUI_API int32 Step(int32 Index, int32 Step, int32 Num);

	/** Engine scalability level (0 Low .. 4 Cinematic, -1 custom) as a word. */
	DAUI_API FText QualityName(int32 Level);

	/** Number of scalability levels the screen offers (Low, Medium, High, Epic, Cinematic). */
	constexpr int32 NumQualityLevels = 5;

	DAUI_API FText WindowModeName(EWindowMode::Type Mode);

	/** Window modes in the order the screen cycles through them. */
	DAUI_API const TArray<EWindowMode::Type>& WindowModes();

	/** Frame limits offered unless UDAGraphicsPresets says otherwise, in frames per second; 0 means no limit. */
	DAUI_API const TArray<float>& FrameLimits();

	/** "60 fps" or "Unlimited". */
	DAUI_API FText FrameLimitName(float Fps);

	/** Index into Limits of the closest entry to Fps. Unlimited (0 or less) maps to the unlimited entry, or the last one if there is none. */
	DAUI_API int32 FrameLimitIndex(const TArray<float>& Limits, float Fps);
	inline int32 FrameLimitIndex(float Fps) { return FrameLimitIndex(FrameLimits(), Fps); }

	/** Volume as a whole percentage, "80%". Input is clamped to 0..1. */
	DAUI_API FText Percent(float Value01);

	/** Volume moved by Steps tenths, clamped to 0..1 and snapped to the nearest tenth so repeated presses stay clean. */
	DAUI_API float StepVolume(float Value01, int32 Steps);

	/** Resolution scale (percent of screen resolution) moved by Steps of 5, clamped to 50..100. */
	DAUI_API float StepResolutionScale(float Percent, int32 Steps);

	/** "1920 x 1080". */
	DAUI_API FText ResolutionName(const FIntPoint& Resolution);

	/** Index of Resolution in List, or of the nearest by pixel count, or INDEX_NONE for an empty list. */
	DAUI_API int32 ResolutionIndex(const TArray<FIntPoint>& List, const FIntPoint& Resolution);

	/** True if Key may be bound to a screen hotkey: not empty, not a mouse axis, not Escape (Escape always closes). */
	DAUI_API bool IsBindableKey(const FKey& Key);
}
