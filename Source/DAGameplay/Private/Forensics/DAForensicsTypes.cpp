// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Forensics/DAForensicsTypes.h"

#define LOCTEXT_NAMESPACE "DAForensics"

namespace DAForensicsPrivate
{
	uint64 SplitMix(uint64 Value)
	{
		Value += 0x9E3779B97F4A7C15ull;
		Value = (Value ^ (Value >> 30)) * 0xBF58476D1CE4E5B9ull;
		Value = (Value ^ (Value >> 27)) * 0x94D049BB133111EBull;
		return Value ^ (Value >> 31);
	}

	/** Precision at or above this reads the weapon family; below CoarseLimit only the rough kind of wound. */
	constexpr float FineLimit = 0.75f;
	constexpr float CoarseLimit = 0.4f;
	/** Precision at or above this reads ages to the nearest few minutes and tracks to eight points. */
	constexpr float ExactLimit = 0.5f;
}

// ---- Ledger ----

int64 FDADeathSiteLedger::Add(FDADeathRecord Record, int32 MaxRecords, TArray<int64>* OutEvicted)
{
	Record.Id = NextId++;
	const int64 NewId = Record.Id;
	Records.Add(MoveTemp(Record));

	const int32 Cap = FMath::Max(1, MaxRecords);
	while (Records.Num() > Cap)
	{
		int32 OldestIndex = 0;
		for (int32 Index = 1; Index < Records.Num(); ++Index)
		{
			const FDADeathRecord& Candidate = Records[Index];
			const FDADeathRecord& Oldest = Records[OldestIndex];
			if (Candidate.DeathWorldTime < Oldest.DeathWorldTime
				|| (Candidate.DeathWorldTime == Oldest.DeathWorldTime && Candidate.Id < Oldest.Id))
			{
				OldestIndex = Index;
			}
		}
		if (OutEvicted)
		{
			OutEvicted->Add(Records[OldestIndex].Id);
		}
		Records.RemoveAt(OldestIndex);
	}
	return NewId;
}

FDADeathRecord* FDADeathSiteLedger::Find(int64 RecordId)
{
	return Records.FindByPredicate([RecordId](const FDADeathRecord& Entry) { return Entry.Id == RecordId; });
}

const FDADeathRecord* FDADeathSiteLedger::Find(int64 RecordId) const
{
	return Records.FindByPredicate([RecordId](const FDADeathRecord& Entry) { return Entry.Id == RecordId; });
}

const FDADeathRecord* FDADeathSiteLedger::FindNearest(const FVector& Location, float MaxDistance, double WorldNow) const
{
	const FDADeathRecord* Best = nullptr;
	double BestDistSq = FMath::Square(static_cast<double>(FMath::Max(0.f, MaxDistance)));
	for (const FDADeathRecord& Entry : Records)
	{
		if (Entry.IsExpired(WorldNow))
		{
			continue;
		}
		const double DistSq = FVector::DistSquared(Entry.Location, Location);
		if (DistSq > BestDistSq)
		{
			continue;
		}
		const bool bNearer = !Best || DistSq < BestDistSq;
		const bool bNewerTie = Best && DistSq == BestDistSq && Entry.DeathWorldTime > Best->DeathWorldTime;
		if (bNearer || bNewerTie)
		{
			Best = &Entry;
			BestDistSq = DistSq;
		}
	}
	return Best;
}

int32 FDADeathSiteLedger::Prune(double WorldNow, TArray<int64>* OutRemoved)
{
	return Records.RemoveAll([WorldNow, OutRemoved](const FDADeathRecord& Entry)
	{
		if (!Entry.IsExpired(WorldNow))
		{
			return false;
		}
		if (OutRemoved)
		{
			OutRemoved->Add(Entry.Id);
		}
		return true;
	});
}

