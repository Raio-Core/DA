// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Skills/DASkillLogic.h"

namespace DASkillLogicPrivate
{
	int32 KeyLength(FName Key)
	{
		return Key.ToString().Len();
	}

	/** Rounds a non-negative amount of experience to whole points. */
	int64 RoundXp(double Value)
	{
		return Value <= 0.0 ? 0 : static_cast<int64>(FMath::FloorToDouble(Value + 0.5));
	}

	/** Index of the Lower skill that should give up a level next: the highest level, then the lowest ID. */
	int32 PickSkillToLower(const FDASkillSet& Set, const FDASkillCatalog& Catalog, int32 ExcludeIndex)
	{
		int32 Best = INDEX_NONE;
		for (int32 Index = 0; Index < Set.Skills.Num(); ++Index)
		{
			const FDASkillProgress& P = Set.Skills[Index];
			if (Index == ExcludeIndex || P.Lock != EDASkillLock::Lower || P.Level <= 1 || !Catalog.Contains(P.SkillId))
			{
				continue;
			}
			if (Best == INDEX_NONE || P.Level > Set.Skills[Best].Level
				|| (P.Level == Set.Skills[Best].Level && P.SkillId.LexicalLess(Set.Skills[Best].SkillId)))
			{
				Best = Index;
			}
		}
		return Best;
	}

	/** The repeat-rule multiplier for one more use of Key, and records the use. */
	float TakeRepeat(FDASkillGainTracker::FSkillMemory& Memory, const FDASkillRules& Rules, FName Key, double Now, bool bRecord)
	{
		if (Key.IsNone())
		{
			return 1.f;
		}
		FDASkillGainTracker::FSource* Source = Memory.Sources.FindByPredicate([Key](const FDASkillGainTracker::FSource& S) { return S.Key == Key; });
		int32 PriorUses = 0;
		if (Source && Now - Source->WindowStart < Rules.RepeatWindowSeconds)
		{
			PriorUses = Source->Uses;
		}
		const int32 Over = PriorUses + 1 - FMath::Max(0, Rules.RepeatFreeUses);
		const float Multiplier = Over <= 0 ? 1.f : FMath::Max(Rules.RepeatFloor, FMath::Pow(Rules.RepeatDecay, static_cast<float>(Over)));
		if (bRecord)
		{
			if (!Source)
			{
				if (Memory.Sources.Num() >= FDASkillGainTracker::MaxSourcesPerSkill)
				{
					int32 Oldest = 0;
					for (int32 Index = 1; Index < Memory.Sources.Num(); ++Index)
					{
						if (Memory.Sources[Index].WindowStart < Memory.Sources[Oldest].WindowStart)
						{
							Oldest = Index;
						}
					}
					Memory.Sources.RemoveAt(Oldest);
				}
				Source = &Memory.Sources.AddDefaulted_GetRef();
				Source->Key = Key;
				Source->WindowStart = Now;
			}
			else if (Now - Source->WindowStart >= Rules.RepeatWindowSeconds)
			{
				Source->Uses = 0;
				Source->WindowStart = Now;
			}
			++Source->Uses;
		}
		return Multiplier;
	}

	/** Recent experience in one skill, faded to Now. */
	double RecentXpAt(const FDASkillGainTracker::FSkillMemory& Memory, const FDASkillRules& Rules, double Now)
	{
		const double Elapsed = FMath::Max(0.0, Now - Memory.RecentAt);
		return Memory.RecentXp * FMath::Pow(0.5, Elapsed / FMath::Max(1.0, static_cast<double>(Rules.FatigueHalfLifeSeconds)));
	}
}

// ---- FDASkillGainTracker ----

FDASkillGainTracker::FSkillMemory& FDASkillGainTracker::FindOrAdd(FName SkillId)
{
	if (FSkillMemory* Found = Skills.FindByPredicate([SkillId](const FSkillMemory& M) { return M.SkillId == SkillId; }))
	{
		return *Found;
	}
	FSkillMemory& Added = Skills.AddDefaulted_GetRef();
	Added.SkillId = SkillId;
	return Added;
}

const FDASkillGainTracker::FSkillMemory* FDASkillGainTracker::Find(FName SkillId) const
{
	return Skills.FindByPredicate([SkillId](const FSkillMemory& M) { return M.SkillId == SkillId; });
}

