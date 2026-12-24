// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAJusticeOptions.h"

namespace DAJusticeOptionsPrivate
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

	float Saturate(float Value, float Scale)
	{
		return 1.f - FMath::Exp(-FMath::Max(0.f, Finite(Value)) / FMath::Max(0.1f, Scale));
	}

	float Mastery(int32 Level, int32 Scale)
	{
		return FMath::Clamp(static_cast<float>(Level - 1) / static_cast<float>(FMath::Max(2, Scale) - 1), 0.f, 1.f);
	}
}

bool FDAPrisonSiteInfo::IsInside(const FVector& Where) const
{
	return FVector::DistSquared(Where, Location) <= FMath::Square(static_cast<double>(FMath::Max(0.f, Radius)));
}

FDAPrisonSiteRules::FDAPrisonSiteRules()
{
	Fallbacks = {EDAPrisonFallback::SiteOfLand, EDAPrisonFallback::CapitalOfLand, EDAPrisonFallback::AnySite, EDAPrisonFallback::TownOfLand};
}

FDAGearRules::FDAGearRules()
{
	// A handful of ready-made ways to run a lock-up; designers add their own.
	FDAGearPolicy Standard;
	Policies.Add(TEXT("Standard"), Standard);

	FDAGearPolicy Lenient;
	Lenient.Custody = EDAGearCustody::ContrabandOnly;
	Lenient.BaseFee = 0;
	Lenient.FeePerStack = 0;
	Lenient.Unclaimed = EDAUnclaimedGear::KeptForever;
	Policies.Add(TEXT("Lenient"), Lenient);

	FDAGearPolicy Strict;
	Strict.Custody = EDAGearCustody::AllButTether;
	Strict.BaseFee = 20;
	Strict.FeePerStack = 5;
	Strict.InfamyFeeScale = 2.f;
	Strict.bReturnOnRelease = false;
	Strict.Unclaimed = EDAUnclaimedGear::Auctioned;
	Strict.UnclaimedSeconds = 2.f * 24.f * 3600.f;
	Strict.LockerSecurity = 2.5f;
	Strict.Corruption = -0.5f;
	Policies.Add(TEXT("Strict"), Strict);

	FDAGearPolicy Crooked;
	Crooked.Custody = EDAGearCustody::AllButTether;
	Crooked.Contraband = EDAContrabandFate::Kept;
	Crooked.bReturnOnRelease = false;
	Crooked.BaseFee = 10;
	Crooked.FeePerStack = 4;
	Crooked.Unclaimed = EDAUnclaimedGear::Auctioned;
	Crooked.LockerSecurity = 0.f;
	Crooked.Corruption = 0.8f;
	Crooked.BribeOverFee = 1.5f;
	Policies.Add(TEXT("Crooked"), Crooked);
}

const FDAGearPolicy& FDAGearRules::PolicyFor(FName Land, FName SiteOverride) const
{
	if (const FDAGearPolicy* Site = SiteOverride.IsNone() ? nullptr : Policies.Find(SiteOverride))
	{
		return *Site;
	}
	if (const FName* Named = ByLand.Find(Land))
	{
		if (const FDAGearPolicy* Found = Policies.Find(*Named))
		{
			return *Found;
		}
	}
	if (const FDAGearPolicy* Default = Policies.Find(DefaultPolicy))
	{
		return *Default;
	}
	static const FDAGearPolicy Fallback;
	return Fallback;
}

FDAArrestRules::FDAArrestRules()
{
	// The worst crimes are wanted dead or alive by default; petty ones only alive. Designers change both per land.
	Default.TermsByCrime.Add(EDACrimeKind::Trespass, EDABountyTerms::AliveOnly);
	Default.TermsByCrime.Add(EDACrimeKind::Theft, EDABountyTerms::AliveOnly);
	Default.TermsByCrime.Add(EDACrimeKind::Bribery, EDABountyTerms::AliveOnly);
}

const FDAArrestPolicy& FDAArrestRules::PolicyFor(FName Land) const
{
	const FDAArrestPolicy* Found = Land.IsNone() ? nullptr : ByLand.Find(Land);
	return Found ? *Found : Default;
}