void FDADeathSiteLedger::Restore(TArray<FDADeathRecord> InRecords, int64 InNextId)
{
	Records = MoveTemp(InRecords);
	int64 HighestId = 0;
	for (const FDADeathRecord& Entry : Records)
	{
		HighestId = FMath::Max(HighestId, Entry.Id);
	}
	NextId = FMath::Max3(NextId, InNextId, HighestId + 1);
}

// ---- Words ----

float FDAForensics::PrecisionFromSkill(int32 SkillLevel, float BasePrecision)
{
	const float Base = FMath::Clamp(BasePrecision, 0.f, 1.f);
	if (SkillLevel <= 0)
	{
		return Base;
	}
	// Training never makes a reader worse than an untrained eye; level 100 reads everything.
	const float Trained = FMath::Clamp(static_cast<float>(SkillLevel) / 100.f, 0.f, 1.f);
	return FMath::Lerp(Base, 1.f, Trained);
}

EDAForensicWound FDAForensics::WoundFromWeapon(const FDAWeaponStats& Weapon)
{
	switch (Weapon.DamageType)
	{
	case EDADamageType::Slash: return EDAForensicWound::Blade;
	case EDADamageType::Pierce: return Weapon.bRanged ? EDAForensicWound::Arrows : EDAForensicWound::Point;
	case EDADamageType::Blunt: return EDAForensicWound::Blunt;
	case EDADamageType::Arcane: return EDAForensicWound::Arcane;
	default: return EDAForensicWound::Weapons;
	}
}

float FDAForensics::BearingDegrees(const FVector& From, const FVector& To)
{
	const double North = To.X - From.X;
	const double East = To.Y - From.Y;
	if (FMath::IsNearlyZero(North) && FMath::IsNearlyZero(East))
	{
		return 0.f;
	}
	double Degrees = FMath::RadiansToDegrees(FMath::Atan2(East, North));
	if (Degrees < 0.0)
	{
		Degrees += 360.0;
	}
	return static_cast<float>(Degrees);
}

FText FDAForensics::CompassPoint(float Bearing, bool bEightWay)
{
	const float Wrapped = FMath::Fmod(FMath::Fmod(Bearing, 360.f) + 360.f, 360.f);
	if (bEightWay)
	{
		static const FText Points[8] = {
			LOCTEXT("N", "north"), LOCTEXT("NE", "northeast"), LOCTEXT("E", "east"), LOCTEXT("SE", "southeast"),
			LOCTEXT("S", "south"), LOCTEXT("SW", "southwest"), LOCTEXT("W", "west"), LOCTEXT("NW", "northwest")};
		return Points[FMath::RoundToInt(Wrapped / 45.f) % 8];
	}
	static const FText Cardinals[4] = {LOCTEXT("N4", "north"), LOCTEXT("E4", "east"), LOCTEXT("S4", "south"), LOCTEXT("W4", "west")};
	return Cardinals[FMath::RoundToInt(Wrapped / 90.f) % 4];
}

FText FDAForensics::AgePhrase(double ElapsedSeconds, float Precision, float FuzzRoll)
{
	using namespace DAForensicsPrivate;
	const float Clamped = FMath::Clamp(Precision, 0.f, 1.f);
	// Up to +/-30% error at precision 0, none at 1.
	return AgePhraseFor(ElapsedSeconds, Clamped >= ExactLimit, (1.f - Clamped) * 0.3f, FuzzRoll);
}