// ---- FDASkillCatalog ----

bool FDASkillCatalog::Add(const FDASkillSpec& Spec)
{
	if (!FDASkillLogic::Validate(Spec).IsEmpty())
	{
		return false;
	}
	if (FDASkillSpec* Existing = Specs.FindByPredicate([&Spec](const FDASkillSpec& S) { return S.SkillId == Spec.SkillId; }))
	{
		*Existing = Spec;
		return true;
	}
	Specs.Add(Spec);
	Specs.Sort([](const FDASkillSpec& A, const FDASkillSpec& B) { return A.SkillId.LexicalLess(B.SkillId); });
	return true;
}

const FDASkillSpec* FDASkillCatalog::Find(FName SkillId) const
{
	return Specs.FindByPredicate([SkillId](const FDASkillSpec& S) { return S.SkillId == SkillId; });
}

TArray<FDASkillCatalog::FMatch> FDASkillCatalog::FindMatches(TConstArrayView<FName> Activities) const
{
	TArray<FMatch> Matches;
	for (const FDASkillSpec& Spec : Specs)
	{
		FMatch Best;
		int32 BestLength = -1;
		for (const FDASkillActivity& Activity : Spec.Activities)
		{
			for (const FName& Reported : Activities)
			{
				if (FDASkillLogic::KeyMatches(Activity.ActivityKey, Reported))
				{
					const int32 Length = DASkillLogicPrivate::KeyLength(Activity.ActivityKey);
					if (Length > BestLength)
					{
						BestLength = Length;
						Best.Spec = &Spec;
						Best.Activity = &Activity;
					}
				}
			}
		}
		if (Best.Spec)
		{
			Matches.Add(Best);
		}
	}
	return Matches;
}

// ---- FDASkillLogic ----

FString FDASkillLogic::Validate(const FDASkillSpec& Spec)
{
	if (Spec.SkillId.IsNone())
	{
		return TEXT("SkillId is empty");
	}
	if (Spec.MasteryLevel < 2 || Spec.MasteryLevel > 1000)
	{
		return FString::Printf(TEXT("%s: MasteryLevel %d is outside 2..1000"), *Spec.SkillId.ToString(), Spec.MasteryLevel);
	}
	if (!(Spec.XpCurveScale >= 0.01f))
	{
		return FString::Printf(TEXT("%s: XpCurveScale must be at least 0.01"), *Spec.SkillId.ToString());
	}
	for (const FDASkillActivity& Activity : Spec.Activities)
	{
		if (Activity.ActivityKey.IsNone())
		{
			return FString::Printf(TEXT("%s: an activity has no key"), *Spec.SkillId.ToString());
		}
		if (!(Activity.XpPerUse >= 0.f) || !FMath::IsFinite(Activity.XpPerUse))
		{
			return FString::Printf(TEXT("%s: %s has a negative XpPerUse"), *Spec.SkillId.ToString(), *Activity.ActivityKey.ToString());
		}
	}
	for (const FDASkillEffectSpec& Effect : Spec.Effects)
	{
		if (!FMath::IsFinite(Effect.AtMastery) || Effect.AtMastery < -0.9f || Effect.AtMastery > 10.f)
		{
			return FString::Printf(TEXT("%s: an effect's AtMastery is outside -0.9..10"), *Spec.SkillId.ToString());
		}
	}
	return FString();
}

bool FDASkillLogic::KeyMatches(FName ActivityKey, FName Activity)
{
	if (ActivityKey.IsNone() || Activity.IsNone())
	{
		return false;
	}
	if (ActivityKey == Activity)
	{
		return true;
	}
	// FName compares case-insensitively; compare the strings the same way.
	const FString Key = ActivityKey.ToString();
	const FString Reported = Activity.ToString();
	if (Reported.Len() <= Key.Len() || (*Reported)[Key.Len()] != TEXT('.'))
	{
		return false;
	}
	return FName(*Reported.Left(Key.Len())) == ActivityKey;
}

FName FDASkillLogic::MakeActivity(const TCHAR* Prefix, const FString& Name)
{
	return FName(*FString::Printf(TEXT("%s.%s"), Prefix, *Name));
}

