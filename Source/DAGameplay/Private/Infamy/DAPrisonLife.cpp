// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAPrisonLife.h"

namespace DAPrisonLifePrivate
{
	float Finite(float Value, float Fallback = 0.f)
	{
		return FMath::IsFinite(Value) ? Value : Fallback;
	}

	float Unit(float Value)
	{
		return FMath::Clamp(Finite(Value), 0.f, 1.f);
	}

	float Logistic(float X)
	{
		return 1.f / (1.f + FMath::Exp(-FMath::Clamp(X, -40.f, 40.f)));
	}

	/** 0 at 0, rising smoothly toward 1; Scale gives about 0.63. */
	float Saturate(float Value, float Scale)
	{
		return 1.f - FMath::Exp(-FMath::Max(0.f, Finite(Value)) / FMath::Max(0.1f, Scale));
	}

	float Mastery(int32 Level, int32 Scale)
	{
		return FMath::Clamp(static_cast<float>(Level - 1) / static_cast<float>(FMath::Max(2, Scale) - 1), 0.f, 1.f);
	}

	/** The level at which Margin would reach Midpoint, given Points from the skill at full mastery. */
	float ChallengeFor(float Margin, float OwnPoints, float Midpoint, float FullPoints, int32 Scale)
	{
		if (FullPoints <= 0.f)
		{
			return -1.f;
		}
		const float Needed = (Midpoint - (Margin - OwnPoints)) / FullPoints;
		const float Levels = static_cast<float>(FMath::Max(2, Scale));
		return FMath::Clamp(1.f + Needed * (Levels - 1.f), 1.f, Levels * 1.5f);
	}

	/**
	 * A good outcome curve and a bad one on one margin. The bad midpoint is kept at or below the good one, so the
	 * two never add to more than 1; the rest is the in-between.
	 */
	void TwoCurves(float Margin, float K, float GoodMid, float BadMid, float MinBad, float MaxGood, float& OutGood, float& OutBad)
	{
		const float Bad = FMath::Min(BadMid, GoodMid);
		const float Floor = FMath::Clamp(MinBad, 0.f, 0.5f);
		OutGood = FMath::Min(Logistic(K * (Margin - GoodMid)), FMath::Clamp(MaxGood, 0.f, 1.f - Floor));
		OutBad = FMath::Clamp(Logistic(K * (Bad - Margin)), Floor, 1.f - OutGood);
	}
}

FDAEscapeRules::FDAEscapeRules()
{
	FDAEscapeMethodRules Locks;
	Locks.Difficulty = 0.5f;
	Locks.PrimarySkill = TEXT("Skill_Lockpicking");
	Locks.SecondarySkill = TEXT("Skill_Pickpocketing");
	Locks.ToolItem = TEXT("Item_BonePick");
	Locks.DarknessScale = 0.75f;
	Locks.CrowdScale = 0.5f;
	Methods.Add(EDAEscapeMethod::Locks, Locks);

	FDAEscapeMethodRules Wall;
	Wall.Difficulty = 1.f;
	Wall.PrimarySkill = TEXT("Skill_Acrobatics");
	Wall.SecondarySkill = TEXT("Skill_Brawling");
	Wall.SecondaryPoints = 0.5f;
	Wall.DarknessScale = 1.75f;
	Wall.CrowdScale = 0.25f;
	Methods.Add(EDAEscapeMethod::Wall, Wall);

	FDAEscapeMethodRules Keys;
	Keys.Difficulty = 1.f;
	Keys.PrimarySkill = TEXT("Skill_Pickpocketing");
	Keys.SecondarySkill = TEXT("Skill_Haggling");
	Keys.DarknessScale = 0.5f;
	Keys.CrowdScale = 2.f;
	Methods.Add(EDAEscapeMethod::Keys, Keys);

	FDAEscapeMethodRules Force;
	Force.Difficulty = 1.5f;
	Force.PrimarySkill = TEXT("Skill_Brawling");
	Force.SecondarySkill = TEXT("Skill_Daggers");
	Force.ToolItem = TEXT("Item_Shiv");
	Force.ToolPoints = 2.f;
	Force.DarknessScale = 0.5f;
	Force.CrowdScale = 1.5f;
	Force.bViolent = true;
	Methods.Add(EDAEscapeMethod::Force, Force);
}

float FDAPrisonLife::Decay(float Value, float Seconds, float HalfLifeSeconds)
{
	const float Safe = FMath::Max(0.f, DAPrisonLifePrivate::Finite(Value));
	return Safe * FMath::Pow(0.5f, FMath::Max(0.f, DAPrisonLifePrivate::Finite(Seconds)) / FMath::Max(1.f, HalfLifeSeconds));
}

