// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Plight/DAPlight.h"
#include "Misc/Crc.h"

namespace DAPlightPrivate
{
	constexpr double SecondsPerDay = 86400.0;
	constexpr double CmPerKm = 100000.0;

	float Unit(float Value)
	{
		return FMath::Clamp(Value, 0.f, 1.f);
	}

	/** a OR b for 0..1 values: two troubles together are worse than either, never more than everything. */
	float SoftOr(float A, float B)
	{
		return 1.f - (1.f - Unit(A)) * (1.f - Unit(B));
	}

	float Halve(float Value, double DtDays, double HalfLifeDays)
	{
		return Value * static_cast<float>(FMath::Pow(0.5, DtDays / FMath::Max(0.01, HalfLifeDays)));
	}

	/** Chance per day to the chance over DtDays. */
	float OverDays(float ChancePerDay, double DtDays)
	{
		return 1.f - static_cast<float>(FMath::Pow(1.0 - static_cast<double>(Unit(ChancePerDay)), FMath::Max(0.0, DtDays)));
	}

	uint64 Mix(uint64 X)
	{
		X += 0x9E3779B97F4A7C15ull;
		X = (X ^ (X >> 30)) * 0xBF58476D1CE4E5B9ull;
		X = (X ^ (X >> 27)) * 0x94D049BB133111EBull;
		return X ^ (X >> 31);
	}

	/** Stable across runs and machines (FName's own hash is not). */
	uint32 RegionHash(FName Region)
	{
		return FCrc::StrCrc32(*Region.ToString());
	}

	enum ESalt : uint32
	{
		SaltWorks = 0x57,
		SaltOutbreak = 0x5101,
		SaltRaid = 0x5102,
		SaltBeast = 0x5103,
	};
}

// ---- Curves ----

float FDAPlightCurve::Eval(float In) const
{
	const float Span = InTo - InFrom;
	float T = FMath::Abs(Span) < KINDA_SMALL_NUMBER ? (In >= InTo ? 1.f : 0.f) : (In - InFrom) / Span;
	T = FMath::Clamp(T, 0.f, 1.f);
	switch (Ease)
	{
	case EDAPlightEase::EaseIn:   T = T * T; break;
	case EDAPlightEase::EaseOut:  T = 1.f - (1.f - T) * (1.f - T); break;
	case EDAPlightEase::Smooth:   T = T * T * (3.f - 2.f * T); break;
	case EDAPlightEase::Smoother: T = T * T * T * (T * (T * 6.f - 15.f) + 10.f); break;
	default: break;
	}
	return FMath::Lerp(OutFrom, OutTo, T);
}

float FDAPlightSeasons::Get(int32 SeasonIndex) const
{
	switch (SeasonIndex)
	{
	case 0: return Spring;
	case 1: return Summer;
	case 2: return Autumn;
	default: return Winter;
	}
}

float FDAPlightResponse::Approach(float Value, float Target, float DtDays) const
{
	const float Rate = Target > Value ? RisePerDay : FallPerDay;
	const float Alpha = 1.f - FMath::Exp(-FMath::Max(0.f, Rate) * FMath::Max(0.f, DtDays));
	return Value + (Target - Value) * Alpha;
}

// ---- Rules defaults ----