int64 FDASkillLogic::XpForLevel(const FDASkillSpec& Spec, const FDASkillRules& Rules, int32 Level)
{
	const int32 Clamped = FMath::Clamp(Level, 1, LevelLimit);
	if (Clamped <= 1)
	{
		return 0;
	}
	const double Base = static_cast<double>(FMath::Max<int64>(1, Rules.CurveBaseXp)) * FMath::Max(0.01, static_cast<double>(Spec.XpCurveScale));
	const double Exponent = FMath::Clamp(static_cast<double>(Rules.CurveExponent), 1.0, 4.0);
	// The ceiling only matters for extreme settings; it keeps the conversion to int64 defined.
	const double Value = FMath::Min(Base * FMath::Pow(static_cast<double>(Clamped - 1), Exponent), 4.0e18);
	// Strictly increasing, even for tiny bases, so every level costs at least one point.
	return FMath::Max<int64>(static_cast<int64>(FMath::FloorToDouble(Value + 0.5)), Clamped - 1);
}

int32 FDASkillLogic::LevelForXp(const FDASkillSpec& Spec, const FDASkillRules& Rules, int64 Xp)
{
	// Binary search for the highest level whose threshold Xp has reached.
	int32 Lo = 1;
	int32 Hi = LevelLimit;
	while (Lo < Hi)
	{
		const int32 Mid = Lo + (Hi - Lo + 1) / 2;
		if (Xp >= XpForLevel(Spec, Rules, Mid))
		{
			Lo = Mid;
		}
		else
		{
			Hi = Mid - 1;
		}
	}
	return Lo;
}

float FDASkillLogic::ProgressInLevel(const FDASkillSpec& Spec, const FDASkillRules& Rules, int64 Xp)
{
	const int32 Level = LevelForXp(Spec, Rules, Xp);
	if (Level >= LevelLimit)
	{
		return 1.f;
	}
	const int64 Start = XpForLevel(Spec, Rules, Level);
	const int64 Next = XpForLevel(Spec, Rules, Level + 1);
	return Next > Start ? FMath::Clamp(static_cast<float>(static_cast<double>(Xp - Start) / static_cast<double>(Next - Start)), 0.f, 1.f) : 0.f;
}

float FDASkillLogic::ChallengeMultiplier(const FDASkillRules& Rules, int32 Level, float Challenge, int32 MasteryLevel)
{
	if (!(Challenge >= 0.f))
	{
		return 1.f;
	}
	// The world's challenges stop around the mastery level, so a master is measured against that, not their own level.
	// Between the two a use is simply fair; only something above the master's real level earns the bonus.
	float Reference = static_cast<float>(Level);
	if (Level > MasteryLevel)
	{
		Reference = FMath::Clamp(Challenge, static_cast<float>(MasteryLevel), static_cast<float>(Level));
	}
	const float Gap = Challenge - Reference;
	if (Gap >= 0.f)
	{
		return 1.f + FMath::Min(FMath::Max(0.f, Rules.MaxChallengeBonus), Gap * FMath::Max(0.f, Rules.BonusPerLevelAbove));
	}
	const float Trivial = FMath::Max(1.f, Rules.TrivialGap);
	return FMath::Clamp(1.f + Gap / Trivial, 0.f, 1.f);
}

float FDASkillLogic::ClimbChallenge(float Height, float BaseReach, float BaseChallenge)
{
	return FMath::Max(BaseChallenge, (Height - BaseReach) / ClimbReachPerLevel);
}

float FDASkillLogic::MasteryGainMultiplier(const FDASkillRules& Rules, int32 MasteryLevel, int32 Level)
{
	const float Above = static_cast<float>(FMath::Max(0, Level - MasteryLevel));
	return 1.f / (1.f + Above / FMath::Max(1.f, Rules.MasteryGainHalfLevels));
}

int32 FDASkillLogic::TotalPoints(const FDASkillSet& Set, const FDASkillCatalog& Catalog)
{
	int32 Points = 0;
	for (const FDASkillProgress& P : Set.Skills)
	{
		if (Catalog.Contains(P.SkillId))
		{
			Points += FMath::Max(0, P.Level - 1);
		}
	}
	return Points;
}

