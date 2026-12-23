// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAMusic.h"

namespace DAMusicPrivate
{
	/** Day and night versions of one place share a group: the change between them never cuts a track short. */
	int32 PlaceGroup(EDAMusicMood Mood)
	{
		switch (Mood)
		{
		case EDAMusicMood::Town:
		case EDAMusicMood::TownNight: return 1;
		case EDAMusicMood::Wilds:     return 2;
		case EDAMusicMood::Combat:    return 3;
		case EDAMusicMood::Boss:      return 4;
		case EDAMusicMood::Dungeon:   return 5;
		default:                      return 0;
		}
	}

	/** So a track that fails to load is not retried every frame. */
	constexpr float FightRetrySeconds = 0.5f;
}

EDAMusicMood FDAMusicDirector::ChooseMood(bool bBoss, bool bFight, bool bDungeon, float Town, float Daylight, bool bWilds)
{
	if (bBoss)
	{
		return EDAMusicMood::Boss;
	}
	if (bFight)
	{
		return EDAMusicMood::Combat;
	}
	if (bDungeon)
	{
		return EDAMusicMood::Dungeon;
	}
	const bool bNight = Daylight < 0.35f;
	if (Town >= 0.5f)
	{
		return bNight ? EDAMusicMood::TownNight : EDAMusicMood::Town;
	}
	if (bWilds)
	{
		return EDAMusicMood::Wilds;
	}
	return bNight ? EDAMusicMood::ExploreNight : EDAMusicMood::Explore;
}

EDAMusicMood FDAMusicDirector::Fallback(EDAMusicMood Mood)
{
	switch (Mood)
	{
	case EDAMusicMood::Boss:         return EDAMusicMood::Combat;
	case EDAMusicMood::TownNight:    return EDAMusicMood::Town;
	case EDAMusicMood::Town:         return EDAMusicMood::Explore;
	case EDAMusicMood::Dungeon:      return EDAMusicMood::Wilds;
	case EDAMusicMood::Wilds:        return EDAMusicMood::ExploreNight;
	case EDAMusicMood::ExploreNight: return EDAMusicMood::Explore;
	// Combat and Explore end the line: better silence than a village tune in a fight.
	default:                         return Mood;
	}
}

FDAMusicOrder FDAMusicDirector::Update(float DeltaSeconds, EDAMusicMood Wanted, bool bPlaying, const FDAMusicRules& Rules, FRandomStream& Random)
{
	using namespace DAMusicPrivate;
	FDAMusicOrder Order;
	const auto RollQuiet = [&Rules, &Random]() { return Random.FRandRange(Rules.QuietMin, FMath::Max(Rules.QuietMin, Rules.QuietMax)); };

	if (!bStarted)
	{
		bStarted = true;
		CurrentMood = Pending = Wanted;
		QuietLeft = IsFight(Wanted) ? 0.f : Rules.ArrivalQuiet;
	}

	// A track just ended by itself.
	if (bWasPlaying && !bPlaying)
	{
		QuietLeft = IsFight(CurrentMood) ? FightRetrySeconds : RollQuiet();
	}

	if (Wanted == CurrentMood)
	{
		Pending = CurrentMood;
		PendingSeconds = 0.f;
	}
	else
	{
		PendingSeconds = Wanted == Pending ? PendingSeconds + DeltaSeconds : 0.f;
		Pending = Wanted;
		// The fight's own linger time has already passed when it ends, so only calm changes wait to settle.
		if (IsFight(Wanted) || IsFight(CurrentMood) || PendingSeconds >= Rules.SettleSeconds)
		{
			const bool bNewPlace = PlaceGroup(Wanted) != PlaceGroup(CurrentMood);
			CurrentMood = Wanted;
			PendingSeconds = 0.f;
			if (bNewPlace)
			{
				Order.bStop = bPlaying;
				bPlaying = false;
				QuietLeft = IsFight(CurrentMood) ? 0.f : Rules.SwitchQuiet;
			}
		}
	}

	if (!bPlaying)
	{
		QuietLeft -= DeltaSeconds;
		if (QuietLeft <= 0.f)
		{
			Order.bStart = true;
			Order.Mood = CurrentMood;
			// If the caller has nothing to play, bPlaying stays false and this is the wait before asking again.
			QuietLeft = IsFight(CurrentMood) ? FightRetrySeconds : RollQuiet();
		}
	}
	bWasPlaying = bPlaying;
	return Order;
}

void FDAFightMemory::Observe(const FDAEnemySighting& Sighting, double Now)
{
	if (Sighting.bEngaged && !Sighting.bDead)
	{
		LastFight = Now;
		if (Sighting.bBoss)
		{
			LastBossFight = Now;
		}
	}
	FSeen* Known = Seen.Find(Sighting.Id);
	if (Known)
	{
		const bool bAttacked = Sighting.TelegraphSerial != Known->TelegraphSerial;
		const bool bHurt = !Sighting.bAnimal && Sighting.HealthFraction < Known->HealthFraction - KINDA_SMALL_NUMBER;
		if (!Known->bDead && (bAttacked || bHurt))
		{
			LastFight = Now;
			if (Sighting.bBoss)
			{
				LastBossFight = Now;
			}
		}
		if (Sighting.bBoss && Sighting.bDead && !Known->bDead)
		{
			// The boss fell: its music may end now rather than linger.
			LastBossFight = -1.0e9;
		}
	}
	else
	{
		Known = &Seen.Add(Sighting.Id);
	}
	Known->TelegraphSerial = Sighting.TelegraphSerial;
	Known->HealthFraction = Sighting.HealthFraction;
	Known->bDead = Sighting.bDead;
	Known->SeenAt = Now;
}

void FDAFightMemory::Forget(double Before)
{
	for (auto It = Seen.CreateIterator(); It; ++It)
	{
		if (It->Value.SeenAt < Before)
		{
			It.RemoveCurrent();
		}
	}
}
