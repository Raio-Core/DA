// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIUserPrefs.h"

#include "DAUISettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "DAAudioVolumes.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

#define LOCTEXT_NAMESPACE "DAUIUserPrefs"

UDAUIUserPrefs::UDAUIUserPrefs()
{
	ResetHotkeys();
}

FKey UDAUIUserPrefs::DefaultHotkey(EDAUIHotkey Which)
{
	switch (Which)
	{
	case EDAUIHotkey::Interact:  return EKeys::E;
	case EDAUIHotkey::Character: return EKeys::I;
	case EDAUIHotkey::Market:    return EKeys::B;
	case EDAUIHotkey::Map:       return EKeys::M;
	case EDAUIHotkey::Bounties:  return EKeys::J;
	case EDAUIHotkey::Quests:    return EKeys::L;
	case EDAUIHotkey::Hirelings: return EKeys::H;
	case EDAUIHotkey::Build:     return EKeys::G;
	case EDAUIHotkey::DismissHint: return EKeys::BackSpace;
	case EDAUIHotkey::Steal:     return EKeys::U;
	default:                     return EKeys::Invalid;
	}
}

FText UDAUIUserPrefs::HotkeyName(EDAUIHotkey Which)
{
	switch (Which)
	{
	case EDAUIHotkey::Interact:  return LOCTEXT("Interact", "Interact / talk");
	case EDAUIHotkey::Character: return LOCTEXT("Character", "Character and bags");
	case EDAUIHotkey::Market:    return LOCTEXT("Market", "Market");
	case EDAUIHotkey::Map:       return LOCTEXT("Map", "Map");
	case EDAUIHotkey::Bounties:  return LOCTEXT("Bounties", "Bounties");
	case EDAUIHotkey::Quests:    return LOCTEXT("Quests", "Quest log");
	case EDAUIHotkey::Hirelings: return LOCTEXT("Hirelings", "Hirelings");
	case EDAUIHotkey::Build:     return LOCTEXT("Build", "Build mode");
	case EDAUIHotkey::DismissHint: return LOCTEXT("DismissHint", "Put a hint away");
	case EDAUIHotkey::Steal:     return LOCTEXT("Steal", "Pick a pocket");
	default:                     return FText::GetEmpty();
	}
}

FKey UDAUIUserPrefs::GetHotkey(EDAUIHotkey Which) const
{
	const int32 Index = static_cast<int32>(Which);
	if (Hotkeys.IsValidIndex(Index) && Hotkeys[Index].IsValid())
	{
		return Hotkeys[Index];
	}
	return DefaultHotkey(Which);
}

void UDAUIUserPrefs::SetHotkey(EDAUIHotkey Which, const FKey& Key)
{
	const int32 Count = static_cast<int32>(EDAUIHotkey::Count);
	const int32 Index = static_cast<int32>(Which);
	if (Index < 0 || Index >= Count || !Key.IsValid())
	{
		return;
	}
	// Fill in any missing entries first so the swap below has something to swap with.
	for (int32 i = 0; i < Count; ++i)
	{
		const FKey Current = GetHotkey(static_cast<EDAUIHotkey>(i));
		if (Hotkeys.IsValidIndex(i))
		{
			Hotkeys[i] = Current;
		}
		else
		{
			Hotkeys.Add(Current);
		}
	}
	const FKey Old = Hotkeys[Index];
	for (int32 i = 0; i < Count; ++i)
	{
		if (i != Index && Hotkeys[i] == Key)
		{
			Hotkeys[i] = Old;
		}
	}
	Hotkeys[Index] = Key;
}

void UDAUIUserPrefs::ResetHotkeys()
{
	Hotkeys.Reset();
	for (int32 i = 0; i < static_cast<int32>(EDAUIHotkey::Count); ++i)
	{
		Hotkeys.Add(DefaultHotkey(static_cast<EDAUIHotkey>(i)));
	}
}

namespace DAUIAudio
{
	namespace
	{
		template <typename T>
		T* LoadIfExists(const TSoftObjectPtr<T>& Ptr)
		{
			if (Ptr.IsNull() || !FPackageName::DoesPackageExist(Ptr.ToSoftObjectPath().GetLongPackageName()))
			{
				return nullptr;
			}
			return Ptr.LoadSynchronous();
		}
	}

	void Apply(const UObject* WorldContext)
	{
		const UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
		const UDAUISettings* Settings = GetDefault<UDAUISettings>();
		USoundMix* Mix = LoadIfExists(Settings->VolumeMix);
		USoundClass* Master = LoadIfExists(Settings->MasterClass);

		// Without a master class there is still a master volume: the engine's own multiplier for every sound.
		FApp::SetVolumeMultiplier(Master ? 1.f : FMath::Clamp(Prefs.MasterVolume, 0.f, 1.f));
		// Ambience and music from DAAudio need no sound assets: their volumes apply at once.
		FDAAudioVolumes::Set(EDAAudioCategory::Music, Prefs.MusicVolume);
		FDAAudioVolumes::Set(EDAAudioCategory::Ambience, Prefs.AmbientVolume);
		FDAAudioVolumes::Set(EDAAudioCategory::Effects, Prefs.EffectsVolume);
		FDAAudioVolumes::Set(EDAAudioCategory::Voice, Prefs.VoiceVolume);
		if (!Mix || !WorldContext)
		{
			return;
		}
		const TPair<USoundClass*, float> Classes[] = {
			{ Master, Prefs.MasterVolume },
			{ LoadIfExists(Settings->MusicClass), Prefs.MusicVolume },
			{ LoadIfExists(Settings->EffectsClass), Prefs.EffectsVolume },
			{ LoadIfExists(Settings->AmbientClass), Prefs.AmbientVolume },
			{ LoadIfExists(Settings->VoiceClass), Prefs.VoiceVolume },
		};
		for (const TPair<USoundClass*, float>& Entry : Classes)
		{
			if (Entry.Key)
			{
				UGameplayStatics::SetSoundMixClassOverride(WorldContext, Mix, Entry.Key, FMath::Clamp(Entry.Value, 0.f, 1.f), 1.f, 0.f, true);
			}
		}
		UGameplayStatics::PushSoundMixModifier(WorldContext, Mix);
	}
}

#undef LOCTEXT_NAMESPACE
