// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUISettingsLogic.h"

#include "InputCoreTypes.h"

#define LOCTEXT_NAMESPACE "DAUISettingsLogic"

namespace DAUISettingsLogic
{
	int32 Cycle(int32 Index, int32 StepBy, int32 Num)
	{
		if (Num <= 0)
		{
			return 0;
		}
		const int32 Next = (Index + StepBy) % Num;
		return Next < 0 ? Next + Num : Next;
	}

	int32 Step(int32 Index, int32 StepBy, int32 Num)
	{
		if (Num <= 0)
		{
			return 0;
		}
		return FMath::Clamp(Index + StepBy, 0, Num - 1);
	}

	FText QualityName(int32 Level)
	{
		switch (Level)
		{
		case 0: return LOCTEXT("Low", "Low");
		case 1: return LOCTEXT("Medium", "Medium");
		case 2: return LOCTEXT("High", "High");
		case 3: return LOCTEXT("Epic", "Epic");
		case 4: return LOCTEXT("Cinematic", "Cinematic");
		default: return LOCTEXT("Custom", "Custom");
		}
	}

	FText WindowModeName(EWindowMode::Type Mode)
	{
		switch (Mode)
		{
		case EWindowMode::Fullscreen:         return LOCTEXT("Fullscreen", "Fullscreen");
		case EWindowMode::WindowedFullscreen: return LOCTEXT("Borderless", "Borderless window");
		case EWindowMode::Windowed:           return LOCTEXT("Windowed", "Windowed");
		default:                              return LOCTEXT("WindowOther", "Other");
		}
	}

	const TArray<EWindowMode::Type>& WindowModes()
	{
		static const TArray<EWindowMode::Type> Modes = { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };
		return Modes;
	}

	const TArray<float>& FrameLimits()
	{
		static const TArray<float> Limits = { 30.f, 60.f, 90.f, 120.f, 144.f, 165.f, 240.f, 0.f };
		return Limits;
	}

	FText FrameLimitName(float Fps)
	{
		if (Fps <= 0.f)
		{
			return LOCTEXT("Unlimited", "Unlimited");
		}
		return FText::Format(LOCTEXT("Fps", "{0} fps"), FText::AsNumber(FMath::RoundToInt(Fps)));
	}

	int32 FrameLimitIndex(const TArray<float>& Limits, float Fps)
	{
		if (Fps <= 0.f)
		{
			const int32 Unlimited = Limits.IndexOfByKey(0.f);
			return Unlimited != INDEX_NONE ? Unlimited : FMath::Max(0, Limits.Num() - 1);
		}
		int32 Best = 0;
		float BestGap = TNumericLimits<float>::Max();
		for (int32 i = 0; i < Limits.Num(); ++i)
		{
			if (Limits[i] <= 0.f)
			{
				continue;
			}
			const float Gap = FMath::Abs(Limits[i] - Fps);
			if (Gap < BestGap)
			{
				BestGap = Gap;
				Best = i;
			}
		}
		return Best;
	}

	FText Percent(float Value01)
	{
		const float Safe = FMath::IsNaN(Value01) ? 0.f : FMath::Clamp(Value01, 0.f, 1.f);
		return FText::Format(LOCTEXT("Percent", "{0}%"), FText::AsNumber(FMath::RoundToInt(Safe * 100.f)));
	}

	float StepVolume(float Value01, int32 Steps)
	{
		const float Safe = FMath::IsNaN(Value01) ? 0.f : Value01;
		const float Tenths = FMath::RoundToFloat(Safe * 10.f) + static_cast<float>(Steps);
		return FMath::Clamp(Tenths / 10.f, 0.f, 1.f);
	}

	float StepResolutionScale(float Percent, int32 Steps)
	{
		const float Safe = FMath::IsNaN(Percent) ? 100.f : Percent;
		const float Snapped = FMath::RoundToFloat(Safe / 5.f) * 5.f + 5.f * static_cast<float>(Steps);
		return FMath::Clamp(Snapped, 50.f, 100.f);
	}

	FText ResolutionName(const FIntPoint& Resolution)
	{
		return FText::Format(LOCTEXT("Resolution", "{0} x {1}"), FText::AsNumber(Resolution.X, &FNumberFormattingOptions::DefaultNoGrouping()),
			FText::AsNumber(Resolution.Y, &FNumberFormattingOptions::DefaultNoGrouping()));
	}

	int32 ResolutionIndex(const TArray<FIntPoint>& List, const FIntPoint& Resolution)
	{
		if (List.IsEmpty())
		{
			return INDEX_NONE;
		}
		const int32 Exact = List.IndexOfByKey(Resolution);
		if (Exact != INDEX_NONE)
		{
			return Exact;
		}
		const int64 Want = static_cast<int64>(Resolution.X) * Resolution.Y;
		int32 Best = 0;
		int64 BestGap = MAX_int64;
		for (int32 i = 0; i < List.Num(); ++i)
		{
			const int64 Gap = FMath::Abs(static_cast<int64>(List[i].X) * List[i].Y - Want);
			if (Gap < BestGap)
			{
				BestGap = Gap;
				Best = i;
			}
		}
		return Best;
	}

	bool IsBindableKey(const FKey& Key)
	{
		return Key.IsValid() && Key != EKeys::Escape && !Key.IsAxis1D() && !Key.IsAxis2D() && !Key.IsAxis3D() && !Key.IsTouch();
	}
}

#undef LOCTEXT_NAMESPACE