FText FDAForensics::AgePhraseFor(double ElapsedSeconds, bool bExact, float MaxFuzz, float FuzzRoll)
{
	const double Error = (static_cast<double>(FMath::Clamp(FuzzRoll, 0.f, 1.f)) * 2.0 - 1.0) * FMath::Clamp(static_cast<double>(MaxFuzz), 0.0, 1.0);
	const double Seen = FMath::Max(0.0, ElapsedSeconds * (1.0 + Error));

	if (bExact)
	{
		if (Seen < 10.0 * 60.0)
		{
			return LOCTEXT("AgeMinutesAgo", "only minutes ago");
		}
		if (Seen < 3600.0)
		{
			const int32 Minutes = FMath::Clamp(FMath::RoundToInt(Seen / 300.0) * 5, 10, 55);
			return FText::Format(LOCTEXT("AgeAboutMinutes", "about {0} minutes ago"), FText::AsNumber(Minutes));
		}
		if (Seen < 86400.0)
		{
			const int32 Hours = FMath::Clamp(FMath::RoundToInt(Seen / 3600.0), 1, 23);
			return Hours == 1 ? LOCTEXT("AgeAboutHour", "about an hour ago")
				: FText::Format(LOCTEXT("AgeAboutHours", "about {0} hours ago"), FText::AsNumber(Hours));
		}
		const int32 Days = FMath::Max(1, FMath::RoundToInt(Seen / 86400.0));
		return Days == 1 ? LOCTEXT("AgeAboutDay", "about a day ago")
			: FText::Format(LOCTEXT("AgeAboutDays", "about {0} days ago"), FText::AsNumber(Days));
	}

	if (Seen < 3600.0)
	{
		return LOCTEXT("AgeWithinHour", "within the hour");
	}
	if (Seen < 6.0 * 3600.0)
	{
		return LOCTEXT("AgeFewHours", "a few hours ago");
	}
	if (Seen < 86400.0)
	{
		return LOCTEXT("AgeLessThanDay", "less than a day ago");
	}
	if (Seen < 2.0 * 86400.0)
	{
		return LOCTEXT("AgeDayOrSo", "a day or so ago");
	}
	if (Seen < 7.0 * 86400.0)
	{
		return LOCTEXT("AgeSomeDays", "some days ago");
	}
	return LOCTEXT("AgeWeekOrMore", "a week or more ago");
}

FText FDAForensics::WoundPhrase(const FDADeathRecord& Record, float Precision)
{
	using namespace DAForensicsPrivate;
	return WoundPhraseAt(Record, Precision >= FineLimit ? 2 : (Precision < CoarseLimit ? 0 : 1));
}

FText FDAForensics::WoundPhraseAt(const FDADeathRecord& Record, int32 Detail)
{
	const bool bFine = Detail >= 2;
	const bool bCoarse = Detail <= 0;
	const bool bKind = bFine && Record.bWeaponKindKnown;

	switch (Record.Wound)
	{
	case EDAForensicWound::Blade:
		if (bKind)
		{
			switch (Record.WeaponKind)
			{
			case EDAWeaponKind::Dagger: return LOCTEXT("WoundDagger", "a dagger");
			case EDAWeaponKind::Sword: return LOCTEXT("WoundSword", "a sword");
			case EDAWeaponKind::Axe: return LOCTEXT("WoundAxe", "an axe");
			default: break;
			}
		}
		return bCoarse ? LOCTEXT("WoundCuts", "deep cuts") : LOCTEXT("WoundBlade", "an edged blade");
	case EDAForensicWound::Point:
		if (bKind && Record.WeaponKind == EDAWeaponKind::Spear)
		{
			return LOCTEXT("WoundSpear", "a spear");
		}
		return bCoarse ? LOCTEXT("WoundStabs", "deep stab wounds") : LOCTEXT("WoundPoint", "a spear or some other point");
	case EDAForensicWound::Arrows:
		return bFine ? LOCTEXT("WoundArrowsFar", "arrows, loosed from some way off") : LOCTEXT("WoundArrows", "arrows");
	case EDAForensicWound::Blunt:
		if (bKind)
		{
			if (Record.WeaponKind == EDAWeaponKind::Staff)
			{
				return LOCTEXT("WoundStaff", "a staff or club");
			}
			if (Record.WeaponKind == EDAWeaponKind::Unarmed)
			{
				return LOCTEXT("WoundFists", "bare fists");
			}
		}
		return bCoarse ? LOCTEXT("WoundHeavy", "heavy blows") : LOCTEXT("WoundBlunt", "something heavy and blunt");
	case EDAForensicWound::Arcane:
		if (bCoarse)
		{
			return LOCTEXT("WoundNothing", "nothing you can name");
		}
		return bFine ? LOCTEXT("WoundHollow", "a working of the Hollow Art") : LOCTEXT("WoundNoMark", "something that left no mark");
	case EDAForensicWound::Beast:
		return bCoarse ? LOCTEXT("WoundTeeth", "teeth and claws") : LOCTEXT("WoundBeast", "a beast's teeth and claws");
	case EDAForensicWound::Monster:
		return bCoarse ? LOCTEXT("WoundSomething", "something with claws") : LOCTEXT("WoundMonster", "something that was neither man nor beast");
	case EDAForensicWound::Weapons:
		return bCoarse ? LOCTEXT("WoundWeapons", "weapons") : LOCTEXT("WoundSteel", "steel, wielded by people");
	case EDAForensicWound::None:
	default:
		return FText::GetEmpty();
	}
}

