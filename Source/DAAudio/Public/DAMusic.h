// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAMusic.generated.h"

/** What the music should feel like. Tracks per mood: the UDAMusicSet asset, else Content/DarkAge/Data/Audio.json. */
UENUM(BlueprintType)
enum class EDAMusicMood : uint8
{
	/** Out in the country by day. */
	Explore,
	ExploreNight,
	Town,
	TownNight,
	/** Full-loot country, day or night. */
	Wilds,
	/** Inside a dungeon's rooms. */
	Dungeon,
	Combat,
	Boss,
	Count UMETA(Hidden),
};

/** How music starts, stops and gives way. Tuning only. */
USTRUCT(BlueprintType)
struct DAAUDIO_API FDAMusicRules
{
	GENERATED_BODY()

	/** Silence between calm tracks, random in range. Music that never rests stops being noticed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music", meta = (ClampMin = "0.0", Units = "s"))
	float QuietMin = 45.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music", meta = (ClampMin = "0.0", Units = "s"))
	float QuietMax = 120.f;

	/** Silence before the first track after arriving in the world. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music", meta = (ClampMin = "0.0", Units = "s"))
	float ArrivalQuiet = 5.f;

	/** Silence between one state's music and the next. 0 = the two cross-fade. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music", meta = (ClampMin = "0.0", Units = "s"))
	float SwitchQuiet = 0.f;

	/** A new place must last this long before the music changes, so walking along a border does not flip it. Fights ignore it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music", meta = (ClampMin = "0.0", Units = "s"))
	float SettleSeconds = 6.f;

	/** Cross-fade when the music changes to a calm state, also out of a fight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music", meta = (ClampMin = "0.0", Units = "s"))
	float FadeSeconds = 2.f;

	/** Cross-fade into fight music, and between its loops. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music", meta = (ClampMin = "0.0", Units = "s"))
	float FightFadeSeconds = 2.f;

	/** An enemy hunting a player starts fight music before the first blow. Off = only attacks and wounds do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music")
	bool bAggroStartsFight = true;

	/** Fight music goes on this long after the last threat: a hunting enemy, an attack or a wound. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music", meta = (ClampMin = "0.0", Units = "s"))
	float FightLingerSeconds = 10.f;

	/** Fights farther away than this do not count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music", meta = (ClampMin = "0.0", Units = "cm"))
	float FightRadius = 3000.f;
};

/** What the music director wants done this moment. */
struct DAAUDIO_API FDAMusicOrder
{
	/** Fade out whatever plays. */
	bool bStop = false;
	/** Start a track from Mood's list. */
	bool bStart = false;
	EDAMusicMood Mood = EDAMusicMood::Explore;
};

/**
 * Decides when music starts, stops and rests. Pure: it is told the mood and whether a track plays, and answers with
 * orders. Day turning to night lets the current track finish; a new place cross-fades to its own; a fight cuts in at once.
 */
class DAAUDIO_API FDAMusicDirector
{
public:
	static bool IsFight(EDAMusicMood Mood) { return Mood == EDAMusicMood::Combat || Mood == EDAMusicMood::Boss; }

	/** The mood for the surroundings. Town is 0..1, Daylight is 0..1. */
	static EDAMusicMood ChooseMood(bool bBoss, bool bFight, bool bDungeon, float Town, float Daylight, bool bWilds);

	/** The mood whose tracks stand in when Mood has none, or Mood itself at the end of the line. */
	static EDAMusicMood Fallback(EDAMusicMood Mood);

	FDAMusicOrder Update(float DeltaSeconds, EDAMusicMood Wanted, bool bPlaying, const FDAMusicRules& Rules, FRandomStream& Random);

	EDAMusicMood GetMood() const { return CurrentMood; }
	/** Seconds of silence left before the next track. */
	float GetQuietLeft() const { return QuietLeft; }

private:
	EDAMusicMood CurrentMood = EDAMusicMood::Explore;
	EDAMusicMood Pending = EDAMusicMood::Explore;
	float PendingSeconds = 0.f;
	float QuietLeft = 0.f;
	bool bStarted = false;
	bool bWasPlaying = false;
};

/** One enemy as this client sees it. */
struct DAAUDIO_API FDAEnemySighting
{
	uint32 Id = 0;
	int32 TelegraphSerial = 0;
	float HealthFraction = 1.f;
	/** Hunting a player right now. */
	bool bEngaged = false;
	/** Wounding a deer is a hunt, not a battle. An animal that attacks still counts. */
	bool bAnimal = false;
	bool bBoss = false;
	bool bDead = false;
};

/** Notices fights from what every client already sees: enemies hunting players, starting attacks and losing health. Pure. */
class DAAUDIO_API FDAFightMemory
{
public:
	/** Call for every enemy in earshot, a few times a second. At first sight only a hunting enemy counts as a fight. */
	void Observe(const FDAEnemySighting& Sighting, double Now);
	/** Forgets enemies not seen since Before. */
	void Forget(double Before);

	bool IsFighting(double Now, float LingerSeconds) const { return Now - LastFight <= LingerSeconds; }
	bool IsBossFight(double Now, float LingerSeconds) const { return Now - LastBossFight <= LingerSeconds; }

private:
	struct FSeen
	{
		int32 TelegraphSerial = 0;
		float HealthFraction = 1.f;
		double SeenAt = 0.0;
		bool bDead = false;
	};

	TMap<uint32, FSeen> Seen;
	double LastFight = -1.0e9;
	double LastBossFight = -1.0e9;
};