FDAPlightPleaRules::FDAPlightPleaRules()
{
	Asks.SetNum(DAPlightCauseCount);
	FDAPlightAsk& Famine = Asks[static_cast<int32>(EDAPlightCause::Famine)];
	Famine.SeverityToAmount = FDAPlightCurve(0.f, 1.f, 1.f, 4.f, EDAPlightEase::Smooth);
	Famine.SeverityToDeadlineHours = FDAPlightCurve(0.f, 1.f, 96.f, 24.f, EDAPlightEase::EaseOut);

	FDAPlightAsk& Sickness = Asks[static_cast<int32>(EDAPlightCause::Sickness)];
	Sickness.Ids = {TEXT("Item_HealingPoultice"), TEXT("Item_MoonwortSalve"), TEXT("Item_Bandage")};
	Sickness.SeverityToAmount = FDAPlightCurve(0.f, 1.f, 0.25f, 1.f, EDAPlightEase::Smooth);
	Sickness.SeverityToDeadlineHours = FDAPlightCurve(0.f, 1.f, 120.f, 36.f, EDAPlightEase::EaseOut);

	FDAPlightAsk& Blight = Asks[static_cast<int32>(EDAPlightCause::Blight)];
	Blight.Ids = {TEXT("Item_Salt")};
	Blight.SeverityToAmount = FDAPlightCurve(0.f, 1.f, 0.3f, 1.2f, EDAPlightEase::Smooth);
	Blight.SeverityToDeadlineHours = FDAPlightCurve(0.f, 1.f, 168.f, 60.f, EDAPlightEase::EaseOut);

	FDAPlightAsk& Works = Asks[static_cast<int32>(EDAPlightCause::BrokenWorks)];
	Works.Ids = {TEXT("Item_Plank"), TEXT("Item_Stone"), TEXT("Item_Log")};
	Works.SeverityToAmount = FDAPlightCurve(0.f, 1.f, 0.5f, 2.f, EDAPlightEase::Smooth);
	Works.SeverityToDeadlineHours = FDAPlightCurve(0.f, 1.f, 240.f, 96.f, EDAPlightEase::EaseOut);

	FDAPlightAsk& Raiders = Asks[static_cast<int32>(EDAPlightCause::Raiders)];
	Raiders.bHunt = true;
	Raiders.Ids = {TEXT("Enemy_Bandit"), TEXT("Enemy_Brute")};
	Raiders.SeverityToAmount = FDAPlightCurve(0.f, 1.f, 3.f, 12.f, EDAPlightEase::Smooth);
	Raiders.SeverityToDeadlineHours = FDAPlightCurve(0.f, 1.f, 96.f, 30.f, EDAPlightEase::EaseOut);

	FDAPlightAsk& Wildlife = Asks[static_cast<int32>(EDAPlightCause::Wildlife)];
	Wildlife.bHunt = true;
	Wildlife.Ids = {TEXT("Enemy_Wolf")};
	Wildlife.SeverityToAmount = FDAPlightCurve(0.f, 1.f, 3.f, 10.f, EDAPlightEase::Smooth);
	Wildlife.SeverityToDeadlineHours = FDAPlightCurve(0.f, 1.f, 120.f, 40.f, EDAPlightEase::EaseOut);

	FDAPlightAsk& Labour = Asks[static_cast<int32>(EDAPlightCause::LostLabour)];
	Labour.Ids = {TEXT("Item_Pickaxe"), TEXT("Item_Axe")};
	Labour.SeverityToAmount = FDAPlightCurve(0.f, 1.f, 0.15f, 0.5f, EDAPlightEase::Smooth);
	Labour.SeverityToDeadlineHours = FDAPlightCurve(0.f, 1.f, 240.f, 120.f, EDAPlightEase::EaseOut);
}

// ---- State ----

EDAPlightBand FDAVillagePlight::GetBand(const FDAPlightWellbeingRules& Rules) const
{
	if (Wellbeing >= Rules.ThrivingAt) { return EDAPlightBand::Thriving; }
	if (Wellbeing >= Rules.HealthyAt) { return EDAPlightBand::Healthy; }
	if (Wellbeing >= Rules.StrainedAt) { return EDAPlightBand::Strained; }
	if (Wellbeing >= Rules.StrugglingAt) { return EDAPlightBand::Struggling; }
	if (Wellbeing >= Rules.DesperateAt) { return EDAPlightBand::Desperate; }
	return EDAPlightBand::Collapsing;
}

EDAPlightCause FDAVillagePlight::GetWorstCause() const
{
	int32 Worst = 0;
	for (int32 Index = 1; Index < DAPlightCauseCount; ++Index)
	{
		if (Pressure[Index] > Pressure[Worst])
		{
			Worst = Index;
		}
	}
	return static_cast<EDAPlightCause>(Worst);
}

FDAVillagePlightView FDAVillagePlight::MakeView(const FDAPlightWellbeingRules& Rules) const
{
	FDAVillagePlightView View;
	View.Region = Region;
	View.Wellbeing = Wellbeing;
	View.Band = GetBand(Rules);
	View.WorstCause = GetWorstCause();
	View.Pressures.Append(Pressure, DAPlightCauseCount);
	View.SickShare = SickShare;
	View.WorksCondition = WorksCondition;
	View.Episodes = Episodes;
	View.Recoveries = Recoveries;
	return View;
}

// ---- The day ----

float FDAPlightMath::Roll(int32 Seed, FName Region, int64 Day, uint32 Salt)
{
	using namespace DAPlightPrivate;
	uint64 X = Mix(static_cast<uint64>(static_cast<uint32>(Seed)) ^ (static_cast<uint64>(RegionHash(Region)) << 32));
	X = Mix(X ^ static_cast<uint64>(Day) * 0xD6E8FEB86659FD93ull);
	X = Mix(X ^ Salt);
	return static_cast<float>(X >> 40) / static_cast<float>(1ull << 24);
}

float FDAPlightMath::SeasonalWeather(int32 Seed, int64 Day, int32 SeasonIndex)
{
	static const float Usual[4] = {0.35f, 0.2f, 0.45f, 0.7f};
	const float Wobble = Roll(Seed, FName(TEXT("Weather")), Day, 0x3EA7) - 0.5f;
	return DAPlightPrivate::Unit(Usual[FMath::Clamp(SeasonIndex, 0, 3)] + 0.4f * Wobble);
}

void FDAPlightMath::Found(FDAVillagePlight& State, FName Region, FName Faction, const FVector& Centre, int32 WorldSeed, const FDAPlightRules& Rules)
{
	State = FDAVillagePlight();
	State.Region = Region;
	State.Faction = Faction;
	State.Centre = Centre;
	const float Low = FMath::Min(Rules.Works.FoundingConditionLow, Rules.Works.FoundingConditionHigh);
	const float High = FMath::Max(Rules.Works.FoundingConditionLow, Rules.Works.FoundingConditionHigh);
	State.WorksCondition = FMath::Lerp(Low, High, Roll(WorldSeed, Region, -1, DAPlightPrivate::SaltWorks));
	State.bSeeded = true;
}