float FDAJusticeOptions::ScoreSite(const FDAPrisonSiteInfo& Site, int32 Occupancy, FName Land, int32 WorstSeverity, const FVector& From,
	const FDAPrisonSiteRules& Rules)
{
	using namespace DAJusticeOptionsPrivate;
	const float Distance = static_cast<float>(FVector::Dist(Site.Location, From));
	const float Fullness = static_cast<float>(FMath::Max(0, Occupancy)) / static_cast<float>(FMath::Max(1, Site.Capacity));
	const float Wanted = Rules.SecurityPerSeverity * static_cast<float>(FMath::Max(0, WorstSeverity));
	// Closer to the wanted security scores best; too little and too much both cost, smoothly.
	const float Mismatch = FMath::Abs(Site.Security - Wanted);
	return -Rules.DistancePoints * Saturate(Distance, Rules.DistanceScale)
		- Rules.CrowdingPoints * Fullness * Fullness
		+ Rules.SecurityMatchPoints * FMath::Exp(-Mismatch)
		+ ((!Land.IsNone() && Site.Land == Land) ? Rules.OwnLandPoints : 0.f);
}

FDAPrisonSiteChoice FDAJusticeOptions::ChooseSite(TConstArrayView<FDAPrisonSiteInfo> Sites, TConstArrayView<int32> Occupancy, FName Land,
	bool bPrison, int32 WorstSeverity, const FVector& From, const FDAPrisonSiteRules& Rules)
{
	FDAPrisonSiteChoice Choice;
	for (const EDAPrisonFallback Fallback : Rules.Fallbacks)
	{
		if (Fallback == EDAPrisonFallback::TownOfLand)
		{
			Choice.Fallback = Fallback;
			Choice.bFound = true;
			return Choice;
		}
		float Best = 0.f;
		int32 BestIndex = INDEX_NONE;
		for (int32 Index = 0; Index < Sites.Num(); ++Index)
		{
			const FDAPrisonSiteInfo& Site = Sites[Index];
			bool bFits = false;
			switch (Fallback)
			{
			case EDAPrisonFallback::SiteOfLand:    bFits = Site.Land == Land && Site.Holds(bPrison); break;
			case EDAPrisonFallback::CapitalOfLand: bFits = Site.Land == Land && Site.bCapital; break;
			case EDAPrisonFallback::AnySite:       bFits = (Site.Land == Land || Site.Land.IsNone()) && Site.Holds(bPrison); break;
			default: break;
			}
			if (!bFits)
			{
				continue;
			}
			const int32 Held = Index < Occupancy.Num() ? Occupancy[Index] : 0;
			const float Score = ScoreSite(Site, Held, Land, WorstSeverity, From, Rules);
			if (BestIndex == INDEX_NONE || Score > Best)
			{
				Best = Score;
				BestIndex = Index;
			}
		}
		if (BestIndex != INDEX_NONE)
		{
			Choice.Index = BestIndex;
			Choice.Fallback = Fallback;
			Choice.Score = Best;
			Choice.bFound = true;
			return Choice;
		}
	}
	return Choice;
}

bool FDAJusticeOptions::TakesItem(EDAGearCustody Custody, const FDAGearItemFacts& Facts)
{
	if (Facts.bTether)
	{
		return false;
	}
	switch (Custody)
	{
	case EDAGearCustody::ContrabandOnly:       return Facts.bContraband;
	case EDAGearCustody::WeaponsAndContraband: return Facts.bContraband || Facts.bWeapon;
	case EDAGearCustody::AllButTether:         return true;
	default:                                   return false;
	}
}

