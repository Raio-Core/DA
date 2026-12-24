// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAGraphicsPresets.h"

#include "DAUISettings.h"
#include "DAUISettingsLogic.h"
#include "DAUIUserPrefs.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "Misc/PackageName.h"
#include "RHI.h"
#include "RHIGlobals.h"

#define LOCTEXT_NAMESPACE "DAGraphicsPresets"

namespace DAGraphicsPrivate
{
	constexpr float BytesPerGB = 1024.f * 1024.f * 1024.f;

	/** Above the project's own renderer settings, below the command line and the console, so testing by hand still wins. */
	static void SetVariable(const FString& Name, int32 Value)
	{
		IConsoleVariable* Variable = Name.IsEmpty() ? nullptr : IConsoleManager::Get().FindConsoleVariable(*Name, false);
		if (Variable && Variable->GetInt() != Value)
		{
			Variable->Set(Value, ECVF_SetByGameOverride);
		}
	}
}

FDAGraphicsLevels::FArray FDAGraphicsLevels::ToArray() const
{
	const int32 Values[Num] = { ViewDistance, Shadows, Textures, Effects, AntiAliasing, PostProcess, Foliage, Shading, GlobalIllumination, Reflections };
	FArray Result{InPlace, 0};
	for (int32 i = 0; i < Num; ++i)
	{
		Result[i] = FMath::Clamp(Values[i], 0, DAUISettingsLogic::NumQualityLevels - 1);
	}
	return Result;
}

FDAHardware FDAHardware::Read()
{
	FDAHardware Result;
	Result.GpuName = GRHIGlobals.GpuInfo.AdapterName;
	Result.MemoryGB = static_cast<float>(FPlatformMemory::GetConstants().TotalPhysical) / DAGraphicsPrivate::BytesPerGB;
	Result.Cores = FPlatformMisc::NumberOfCores();
	if (GDynamicRHI)
	{
		FTextureMemoryStats Stats;
		RHIGetTextureMemoryStats(Stats);
		Result.VideoMemoryGB = FMath::Max(0.f, static_cast<float>(Stats.DedicatedVideoMemory) / DAGraphicsPrivate::BytesPerGB);
	}
	return Result;
}

FDAGraphicsChoices FDAGraphicsChoices::ReadCurrent(const UGameUserSettings& Settings)
{
	const UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
	FDAGraphicsChoices Result;
	Result.Levels[0] = Settings.GetViewDistanceQuality();
	Result.Levels[1] = Settings.GetShadowQuality();
	Result.Levels[2] = Settings.GetTextureQuality();
	Result.Levels[3] = Settings.GetVisualEffectQuality();
	Result.Levels[4] = Settings.GetAntiAliasingQuality();
	Result.Levels[5] = Settings.GetPostProcessingQuality();
	Result.Levels[6] = Settings.GetFoliageQuality();
	Result.Levels[7] = Settings.GetShadingQuality();
	Result.Levels[8] = Settings.GetGlobalIlluminationQuality();
	Result.Levels[9] = Settings.GetReflectionQuality();
	float Normalized = 1.f, Current = 100.f, Min = 50.f, Max = 100.f;
	Settings.GetResolutionScaleInformationEx(Normalized, Current, Min, Max);
	// 0 = nobody has chosen yet and the project's default applies.
	Result.ScreenPercentage = Current > 0.f ? Current : 100.f;
	Result.Upscaler = UDAGraphicsPresets::Get().IsUpscalerAvailable(Prefs.Upscaler) ? Prefs.Upscaler : EDAUpscaler::TSR;
	Result.bPerformanceSavings = Prefs.bPerformanceSavings;
	return Result;
}

void FDAGraphicsChoices::Apply(UGameUserSettings& Settings) const
{
	using namespace DAGraphicsPrivate;

	Settings.SetViewDistanceQuality(Levels[0]);
	Settings.SetShadowQuality(Levels[1]);
	Settings.SetTextureQuality(Levels[2]);
	Settings.SetVisualEffectQuality(Levels[3]);
	Settings.SetAntiAliasingQuality(Levels[4]);
	Settings.SetPostProcessingQuality(Levels[5]);
	Settings.SetFoliageQuality(Levels[6]);
	Settings.SetShadingQuality(Levels[7]);
	Settings.SetGlobalIlluminationQuality(Levels[8]);
	Settings.SetReflectionQuality(Levels[9]);
	Settings.SetResolutionScaleValueEx(ScreenPercentage);

	UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
	Prefs.Upscaler = Upscaler;
	Prefs.bPerformanceSavings = bPerformanceSavings;

	const UDAGraphicsPresets& Presets = UDAGraphicsPresets::Get();
	const bool bFsr = Upscaler == EDAUpscaler::FSR && Presets.IsUpscalerAvailable(EDAUpscaler::FSR);
	// 2 = temporal, 4 = TSR. The FSR plugin asks for TSR underneath it.
	SetVariable(TEXT("r.AntiAliasingMethod"), Upscaler == EDAUpscaler::Temporal ? 2 : 4);
	SetVariable(TEXT("r.TemporalAA.Upsampling"), 1);
	SetVariable(Presets.FsrEnableVariable, bFsr ? 1 : 0);
	if (bFsr)
	{
		SetVariable(Presets.FsrQualityVariable, UDAGraphicsPresets::FsrQualityMode(ScreenPercentage));
	}
	SetVariable(TEXT("da.Perf.Enabled"), bPerformanceSavings ? 1 : 0);
}