float FDAPlightMath::CombineDistress(const float (&Pressures)[DAPlightCauseCount], const FDAPlightWellbeingRules& Rules)
{
	float Keep = 1.f;
	for (int32 Index = 0; Index < DAPlightCauseCount; ++Index)
	{
		const float Weight = Rules.CauseWeights.IsValidIndex(Index) ? FMath::Clamp(Rules.CauseWeights[Index], 0.f, 1.f) : 0.5f;
		Keep *= 1.f - Weight * DAPlightPrivate::Unit(Pressures[Index]);
	}
	return DAPlightPrivate::Unit(1.f - Keep);
}

FDAPlightDayResult FDAPlightMath::Step(FDAVillagePlight& State, const FDAPlightInputs& In, const FDAPlightRules& Rules, double DtDays, double NowSimSeconds)
{
	using namespace DAPlightPrivate;
	FDAPlightDayResult Out;
	const float Dt = static_cast<float>(FMath::Clamp(DtDays, 0.0, 30.0));
	if (Dt <= 0.f)
	{
		return Out;
	}
	const int32 Living = FMath::Max(0, In.Health.Living);
	const int32 SeasonIndex = FMath::Clamp(In.SeasonIndex, 0, 3);
	float (&P)[DAPlightCauseCount] = State.Pressure;
	const auto Idx = [](EDAPlightCause Cause) { return static_cast<int32>(Cause); };

	if (Living == 0)
	{
		// Nobody left to suffer or to ask: the troubles fade, the emptiness stays.
		for (int32 Index = 0; Index < DAPlightCauseCount; ++Index)
		{
			P[Index] = Index == Idx(EDAPlightCause::LostLabour) ? (In.Founded > 0 ? 1.f : 0.f) : Halve(P[Index], Dt, 3.0);
		}
		State.SickShare = 0.f;
	}
	else
	{
		const float Hunger = In.Levels.GetHunger();
		const float Fed = 1.f - Hunger;
		const float Rootrot = In.Levels.GetRootrot();
		const float Weather = Unit(In.WeatherSeverity);
		const double Meals = static_cast<double>(Living) * FMath::Max(0.1f, Rules.Famine.MealsPerPersonDay);
		const float StoreDays = static_cast<float>(static_cast<double>(FMath::Max<int64>(0, In.FoodHeld)) / Meals);

		// Famine: hunger now, and thin stores weighted by what the season ahead asks of them.
		{
			const float FromHunger = Rules.Famine.HungerToPressure.Eval(Hunger);
			const float FromStores = Rules.Famine.StoreDaysToShortfall.Eval(StoreDays) * Rules.Famine.ShortfallWeight.Get(SeasonIndex);
			P[Idx(EDAPlightCause::Famine)] = Rules.Famine.Response.Approach(P[Idx(EDAPlightCause::Famine)], SoftOr(FromHunger, FromStores), Dt);
		}

		// Lost hands, needed by sickness and works below.
		const float Lost = In.Founded > 0 ? Unit(static_cast<float>(In.Founded - Living) / static_cast<float>(In.Founded)) : 0.f;

		// Sickness: susceptible, sick, recovered, with outbreaks that start from how ripe the village is.
		{
			const FDAPlightSicknessRules& S = Rules.Sickness;
			const float Crowding = static_cast<float>(Living) / static_cast<float>(FMath::Max(1, In.Homes));
			const float Corpses = static_cast<float>(In.Health.DeadRecent) / static_cast<float>(Living);
			const float Spread = FMath::Max(0.f, S.BaseContagion) * S.CrowdingToSpread.Eval(Crowding) * S.HungerToSpread.Eval(Hunger)
				* S.CorpsesToSpread.Eval(Corpses) * S.SeasonSpread.Get(SeasonIndex);
			const float Recovery = FMath::Max(0.01f, S.BaseRecovery * S.FedToRecovery.Eval(Fed));
			State.ImmuneShare = Halve(State.ImmuneShare, Dt, S.ImmunityHalfLifeDays);
			float Susceptible = Unit(1.f - State.SickShare - State.ImmuneShare);
			if (State.SickShare < 0.005f)
			{
				// Ripeness: how far one case would spread before it burnt out (R0 x susceptible), scaled into 0..1.
				const float Ripeness = Unit(Spread / Recovery * Susceptible / 3.f);
				if (Roll(Rules.Seed, State.Region, State.Day, SaltOutbreak) < OverDays(S.RipenessToOutbreakChance.Eval(Ripeness), Dt))
				{
					State.SickShare += Unit(S.OutbreakSeedShare) * Susceptible;
					Susceptible = Unit(1.f - State.SickShare - State.ImmuneShare);
					Out.bOutbreak = true;
				}
			}
			// Integrate in four quarter steps so a day's spread doesn't overshoot.
			const int32 Sub = 4;
			const float H = Dt / Sub;
			for (int32 Quarter = 0; Quarter < Sub && State.SickShare > 0.f; ++Quarter)
			{
				const float NewSick = FMath::Min(Susceptible, Spread * State.SickShare * Susceptible * H);
				const float Better = FMath::Min(State.SickShare, Recovery * State.SickShare * H);
				State.SickShare = Unit(State.SickShare + NewSick - Better);
				State.ImmuneShare = Unit(State.ImmuneShare + Better);
				Susceptible = Unit(1.f - State.SickShare - State.ImmuneShare);
			}
			if (State.SickShare < 0.002f)
			{
				State.ImmuneShare = Unit(State.ImmuneShare + State.SickShare);
				State.SickShare = 0.f;
			}
			P[Idx(EDAPlightCause::Sickness)] = S.SickShareToPressure.Eval(State.SickShare);
			if (State.SickShare <= 0.f)
			{
				P[Idx(EDAPlightCause::Sickness)] = 0.f;
			}
			Out.RestDrain = Rules.bEffectsOnWorld ? S.SickShareToRestDrain.Eval(State.SickShare) : 0.f;
		}

		// Blight: Rootrot at the edge and fields rotting, worse in foul weather.
		{
			const float RotShare = static_cast<float>(In.RottedPlots) / static_cast<float>(FMath::Max(1, In.Health.Plots));
			const float Target = Unit(SoftOr(Rules.Blight.RootrotToPressure.Eval(Rootrot), Rules.Blight.RottedShareToPressure.Eval(RotShare))
				* Rules.Blight.WeatherToMultiplier.Eval(Weather));
			P[Idx(EDAPlightCause::Blight)] = Rules.Blight.Response.Approach(P[Idx(EDAPlightCause::Blight)], Target, Dt);
		}

		// Works: placed public works when there are any, otherwise wear against what free hands can mend.
		{
			const FDAPlightWorksRules& W = Rules.Works;
			if (W.bUsePlacedPublicWorks && In.PublicWorksCondition >= 0.f)
			{
				State.WorksCondition = Unit(In.PublicWorksCondition);
			}
			else
			{
				const float FreeHands = Unit(1.f - 0.6f * Hunger - State.SickShare - Lost);
				const float Wear = FMath::Max(0.f, W.WearPerDay) * W.WeatherToWear.Eval(Weather) * W.SeasonWear.Get(SeasonIndex);
				const float Repair = FMath::Max(0.f, W.RepairPerDay) * W.FreeHandsToRepair.Eval(FreeHands);
				State.WorksCondition = Unit(State.WorksCondition + (Repair - Wear) * Dt);
			}
			P[Idx(EDAPlightCause::BrokenWorks)] = W.ConditionToPressure.Eval(State.WorksCondition);
		}

		// Raiders: heat builds with full stores, a lonely road and a thin watch, and breaks as a raid.
		{
			const FDAPlightRaidRules& R = Rules.Raids;
			const float Watch = static_cast<float>(In.Soldiers) * 10.f / static_cast<float>(Living);
			const float Gain = FMath::Max(0.f, R.HeatPerDay) * R.StoreDaysToLure.Eval(StoreDays) * R.IsolationKmToMultiplier.Eval(In.IsolationKm)
				* R.WatchToMultiplier.Eval(Watch) * R.BanditsNearbyToMultiplier.Eval(static_cast<float>(In.BanditsNearby)) * R.SeasonHeat.Get(SeasonIndex);
			State.RaidHeat = Unit(State.RaidHeat + Gain * Dt);
			float& Raid = P[Idx(EDAPlightCause::Raiders)];
			Raid *= FMath::Exp(-FMath::Max(0.f, R.WatchToEasePerDay.Eval(Watch)) * Dt);
			if (Roll(Rules.Seed, State.Region, State.Day, SaltRaid) < OverDays(R.HeatToRaidChance.Eval(State.RaidHeat), Dt))
			{
				const float Hit = R.HeatToRaidPressure.Eval(State.RaidHeat);
				Raid = FMath::Max(Raid, Hit);
				State.RaidHeat = Unit(State.RaidHeat * (1.f - Unit(R.HeatSpentByRaid)));
				Out.bRaid = true;
				Out.FoodTakenShare = Rules.bEffectsOnWorld ? Unit(R.PressureToFoodTaken.Eval(Hit)) : 0.f;
			}
		}

		// Wildlife: bolder in winter, near the wilds and around hungry people.
		{
			const FDAPlightWildlifeRules& B = Rules.Wildlife;
			const float Gain = FMath::Max(0.f, B.HeatPerDay) * B.SeasonHeat.Get(SeasonIndex) * B.IsolationKmToMultiplier.Eval(In.IsolationKm)
				* B.BeastsNearbyToMultiplier.Eval(static_cast<float>(In.BeastsNearby)) * B.HungerToMultiplier.Eval(Hunger);
			State.BeastHeat = Unit(State.BeastHeat + Gain * Dt);
			float& Beasts = P[Idx(EDAPlightCause::Wildlife)];
			Beasts *= FMath::Exp(-FMath::Max(0.f, B.EasePerDay) * Dt);
			if (Roll(Rules.Seed, State.Region, State.Day, SaltBeast) < OverDays(B.HeatToAttackChance.Eval(State.BeastHeat), Dt))
			{
				const float Hit = B.HeatToAttackPressure.Eval(State.BeastHeat);
				Beasts = FMath::Max(Beasts, Hit);
				State.BeastHeat = Unit(State.BeastHeat * (1.f - Unit(B.HeatSpentByAttack)));
				Out.bBeastAttack = true;
				Out.FearDrop = Rules.bEffectsOnWorld ? Unit(B.PressureToFear.Eval(Hit)) : 0.f;
			}
		}

		// Lost labour: the dead and the gone, and the sick who can't work.
		{
			const float Missing = Unit(Lost + (1.f - Lost) * State.SickShare * Unit(Rules.Labour.SickCountsAs));
			P[Idx(EDAPlightCause::LostLabour)] = Rules.Labour.Response.Approach(P[Idx(EDAPlightCause::LostLabour)],
				Rules.Labour.MissingShareToPressure.Eval(Missing), Dt);
		}
	}

	for (int32 Index = 0; Index < DAPlightCauseCount; ++Index)
	{
		P[Index] = Unit(P[Index]);
	}

	// Wellbeing: falls quickly toward what the troubles say, recovers slowly, slower still for a scarred village.
	const FDAPlightWellbeingRules& WB = Rules.Wellbeing;
	const float Target = 1.f - CombineDistress(P, WB);
	const float Rate = Target < State.Wellbeing ? FMath::Max(0.f, WB.DeclinePerDay) : FMath::Max(0.f, WB.RecoveryPerDay) * WB.ScarToRecovery.Eval(State.Scar);
	State.Wellbeing = Unit(State.Wellbeing + (Target - State.Wellbeing) * (1.f - FMath::Exp(-Rate * Dt)));
	State.Scar = Unit(Halve(State.Scar, Dt, WB.ScarHalfLifeDays) + FMath::Max(0.f, WB.ScarPerDistressDay) * (1.f - State.Wellbeing) * Dt);

	if (!State.bDistressed && State.Wellbeing < WB.HealthyAt)
	{
		State.bDistressed = true;
		State.DistressSince = NowSimSeconds;
		State.LowestWellbeing = State.Wellbeing;
		++State.Episodes;
		Out.bFellIntoDistress = true;
	}
	else if (State.bDistressed)
	{
		State.LowestWellbeing = FMath::Min(State.LowestWellbeing, State.Wellbeing);
		if (State.Wellbeing >= WB.HealthyAt + WB.RecoveryMargin)
		{
			State.bDistressed = false;
			State.DistressSince = -1.0;
			++State.Recoveries;
			Out.bRecovered = true;
		}
	}
	State.Day += FMath::Max<int64>(1, static_cast<int64>(FMath::RoundToDouble(Dt)));
	return Out;
}