int64 FDAJusticeOptions::ReleaseFee(const FDAGearPolicy& Policy, int32 Stacks, float Infamy, int32 Severity)
{
	using namespace DAJusticeOptionsPrivate;
	const double Base = static_cast<double>(FMath::Max(0, Policy.BaseFee)) + static_cast<double>(FMath::Max(0, Policy.FeePerStack)) * FMath::Max(0, Stacks);
	// Smooth in infamy: half the extra at InfamyFeeHalfAt, all of it far beyond.
	const float InfamyShare = Infamy > 0.f ? Finite(Infamy) / (Finite(Infamy) + FMath::Max(1.f, Policy.InfamyFeeHalfAt)) : 0.f;
	const double Scale = (1.0 + FMath::Max(0.f, Policy.InfamyFeeScale) * InfamyShare) * (1.0 + FMath::Max(0.f, Policy.SeverityFeeScale) * FMath::Max(0, Severity - 1));
	return FMath::Max<int64>(0, static_cast<int64>(FMath::CeilToDouble(Base * Scale)));
}

FDAGearBribeOdds FDAJusticeOptions::JudgeBribe(const FDAGearBribeContext& C, const FDAGearPolicy& Policy, const FDAGearRules& Rules)
{
	using namespace DAJusticeOptionsPrivate;
	FDAGearBribeOdds O;
	if (!Policy.bBribable || C.Offer <= 0)
	{
		return O;
	}
	const double Expected = FMath::Max(1.0, static_cast<double>(FMath::Max<int64>(1, C.Fee)) * FMath::Max(0.1f, Policy.BribeOverFee));
	// Each doubling of the offer over what they expect is worth OfferPoints; half of it costs the same.
	const float OfferRatio = static_cast<float>(FMath::Loge(static_cast<double>(C.Offer) / Expected) / FMath::Loge(2.0));
	O.Margin = Rules.SkillPoints * Mastery(C.HagglingLevel, Rules.SkillLevelScale) + Rules.CorruptionPoints * FMath::Clamp(Policy.Corruption, -1.f, 1.f)
		+ Rules.OfferPoints * OfferRatio - Rules.AlertnessPoints * Saturate(C.GuardAlertness, 1.f)
		- Rules.InfamyPoints * Saturate(static_cast<float>(FMath::Max(0, C.InfamyTier)), 1.5f);
	const float K = FMath::Max(0.05f, Rules.Steepness);
	O.AcceptChance = Logistic(K * (O.Margin - Rules.BribeMidpoint));
	O.ReportChance = FMath::Min(Logistic(K * (FMath::Min(Rules.ReportMidpoint, Rules.BribeMidpoint) - O.Margin)), 1.f - O.AcceptChance);
	return O;
}

float FDAJusticeOptions::LockerChance(const FDALockerContext& C, const FDAGearPolicy& Policy, const FDAGearRules& Rules)
{
	using namespace DAJusticeOptionsPrivate;
	if (!Policy.bLockerStealable)
	{
		return 0.f;
	}
	const float Hands = FMath::Max(Mastery(C.LockpickingLevel, Rules.SkillLevelScale), 0.75f * Mastery(C.PickpocketLevel, Rules.SkillLevelScale));
	const float Margin = Rules.SkillPoints * Hands - Policy.LockerSecurity - Rules.AlertnessPoints * Saturate(C.GuardAlertness, 1.f)
		- Rules.InfamyPoints * Saturate(static_cast<float>(FMath::Max(0, C.InfamyTier)), 1.5f);
	return Logistic(FMath::Max(0.05f, Rules.Steepness) * (Margin - Rules.LockerMidpoint));
}

EDABountyTerms FDAJusticeOptions::TermsFor(const FDAArrestPolicy& Policy, EDACrimeKind WorstCrime)
{
	const EDABountyTerms* Found = Policy.TermsByCrime.Find(WorstCrime);
	return Found ? *Found : Policy.DefaultTerms;
}

EDALawResponse FDALawResponseWeights::Pick(float Roll) const
{
	const float R = FMath::IsFinite(Roll) ? FMath::Clamp(Roll, 0.f, 1.f) : 0.f;
	float Edge = Ignore;
	if (R < Edge)
	{
		return EDALawResponse::Ignore;
	}
	Edge += Warn;
	if (R < Edge)
	{
		return EDALawResponse::Warn;
	}
	Edge += Arrest;
	return R < Edge ? EDALawResponse::Arrest : EDALawResponse::Kill;
}