TArray<FDASkillGain> FDASkillLogic::RecordUse(FDASkillSet& Set, FDASkillGainTracker* Tracker, const FDASkillCatalog& Catalog,
	const FDASkillRules& Rules, const FDASkillUse& Use)
{
	using namespace DASkillLogicPrivate;

	TArray<FDASkillGain> Gains;
	const float Weight = FMath::IsFinite(Use.Weight) ? FMath::Clamp(Use.Weight, 0.f, 100.f) : 0.f;

	for (const FDASkillCatalog::FMatch& Match : Catalog.FindMatches(Use.Activities))
	{
		const FDASkillSpec& Spec = *Match.Spec;
		FDASkillGain& Gain = Gains.AddDefaulted_GetRef();
		Gain.SkillId = Spec.SkillId;

		int32 Index = Set.IndexOf(Spec.SkillId);
		const int32 CurrentLevel = Index == INDEX_NONE ? 1 : Set.Skills[Index].Level;
		const EDASkillLock CurrentLock = Index == INDEX_NONE ? EDASkillLock::Raise : Set.Skills[Index].Lock;
		Gain.OldLevel = Gain.NewLevel = CurrentLevel;

		// Using a skill keeps the rust off, even when the use teaches nothing.
		if (Index != INDEX_NONE && Use.NowUnix > 0)
		{
			Set.Skills[Index].LastUsedAt = Use.NowUnix;
		}

		if (CurrentLock != EDASkillLock::Raise)
		{
			Gain.Outcome = EDASkillGainOutcome::NotRaising;
			continue;
		}
		if (CurrentLevel >= LevelLimit)
		{
			Gain.Outcome = EDASkillGainOutcome::AtLevelLimit;
			continue;
		}

		const float Challenge = Match.Activity->Challenge >= 0.f ? Match.Activity->Challenge : Use.Challenge;
		double Multiplier = ChallengeMultiplier(Rules, CurrentLevel, Challenge, Spec.MasteryLevel);
		Multiplier *= MasteryGainMultiplier(Rules, Spec.MasteryLevel, CurrentLevel);

		FDASkillGainTracker::FSkillMemory* Memory = nullptr;
		if (Tracker)
		{
			Memory = &Tracker->FindOrAdd(Spec.SkillId);
			if (Use.NowSeconds - Memory->LastGainSeconds < Rules.MinSecondsBetweenGains)
			{
				Gain.Outcome = EDASkillGainOutcome::NothingEarned;
				continue;
			}
			Multiplier *= TakeRepeat(*Memory, Rules, Use.SourceKey, Use.NowSeconds, /*bRecord*/ true);
			if (RecentXpAt(*Memory, Rules, Use.NowSeconds) >= static_cast<double>(Rules.FatigueSoftXp))
			{
				Multiplier *= FMath::Clamp(static_cast<double>(Rules.FatigueMultiplier), 0.0, 1.0);
			}
		}

		int64 Earned = RoundXp(static_cast<double>(Match.Activity->XpPerUse) * Weight * Multiplier);
		if (Earned <= 0)
		{
			Gain.Outcome = EDASkillGainOutcome::NothingEarned;
			continue;
		}

		if (Index == INDEX_NONE)
		{
			FDASkillProgress& Added = Set.Skills.AddDefaulted_GetRef();
			Added.SkillId = Spec.SkillId;
			Added.LastUsedAt = FMath::Max<int64>(0, Use.NowUnix);
			Index = Set.Skills.Num() - 1;
		}

		const int64 XpBefore = Set.Skills[Index].Xp;
		// Walk level by level so every level crossed is checked against the cap.
		const int64 TopXp = XpForLevel(Spec, Rules, LevelLimit);
		int64 Remaining = Earned;
		Gain.Outcome = EDASkillGainOutcome::Gained;
		while (Remaining > 0)
		{
			FDASkillProgress& Progress = Set.Skills[Index];
			if (Progress.Level >= LevelLimit)
			{
				break;
			}
			const int64 NextThreshold = XpForLevel(Spec, Rules, Progress.Level + 1);
			const int64 ToNext = NextThreshold - Progress.Xp;
			if (Remaining < ToNext)
			{
				Progress.Xp += Remaining;
				Remaining = 0;
				break;
			}
			// This gain crosses into the next level: it needs a free point.
			if (Rules.TotalPointCap > 0 && TotalPoints(Set, Catalog) >= Rules.TotalPointCap)
			{
				const int32 LowerIndex = PickSkillToLower(Set, Catalog, Index);
				if (LowerIndex == INDEX_NONE)
				{
					// Stop one point short of the next level; the rest is lost.
					Progress.Xp = FMath::Max(Progress.Xp, NextThreshold - 1);
					Remaining = 0;
					Gain.bStoppedByCap = true;
					break;
				}
				FDASkillProgress& Lowered = Set.Skills[LowerIndex];
				const FDASkillSpec* LoweredSpec = Catalog.Find(Lowered.SkillId);
				Lowered.Level -= 1;
				Lowered.Xp = LoweredSpec ? XpForLevel(*LoweredSpec, Rules, Lowered.Level) : 0;
				Gain.LoweredSkills.Add(Lowered.SkillId);
			}
			FDASkillProgress& Raised = Set.Skills[Index];
			Raised.Xp = NextThreshold;
			Raised.Level += 1;
			Remaining -= ToNext;
		}
		FDASkillProgress& Final = Set.Skills[Index];
		Final.Xp = FMath::Min(Final.Xp, TopXp);
		Gain.NewLevel = Final.Level;
		Gain.XpGained = Final.Xp - XpBefore;
		if (Gain.XpGained <= 0 && Gain.NewLevel == Gain.OldLevel)
		{
			Gain.XpGained = 0;
			Gain.Outcome = Gain.bStoppedByCap ? EDASkillGainOutcome::CapFull : EDASkillGainOutcome::NothingEarned;
		}

		if (Memory && Gain.XpGained > 0)
		{
			Memory->RecentXp = RecentXpAt(*Memory, Rules, Use.NowSeconds) + static_cast<double>(Gain.XpGained);
			Memory->RecentAt = Use.NowSeconds;
			Memory->LastGainSeconds = Use.NowSeconds;
		}
	}
	return Gains;
}