// ---- Pleas ----

float FDAPlightMath::Severity(const FDAVillagePlight& State, EDAPlightCause Cause, const FDAPlightRules& Rules)
{
	const float Healthy = FMath::Max(0.01f, Rules.Wellbeing.HealthyAt);
	const float Below = DAPlightPrivate::Unit((Healthy - State.Wellbeing) / Healthy);
	return DAPlightPrivate::Unit(State.GetPressure(Cause) * (0.55f + 0.45f * Below) + 0.25f * Below * State.GetPressure(Cause));
}

void FDAPlightMath::BuildPleas(const FDAVillagePlight& State, int32 Living, FName FoodItem, const FDAPlightRules& Rules,
	TFunctionRef<bool(FName ItemId)> ItemExists, TArray<FDAPlightPlea>& OutPleas)
{
	const FDAPlightPleaRules& Pleas = Rules.Pleas;
	if (Living <= 0 || !State.bDistressed)
	{
		return;
	}
	TArray<int32> Order;
	for (int32 Index = 0; Index < DAPlightCauseCount; ++Index)
	{
		if (State.Pressure[Index] >= Pleas.AskAtPressure)
		{
			Order.Add(Index);
		}
	}
	Order.Sort([&State](const int32 A, const int32 B) { return State.Pressure[A] != State.Pressure[B] ? State.Pressure[A] > State.Pressure[B] : A < B; });

	int32 Causes = 0;
	for (const int32 Index : Order)
	{
		if (Causes >= Pleas.MaxPleasPerVillage || !Pleas.Asks.IsValidIndex(Index))
		{
			break;
		}
		const EDAPlightCause Cause = static_cast<EDAPlightCause>(Index);
		const FDAPlightAsk& Ask = Pleas.Asks[Index];
		const float Sev = Severity(State, Cause, Rules);

		FDAPlightPlea Base;
		Base.Region = State.Region;
		Base.Cause = Cause;
		Base.bHunt = Ask.bHunt;
		Base.Severity = Sev;
		Base.DeadlineHours = FMath::Max(1.f, Ask.SeverityToDeadlineHours.Eval(Sev));
		Base.CoinsPerUnit = FMath::Max<int64>(0, FMath::RoundToInt(Pleas.SeverityToCoinsPerUnit.Eval(Sev)));
		Base.bTrustedOnly = Sev >= Pleas.TrustedOnlyAtSeverity;
		int32 Total = 0;
		if (Ask.bHunt)
		{
			if (Ask.Ids.IsEmpty())
			{
				continue;
			}
			Base.EnemyIds = Ask.Ids;
			Total = FMath::Max(1, FMath::CeilToInt(Ask.SeverityToAmount.Eval(Sev)));
		}
		else
		{
			for (const FName Id : Ask.Ids)
			{
				if (!Id.IsNone() && ItemExists(Id))
				{
					Base.ItemId = Id;
					break;
				}
			}
			if (Base.ItemId.IsNone() && Cause == EDAPlightCause::Famine && !FoodItem.IsNone())
			{
				Base.ItemId = FoodItem;
			}
			if (Base.ItemId.IsNone())
			{
				continue;
			}
			Total = FMath::Max(1, FMath::CeilToInt(Ask.SeverityToAmount.Eval(Sev) * static_cast<float>(Living)));
		}
		++Causes;
		const int32 PerPart = FMath::Max(1, Pleas.MaxUnitsPerPart);
		const int32 Parts = FMath::Clamp((Total + PerPart - 1) / PerPart, 1, FMath::Max(1, Pleas.MaxPartsPerPlea));
		const int32 Each = (Total + Parts - 1) / Parts;
		int32 Left = Total;
		for (int32 Part = 0; Part < Parts && Left > 0; ++Part)
		{
			FDAPlightPlea& Plea = OutPleas.Add_GetRef(Base);
			Plea.Amount = FMath::Min(Each, Left);
			Plea.TotalNeed = Total;
			Plea.Part = Part;
			Plea.Parts = Parts;
			Left -= Plea.Amount;
		}
	}
}