FDAEscapeOdds FDAPrisonLife::JudgeEscape(const FDAEscapeContext& C, const FDAEscapeRules& R)
{
	using namespace DAPrisonLifePrivate;
	FDAEscapeOdds O;
	const FDAEscapeMethodRules* Found = R.FindMethod(C.Method);
	const FDAEscapeMethodRules Method = Found ? *Found : FDAEscapeMethodRules();

	const float PrimaryMastery = Mastery(C.PrimaryLevel, R.SkillLevelScale);
	const float OwnPoints = Method.PrimaryPoints * PrimaryMastery;
	O.Skill = OwnPoints + Method.SecondaryPoints * Mastery(C.SecondaryLevel, R.SkillLevelScale);
	O.Tool = (C.bHasTool && !Method.ToolItem.IsNone()) ? Method.ToolPoints : 0.f;
	O.Routine = R.RoutinePoints * Saturate(C.SecondsServed, R.RoutineSeconds);
	O.Friends = R.UnderworldPoints * Saturate(C.UnderworldStanding, R.UnderworldScale);
	O.Body = -R.InjuryPoints * (1.f - Unit(C.HealthFraction)) - R.LoadPoints * Saturate(C.CarriedWeight, R.HeavyLoad);
	O.Cover = Method.DarknessScale * (R.DarknessPoints * (1.f - Unit(C.Light)) + R.WeatherPoints * Unit(C.WeatherCover))
		+ Method.CrowdScale * R.CrowdPoints * Saturate(static_cast<float>(C.PrisonersNearby), R.CrowdScale);
	O.Walls = (C.bPrison ? R.PrisonSecurity : R.JailSecurity) + Method.Difficulty + Finite(C.SiteSecurity);
	O.Guards = R.GuardsPoints * Saturate(static_cast<float>(C.GuardsNearby), 1.f) + R.AlertnessPoints * Saturate(C.GuardAlertness, 1.f);
	O.Watched = R.InfamyTierPoints * static_cast<float>(FMath::Max(0, C.InfamyTier))
		+ R.RecordPoints * Saturate(static_cast<float>(FMath::Max(0, C.PastEscapes) + FMath::Max(0, C.PastFailedEscapes)), R.RecordScale);

	O.Margin = O.Skill + O.Tool + O.Routine + O.Friends + O.Body + O.Cover - O.Walls - O.Guards - O.Watched;
	TwoCurves(O.Margin, FMath::Max(0.05f, R.Steepness), R.EscapeMidpoint, R.CaughtMidpoint, R.MinCaught, R.MaxEscape, O.EscapeChance, O.CaughtChance);
	O.AbortChance = FMath::Max(0.f, 1.f - O.EscapeChance - O.CaughtChance);
	O.Challenge = ChallengeFor(O.Margin, OwnPoints, R.EscapeMidpoint, Method.PrimaryPoints, R.SkillLevelScale);
	return O;
}

FDAEscapeResolution FDAPrisonLife::ResolveEscape(const FDAEscapeContext& Context, float Roll, const FDAEscapeRules& Rules)
{
	using namespace DAPrisonLifePrivate;
	FDAEscapeResolution Out;
	Out.Odds = JudgeEscape(Context, Rules);
	const FDAEscapeMethodRules* Method = Rules.FindMethod(Context.Method);
	const float R = FMath::IsFinite(Roll) ? FMath::Clamp(Roll, 0.f, 1.f) : 1.f;
	if (R >= 1.f - Out.Odds.CaughtChance)
	{
		Out.Kind = EDAEscapeOutcomeKind::Caught;
		// A botch costs more than a near miss, smoothly.
		const float Botch = Logistic(FMath::Max(0.05f, Rules.Steepness) * (FMath::Min(Rules.CaughtMidpoint, Rules.EscapeMidpoint) - Out.Odds.Margin));
		Out.ExtraShare = FMath::Lerp(FMath::Max(0.f, Rules.MinExtraShare), FMath::Max(Rules.MinExtraShare, Rules.MaxExtraShare), Botch)
			+ (Context.bCarryingContraband ? FMath::Max(0.f, Rules.ContrabandExtraShare) : 0.f);
		Out.Alertness = FMath::Max(0.f, Rules.AlertFromCaught);
		Out.LearnWeight = Unit(Rules.CaughtTeaches);
		Out.bAssault = Method && Method->bViolent;
		return Out;
	}
	if (R >= Out.Odds.EscapeChance)
	{
		Out.Kind = EDAEscapeOutcomeKind::Aborted;
		Out.Alertness = FMath::Max(0.f, Rules.AlertFromAborted);
		Out.LearnWeight = Unit(Rules.AbortedTeaches);
		return Out;
	}
	Out.Kind = EDAEscapeOutcomeKind::Escaped;
	Out.LearnWeight = 1.f;
	// A break against long odds makes a bigger name.
	Out.StandingEarned = FMath::Max(0.f, Rules.EscapeStanding) * (1.f + FMath::Max(0.f, Rules.HardWonBonus) * (1.f - Out.Odds.EscapeChance));
	return Out;
}