TArray<FName> FDASkillLogic::ApplyRust(FDASkillSet& Set, const FDASkillCatalog& Catalog, const FDASkillRules& Rules, int64 NowUnix)
{
	constexpr double SecondsPerDay = 86400.0;

	TArray<FName> Fallen;
	if (NowUnix <= 0 || !(Rules.RustHalfLifeDays > 0.f))
	{
		return Fallen;
	}
	const int64 GraceSeconds = static_cast<int64>(FMath::Max(0.0, static_cast<double>(Rules.RustGraceDays)) * SecondsPerDay);
	for (FDASkillProgress& P : Set.Skills)
	{
		const FDASkillSpec* Spec = Catalog.Find(P.SkillId);
		if (!Spec || P.Level <= Spec->MasteryLevel)
		{
			continue;
		}
		// Unknown (an old save) or in the future (the clock was set back): start counting from now.
		if (P.LastUsedAt <= 0 || P.LastUsedAt > NowUnix)
		{
			P.LastUsedAt = NowUnix;
			continue;
		}
		const int64 RustingSeconds = NowUnix - P.LastUsedAt - GraceSeconds;
		if (RustingSeconds <= 0)
		{
			continue;
		}
		const int64 MasteryXp = XpForLevel(*Spec, Rules, Spec->MasteryLevel);
		const double Above = static_cast<double>(P.Xp - MasteryXp);
		const double Kept = Above * FMath::Pow(0.5, static_cast<double>(RustingSeconds) / (static_cast<double>(Rules.RustHalfLifeDays) * SecondsPerDay));
		const int64 Lost = static_cast<int64>(FMath::FloorToDouble(Above - Kept));
		if (Lost <= 0)
		{
			continue; // Less than a point so far: leave the clock running so it adds up.
		}
		P.Xp = FMath::Max(MasteryXp, P.Xp - Lost);
		// These days are paid for, and the grace period is already spent.
		P.LastUsedAt = NowUnix - GraceSeconds;
		const int32 NewLevel = LevelForXp(*Spec, Rules, P.Xp);
		if (NewLevel < P.Level)
		{
			Fallen.Add(P.SkillId);
		}
		P.Level = NewLevel;
	}
	return Fallen;
}