double FDAForensics::TrackLifetimeFor(const FDAForensicRules& Rules, float Precision)
{
	return FMath::Max(0.0, Rules.TrackLifetime) * (0.5 + static_cast<double>(FMath::Clamp(Precision, 0.f, 1.f)));
}

uint64 FDAForensics::MakeSeed(int64 RecordId, int64 InspectorKey)
{
	return DAForensicsPrivate::SplitMix(static_cast<uint64>(RecordId) * 0x100000001B3ull ^ DAForensicsPrivate::SplitMix(static_cast<uint64>(InspectorKey)));
}

float FDAForensics::Roll(uint64 Seed, uint32 Salt)
{
	const uint64 Mixed = DAForensicsPrivate::SplitMix(Seed ^ (static_cast<uint64>(Salt) << 32 | Salt));
	// 24 bits, exactly what a float holds: more would let the top values round up to 1.
	return static_cast<float>(Mixed >> 40) / static_cast<float>(1u << 24);
}

FText FDAForensics::AttackerPhrase(int32 AttackerCount, int32 Detail)
{
	if (AttackerCount <= 0 || Detail <= 0)
	{
		return FText::GetEmpty();
	}
	if (AttackerCount == 1)
	{
		return LOCTEXT("OneAttacker", "There was one attacker.");
	}
	if (Detail == 1)
	{
		return LOCTEXT("SeveralAttackers", "There was more than one attacker.");
	}
	return FText::Format(LOCTEXT("NAttackers", "There were {0} attackers."), FText::AsNumber(AttackerCount));
}

int32 FDAForensics::PacesFor(float DistanceCm)
{
	const float Paces = FMath::Max(0.f, DistanceCm) / 75.f;
	if (Paces < 20.f)
	{
		return FMath::Max(1, FMath::RoundToInt(Paces / 5.f) * 5);
	}
	return FMath::RoundToInt(Paces / 10.f) * 10;
}

FText FDAForensics::Describe(const FDADeathRecord& Record, double WorldNow, float Precision, uint64 Seed, const FDAForensicRules& Rules)
{
	return DescribeReading(Record, WorldNow, FDAForensicReading::FromPrecision(Precision), Seed, Rules);
}