void FDAPlightMath::ApplyRelief(FDAVillagePlight& State, EDAPlightCause Cause, float ShareMet, const FDAPlightRules& Rules)
{
	const int32 Index = static_cast<int32>(Cause);
	if (Index < 0 || Index >= DAPlightCauseCount)
	{
		return;
	}
	const float Relief = Rules.Pleas.Asks.IsValidIndex(Index)
		? DAPlightPrivate::Unit(Rules.Pleas.Asks[Index].ShareMetToRelief.Eval(DAPlightPrivate::Unit(ShareMet)))
		: DAPlightPrivate::Unit(ShareMet) * 0.5f;
	State.Pressure[Index] *= 1.f - Relief;
	switch (Cause)
	{
	case EDAPlightCause::Sickness:
	{
		const float Cured = State.SickShare * Relief;
		State.SickShare -= Cured;
		State.ImmuneShare = DAPlightPrivate::Unit(State.ImmuneShare + Cured);
		break;
	}
	case EDAPlightCause::BrokenWorks:
		State.WorksCondition = DAPlightPrivate::Unit(State.WorksCondition + Relief * (1.f - State.WorksCondition));
		break;
	case EDAPlightCause::Raiders:
		State.RaidHeat *= 1.f - Relief;
		break;
	case EDAPlightCause::Wildlife:
		State.BeastHeat *= 1.f - Relief;
		break;
	default:
		break;
	}
}