bool FDASkillLogic::SetLock(FDASkillSet& Set, const FDASkillCatalog& Catalog, FName SkillId, EDASkillLock Lock)
{
	if (!Catalog.Contains(SkillId) || static_cast<uint8>(Lock) > static_cast<uint8>(EDASkillLock::Lower))
	{
		return false;
	}
	FDASkillProgress* Progress = Set.Find(SkillId);
	if (!Progress)
	{
		if (Lock == EDASkillLock::Raise)
		{
			return true; // Absent skills already raise.
		}
		Progress = &Set.Skills.AddDefaulted_GetRef();
		Progress->SkillId = SkillId;
	}
	Progress->Lock = Lock;
	return true;
}

void FDASkillLogic::Sanitize(FDASkillSet& Set, const FDASkillCatalog& Catalog, const FDASkillRules& Rules)
{
	TArray<FDASkillProgress> Clean;
	for (const FDASkillProgress& P : Set.Skills)
	{
		if (P.SkillId.IsNone() || P.Xp < 0 || static_cast<uint8>(P.Lock) > static_cast<uint8>(EDASkillLock::Lower)
			|| Clean.ContainsByPredicate([&P](const FDASkillProgress& C) { return C.SkillId == P.SkillId; }))
		{
			continue;
		}
		FDASkillProgress Fixed = P;
		if (const FDASkillSpec* Spec = Catalog.Find(P.SkillId))
		{
			Fixed.Xp = FMath::Min(Fixed.Xp, XpForLevel(*Spec, Rules, LevelLimit));
			Fixed.Level = LevelForXp(*Spec, Rules, Fixed.Xp);
		}
		Fixed.Level = FMath::Max(1, Fixed.Level);
		Clean.Add(Fixed);
	}
	Set.Skills = MoveTemp(Clean);
}

float FDASkillLogic::EffectFraction(const FDASkillSpec& Spec, const FDASkillRules& Rules, int32 Level)
{
	if (Spec.MasteryLevel <= 1)
	{
		return 0.f;
	}
	if (Level <= Spec.MasteryLevel)
	{
		return FMath::Max(0.f, static_cast<float>(Level - 1) / static_cast<float>(Spec.MasteryLevel - 1));
	}
	const float Above = static_cast<float>(Level - Spec.MasteryLevel);
	return 1.f + FMath::Clamp(Rules.MasteryMaxExtraEffect, 0.f, 1.f) * Above / (Above + FMath::Max(1.f, Rules.MasteryEffectHalfLevels));
}

float FDASkillLogic::EffectAtLevel(const FDASkillSpec& Spec, const FDASkillRules& Rules, EDASkillEffect Effect, int32 Level)
{
	const float Fraction = EffectFraction(Spec, Rules, Level);
	float Total = 0.f;
	for (const FDASkillEffectSpec& E : Spec.Effects)
	{
		if (E.Effect == Effect)
		{
			Total += E.AtMastery * Fraction;
		}
	}
	return Total;
}

float FDASkillLogic::EffectForUse(const FDASkillSet& Set, const FDASkillCatalog& Catalog, const FDASkillRules& Rules, TConstArrayView<FName> Activities, EDASkillEffect Effect)
{
	float Total = 0.f;
	for (const FDASkillCatalog::FMatch& Match : Catalog.FindMatches(Activities))
	{
		Total += EffectAtLevel(*Match.Spec, Rules, Effect, Set.GetLevel(Match.Spec->SkillId));
	}
	return Total;
}

float FDASkillLogic::MultiplierForUse(const FDASkillSet& Set, const FDASkillCatalog& Catalog, const FDASkillRules& Rules, TConstArrayView<FName> Activities, EDASkillEffect Effect)
{
	return FMath::Max(0.1f, 1.f + EffectForUse(Set, Catalog, Rules, Activities, Effect));
}

int32 FDASkillLogic::ScaleYield(int32 Count, float Bonus, float Roll01)
{
	if (Count <= 0 || !(Bonus > 0.f))
	{
		return FMath::Max(0, Count);
	}
	const double Extra = static_cast<double>(Count) * FMath::Min(static_cast<double>(Bonus), 10.0);
	const double Whole = FMath::FloorToDouble(Extra);
	const int64 Total = static_cast<int64>(Count) + static_cast<int64>(Whole) + ((static_cast<double>(Roll01) < Extra - Whole) ? 1 : 0);
	return static_cast<int32>(FMath::Min<int64>(Total, MAX_int32));
}