FText FDAForensics::DescribeReading(const FDADeathRecord& Record, double WorldNow, const FDAForensicReading& Reading, uint64 Seed,
	const FDAForensicRules& Rules)
{
	const double Elapsed = FMath::Max(0.0, WorldNow - Record.DeathWorldTime);
	const FText Age = AgePhraseFor(Elapsed, Reading.bExactTime, Reading.AgeFuzz, Roll(Seed, 1));

	TArray<FText> Sentences;

	// What the place is.
	if (Record.Kind == EDADeathSiteKind::NpcGrave)
	{
		Sentences.Add(Record.VictimLabel.IsEmpty() ? LOCTEXT("GraveUnknown", "Someone died here; nothing says who.")
			: FText::Format(LOCTEXT("GraveNamed", "{0} died here."), FText::FromString(Record.VictimLabel)));
	}
	else
	{
		Sentences.Add(Record.bRemainsGone ? LOCTEXT("RemainsGone", "Someone fell here. Little is left but blood and scuffed earth.")
			: LOCTEXT("RemainsHere", "The remains of a traveller."));
	}

	// When, and by what.
	switch (Record.Cause)
	{
	case EDAForensicCause::Violence:
	{
		const FText Wound = WoundPhraseAt(Record, Reading.WoundDetail);
		Sentences.Add(Wound.IsEmpty() ? FText::Format(LOCTEXT("SlainUnknown", "Slain {0}, by what is hard to say."), Age)
			: FText::Format(LOCTEXT("SlainBy", "Slain {0} by {1}."), Age, Wound));
		const FText Attackers = AttackerPhrase(Record.AttackerCount, Reading.AttackerDetail);
		if (!Attackers.IsEmpty())
		{
			Sentences.Add(Attackers);
		}
		break;
	}
	case EDAForensicCause::Starvation:
		Sentences.Add(FText::Format(LOCTEXT("Starved", "Died {0}, wasted by hunger."), Age));
		break;
	case EDAForensicCause::OldAge:
		Sentences.Add(FText::Format(LOCTEXT("OldAge", "Died {0}, worn out by years."), Age));
		break;
	case EDAForensicCause::Unknown:
	default:
		Sentences.Add(FText::Format(LOCTEXT("DeadUnknown", "Dead {0}. What killed them is hard to read."), Age));
		break;
	}

	// The Rootrot shows to anyone.
	if (Record.bRootrotTouched)
	{
		Sentences.Add(LOCTEXT("Rootrot", "Grey veins run through what is left. The Rootrot was at work here."));
	}

	// Tracks.
	if (Record.bHadKiller)
	{
		const bool bLegacyFresh = Reading.TrackLifetimeScale < 0.0
			|| Elapsed <= FMath::Max(0.0, Rules.TrackLifetime) * Reading.TrackLifetimeScale;
		if (Record.bHasHeading && Reading.DirectionPoints > 0 && bLegacyFresh)
		{
			const FText Direction = CompassPoint(Record.HeadingDegrees, Reading.DirectionPoints >= 8);
			FText Prints;
			switch (Record.TrackMaker)
			{
			case EDAForensicTrackMaker::Person: Prints = LOCTEXT("PrintsPerson", "Footprints"); break;
			case EDAForensicTrackMaker::Beast: Prints = LOCTEXT("PrintsBeast", "Paw prints"); break;
			default: Prints = LOCTEXT("PrintsAny", "Tracks"); break;
			}
			if (Reading.bDistance && Record.TrackDistance > 0.f)
			{
				Sentences.Add(FText::Format(LOCTEXT("TracksFar", "{0} lead {1} for some {2} paces."), Prints, Direction,
					FText::AsNumber(PacesFor(Record.TrackDistance))));
			}
			else
			{
				Sentences.Add(FText::Format(LOCTEXT("TracksLead", "{0} lead {1}."), Prints, Direction));
			}
			if (Reading.bTrailSigns && Record.TrailPoints.Num() > 0)
			{
				Sentences.Add(LOCTEXT("TrailSigns", "You mark the trail so you can follow it."));
			}
		}
		else if (Record.bHasHeading)
		{
			Sentences.Add(LOCTEXT("TracksCold", "Any tracks have gone cold."));
		}
		else
		{
			Sentences.Add(LOCTEXT("TracksNone", "No clear trail leads away."));
		}
	}

	return FText::Join(FText::FromString(TEXT(" ")), Sentences);
}

#undef LOCTEXT_NAMESPACE
