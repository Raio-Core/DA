// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAMusic.h"
#include "DASoundscape.h"
#include "DASoundLibrary.generated.h"

class UDAMusicSet;

/** One sound of the surroundings, as written in Content/DarkAge/Data/Audio.json. See FDASoundRule. */
USTRUCT()
struct DAAUDIO_API FDASoundRuleJson
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	/** Any, Day, Night or Twilight. */
	UPROPERTY() FString Time;
	/** Any, Rain, Snow, Wind, Fog or Lightning. */
	UPROPERTY() FString Weather;
	/** Any, Town, Country or Wilds. */
	UPROPERTY() FString Place;
	/** Spring, Summer, Autumn, Winter. Empty = all year. */
	UPROPERTY() TArray<FString> Seasons;
	UPROPERTY() float WeatherHush = 0.f;
	UPROPERTY() float Volume = 1.f;
	/** "/Game/Folder/Asset". Sounds not installed on this machine are skipped. */
	UPROPERTY() TArray<FString> Sounds;
	UPROPERTY() float IntervalMin = 10.f;
	UPROPERTY() float IntervalMax = 30.f;
	UPROPERTY() float DistanceMin = 0.f;
	UPROPERTY() float DistanceMax = 0.f;
};

USTRUCT()
struct DAAUDIO_API FDAMusicMoodJson
{
	GENERATED_BODY()

	/** An EDAMusicMood name: Explore, ExploreNight, Town, TownNight, Wilds, Dungeon, Combat or Boss. */
	UPROPERTY() FString Mood;
	UPROPERTY() float Volume = 1.f;
	UPROPERTY() TArray<FString> Tracks;
};

/** Sounds for one thing a body does. The ids are made by FDABodySoundRules ("Step.Grass.Walk"). */
USTRUCT()
struct DAAUDIO_API FDAEffectSetJson
{
	GENERATED_BODY()

	UPROPERTY() FString Id;
	UPROPERTY() float Volume = 1.f;
	UPROPERTY() float PitchMin = 0.95f;
	UPROPERTY() float PitchMax = 1.05f;
	UPROPERTY() TArray<FString> Sounds;
};

USTRUCT()
struct DAAUDIO_API FDASoundLibraryJson
{
	GENERATED_BODY()

	/** Loops that play for as long as their conditions hold. */
	UPROPERTY() TArray<FDASoundRuleJson> Ambience;
	/** Single sounds at random moments while their conditions hold. */
	UPROPERTY() TArray<FDASoundRuleJson> OneShots;
	UPROPERTY() TArray<FDAMusicMoodJson> Music;
	/** Swings, blows, footsteps, armour and voices, by id. */
	UPROPERTY() TArray<FDAEffectSetJson> Effects;
};

struct DAAUDIO_API FDAMusicList
{
	float Volume = 1.f;
	TArray<FSoftObjectPath> Tracks;
	/** Meant to have no music: nothing stands in for it. */
	bool bSilent = false;
};

struct DAAUDIO_API FDAEffectSet
{
	float Volume = 1.f;
	float PitchMin = 0.95f;
	float PitchMax = 1.05f;
	TArray<FSoftObjectPath> Sounds;
};

/**
 * Which sound asset plays when. The packs are bought and stay out of git, so any of them may be missing on a machine:
 * missing sounds are dropped from the library and the rest carries on.
 */
struct DAAUDIO_API FDASoundLibrary
{
	TArray<FDASoundRule> Ambience;
	TArray<FDASoundRule> OneShots;
	TMap<EDAMusicMood, FDAMusicList> Music;
	TMap<FName, FDAEffectSet> Effects;

	/** Fills Out from Json. False with OutError on a bad file, naming the entry at fault. */
	static bool ParseJson(const FString& Json, FDASoundLibrary& Out, FString& OutError);

	/** Puts the asset's states in place of the ones read from Audio.json. States without tracks are left alone. */
	void ApplyMusicSet(const UDAMusicSet& Set);

	/** Drops every sound IsInstalled says no to, and entries left with none. Returns how many sounds were dropped. */
	int32 KeepInstalled(TFunctionRef<bool(const FSoftObjectPath&)> IsInstalled);

	/** The tracks for Mood, or for its nearest stand-in that has some. Null when there is nothing fitting. */
	const FDAMusicList* FindMusic(EDAMusicMood Mood) const;

	/** The shipped library with only the sounds on this machine. Read once; in the editor, again for each play session. */
	static const FDASoundLibrary& Get();
	static void ResetCache();

	/** "/Game/A/B" becomes "/Game/A/B.B"; a full object path stays as it is. */
	static FSoftObjectPath ToAssetPath(const FString& Text);
};
