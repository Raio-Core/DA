// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Forensics/DAForensicsReading.h"

FDATrackingTuning::FDATrackingTuning()
{
	SurfaceSoftness.Add(TEXT("Snow"), 0.95f);
	SurfaceSoftness.Add(TEXT("Mud"), 0.9f);
	SurfaceSoftness.Add(TEXT("Sand"), 0.8f);
	SurfaceSoftness.Add(TEXT("Dirt"), 0.7f);
	SurfaceSoftness.Add(TEXT("Grass"), 0.6f);
	SurfaceSoftness.Add(TEXT("Wood"), 0.3f);
	SurfaceSoftness.Add(TEXT("Gravel"), 0.3f);
	SurfaceSoftness.Add(TEXT("Stone"), 0.15f);
	SurfaceSoftness.Add(TEXT("Rock"), 0.15f);
}

float FDATrackingTuning::HeftFor(EDAArmourClass Armour) const
{
	switch (Armour)
	{
	case EDAArmourClass::Cloth: return HeftCloth;
	case EDAArmourClass::Leather: return HeftLeather;
	case EDAArmourClass::Mail: return HeftMail;
	case EDAArmourClass::Plate: return HeftPlate;
	case EDAArmourClass::None:
	default: return HeftUnarmoured;
	}
}

float FDATrackingTuning::SoftnessFor(const FString& MaterialName) const
{
	// The longest matching key wins, so "WetStone" can beat "Stone" when both are listed.
	float Best = DefaultSoftness;
	int32 BestLength = 0;
	for (const TPair<FName, float>& Pair : SurfaceSoftness)
	{
		const FString Key = Pair.Key.ToString();
		if (!Key.IsEmpty() && Key.Len() > BestLength && MaterialName.Contains(Key, ESearchCase::IgnoreCase))
		{
			Best = Pair.Value;
			BestLength = Key.Len();
		}
	}
	return FMath::Clamp(Best, 0.f, 1.f);
}

float FDATrackingTuning::WashPerHour(EDAForensicWeather Weather) const
{
	switch (Weather)
	{
	case EDAForensicWeather::Fog: return FogWashPerHour;
	case EDAForensicWeather::Rain: return RainWashPerHour;
	case EDAForensicWeather::Storm: return StormWashPerHour;
	case EDAForensicWeather::Snow: return SnowWashPerHour;
	case EDAForensicWeather::Dry:
	default: return 0.f;
	}
}

FDAForensicReading FDAForensicReading::FromPrecision(float Precision)
{
	const float P = FMath::Clamp(Precision, 0.f, 1.f);
	FDAForensicReading Out;
	Out.Clarity = P;
	Out.bExactTime = P >= 0.5f;
	Out.AgeFuzz = (1.f - P) * 0.3f;
	Out.WoundDetail = P >= 0.75f ? 2 : (P >= 0.4f ? 1 : 0);
	Out.AttackerDetail = 0;
	Out.DirectionPoints = P >= 0.5f ? 8 : 4;
	Out.TrackLifetimeScale = 0.5 + static_cast<double>(P);
	return Out;
}

FDAForensicReading FDAForensicReading::Compute(const FDATrackingTuning& Tuning, const FDAForensicReadInput& Input)
{
	const float Skill = FMath::Clamp(static_cast<float>(Input.SkillLevel) / 100.f, 0.f, 1.f);
	const double AgeHours = FMath::Max(0.0, Input.ElapsedSeconds) / 3600.0;

	const float AgeLoss = FMath::Min(Tuning.AgeCap, Tuning.AgeWeight * static_cast<float>(AgeHours / FMath::Max(0.1f, Tuning.AgeHorizonHours)));
	const float WashLoss = FMath::Min(Tuning.WashoutCap, Tuning.WashoutWeight * FMath::Max(0.f, Input.Washout));
	const float TrafficLoss = FMath::Min(Tuning.TrafficCap, Tuning.TrafficWeightPerPasser * static_cast<float>(FMath::Max(0, Input.Traffic)));
	const float Light = FMath::Max(FMath::Clamp(Input.Light, 0.f, 1.f), Tuning.LightFloor);
	const float DarkLoss = Tuning.DarknessWeight * (1.f - Light);
	const float StealthLoss = Tuning.StealthWeight * FMath::Clamp(Input.Stealth, 0.f, 1.f);
	const float RootrotLoss = Input.bRootrot ? Tuning.RootrotWeight : 0.f;
	// Soft ground and heavy killers help, hard ground and light ones hurt; 0.5 is neutral for both.
	const float GroundTerm = Tuning.SoftnessWeight * (FMath::Clamp(Input.Softness, 0.f, 1.f) - 0.5f) * 2.f;
	const float HeftTerm = Tuning.HeftWeight * (FMath::Clamp(Input.Heft, 0.f, 1.f) - 0.5f) * 2.f;
	const float Fresh = AgeHours <= Tuning.FreshHours ? Tuning.FreshBonus : 0.f;

	const float Penalties = AgeLoss + WashLoss + TrafficLoss + DarkLoss + StealthLoss + RootrotLoss - GroundTerm - HeftTerm - Fresh;

	FDAForensicReading Out;
	Out.Clarity = FMath::Clamp(Tuning.BaseClarity + Tuning.SkillWeight * Skill - Penalties, 0.f, 1.f);
	// Normalised against the worst a site could be, so training reads harder sites as harder.
	const float WorstCase = FMath::Max(0.01f, Tuning.AgeCap + Tuning.WashoutCap + Tuning.TrafficCap + Tuning.DarknessWeight
		+ Tuning.StealthWeight + Tuning.RootrotWeight + Tuning.SoftnessWeight + Tuning.HeftWeight);
	Out.Difficulty = FMath::Clamp((Penalties + Tuning.SoftnessWeight + Tuning.HeftWeight) / WorstCase, 0.f, 1.f);

	const float C = Out.Clarity;
	Out.bExactTime = C >= Tuning.ExactTimeAt;
	Out.AgeFuzz = Tuning.MaxAgeFuzz * (1.f - C);
	Out.WoundDetail = C >= Tuning.WeaponKindAt ? 2 : (C >= Tuning.WeaponClassAt ? 1 : 0);
	Out.AttackerDetail = C >= Tuning.AttackersExactAt ? 2 : (C >= Tuning.AttackersRoughAt ? 1 : 0);
	Out.DirectionPoints = C >= Tuning.FineDirectionAt ? 8 : (C >= Tuning.DirectionAt ? 4 : 0);
	Out.bDistance = Out.DirectionPoints > 0 && C >= Tuning.DistanceAt;
	Out.bTrailSigns = Out.DirectionPoints > 0 && C >= Tuning.TrailSignsAt;
	return Out;
}