FDALawResponseWeights FDAJusticeOptions::JudgeResponse(const FDALawResponseContext& C, const FDAArrestPolicy& Policy)
{
	using namespace DAJusticeOptionsPrivate;
	const float Severity = static_cast<float>(FMath::Max(0, C.WorstSeverity));
	const float Tier = static_cast<float>(FMath::Max(0, C.InfamyTier));
	const float Resisted = Saturate(static_cast<float>(FMath::Max(0, C.TimesResisted)), 1.f);
	// Each response's score; a softmax turns them into weights, so nothing is ever certain or impossible.
	const float Petty = FMath::Exp(-0.5f * (Severity + 2.f * Tier));
	const float IgnoreScore = Policy.IgnorePetty * Petty * 2.f - 1.f - Resisted * 2.f;
	const float WarnScore = C.bWarned ? -5.f : Policy.WarnFirst - 0.25f * Severity - 0.5f * Tier - Resisted * 2.f;
	const float ArrestScore = Policy.Mercy;
	const float KillScore = Policy.KillPerSeverity * Severity + Policy.KillPerTier * Tier + Policy.KillForResisting * Resisted
		+ (C.bWeaponOut ? Policy.KillForWeaponOut : 0.f) - 1.5f;
	const float T = FMath::Max(0.05f, Policy.Temperature);
	const float Top = FMath::Max(FMath::Max(IgnoreScore, WarnScore), FMath::Max(ArrestScore, KillScore));
	FDALawResponseWeights W;
	W.Ignore = FMath::Exp((IgnoreScore - Top) / T);
	W.Warn = FMath::Exp((WarnScore - Top) / T);
	W.Arrest = FMath::Exp((ArrestScore - Top) / T);
	W.Kill = FMath::Exp((KillScore - Top) / T);
	const float Sum = W.Ignore + W.Warn + W.Arrest + W.Kill;
	W.Ignore /= Sum;
	W.Warn /= Sum;
	W.Arrest /= Sum;
	W.Kill /= Sum;
	return W;
}

FDAArrestOdds FDAJusticeOptions::JudgeArrest(const FDAArrestContext& C, const FDAArrestRules& Rules)
{
	using namespace DAJusticeOptionsPrivate;
	FDAArrestOdds O;
	if (C.bSurrendered)
	{
		O.bCanTry = true;
		O.HoldChance = 1.f;
		O.Margin = 10.f;
		return O;
	}
	const float Health = Unit(C.TargetHealth);
	const float Stamina = Unit(C.TargetStamina);
	// Worn down: low health, or near spent and hurt (the lower of health, and the mean of both).
	O.bCanTry = FMath::Min(Health, 0.5f * (Health + Stamina)) <= Unit(Rules.SubdueAt);
	O.Margin = Rules.ArresterSkillPoints * Mastery(C.ArresterBrawling, Rules.SkillLevelScale)
		+ Rules.HelperPoints * Saturate(static_cast<float>(FMath::Max(0, C.Helpers)), 1.5f)
		- Rules.TargetBrawlingPoints * Mastery(C.TargetBrawling, Rules.SkillLevelScale)
		- Rules.TargetAcrobaticsPoints * Mastery(C.TargetAcrobatics, Rules.SkillLevelScale)
		- Rules.HealthPoints * Health - Rules.StaminaPoints * Stamina - (C.bTargetArmed ? Rules.ArmedPoints : 0.f);
	O.HoldChance = O.bCanTry ? Logistic(FMath::Max(0.05f, Rules.Steepness) * (O.Margin - Rules.Midpoint)) : 0.f;
	return O;
}

float FDAJusticeOptions::SurrenderShare(const FDAArrestPolicy& Policy, int32 InfamyTier)
{
	// Full discount for the barely wanted, two thirds at Notorious, half for the Infamous.
	return FMath::Clamp(Policy.SurrenderDiscount, 0.f, 0.9f) / (1.f + 0.5f * static_cast<float>(FMath::Max(0, InfamyTier - 1)));
}
