// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAPickpocket.h"

#include "Items/DAWeaponTypes.h"

namespace DAPickpocketPrivate
{
	float Finite(float Value, float Fallback = 0.f)
	{
		return FMath::IsFinite(Value) ? Value : Fallback;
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

	/** Mastery 0..1 from a level on 1..Scale. */
	float Mastery(int32 Level, int32 Scale)
	{
		return FMath::Clamp(static_cast<float>(Level - 1) / static_cast<float>(FMath::Max(2, Scale) - 1), 0.f, 1.f);
	}

	float Tanh(float X)
	{
		return 2.f * Logistic(2.f * X) - 1.f;
	}

	float Unit(float Value)
	{
		return FMath::Clamp(Finite(Value), 0.f, 1.f);
	}

	float CoverOf(EDAWeatherState Weather, const FDAPickpocketRules& Rules)
	{
		switch (Weather)
		{
		case EDAWeatherState::Overcast: return Rules.OvercastCover;
		case EDAWeatherState::Rain:     return Rules.RainCover;
		case EDAWeatherState::Storm:    return Rules.StormCover;
		case EDAWeatherState::Fog:      return Rules.FogCover;
		case EDAWeatherState::Snow:     return Rules.SnowCover;
		default:                        return 0.f;
		}
	}
}

float FDAPickpocketWariness::ValueAt(double Now, float HalfLifeSeconds) const
{
	const double Age = FMath::Max(0.0, Now - AtSeconds);
	return Value * static_cast<float>(FMath::Pow(0.5, Age / FMath::Max(1.0, static_cast<double>(HalfLifeSeconds))));
}

void FDAPickpocketWariness::Add(double Now, float Amount, float HalfLifeSeconds)
{
	Value = ValueAt(Now, HalfLifeSeconds) + FMath::Max(0.f, DAPickpocketPrivate::Finite(Amount));
	AtSeconds = Now;
}

float FDAPickpocket::SceneLight(float Daylight, float MoonIllumination, float MoonElevationDegrees, bool bInTown, const FDAPickpocketRules& Rules)
{
	using namespace DAPickpocketPrivate;
	// Only a moon that is up lights anything.
	const float Fullness = Unit(MoonIllumination);
	const float MoonUp = FMath::Clamp(Finite(MoonElevationDegrees) / 30.f, 0.f, 1.f);
	const float Night = FMath::Max(Unit(Rules.FullMoonLight) * Fullness * MoonUp, bInTown ? Unit(Rules.TownNightLight) : 0.f);
	const float Day = Unit(Daylight);
	return FMath::Clamp(Day + (1.f - Day) * Night, 0.f, 1.f);
}

float FDAPickpocket::WeatherCover(EDAWeatherState Weather, EDAWeatherState Next, float Blend, const FDAPickpocketRules& Rules)
{
	using namespace DAPickpocketPrivate;
	return FMath::Lerp(Unit(CoverOf(Weather, Rules)), Unit(CoverOf(Next, Rules)), Unit(Blend));
}

float FDAPickpocket::GearNoise(TConstArrayView<EDAArmourClass> Worn, const FDAPickpocketRules& Rules)
{
	using namespace DAPickpocketPrivate;
	float Sum = 0.f;
	for (const EDAArmourClass Class : Worn)
	{
		switch (Class)
		{
		case EDAArmourClass::Cloth:   Sum += Unit(Rules.ClothNoise); break;
		case EDAArmourClass::Leather: Sum += Unit(Rules.LeatherNoise); break;
		case EDAArmourClass::Mail:    Sum += Unit(Rules.MailNoise); break;
		case EDAArmourClass::Plate:   Sum += Unit(Rules.PlateNoise); break;
		default: break;
		}
	}
	// Soft cap: a second mail piece adds less than the first.
	return FMath::Min(1.f, Saturate(Sum, 0.5f) / Saturate(1.f, 0.5f));
}

FDAPickpocketOdds FDAPickpocket::Judge(const FDAPickpocketContext& C, const FDAPickpocketRules& R)
{
	using namespace DAPickpocketPrivate;
	FDAPickpocketOdds O;

	// ---- Thief ----
	const float PickMastery = Mastery(C.PickpocketLevel, R.SkillLevelScale);
	O.Skill = R.PickpocketSkillPoints * PickMastery + R.AcrobaticsSkillPoints * Mastery(C.AcrobaticsLevel, R.SkillLevelScale);
	const float Facing = FMath::Clamp(Finite(C.FacingCos), -1.f, 1.f);
	const float FrontShare = 0.5f * (1.f + Facing);
	// Patter only works on someone looking at you.
	O.Patter = R.PatterSkillPoints * Mastery(C.HagglingLevel, R.SkillLevelScale) * FrontShare;
	O.Underworld = R.UnderworldPoints * Saturate(C.UnderworldStanding, R.UnderworldScale);
	O.Approach = -R.ApproachPoints * Facing;
	if (C.bCrouched)
	{
		O.Approach += R.CrouchPoints - R.CrouchOddPoints * FrontShare;
	}
	const float ReachSpan = FMath::Max(1.f, R.FarDistance - R.CloseDistance);
	O.Reach = -R.ReachPenaltyPoints * FMath::SmoothStep(0.f, 1.f, (Finite(C.Distance) - R.CloseDistance) / ReachSpan);
	const float Run = FMath::Clamp(Finite(C.ThiefSpeed) / FMath::Max(1.f, R.RunSpeed), 0.f, 1.f);
	O.Movement = -R.RunningPenaltyPoints * Run * Run
		+ R.JostlePoints * FMath::Clamp(Finite(C.MarkSpeed) / FMath::Max(1.f, R.WalkSpeed), 0.f, 1.f);
	O.Gear = -R.NoisePenaltyPoints * Unit(C.GearNoise) - R.LoadPenaltyPoints * Saturate(C.CarriedWeight, R.HeavyLoad);
	O.Cover = R.CrowdCoverPoints * Saturate(static_cast<float>(C.Bystanders), R.CrowdScale) + (C.bMarketDay ? R.MarketDayPoints : 0.f);
	O.Darkness = R.DarknessPoints * (1.f - Unit(C.Light));
	O.WeatherCover = R.WeatherPoints * FDAPickpocket::WeatherCover(C.Weather, C.NextWeather, C.WeatherBlend, R);

	// ---- Mark ----
	O.Watchfulness = R.BaseAwareness + R.VigilancePoints * FMath::Clamp(Finite(C.Vigilance), -1.f, 1.f)
		+ (C.bShopkeeper ? R.ShopkeeperPoints : 0.f) + R.StandingPoints * static_cast<float>(static_cast<int32>(C.Standing))
		+ R.WatchNearbyPoints * Saturate(static_cast<float>(C.Watchers), 1.f)
		+ (C.bWeaponOut ? R.WeaponOutPoints : 0.f);

	float Busy = 0.f;
	if (C.Action == EDANpcAction::Resting)
	{
		Busy = R.RestingPoints;
	}
	else if (C.Action == EDANpcAction::Working)
	{
		Busy = R.WorkingPoints;
	}
	O.Distraction = Busy + R.TiredPoints * (1.f - Unit(C.Needs.Rest)) + R.HungryPoints * (1.f - Unit(C.Needs.Hunger))
		+ (C.bGrieving ? R.GriefPoints : 0.f) + R.DrunkPoints * Unit(C.Drunkenness)
		- R.FrightenedPoints * (1.f - Unit(C.Needs.Safety));

	const float Opinion = Finite(C.OpinionScore) / FMath::Max(0.1f, R.OpinionScale);
	O.Suspicion = (C.bBelievesThief ? R.KnownThiefPoints : 0.f) + (C.bBelievesViolent ? R.KnownViolentPoints : 0.f)
		+ (C.bBelievesServedTime ? R.ServedTimePoints : 0.f) + (C.bHarmedSelfOrKin ? R.GrudgePoints : 0.f)
		+ (Opinion > 0.f ? -R.TrustPoints * Tanh(Opinion) : R.DistrustPoints * Tanh(-Opinion))
		+ R.InfamyTierPoints * static_cast<float>(static_cast<int32>(C.Infamy))
		+ R.RecordPoints * Saturate(static_cast<float>(C.KnownThefts), R.RecordScale);
	O.Wariness = R.MarkWaryPoints * Saturate(C.MarkWariness, 1.f) + R.ThiefHeatPoints * Saturate(C.ThiefHeat, 2.f);
	const float Rich = FMath::Loge(1.f + static_cast<float>(FMath::Max<int64>(2, R.RichPurse)));
	O.PurseCare = R.PurseCarePoints * FMath::Min(1.f, FMath::Loge(1.f + static_cast<float>(FMath::Max<int64>(0, C.Coins))) / Rich);

	O.ThiefTotal = O.Skill + O.Patter + O.Underworld + O.Approach + O.Reach + O.Movement + O.Gear + O.Cover + O.Darkness + O.WeatherCover;
	O.MarkTotal = O.Watchfulness - O.Distraction + O.Suspicion + O.Wariness + O.PurseCare;
	O.Margin = O.ThiefTotal - O.MarkTotal;

	// Two curves on one margin; keeping the caught midpoint at or below the clean one keeps their sum at most 1.
	const float K = FMath::Max(0.05f, R.Steepness);
	const float CaughtMid = FMath::Min(R.CaughtMidpoint, R.CleanMidpoint);
	const float MinCaught = FMath::Clamp(R.MinCaught, 0.f, 0.5f);
	O.CleanChance = FMath::Min(Logistic(K * (O.Margin - R.CleanMidpoint)), FMath::Clamp(R.MaxClean, 0.5f, 1.f - MinCaught));
	O.CaughtChance = FMath::Clamp(Logistic(K * (CaughtMid - O.Margin)), MinCaught, 1.f - O.CleanChance);
	O.FumbleChance = FMath::Max(0.f, 1.f - O.CleanChance - O.CaughtChance);

	const float MinShare = Unit(R.MinShare);
	const float MaxShare = FMath::Max(MinShare, Unit(R.MaxShare));
	O.Share = FMath::Lerp(MinShare, MaxShare, Logistic(K * (O.Margin - R.CleanMidpoint - R.ShareMidpoint)));
	const int32 Novice = FMath::Max(1, R.NoviceMaxCoins);
	O.MaxCoins = FMath::Max<int64>(1, FMath::RoundToInt64(FMath::Lerp(static_cast<float>(Novice),
		static_cast<float>(FMath::Max(Novice, R.MasterMaxCoins)), PickMastery)));

	// The level that would make this a coin toss, everything else as it is: a hard mark teaches more.
	if (R.PickpocketSkillPoints > 0.f)
	{
		const float Needed = (R.CleanMidpoint - (O.Margin - R.PickpocketSkillPoints * PickMastery)) / R.PickpocketSkillPoints;
		const float Scale = static_cast<float>(FMath::Max(2, R.SkillLevelScale));
		O.Challenge = FMath::Clamp(1.f + Needed * (Scale - 1.f), 1.f, Scale * 1.5f);
	}
	return O;
}

FDAPickpocketOutcome FDAPickpocket::Resolve(const FDAPickpocketContext& Context, float Roll, const FDAPickpocketRules& Rules)
{
	FDAPickpocketOutcome Out;
	Out.Odds = Judge(Context, Rules);
	const float R = FMath::IsFinite(Roll) ? FMath::Clamp(Roll, 0.f, 1.f) : 1.f;
	if (R >= 1.f - Out.Odds.CaughtChance)
	{
		Out.Result = EDAPickpocketResult::Caught;
		Out.LearnWeight = FMath::Clamp(Rules.CaughtTeaches, 0.f, 1.f);
		return Out;
	}
	if (R >= Out.Odds.CleanChance || Context.Coins <= 0)
	{
		Out.Result = EDAPickpocketResult::Fumbled;
		Out.LearnWeight = FMath::Clamp(Rules.FumbleTeaches, 0.f, 1.f);
		return Out;
	}
	Out.Result = EDAPickpocketResult::Clean;
	Out.LearnWeight = 1.f;
	const int64 Wanted = FMath::Max<int64>(1, static_cast<int64>(FMath::FloorToDouble(static_cast<double>(Context.Coins) * Out.Odds.Share)));
	Out.Taken = FMath::Min3<int64>(Wanted, Context.Coins, Out.Odds.MaxCoins);
	return Out;
}

float FDAPickpocket::WarinessFrom(EDAPickpocketResult Result, const FDAPickpocketRules& Rules)
{
	switch (Result)
	{
	case EDAPickpocketResult::Caught: return Rules.WaryFromCaught;
	case EDAPickpocketResult::Clean:  return Rules.WaryFromClean;
	default:                          return Rules.WaryFromFumble;
	}
}
