// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DASoundLibrary.h"
#include "DAAudio.h"
#include "DAAudioSettings.h"
#include "DAMusicSet.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"

namespace DASoundLibraryPrivate
{
	bool bLoaded = false;
	FDASoundLibrary Cached;

	/** Reads an enum value by its short name. Empty text leaves Out alone; an unknown name fails. */
	template <typename TEnum>
	bool ReadEnum(const FString& Text, TEnum& Out)
	{
		if (Text.IsEmpty())
		{
			return true;
		}
		const int64 Value = StaticEnum<TEnum>()->GetValueByNameString(Text);
		if (Value == INDEX_NONE)
		{
			return false;
		}
		Out = static_cast<TEnum>(Value);
		return true;
	}

	bool ReadRules(const TArray<FDASoundRuleJson>& In, bool bOneShots, TArray<FDASoundRule>& Out, FString& OutError)
	{
		for (const FDASoundRuleJson& Entry : In)
		{
			FDASoundRule Rule;
			Rule.Id = FName(*Entry.Id);
			if (Entry.Id.IsEmpty() || Entry.Sounds.Num() == 0)
			{
				OutError = FString::Printf(TEXT("Sound '%s' needs an Id and at least one entry in Sounds."), *Entry.Id);
				return false;
			}
			if (!ReadEnum(Entry.Time, Rule.Time) || !ReadEnum(Entry.Weather, Rule.Weather) || !ReadEnum(Entry.Place, Rule.Place))
			{
				OutError = FString::Printf(TEXT("Sound '%s' has an unknown Time, Weather or Place."), *Entry.Id);
				return false;
			}
			for (const FString& SeasonName : Entry.Seasons)
			{
				EDASeason Season = EDASeason::Spring;
				if (SeasonName.IsEmpty() || !ReadEnum(SeasonName, Season))
				{
					OutError = FString::Printf(TEXT("Sound '%s' has an unknown season '%s'."), *Entry.Id, *SeasonName);
					return false;
				}
				Rule.Seasons.AddUnique(Season);
			}
			Rule.WeatherHush = FMath::Clamp(Entry.WeatherHush, 0.f, 1.f);
			Rule.Volume = FMath::Clamp(Entry.Volume, 0.f, 4.f);
			for (const FString& Sound : Entry.Sounds)
			{
				Rule.Sounds.Add(FDASoundLibrary::ToAssetPath(Sound));
			}
			if (bOneShots)
			{
				Rule.IntervalMin = FMath::Max(0.5f, Entry.IntervalMin);
				Rule.IntervalMax = FMath::Max(Rule.IntervalMin, Entry.IntervalMax);
				Rule.DistanceMin = FMath::Max(0.f, Entry.DistanceMin);
				Rule.DistanceMax = FMath::Max(Rule.DistanceMin, Entry.DistanceMax);
			}
			Out.Add(MoveTemp(Rule));
		}
		return true;
	}
}

FSoftObjectPath FDASoundLibrary::ToAssetPath(const FString& Text)
{
	if (Text.IsEmpty() || Text.Contains(TEXT(".")))
	{
		return FSoftObjectPath(Text);
	}
	return FSoftObjectPath(Text + TEXT(".") + FPaths::GetCleanFilename(Text));
}

bool FDASoundLibrary::ParseJson(const FString& Json, FDASoundLibrary& Out, FString& OutError)
{
	using namespace DASoundLibraryPrivate;
	Out = FDASoundLibrary();
	FDASoundLibraryJson File;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &File, 0, 0))
	{
		OutError = TEXT("Audio data is not a JSON object with Ambience, OneShots, Music and Effects arrays.");
		return false;
	}
	if (!ReadRules(File.Ambience, false, Out.Ambience, OutError) || !ReadRules(File.OneShots, true, Out.OneShots, OutError))
	{
		return false;
	}
	for (const FDAMusicMoodJson& Entry : File.Music)
	{
		EDAMusicMood Mood = EDAMusicMood::Count;
		if (!ReadEnum(Entry.Mood, Mood) || Mood >= EDAMusicMood::Count)
		{
			OutError = FString::Printf(TEXT("Unknown music mood '%s'."), *Entry.Mood);
			return false;
		}
		FDAMusicList& List = Out.Music.FindOrAdd(Mood);
		List.Volume = FMath::Clamp(Entry.Volume, 0.f, 4.f);
		for (const FString& Track : Entry.Tracks)
		{
			List.Tracks.Add(ToAssetPath(Track));
		}
	}
	for (const FDAEffectSetJson& Entry : File.Effects)
	{
		const FName Id(*Entry.Id);
		if (Entry.Id.IsEmpty() || Entry.Sounds.Num() == 0 || Out.Effects.Contains(Id))
		{
			OutError = FString::Printf(TEXT("Effect '%s' needs an Id of its own and at least one entry in Sounds."), *Entry.Id);
			return false;
		}
		FDAEffectSet& Set = Out.Effects.Add(Id);
		Set.Volume = FMath::Clamp(Entry.Volume, 0.f, 4.f);
		Set.PitchMin = FMath::Clamp(Entry.PitchMin, 0.1f, 4.f);
		Set.PitchMax = FMath::Clamp(Entry.PitchMax, Set.PitchMin, 4.f);
		for (const FString& Sound : Entry.Sounds)
		{
			Set.Sounds.Add(ToAssetPath(Sound));
		}
	}
	return true;
}