UDAGraphicsPresets::UDAGraphicsPresets()
{
	FrameLimits = DAUISettingsLogic::FrameLimits();
	UnknownCardPreset = TEXT("Low");

	auto Add = [this](const TCHAR* Id, const FText& Name, const FDAGraphicsLevels& Levels, float Scale, EDAUpscaler Upscaler,
		float VideoGB, float MemoryGB, int32 Cores)
	{
		FDAGraphicsPreset& Preset = Presets.AddDefaulted_GetRef();
		Preset.Id = Id;
		Preset.DisplayName = Name;
		Preset.Levels = Levels;
		Preset.ScreenPercentage = Scale;
		Preset.Upscaler = Upscaler;
		Preset.MinVideoMemoryGB = VideoGB;
		Preset.MinMemoryGB = MemoryGB;
		Preset.MinCores = Cores;
	};
	auto Every = [](int32 Level)
	{
		FDAGraphicsLevels Levels;
		Levels.ViewDistance = Levels.Shadows = Levels.Textures = Levels.Effects = Levels.AntiAliasing = Level;
		Levels.PostProcess = Levels.Foliage = Levels.Shading = Levels.GlobalIllumination = Levels.Reflections = Level;
		return Levels;
	};

	// Starting points, not measured yet.
	Add(TEXT("Potato"), LOCTEXT("Potato", "Potato"), Every(0), 50.f, EDAUpscaler::Temporal, 0.f, 0.f, 0);

	// The floor: GTX 1060 with 8 GB of main memory. No Lumen.
	FDAGraphicsLevels Low = Every(1);
	Low.GlobalIllumination = 0;
	Low.Reflections = 0;
	Add(TEXT("Low"), LOCTEXT("Low", "Low"), Low, 65.f, EDAUpscaler::Temporal, 2.8f, 7.f, 4);

	// Everything High except what needs Lumen, which older cards do not run well.
	FDAGraphicsLevels Medium = Every(2);
	Medium.PostProcess = 1;
	Medium.GlobalIllumination = 1;
	Medium.Reflections = 1;
	Add(TEXT("Medium"), LOCTEXT("Medium", "Medium"), Medium, 70.f, EDAUpscaler::TSR, 5.5f, 11.f, 4);

	// About an RTX 2080 Super laptop with 16 GB.
	FDAGraphicsLevels High = Every(2);
	High.ViewDistance = 3;
	High.Textures = 3;
	High.AntiAliasing = 3;
	Add(TEXT("High"), LOCTEXT("High", "High"), High, 70.f, EDAUpscaler::TSR, 7.5f, 14.f, 6);

	Add(TEXT("Ultra"), LOCTEXT("Ultra", "Ultra"), Every(3), 80.f, EDAUpscaler::TSR, 11.f, 14.f, 8);

	const TPair<const TCHAR*, const TCHAR*> Caps[] = {
		// Integrated graphics share main memory, and some set aside a lot of it and look like a real card.
		{ TEXT("*Intel*HD Graphics*"), TEXT("Potato") },
		{ TEXT("*Intel*Iris*"), TEXT("Potato") },
		{ TEXT("*Radeon(TM) Graphics*"), TEXT("Potato") },
		{ TEXT("*Radeon Graphics*"), TEXT("Potato") },
		{ TEXT("*Vega ? Graphics*"), TEXT("Potato") },
		{ TEXT("*Vega ?? Graphics*"), TEXT("Potato") },
		{ TEXT("*Radeon ???M *"), TEXT("Potato") },
		{ TEXT("*GTX 9*"), TEXT("Low") },
		{ TEXT("*GTX 105*"), TEXT("Low") },
		{ TEXT("*GTX 106*"), TEXT("Low") },
		// Epic lists RTX 20 and RX 6000 as the first cards for Lumen, so older ones stop at Medium.
		{ TEXT("*GTX *"), TEXT("Medium") },
		{ TEXT("*RX 4?? *"), TEXT("Medium") },
		{ TEXT("*RX 5?? *"), TEXT("Medium") },
		{ TEXT("*RX 5??? *"), TEXT("Medium") },
		{ TEXT("*RX Vega*"), TEXT("Medium") },
	};
	for (const TPair<const TCHAR*, const TCHAR*>& Cap : Caps)
	{
		FDASlowerCard& Card = SlowerCards.AddDefaulted_GetRef();
		Card.NamePattern = Cap.Key;
		Card.HighestPreset = Cap.Value;
	}
}