FDAWagerOdds FDAPrisonLife::JudgeWager(const FDAWagerContext& C, const FDAGamblingRules& R)
{
	using namespace DAPrisonLifePrivate;
	FDAWagerOdds O;
	const float GamblingMastery = Mastery(C.GamblingLevel, R.SkillLevelScale);
	const float OwnPoints = R.GamblingPoints * GamblingMastery;
	const float Sleight = R.SleightPoints * Mastery(C.PickpocketLevel, R.SkillLevelScale);
	const float Table = C.bPrison ? R.PrisonTable : R.JailTable;
	const float StakeShare = C.Purse > 0 ? static_cast<float>(FMath::Max<int64>(0, C.Stake)) / static_cast<float>(C.Purse) : 1.f;
	const float Streak = R.StreakPoints * Saturate(C.Streak, 2.f);
	const float Friends = R.UnderworldPoints * Saturate(C.UnderworldStanding, R.UnderworldScale);

	O.Margin = OwnPoints + Sleight * (C.bLoadedDice ? 1.f : Unit(R.SleightWithoutDice)) + (C.bLoadedDice ? R.LoadedDicePoints : 0.f) + Friends
		- Table - Streak - R.NervesPoints * Saturate(StakeShare, 0.5f) - R.InjuryPoints * (1.f - Unit(C.HealthFraction));
	// The ceiling is held below even money whatever the rules say: the tables are a sink, never a faucet.
	const float MaxWin = FMath::Clamp(R.MaxWin, 0.f, 0.49f);
	const float MinWin = FMath::Clamp(R.MinWin, 0.f, MaxWin);
	const float K = FMath::Max(0.05f, R.Steepness);
	O.WinChance = FMath::Lerp(MinWin, MaxWin, Logistic(K * (O.Margin - R.WinMidpoint)));
	if (C.bLoadedDice)
	{
		// Spotting turns on hands and nerve against the table's eyes, sharper after a streak.
		const float CheatMargin = Sleight + 0.5f * OwnPoints + Friends - Table - Streak;
		O.SpottedChance = FMath::Clamp(Logistic(K * (R.SpottedMidpoint - CheatMargin)), Unit(R.MinSpotted), 1.f);
	}
	O.Challenge = ChallengeFor(O.Margin, OwnPoints, R.WinMidpoint, R.GamblingPoints, R.SkillLevelScale);
	return O;
}

FDAWagerResolution FDAPrisonLife::ResolveWager(const FDAWagerContext& Context, float WinRoll, float SpotRoll, const FDAGamblingRules& Rules)
{
	using namespace DAPrisonLifePrivate;
	FDAWagerResolution Out;
	Out.Odds = JudgeWager(Context, Rules);
	if (Context.Stake <= 0)
	{
		return Out;
	}
	// Bigger stakes make more of a name, with diminishing returns.
	const float StakeShare = FMath::Clamp(static_cast<float>(Context.Stake) / static_cast<float>(FMath::Max(1, Rules.MaxWager)), 0.f, 1.f);
	Out.StandingChange = FMath::Max(0.f, Rules.UnderworldPerWager) * FMath::Sqrt(StakeShare);
	const float Spot = FMath::IsFinite(SpotRoll) ? FMath::Clamp(SpotRoll, 0.f, 1.f) : 0.f;
	if (Context.bLoadedDice && Spot < Out.Odds.SpottedChance)
	{
		Out.bSpotted = true;
		Out.StandingChange = -FMath::Max(0.f, Rules.SpottedStandingLoss);
		Out.LearnWeight = Unit(Rules.LossTeaches);
		return Out;
	}
	const float Win = FMath::IsFinite(WinRoll) ? FMath::Clamp(WinRoll, 0.f, 1.f) : 1.f;
	if (Win < Out.Odds.WinChance)
	{
		Out.bWon = true;
		Out.Payout = Context.Stake * 2;
		Out.StreakAdded = FMath::Max(0.f, Rules.StreakPerWin);
		Out.LearnWeight = 1.f;
		return Out;
	}
	Out.LearnWeight = Unit(Rules.LossTeaches);
	return Out;
}

float FDAPrisonLife::LabourOutput(const FDALabourContext& C, const FDAPrisonLabourRules& R)
{
	using namespace DAPrisonLifePrivate;
	const float Skill = FMath::Lerp(FMath::Max(0.f, R.NoviceOutput), FMath::Max(0.f, R.MasterOutput),
		FMath::SmoothStep(0.f, 1.f, Mastery(C.SkillLevel, R.SkillLevelScale)));
	const float Floor = Unit(R.FatigueFloor);
	const float Fatigue = Floor + (1.f - Floor) * Decay(1.f, C.SecondsAtIt, R.FatigueHalfLifeSeconds);
	const float Health = FMath::Lerp(Unit(R.InjuredOutput), 1.f, Unit(C.HealthFraction));
	float Output = Skill * Fatigue * Health;
	if (C.bHonestWork)
	{
		Output /= 1.f + FMath::Max(0.f, R.AlertnessPenalty) * FMath::Max(0.f, Finite(C.GuardAlertness));
	}
	else
	{
		Output *= 1.f + FMath::Max(0.f, R.ContactsBoost) * Saturate(C.UnderworldStanding, R.ContactsScale);
	}
	return FMath::Max(0.f, Output);
}