void FDASoundLibrary::ApplyMusicSet(const UDAMusicSet& Set)
{
	for (const TPair<EDAMusicMood, FDAMusicStateCues>& State : Set.States)
	{
		FDAMusicList List;
		List.Volume = FMath::Clamp(State.Value.Volume, 0.f, 4.f);
		List.bSilent = State.Value.bSilent;
		if (!List.bSilent)
		{
			for (const TSoftObjectPtr<USoundBase>& Track : State.Value.Tracks)
			{
				if (!Track.IsNull())
				{
					List.Tracks.Add(Track.ToSoftObjectPath());
				}
			}
		}
		if (List.bSilent || List.Tracks.Num() > 0)
		{
			Music.Add(State.Key, MoveTemp(List));
		}
	}
}

int32 FDASoundLibrary::KeepInstalled(TFunctionRef<bool(const FSoftObjectPath&)> IsInstalled)
{
	int32 Dropped = 0;
	const auto Filter = [&Dropped, &IsInstalled](TArray<FSoftObjectPath>& Paths)
	{
		Dropped += Paths.RemoveAll([&IsInstalled](const FSoftObjectPath& Path) { return !IsInstalled(Path); });
	};
	const auto FilterRules = [&Filter](TArray<FDASoundRule>& Rules)
	{
		for (FDASoundRule& Rule : Rules)
		{
			Filter(Rule.Sounds);
		}
		Rules.RemoveAll([](const FDASoundRule& Rule) { return Rule.Sounds.Num() == 0; });
	};
	FilterRules(Ambience);
	FilterRules(OneShots);
	for (auto It = Music.CreateIterator(); It; ++It)
	{
		Filter(It->Value.Tracks);
		if (It->Value.Tracks.Num() == 0 && !It->Value.bSilent)
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = Effects.CreateIterator(); It; ++It)
	{
		Filter(It->Value.Sounds);
		if (It->Value.Sounds.Num() == 0)
		{
			It.RemoveCurrent();
		}
	}
	return Dropped;
}

const FDAMusicList* FDASoundLibrary::FindMusic(EDAMusicMood Mood) const
{
	for (;;)
	{
		if (const FDAMusicList* Found = Music.Find(Mood))
		{
			return Found->bSilent ? nullptr : Found;
		}
		const EDAMusicMood Next = FDAMusicDirector::Fallback(Mood);
		if (Next == Mood)
		{
			return nullptr;
		}
		Mood = Next;
	}
}

const FDASoundLibrary& FDASoundLibrary::Get()
{
	using namespace DASoundLibraryPrivate;
	if (!bLoaded)
	{
		bLoaded = true;
		const FString Path = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/Audio.json");
		FString Json;
		FString Error;
		if (!FFileHelper::LoadFileToString(Json, *Path))
		{
			UE_LOG(LogDAAudio, Warning, TEXT("Audio: %s not found; the world is silent."), *Path);
		}
		else if (!ParseJson(Json, Cached, Error))
		{
			UE_LOG(LogDAAudio, Error, TEXT("Audio: %s: %s"), *Path, *Error);
			Cached = FDASoundLibrary();
		}
		else
		{
			// Asked for first: loading a missing asset would log a warning at every start.
			const TSoftObjectPtr<UDAMusicSet>& SetPath = GetDefault<UDAAudioSettings>()->MusicSet;
			if (!SetPath.IsNull() && FPackageName::DoesPackageExist(SetPath.GetLongPackageName()))
			{
				if (const UDAMusicSet* Set = SetPath.LoadSynchronous())
				{
					Cached.ApplyMusicSet(*Set);
				}
			}
			const int32 Dropped = Cached.KeepInstalled([](const FSoftObjectPath& Sound)
			{
				return FPackageName::DoesPackageExist(Sound.GetLongPackageName());
			});
			UE_LOG(LogDAAudio, Log, TEXT("Audio: %d ambience loops, %d one-off sounds, %d music moods, %d effects ready; %d sounds not installed here."),
				Cached.Ambience.Num(), Cached.OneShots.Num(), Cached.Music.Num(), Cached.Effects.Num(), Dropped);
		}
	}
	return Cached;
}

void FDASoundLibrary::ResetCache()
{
	DASoundLibraryPrivate::bLoaded = false;
	DASoundLibraryPrivate::Cached = FDASoundLibrary();
}