const UDAGraphicsPresets& UDAGraphicsPresets::Get()
{
	const TSoftObjectPtr<UDAGraphicsPresets>& Asset = GetDefault<UDAUISettings>()->GraphicsPresets;
	if (!Asset.IsNull() && FPackageName::DoesPackageExist(Asset.ToSoftObjectPath().GetLongPackageName()))
	{
		if (const UDAGraphicsPresets* Loaded = Asset.LoadSynchronous())
		{
			return *Loaded;
		}
	}
	return *GetDefault<UDAGraphicsPresets>();
}

int32 UDAGraphicsPresets::IndexOf(FName Id) const
{
	return Presets.IndexOfByPredicate([Id](const FDAGraphicsPreset& Preset) { return Preset.Id == Id; });
}

int32 UDAGraphicsPresets::PickFor(const FDAHardware& Hardware) const
{
	if (Presets.IsEmpty())
	{
		return INDEX_NONE;
	}
	const bool bKnownCard = Hardware.VideoMemoryGB > 0.f;
	int32 Best = 0;
	for (int32 i = 0; i < Presets.Num(); ++i)
	{
		const FDAGraphicsPreset& Preset = Presets[i];
		if ((!bKnownCard || Hardware.VideoMemoryGB >= Preset.MinVideoMemoryGB)
			&& Hardware.MemoryGB >= Preset.MinMemoryGB
			&& Hardware.Cores >= Preset.MinCores)
		{
			Best = i;
		}
	}

	auto CapAt = [this, &Best](FName Id)
	{
		const int32 Cap = IndexOf(Id);
		if (Cap != INDEX_NONE)
		{
			Best = FMath::Min(Best, Cap);
		}
	};
	if (!bKnownCard)
	{
		CapAt(UnknownCardPreset);
	}
	const FString Name = Hardware.GpuName.TrimStartAndEnd() + TEXT(" ");
	for (const FDASlowerCard& Card : SlowerCards)
	{
		if (!Card.NamePattern.IsEmpty() && Name.MatchesWildcard(Card.NamePattern))
		{
			CapAt(Card.HighestPreset);
		}
	}
	return Best;
}

FDAGraphicsChoices UDAGraphicsPresets::ChoicesOf(int32 Index) const
{
	FDAGraphicsChoices Result;
	if (Presets.IsValidIndex(Index))
	{
		const FDAGraphicsPreset& Preset = Presets[Index];
		Result.Levels = Preset.Levels.ToArray();
		Result.ScreenPercentage = FMath::Clamp(Preset.ScreenPercentage, 50.f, 100.f);
		Result.Upscaler = IsUpscalerAvailable(Preset.Upscaler) ? Preset.Upscaler : EDAUpscaler::TSR;
		Result.bPerformanceSavings = Preset.bPerformanceSavings;
	}
	return Result;
}

int32 UDAGraphicsPresets::Find(const FDAGraphicsChoices& Choices) const
{
	for (int32 i = 0; i < Presets.Num(); ++i)
	{
		const FDAGraphicsChoices Preset = ChoicesOf(i);
		bool bSame = Preset.Upscaler == Choices.Upscaler && Preset.bPerformanceSavings == Choices.bPerformanceSavings
			&& FMath::IsNearlyEqual(Preset.ScreenPercentage, Choices.ScreenPercentage, 0.5f);
		for (int32 Level = 0; bSame && Level < FDAGraphicsLevels::Num; ++Level)
		{
			bSame = Preset.Levels[Level] == Choices.Levels[Level];
		}
		if (bSame)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

bool UDAGraphicsPresets::IsUpscalerAvailable(EDAUpscaler Upscaler) const
{
	return Upscaler != EDAUpscaler::FSR
		|| (!FsrEnableVariable.IsEmpty() && IConsoleManager::Get().FindConsoleVariable(*FsrEnableVariable, false) != nullptr);
}

int32 UDAGraphicsPresets::FsrQualityMode(float ScreenPercentage)
{
	static constexpr float Scales[] = { 100.f, 66.7f, 58.8f, 50.f };
	int32 Best = 0;
	for (int32 i = 1; i < UE_ARRAY_COUNT(Scales); ++i)
	{
		if (FMath::Abs(Scales[i] - ScreenPercentage) < FMath::Abs(Scales[Best] - ScreenPercentage))
		{
			Best = i;
		}
	}
	return Best;
}

#undef LOCTEXT_NAMESPACE