// ---- Deeds ----

float FDAPlightMath::DeedStanding(const FDAPlightDeedContext& C, const FDAPlightStandingRules& R)
{
	const float Sev = DAPlightPrivate::Unit(C.Severity);
	switch (C.Deed)
	{
	case EDAPlightDeed::Relieved:
	case EDAPlightDeed::PartlyRelieved:
		return R.SeverityToRelief.Eval(Sev) * R.ShareMetToCredit.Eval(DAPlightPrivate::Unit(C.ShareMet)) * R.TimeLeftToMultiplier.Eval(DAPlightPrivate::Unit(C.TimeLeftShare))
			* R.PayRatioToMultiplier.Eval(FMath::Max(0.f, C.PayRatio)) * R.PriorHelpToMultiplier.Eval(static_cast<float>(FMath::Max(0, C.PriorHelps)));
	case EDAPlightDeed::Ignored:
		return R.SeverityToIgnored.Eval(Sev) * R.PresenceHoursToBlame.Eval(FMath::Max(0.f, C.PresenceHours));
	case EDAPlightDeed::Abandoned:
		return R.SeverityToAbandoned.Eval(Sev);
	case EDAPlightDeed::Profiteered:
		return FMath::Max(R.MaxLossPerSale, R.MarkupToLossPerUnit.Eval(C.Markup) * static_cast<float>(FMath::Max(0, C.Units)) * R.SeverityToGougeMultiplier.Eval(Sev));
	}
	return 0.f;
}

const TCHAR* FDAPlightMath::CauseName(EDAPlightCause Cause)
{
	switch (Cause)
	{
	case EDAPlightCause::Famine:      return TEXT("Famine");
	case EDAPlightCause::Sickness:    return TEXT("Sickness");
	case EDAPlightCause::Blight:      return TEXT("Blight");
	case EDAPlightCause::BrokenWorks: return TEXT("BrokenWorks");
	case EDAPlightCause::Raiders:     return TEXT("Raiders");
	case EDAPlightCause::Wildlife:    return TEXT("Wildlife");
	case EDAPlightCause::LostLabour:  return TEXT("LostLabour");
	default:                          return TEXT("?");
	}
}

const TCHAR* FDAPlightMath::BandName(EDAPlightBand Band)
{
	switch (Band)
	{
	case EDAPlightBand::Thriving:   return TEXT("Thriving");
	case EDAPlightBand::Healthy:    return TEXT("Healthy");
	case EDAPlightBand::Strained:   return TEXT("Strained");
	case EDAPlightBand::Struggling: return TEXT("Struggling");
	case EDAPlightBand::Desperate:  return TEXT("Desperate");
	default:                        return TEXT("Collapsing");
	}
}

EDAFactKind DAPlightFactKind(EDAPlightDeed Deed)
{
	switch (Deed)
	{
	case EDAPlightDeed::Relieved:
	case EDAPlightDeed::PartlyRelieved: return EDAFactKind::Helped;
	case EDAPlightDeed::Profiteered:    return EDAFactKind::Profiteered;
	default:                            return EDAFactKind::Abandoned;
	}
}

// ---- Standing ----

void FDAPlightStandingLedger::Add(FName Player, FName Region, FName Faction, float Delta, const FDAPlightStandingRules& Rules)
{
	if (Player.IsNone() || !FMath::IsFinite(Delta) || Delta == 0.f)
	{
		return;
	}
	if (!Region.IsNone())
	{
		FEntry& Entry = Villages.FindOrAdd(Player).FindOrAdd(Region);
		Entry.Standing = FMath::Clamp(Entry.Standing + Delta, -100.f, 100.f);
	}
	if (!Faction.IsNone())
	{
		float& Value = Factions.FindOrAdd(Player).FindOrAdd(Faction);
		Value = FMath::Clamp(Value + Delta * FMath::Clamp(Rules.FactionShare, 0.f, 1.f), -100.f, 100.f);
	}
}

void FDAPlightStandingLedger::NoteHelp(FName Player, FName Region)
{
	if (!Player.IsNone() && !Region.IsNone())
	{
		++Villages.FindOrAdd(Player).FindOrAdd(Region).Helps;
	}
}

float FDAPlightStandingLedger::GetVillage(FName Player, FName Region) const
{
	const TMap<FName, FEntry>* ByRegion = Villages.Find(Player);
	const FEntry* Entry = ByRegion ? ByRegion->Find(Region) : nullptr;
	return Entry ? Entry->Standing : 0.f;
}

float FDAPlightStandingLedger::GetFaction(FName Player, FName Faction) const
{
	const TMap<FName, float>* ByFaction = Factions.Find(Player);
	const float* Value = ByFaction ? ByFaction->Find(Faction) : nullptr;
	return Value ? *Value : 0.f;
}

int32 FDAPlightStandingLedger::GetHelps(FName Player, FName Region) const
{
	const TMap<FName, FEntry>* ByRegion = Villages.Find(Player);
	const FEntry* Entry = ByRegion ? ByRegion->Find(Region) : nullptr;
	return Entry ? Entry->Helps : 0;
}

float FDAPlightStandingLedger::GetCombined(FName Player, FName Region, FName Faction, const FDAPlightStandingRules& Rules) const
{
	return FMath::Clamp(GetVillage(Player, Region) + FMath::Clamp(Rules.FactionWeightInWelcome, 0.f, 1.f) * GetFaction(Player, Faction), -100.f, 100.f);
}

EDAPlightWelcome FDAPlightStandingLedger::WelcomeFor(float Combined, const FDAPlightStandingRules& Rules)
{
	if (Combined < Rules.ShunnedBelow) { return EDAPlightWelcome::Shunned; }
	if (Combined < Rules.WaryBelow) { return EDAPlightWelcome::Wary; }
	if (Combined >= Rules.TrustedAt) { return EDAPlightWelcome::Trusted; }
	if (Combined >= Rules.WelcomeAt) { return EDAPlightWelcome::Welcome; }
	return EDAPlightWelcome::Neutral;
}

EDAPlightWelcome FDAPlightStandingLedger::GetWelcome(FName Player, FName Region, FName Faction, const FDAPlightStandingRules& Rules) const
{
	return WelcomeFor(GetCombined(Player, Region, Faction, Rules), Rules);
}

void FDAPlightStandingLedger::Fade(double DtDays, const FDAPlightStandingRules& Rules)
{
	const float Keep = static_cast<float>(FMath::Pow(0.5, FMath::Max(0.0, DtDays) / FMath::Max(1.0, static_cast<double>(Rules.HalfLifeDays))));
	for (auto PlayerIt = Villages.CreateIterator(); PlayerIt; ++PlayerIt)
	{
		for (auto It = PlayerIt.Value().CreateIterator(); It; ++It)
		{
			It.Value().Standing *= Keep;
			if (FMath::Abs(It.Value().Standing) < 0.05f && It.Value().Helps == 0)
			{
				It.RemoveCurrent();
			}
		}
		if (PlayerIt.Value().Num() == 0)
		{
			PlayerIt.RemoveCurrent();
		}
	}
	for (auto PlayerIt = Factions.CreateIterator(); PlayerIt; ++PlayerIt)
	{
		for (auto It = PlayerIt.Value().CreateIterator(); It; ++It)
		{
			It.Value() *= Keep;
			if (FMath::Abs(It.Value()) < 0.05f)
			{
				It.RemoveCurrent();
			}
		}
		if (PlayerIt.Value().Num() == 0)
		{
			PlayerIt.RemoveCurrent();
		}
	}
}

// ---- Gossip ----

float FDAPlightGossip::Strength(float Km, float AgeDays, bool bSameFaction, const FDAPlightGossipRules& Rules)
{
	const float Kin = bSameFaction ? 1.f : FMath::Clamp(Rules.OtherFactionStrength, 0.f, 1.f);
	return DAPlightPrivate::Unit(Rules.KmToStrength.Eval(FMath::Max(0.f, Km)) * Rules.AgeDaysToStrength.Eval(FMath::Max(0.f, AgeDays)) * Kin);
}

void FDAPlightGossip::Advance(TArray<FDAPlightStory>& Stories, const TArray<FDAPlightPlace>& Places, double NowSimSeconds,
	const FDAPlightGossipRules& Rules, TArray<FDAPlightEcho>& OutEchoes)
{
	using namespace DAPlightPrivate;
	OutEchoes.Reset();
	const double KmPerDay = FMath::Max(0.1, static_cast<double>(Rules.KmPerDay));
	for (int32 StoryIndex = 0; StoryIndex < Stories.Num(); ++StoryIndex)
	{
		FDAPlightStory& Story = Stories[StoryIndex];
		const double AgeDays = FMath::Max(0.0, NowSimSeconds - Story.StartSimTime) / SecondsPerDay;
		const int32 FirstEcho = OutEchoes.Num();
		TArray<float> Distances;
		for (const FDAPlightPlace& Place : Places)
		{
			if (Place.Region.IsNone() || Story.Reached.Contains(Place.Region))
			{
				continue;
			}
			const double Km = FVector::Dist2D(Place.Centre, Story.Origin) / CmPerKm;
			if (AgeDays < Km / KmPerDay)
			{
				continue; // Not there yet.
			}
			Story.Reached.Add(Place.Region);
			const float Heard = FDAPlightGossip::Strength(static_cast<float>(Km), static_cast<float>(AgeDays), Place.Faction == Story.OriginFaction, Rules);
			if (Heard >= Rules.MinStrength)
			{
				FDAPlightEcho& Echo = OutEchoes.AddDefaulted_GetRef();
				Echo.StoryIndex = StoryIndex;
				Echo.Region = Place.Region;
				Echo.Strength = Heard;
				Distances.Add(static_cast<float>(Km));
			}
		}
		// Nearest first within a story, ties by region name, so the order never depends on the place list.
		const int32 Count = OutEchoes.Num() - FirstEcho;
		for (int32 A = 1; A < Count; ++A)
		{
			for (int32 B = A; B > 0; --B)
			{
				FDAPlightEcho& Left = OutEchoes[FirstEcho + B - 1];
				FDAPlightEcho& Right = OutEchoes[FirstEcho + B];
				const bool bSwap = Distances[B] < Distances[B - 1] || (Distances[B] == Distances[B - 1] && Right.Region.LexicalLess(Left.Region));
				if (!bSwap)
				{
					break;
				}
				Swap(Left, Right);
				Swap(Distances[B], Distances[B - 1]);
			}
		}
	}
	// Drop stories that have reached everywhere or grown too old, keeping any this call echoed (until the next call), and
	// renumber the echoes to match.
	TArray<FDAPlightStory> Kept;
	TArray<int32> NewIndex;
	NewIndex.Init(INDEX_NONE, Stories.Num());
	for (int32 Index = 0; Index < Stories.Num(); ++Index)
	{
		const FDAPlightStory& Story = Stories[Index];
		const double AgeDays = FMath::Max(0.0, NowSimSeconds - Story.StartSimTime) / SecondsPerDay;
		bool bEverywhere = true;
		for (const FDAPlightPlace& Place : Places)
		{
			if (!Place.Region.IsNone() && !Story.Reached.Contains(Place.Region))
			{
				bEverywhere = false;
				break;
			}
		}
		const bool bInEcho = OutEchoes.ContainsByPredicate([Index](const FDAPlightEcho& Echo) { return Echo.StoryIndex == Index; });
		if ((!bEverywhere && AgeDays <= Rules.MaxStoryDays) || bInEcho)
		{
			NewIndex[Index] = Kept.Add(Story);
		}
	}
	for (FDAPlightEcho& Echo : OutEchoes)
	{
		Echo.StoryIndex = NewIndex[Echo.StoryIndex];
	}
	Stories = MoveTemp(Kept);
}
