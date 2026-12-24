// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "PublicWorks/DAPublicWorksSabotage.h"
#include "DASimRandom.h"
#include "Items/DAWeaponTypes.h"

namespace DAPublicWorksSabotagePrivate
{
	float SabFinite(float Value, float Fallback = 0.f)
	{
		return FMath::IsFinite(Value) ? Value : Fallback;
	}

	float SabUnit(float Value)
	{
		return FMath::Clamp(SabFinite(Value), 0.f, 1.f);
	}

	float SabLogistic(float X)
	{
		return 1.f / (1.f + FMath::Exp(-FMath::Clamp(SabFinite(X), -40.f, 40.f)));
	}

	/** 0 at 0, rising smoothly toward 1; Scale gives about 0.63. */
	float SabSaturate(float Value, float Scale)
	{
		return 1.f - FMath::Exp(-FMath::Max(0.f, SabFinite(Value)) / FMath::Max(0.1f, Scale));
	}

	/** Mastery 0..1 from a level on 1..Scale. */
	float SabMastery(int32 Level, int32 Scale)
	{
		return FMath::Clamp(static_cast<float>(Level - 1) / static_cast<float>(FMath::Max(2, Scale) - 1), 0.f, 1.f);
	}

	int32 SabLevelOf(const TMap<FName, int32>& Levels, FName SkillId)
	{
		const int32* Found = Levels.Find(SkillId);
		return Found ? *Found : 1;
	}

	float SabSkillPoints(const TArray<FDAPublicWorkSabotageSkill>& Skills, const TMap<FName, int32>& Levels, int32 Scale, float* OutWeightedMastery = nullptr)
	{
		float Sum = 0.f;
		float Weights = 0.f;
		for (const FDAPublicWorkSabotageSkill& Skill : Skills)
		{
			const float Points = FMath::Max(0.f, SabFinite(Skill.Points));
			Sum += Points * SabMastery(SabLevelOf(Levels, Skill.SkillId), Scale);
			Weights += Points;
		}
		if (OutWeightedMastery)
		{
			*OutWeightedMastery = Weights > 0.f ? FMath::Clamp(Sum / Weights, 0.f, 1.f) : 0.f;
		}
		return Sum;
	}

	float SabWeatherCover(EDAWeatherState Weather, const FDAPublicWorkSabotageRules& Rules)
	{
		switch (Weather)
		{
		case EDAWeatherState::Overcast: return SabUnit(Rules.OvercastCover);
		case EDAWeatherState::Rain:     return SabUnit(Rules.RainCover);
		case EDAWeatherState::Storm:    return SabUnit(Rules.StormCover);
		case EDAWeatherState::Fog:      return SabUnit(Rules.FogCover);
		case EDAWeatherState::Snow:     return SabUnit(Rules.SnowCover);
		default:                        return 0.f;
		}
	}

	float SabBlend(float A, float B, float Alpha)
	{
		return FMath::Lerp(A, B, SabUnit(Alpha));
	}

	int64 SabDayOf(double WorldHours)
	{
		return static_cast<int64>(FMath::FloorToDouble(FMath::Max(0.0, WorldHours) / 24.0));
	}

	/** Stable across runs and platforms: FNV-1a over the lower-case ID. */
	uint64 SabStableHash(FName Id)
	{
		const FString Text = Id.ToString().ToLower();
		uint64 Hash = 14695981039346656037ull;
		for (int32 Index = 0; Index < Text.Len(); ++Index)
		{
			Hash ^= static_cast<uint64>(Text[Index]);
			Hash *= 1099511628211ull;
		}
		return Hash;
	}

	/** How tended a work looks: working ones are watched, ruins are not. */
	float SabUpkeepShare(EDAPublicWorkCondition Condition)
	{
		switch (Condition)
		{
		case EDAPublicWorkCondition::Working:   return 1.f;
		case EDAPublicWorkCondition::Damaged:   return 0.6f;
		case EDAPublicWorkCondition::Repairing: return 0.3f;
		default:                                return 0.1f;
		}
	}

	FDAPublicWorkSabotageKindRules MakeKind(EDAPublicWorkSabotageCrime Crime, std::initializer_list<FDAPublicWorkSabotageSkill> Craft,
		std::initializer_list<FDAPublicWorkSabotageTool> Tools, std::initializer_list<FDAPublicWorkSabotageSkill> Stealth)
	{
		FDAPublicWorkSabotageKindRules Kind;
		Kind.Crime = Crime;
		Kind.CraftSkills = Craft;
		Kind.Tools = Tools;
		Kind.StealthSkills = Stealth;
		Kind.LearnActivities = {FName(TEXT("Sabotage"))};
		return Kind;
	}

	constexpr int32 SabMaxCatchUpDays = 30;
}

// ---- Names ----

const TCHAR* LexToString(EDAPublicWorkSabotageKind Kind)
{
	switch (Kind)
	{
	case EDAPublicWorkSabotageKind::Smash:          return TEXT("Smash");
	case EDAPublicWorkSabotageKind::StealMaterials: return TEXT("StealMaterials");
	case EDAPublicWorkSabotageKind::Poison:         return TEXT("Poison");
	case EDAPublicWorkSabotageKind::WeakenSupports: return TEXT("WeakenSupports");
	case EDAPublicWorkSabotageKind::Jam:            return TEXT("Jam");
	default:                                        return TEXT("Unknown");
	}
}

const TCHAR* LexToString(EDAPublicWorkSabotageDetection Detection)
{
	switch (Detection)
	{
	case EDAPublicWorkSabotageDetection::Unseen:     return TEXT("Unseen");
	case EDAPublicWorkSabotageDetection::Noticed:    return TEXT("Noticed");
	case EDAPublicWorkSabotageDetection::Identified: return TEXT("Identified");
	default:                                         return TEXT("Unknown");
	}
}

const TCHAR* LexToString(EDAPublicWorkSabotageResult Result)
{
	switch (Result)
	{
	case EDAPublicWorkSabotageResult::Started:       return TEXT("Started");
	case EDAPublicWorkSabotageResult::Done:          return TEXT("Done");
	case EDAPublicWorkSabotageResult::Disabled:      return TEXT("Disabled");
	case EDAPublicWorkSabotageResult::UnknownWork:   return TEXT("UnknownWork");
	case EDAPublicWorkSabotageResult::Forbidden:     return TEXT("Forbidden");
	case EDAPublicWorkSabotageResult::KindDisabled:  return TEXT("KindDisabled");
	case EDAPublicWorkSabotageResult::WrongWorkKind: return TEXT("WrongWorkKind");
	case EDAPublicWorkSabotageResult::NothingToDo:   return TEXT("NothingToDo");
	case EDAPublicWorkSabotageResult::MissingTool:   return TEXT("MissingTool");
	case EDAPublicWorkSabotageResult::MissingPoison: return TEXT("MissingPoison");
	case EDAPublicWorkSabotageResult::NoRoom:        return TEXT("NoRoom");
	case EDAPublicWorkSabotageResult::OutOfRange:    return TEXT("OutOfRange");
	case EDAPublicWorkSabotageResult::NotSaved:      return TEXT("NotSaved");
	case EDAPublicWorkSabotageResult::TooFrequent:   return TEXT("TooFrequent");
	case EDAPublicWorkSabotageResult::Busy:          return TEXT("Busy");
	case EDAPublicWorkSabotageResult::Cancelled:     return TEXT("Cancelled");
	case EDAPublicWorkSabotageResult::DailyLimit:    return TEXT("DailyLimit");
	case EDAPublicWorkSabotageResult::ServerError:   return TEXT("ServerError");
	default:                                         return TEXT("Unknown");
	}
}

// ---- Rules ----

FDAPublicWorkSabotageRules::FDAPublicWorkSabotageRules()
{
	using namespace DAPublicWorksSabotagePrivate;

	SafeZone = FDAPublicWorkSabotagePlaceRule(EDAPublicWorkSabotageAccess::Crime, 2.f, 1.5f, 1.f);
	SafeZone.IntegrityFloor = 25.f; // In the heartland one saboteur can hurt a work but not bring it down alone.
	PartialZone = FDAPublicWorkSabotagePlaceRule(EDAPublicWorkSabotageAccess::Crime, 1.f, 1.f, 0.f);
	FullZone = FDAPublicWorkSabotagePlaceRule(EDAPublicWorkSabotageAccess::Lawful, 0.f, 0.5f, -0.5f);

	// The powers that already care about these works (see FDAKillStandingRules).
	FactionsWhoCare = {
		FDAPublicWorkSabotageCare(EDAPublicWorkKind::Well, TEXT("Faction_Wellkeepers"), 3.f),
		FDAPublicWorkSabotageCare(EDAPublicWorkKind::SaltTrench, TEXT("Faction_GreyCloister"), 3.f),
		FDAPublicWorkSabotageCare(EDAPublicWorkKind::SaltTrench, TEXT("Faction_Rootwise"), 1.5f),
	};

	Smash = MakeKind(EDAPublicWorkSabotageCrime::Vandalism,
		{{TEXT("Mining"), 2.5f}, {TEXT("Woodcutting"), 1.5f}, {TEXT("Brawling"), 0.5f}},
		{{TEXT("Item_Pickaxe"), 2.f}, {TEXT("Item_Greataxe"), 1.5f}, {TEXT("Item_Axe"), 1.2f}},
		{{TEXT("Acrobatics"), 0.5f}});
	Smash.BareHandedPoints = -1.5f;
	Smash.Noise = 0.9f;
	Smash.Visibility = 1.f;
	Smash.BaseSeconds = 8.f;
	Smash.MaxEffect = 30.f;
	Smash.Severity = 1.f;
	Smash.BaseInfamy = 40.f;

	// Pickpocketing counts once that skill exists (PR 211); until then it is level 1 for everyone.
	StealMaterials = MakeKind(EDAPublicWorkSabotageCrime::Theft,
		{{TEXT("Lockpicking"), 1.5f}, {TEXT("Acrobatics"), 1.f}, {TEXT("Pickpocketing"), 2.f}},
		{},
		{{TEXT("Acrobatics"), 1.f}, {TEXT("Pickpocketing"), 1.5f}});
	StealMaterials.BareHandedPoints = 0.f;
	StealMaterials.HardnessWeight = 0.f;
	StealMaterials.Noise = 0.2f;
	StealMaterials.Visibility = 0.3f;
	StealMaterials.BaseSeconds = 5.f;
	StealMaterials.MaxEffect = 0.5f;
	StealMaterials.Severity = 0.6f;
	StealMaterials.BaseInfamy = 25.f;
	StealMaterials.LandStandingPerHarm = 2.f;
	StealMaterials.AlertPerHarm = 0.75f;
	StealMaterials.SafetyPerHarm = 0.02f;

	Poison = MakeKind(EDAPublicWorkSabotageCrime::Poisoning,
		{{TEXT("Herbalism"), 3.f}, {TEXT("Medicine"), 1.5f}},
		{FDAPublicWorkSabotageTool(TEXT("Item_SpoiledMeat"), 1.f, 1.f, true), FDAPublicWorkSabotageTool(TEXT("Item_GreySap"), 1.2f, 1.5f, true),
			FDAPublicWorkSabotageTool(TEXT("Item_BlightedMeat"), 1.5f, 2.f, true)},
		{{TEXT("Acrobatics"), 0.5f}, {TEXT("Herbalism"), 0.5f}});
	Poison.WorkKinds = {EDAPublicWorkKind::Well};
	Poison.bRequiresTool = true;
	Poison.HardnessWeight = 0.f;
	Poison.Noise = 0.05f;
	Poison.Visibility = 0.5f;
	Poison.BaseSeconds = 4.f;
	Poison.MaxEffect = 4.f;
	Poison.Severity = 1.6f;
	Poison.BaseInfamy = 70.f;
	Poison.LandStandingPerHarm = 6.f;
	Poison.AlertPerHarm = 1.5f;
	Poison.SafetyPerHarm = 0.1f;

	WeakenSupports = MakeKind(EDAPublicWorkSabotageCrime::Sabotage,
		{{TEXT("Woodworking"), 3.f}, {TEXT("Mining"), 1.5f}, {TEXT("Smithing"), 1.f}},
		{{TEXT("Item_Pickaxe"), 1.5f}, {TEXT("Item_Axe"), 1.2f}, {TEXT("Item_RootHook"), 1.f}, {TEXT("Item_GraftingKnife"), 0.8f}},
		{{TEXT("Acrobatics"), 0.5f}});
	WeakenSupports.WorkKinds = {EDAPublicWorkKind::Bridge, EDAPublicWorkKind::Ford, EDAPublicWorkKind::Watermill, EDAPublicWorkKind::Well};
	WeakenSupports.BareHandedPoints = -2.f;
	WeakenSupports.HardnessWeight = 0.7f;
	WeakenSupports.Noise = 0.4f;
	WeakenSupports.Visibility = 0.f;
	WeakenSupports.BaseSeconds = 12.f;
	WeakenSupports.MaxEffect = 6.f;
	WeakenSupports.Severity = 0.8f;
	WeakenSupports.BaseInfamy = 45.f;
	WeakenSupports.SafetyPerHarm = 0.03f;

	Jam = MakeKind(EDAPublicWorkSabotageCrime::Vandalism,
		{{TEXT("Woodworking"), 2.f}, {TEXT("Smithing"), 1.5f}},
		{{TEXT("Item_Log"), 1.2f}, {TEXT("Item_Plank"), 0.8f}, {TEXT("Item_RootHook"), 0.6f}},
		{{TEXT("Acrobatics"), 0.5f}});
	Jam.WorkKinds = {EDAPublicWorkKind::Bridge, EDAPublicWorkKind::Ford, EDAPublicWorkKind::Watermill, EDAPublicWorkKind::SaltTrench};
	Jam.BareHandedPoints = -0.5f;
	Jam.HardnessWeight = 0.4f;
	Jam.Noise = 0.6f;
	Jam.Visibility = 1.f;
	Jam.BaseSeconds = 6.f;
	Jam.MaxEffect = 24.f;
	Jam.Severity = 0.5f;
	Jam.BaseInfamy = 20.f;
	Jam.LandStandingPerHarm = 2.f;
	Jam.AlertPerHarm = 0.75f;
	Jam.SafetyPerHarm = 0.02f;

	WatcherArchetypeWords = {TEXT("Soldier"), TEXT("Guard"), TEXT("Warden"), TEXT("Watch")};
}

const FDAPublicWorkSabotageKindRules& FDAPublicWorkSabotageRules::ForKind(EDAPublicWorkSabotageKind Kind) const
{
	switch (Kind)
	{
	case EDAPublicWorkSabotageKind::StealMaterials: return StealMaterials;
	case EDAPublicWorkSabotageKind::Poison:         return Poison;
	case EDAPublicWorkSabotageKind::WeakenSupports: return WeakenSupports;
	case EDAPublicWorkSabotageKind::Jam:            return Jam;
	default:                                        return Smash;
	}
}

FDAPublicWorkSabotageKindRules& FDAPublicWorkSabotageRules::ForKind(EDAPublicWorkSabotageKind Kind)
{
	return const_cast<FDAPublicWorkSabotageKindRules&>(static_cast<const FDAPublicWorkSabotageRules*>(this)->ForKind(Kind));
}

const FDAPublicWorkSabotagePlaceRule& FDAPublicWorkSabotageRules::ForTier(EDAZoneRiskTier Tier) const
{
	switch (Tier)
	{
	case EDAZoneRiskTier::Partial: return PartialZone;
	case EDAZoneRiskTier::Full:    return FullZone;
	default:                       return SafeZone;
	}
}

bool FDAPublicWorkSabotageRules::Validate(FString& OutError) const
{
	if (IdentifiedMidpoint > UnseenMidpoint)
	{
		OutError = TEXT("IdentifiedMidpoint must be at or below UnseenMidpoint");
		return false;
	}
	if (MasterMaxUnits < NoviceMaxUnits || MasterMaxCoins < NoviceMaxCoins)
	{
		OutError = TEXT("master theft caps must be at least the novice caps");
		return false;
	}
	for (int32 Index = 0; Index < DANumPublicWorkSabotageKinds; ++Index)
	{
		const FDAPublicWorkSabotageKindRules& Kind = ForKind(static_cast<EDAPublicWorkSabotageKind>(Index));
		if (!FMath::IsFinite(Kind.MaxEffect) || Kind.MaxEffect < 0.f || !FMath::IsFinite(Kind.Severity) || Kind.Severity < 0.f)
		{
			OutError = FString::Printf(TEXT("%s: effect and severity must be finite and not negative"), LexToString(static_cast<EDAPublicWorkSabotageKind>(Index)));
			return false;
		}
		if (static_cast<EDAPublicWorkSabotageKind>(Index) == EDAPublicWorkSabotageKind::Poison && Kind.bEnabled && Kind.Tools.Num() == 0)
		{
			OutError = TEXT("Poison needs at least one poison item in its Tools");
			return false;
		}
	}
	return true;
}

// ---- Decaying values and state ----

float FDAPublicWorkDecaying::ValueAt(double NowHours, float HalfLifeHours) const
{
	const double Age = FMath::Max(0.0, NowHours - AtHours);
	return Value * static_cast<float>(FMath::Pow(0.5, Age / FMath::Max(0.1, static_cast<double>(HalfLifeHours))));
}

void FDAPublicWorkDecaying::Add(double NowHours, float Amount, float HalfLifeHours)
{
	Value = ValueAt(NowHours, HalfLifeHours) + FMath::Max(0.f, DAPublicWorksSabotagePrivate::SabFinite(Amount));
	AtHours = NowHours;
}

bool FDAPublicWorkSabotageState::IsQuiet(double NowHours, float UrgencyHalfLife) const
{
	return JamUntilHours <= NowHours && PoisonDays <= 0.f && Weakness <= 0.f && Urgency.ValueAt(NowHours, UrgencyHalfLife) < 0.01f;
}

// ---- Pure rules ----

FDAPublicWorkSabotageLaw FDAPublicWorksSabotage::ResolveLaw(const FDAPublicWorkSabotageRules& Rules, EDAZoneRiskTier Tier, FName LandFaction,
	bool bOwnerGuildMember, bool bActiveSiegeFighter)
{
	FDAPublicWorkSabotageLaw Law;
	const FDAPublicWorkSabotagePlaceRule& Place = Rules.ForTier(Tier);
	Law.Access = Place.Access;
	Law.InfamyScale = FMath::Max(0.f, Place.InfamyScale);
	Law.StandingScale = FMath::Max(0.f, Place.StandingScale);
	Law.WatchPoints = Place.WatchPoints;
	Law.IntegrityFloor = FMath::Clamp(Place.IntegrityFloor, 0.f, 100.f);
	Law.LandFaction = LandFaction;
	if (!LandFaction.IsNone())
	{
		if (const FDAPublicWorkSabotageLandRule* Land = Rules.FactionLand.Find(LandFaction))
		{
			Law.Land = Land;
			if (Land->bOverrideAccess)
			{
				Law.Access = Land->Access;
			}
			Law.InfamyScale *= FMath::Max(0.f, Land->InfamyScale);
			Law.StandingScale *= FMath::Max(0.f, Land->StandingScale);
			Law.WatchPoints += Land->WatchPoints;
		}
	}
	if (Rules.bOwnerGuildRule && bOwnerGuildMember)
	{
		Law.Access = Rules.OwnerGuildAccess;
	}
	if (Rules.bActiveSiegeRule && bActiveSiegeFighter)
	{
		Law.Access = Rules.ActiveSiegeAccess;
	}
	return Law;
}

EDAPublicWorkMaterial FDAPublicWorksSabotage::DefaultMaterial(EDAPublicWorkKind Kind)
{
	switch (Kind)
	{
	case EDAPublicWorkKind::Bridge:     return EDAPublicWorkMaterial::Stone;
	case EDAPublicWorkKind::Ford:       return EDAPublicWorkMaterial::Stone;
	case EDAPublicWorkKind::Well:       return EDAPublicWorkMaterial::Stone;
	case EDAPublicWorkKind::SaltTrench: return EDAPublicWorkMaterial::Earthwork;
	default:                            return EDAPublicWorkMaterial::Timber;
	}
}

float FDAPublicWorksSabotage::MaterialHardness(EDAPublicWorkMaterial Material, EDAPublicWorkKind Kind, const FDAPublicWorkSabotageRules& Rules)
{
	switch (Material == EDAPublicWorkMaterial::Auto ? DefaultMaterial(Kind) : Material)
	{
	case EDAPublicWorkMaterial::Stone:     return Rules.StoneHardness;
	case EDAPublicWorkMaterial::Earthwork: return Rules.EarthworkHardness;
	case EDAPublicWorkMaterial::Iron:      return Rules.IronHardness;
	default:                               return Rules.TimberHardness;
	}
}

float FDAPublicWorksSabotage::SceneLight(float Daylight, float MoonIllumination, float MoonElevationDegrees, float DistanceToHomesCm,
	const FDAPublicWorkSabotageRules& Rules)
{
	using namespace DAPublicWorksSabotagePrivate;
	const float MoonUp = FMath::Clamp(SabFinite(MoonElevationDegrees) / 30.f, 0.f, 1.f);
	const float Moon = SabUnit(Rules.FullMoonLight) * SabUnit(MoonIllumination) * MoonUp;
	// Village lamps fade out with distance from homes.
	const float Lamps = SabUnit(Rules.VillageNightLight) * (1.f - SabSaturate(DistanceToHomesCm, Rules.RemoteScaleCm));
	const float Night = FMath::Max(Moon, Lamps);
	const float Day = SabUnit(Daylight);
	return FMath::Clamp(Day + (1.f - Day) * Night, 0.f, 1.f);
}

float FDAPublicWorksSabotage::GearNoise(TConstArrayView<EDAArmourClass> Worn, const FDAPublicWorkSabotageRules& Rules)
{
	using namespace DAPublicWorksSabotagePrivate;
	float Sum = 0.f;
	for (const EDAArmourClass Class : Worn)
	{
		switch (Class)
		{
		case EDAArmourClass::Cloth:   Sum += SabUnit(Rules.ClothNoise); break;
		case EDAArmourClass::Leather: Sum += SabUnit(Rules.LeatherNoise); break;
		case EDAArmourClass::Mail:    Sum += SabUnit(Rules.MailNoise); break;
		case EDAArmourClass::Plate:   Sum += SabUnit(Rules.PlateNoise); break;
		default: break;
		}
	}
	// Soft cap: the second mail piece adds less than the first.
	return FMath::Min(1.f, SabSaturate(Sum, 0.5f) / SabSaturate(1.f, 0.5f));
}

FDAPublicWorkSabotageOdds FDAPublicWorksSabotage::Judge(const FDAPublicWorkSabotageContext& C, const FDAPublicWorkSabotageRules& R)
{
	using namespace DAPublicWorksSabotagePrivate;
	const FDAPublicWorkSabotageKindRules& K = R.ForKind(C.Kind);
	FDAPublicWorkSabotageOdds O;
	const float Care = SabUnit(C.Care);
	const float Light = SabUnit(C.Light);

	// ---- Craft ----
	O.CraftSkill = SabSkillPoints(K.CraftSkills, C.SkillLevels, R.SkillLevelScale, &O.CraftMastery);

	TArray<FDAPublicWorkSabotageTool> Held;
	for (const FDAPublicWorkSabotageTool& Tool : K.Tools)
	{
		const int32* Count = C.ToolsHeld.Find(Tool.ItemId);
		if (Count && *Count > 0 && !Tool.ItemId.IsNone())
		{
			Held.Add(Tool);
		}
	}
	// Best first; ties keep the designer's order.
	Held.StableSort([](const FDAPublicWorkSabotageTool& A, const FDAPublicWorkSabotageTool& B) { return A.Points > B.Points; });
	if (Held.Num() > 0)
	{
		O.bHasTool = true;
		float Share = 1.f;
		for (const FDAPublicWorkSabotageTool& Tool : Held)
		{
			O.Tools += FMath::Max(0.f, SabFinite(Tool.Points)) * Share;
			Share *= SabUnit(R.ExtraToolShare);
		}
		O.Potency = FMath::Max(0.f, SabFinite(Held[0].Potency, 1.f));
		O.ConsumedTool = Held[0].bConsumed ? Held[0].ItemId : NAME_None;
	}
	else
	{
		O.Tools = K.BareHandedPoints;
	}
	O.CareCraft = R.CarePoints * Care;
	const float StormNow = C.Weather == EDAWeatherState::Storm ? 1.f : 0.f;
	const float StormNext = C.NextWeather == EDAWeatherState::Storm ? 1.f : 0.f;
	O.WorkConditions = -R.DarkWorkPoints * (1.f - Light) - R.StormWorkPoints * SabBlend(StormNow, StormNext, C.WeatherBlend);
	const float Soundness = FMath::Clamp(SabFinite(C.Integrity), 0.f, 100.f) / 100.f;
	O.Hardness = SabUnit(K.HardnessWeight)
		* (R.BaseHardness + MaterialHardness(C.Material, C.WorkKind, R) + R.SoundnessHardness * Soundness + SabFinite(C.HardnessOffset)
			- R.WeaknessSofteningPoints * SabSaturate(C.Weakness, R.WeaknessScale));
	const float CraftOthers = O.Tools + O.CareCraft + O.WorkConditions - O.Hardness;
	O.CraftMargin = O.CraftSkill + CraftOthers;
	const float Steep = FMath::Max(0.05f, R.Steepness);
	O.EffectStrength = SabLogistic(Steep * (O.CraftMargin - R.EffectMidpoint));

	// The level where this would land at half effect, all else as it is.
	float SkillWeights = 0.f;
	for (const FDAPublicWorkSabotageSkill& Skill : K.CraftSkills)
	{
		SkillWeights += FMath::Max(0.f, SabFinite(Skill.Points));
	}
	if (SkillWeights > 0.f)
	{
		const float NeededMastery = FMath::Clamp((R.EffectMidpoint - CraftOthers) / SkillWeights, 0.f, 1.f);
		O.Challenge = 1.f + NeededMastery * static_cast<float>(FMath::Max(2, R.SkillLevelScale) - 1);
	}

	// ---- Stealth ----
	O.StealthSkill = SabSkillPoints(K.StealthSkills, C.SkillLevels, R.SkillLevelScale);
	O.Darkness = R.DarknessPoints * (1.f - Light);
	const float Cover = SabBlend(SabWeatherCover(C.Weather, R), SabWeatherCover(C.NextWeather, R), C.WeatherBlend);
	O.WeatherCover = R.WeatherPoints * Cover;
	O.Remoteness = R.RemotePoints * SabSaturate(C.DistanceToHomesCm, R.RemoteScaleCm);
	O.CareQuiet = R.CareQuietPoints * Care;
	O.Gear = -R.GearNoisePoints * SabUnit(C.GearNoise);
	O.StealthTotal = O.StealthSkill + O.Darkness + O.WeatherCover + O.Remoteness + O.CareQuiet + O.Gear;

	// ---- Watch ----
	const float Awake = FMath::Max(0.f, SabFinite(C.Bystanders)) + SabUnit(R.SleeperShare) * FMath::Max(0.f, SabFinite(C.Sleepers));
	O.Eyes = R.WatcherPoints * SabSaturate(static_cast<float>(FMath::Max(0, C.Watchers)), R.WatcherScale) + R.BystanderPoints * SabSaturate(Awake, R.BystanderScale);
	O.Alert = R.AlertnessPoints * SabSaturate(C.Alertness, R.AlertnessScale);
	O.Upkeep = R.UpkeepPoints * SabUpkeepShare(C.Condition) + (C.Condition == EDAPublicWorkCondition::Repairing ? R.RepairCrewPoints : 0.f);
	O.NoiseHeard = R.NoisePoints * SabUnit(K.Noise) * (1.f - Cover);
	O.Exposure = R.CareExposurePoints * Care;
	O.Clumsy = R.ClumsyPoints * (1.f - O.EffectStrength);
	O.Suspicion = R.InfamyTierPoints * static_cast<float>(static_cast<int32>(C.Infamy)) + R.RecordPoints * SabSaturate(C.Record, R.RecordScale);
	O.Watch = R.BaseWatch + SabFinite(C.PlaceWatchPoints);
	O.WatchTotal = O.Watch + O.Eyes + O.Alert + O.Upkeep + O.NoiseHeard + O.Exposure + O.Clumsy + O.Suspicion;

	O.StealthMargin = O.StealthTotal - O.WatchTotal;
	const float MaxUnseen = FMath::Min(FMath::Clamp(R.MaxUnseen, 0.5f, 1.f), 1.f - FMath::Clamp(R.MinNoticed, 0.f, 0.5f));
	O.UnseenChance = FMath::Min(SabLogistic(Steep * (O.StealthMargin - R.UnseenMidpoint)), MaxUnseen);
	O.IdentifiedChance = FMath::Min(SabLogistic(Steep * (FMath::Min(R.IdentifiedMidpoint, R.UnseenMidpoint) - O.StealthMargin)), 1.f - O.UnseenChance);
	O.NoticedChance = FMath::Max(0.f, 1.f - O.UnseenChance - O.IdentifiedChance);
	return O;
}

FDAPublicWorkSabotageOutcome FDAPublicWorksSabotage::Resolve(const FDAPublicWorkSabotageContext& Context, const FDAPublicWorkSabotageRules& Rules,
	double EffectRoll, double DetectRoll)
{
	FDAPublicWorkSabotageOutcome Out;
	Out.Kind = Context.Kind;
	Out.Odds = Judge(Context, Rules);
	const float Spread = FMath::Clamp(Rules.EffectSpread, 0.f, 0.9f);
	const float Roll = static_cast<float>(FMath::Clamp(FMath::IsFinite(EffectRoll) ? EffectRoll : 0.5, 0.0, 1.0));
	Out.Strength = FMath::Clamp(Out.Odds.EffectStrength * (1.f + Spread * (2.f * Roll - 1.f)), 0.f, 1.f);
	Out.Effect = FMath::Max(0.f, Rules.ForKind(Context.Kind).MaxEffect) * Out.Strength;

	const double Detect = FMath::Clamp(FMath::IsFinite(DetectRoll) ? DetectRoll : 0.5, 0.0, 1.0);
	if (Detect < Out.Odds.UnseenChance)
	{
		Out.Detection = EDAPublicWorkSabotageDetection::Unseen;
	}
	else if (Detect < Out.Odds.UnseenChance + Out.Odds.NoticedChance)
	{
		Out.Detection = EDAPublicWorkSabotageDetection::Noticed;
	}
	else
	{
		Out.Detection = EDAPublicWorkSabotageDetection::Identified;
	}
	Out.LearnWeight = 0.35f + 0.65f * Out.Strength;
	return Out;
}

float FDAPublicWorksSabotage::AttemptSeconds(EDAPublicWorkSabotageKind Kind, float Care, const FDAPublicWorkSabotageRules& Rules)
{
	const FDAPublicWorkSabotageKindRules& K = Rules.ForKind(Kind);
	return FMath::Max(0.5f, K.BaseSeconds) * (1.f + FMath::Max(0.f, K.CareTimeScale) * DAPublicWorksSabotagePrivate::SabUnit(Care));
}

float FDAPublicWorksSabotage::HarmOf(EDAPublicWorkSabotageKind Kind, float AppliedEffect, int64 UnitsStolen, int64 CoinsStolen, const FDAPublicWorkSabotageRules& Rules)
{
	if (Kind == EDAPublicWorkSabotageKind::StealMaterials)
	{
		const double Weighted = static_cast<double>(FMath::Max<int64>(0, UnitsStolen)) + static_cast<double>(FMath::Max<int64>(0, CoinsStolen)) / 10.0;
		return FMath::Max(0.f, Rules.HarmPerUnitStolen) * static_cast<float>(Weighted);
	}
	const FDAPublicWorkSabotageKindRules& K = Rules.ForKind(Kind);
	if (!(K.MaxEffect > 0.f))
	{
		return 0.f;
	}
	return FMath::Max(0.f, K.Severity) * FMath::Max(0.f, DAPublicWorksSabotagePrivate::SabFinite(AppliedEffect)) / K.MaxEffect;
}

float FDAPublicWorksSabotage::SuggestedInfamy(EDAPublicWorkSabotageKind Kind, float Harm, EDAPublicWorkSabotageDetection Detection,
	const FDAPublicWorkSabotageLaw& Law, const FDAPublicWorkSabotageRules& Rules)
{
	if (Law.Access != EDAPublicWorkSabotageAccess::Crime || Detection != EDAPublicWorkSabotageDetection::Identified || !(Harm > 0.f))
	{
		return 0.f;
	}
	const FDAPublicWorkSabotageKindRules& K = Rules.ForKind(Kind);
	// In full attempts' worth of harm; soft-capped so a long spree doesn't run away (about three attempts' worth at most).
	const float Attempts = Harm / FMath::Max(0.01f, K.Severity);
	const float Curve = 3.f * DAPublicWorksSabotagePrivate::SabSaturate(Attempts, 3.f);
	return FMath::Max(0.f, K.BaseInfamy) * Curve * FMath::Max(0.f, Law.InfamyScale);
}

void FDAPublicWorksSabotage::StandingDeltas(EDAPublicWorkSabotageKind Kind, EDAPublicWorkKind WorkKind, float Harm, EDAPublicWorkSabotageDetection Detection,
	const FDAPublicWorkSabotageLaw& Law, const FDAPublicWorkSabotageRules& Rules, TMap<FName, float>& OutDeltas)
{
	OutDeltas.Reset();
	float Share = 1.f;
	if (Detection == EDAPublicWorkSabotageDetection::Noticed)
	{
		Share = FMath::Clamp(Rules.NoticedStandingShare, 0.f, 1.f);
	}
	else if (Detection == EDAPublicWorkSabotageDetection::Unseen)
	{
		Share = FMath::Clamp(Rules.UnseenStandingShare, 0.f, 1.f);
	}
	const float Scale = Share * FMath::Max(0.f, Law.StandingScale) * FMath::Max(0.f, Harm);
	if (!(Scale > 0.f))
	{
		return;
	}
	auto AddDelta = [&OutDeltas](FName Faction, float Delta)
	{
		if (!Faction.IsNone() && Delta != 0.f && FMath::IsFinite(Delta))
		{
			OutDeltas.FindOrAdd(Faction) += Delta;
		}
	};
	AddDelta(Law.LandFaction, -Rules.ForKind(Kind).LandStandingPerHarm * Scale);
	if (Law.Land)
	{
		for (const TPair<FName, float>& Other : Law.Land->OtherFactionStandingPerHarm)
		{
			AddDelta(Other.Key, -Other.Value * Scale);
		}
	}
	for (const FDAPublicWorkSabotageCare& Care : Rules.FactionsWhoCare)
	{
		if (Care.WorkKind == WorkKind)
		{
			AddDelta(Care.FactionId, -Care.StandingPerHarm * Scale);
		}
	}
}

int32 FDAPublicWorksSabotage::StealUnitCap(float CraftMastery, float Strength, const FDAPublicWorkSabotageRules& Rules)
{
	using namespace DAPublicWorksSabotagePrivate;
	const float Cap = FMath::Lerp(static_cast<float>(Rules.NoviceMaxUnits), static_cast<float>(FMath::Max(Rules.NoviceMaxUnits, Rules.MasterMaxUnits)), SabUnit(CraftMastery));
	return FMath::Max(1, FMath::RoundToInt(Cap * FMath::Lerp(0.5f, 1.f, SabUnit(Strength))));
}

int64 FDAPublicWorksSabotage::StealCoinCap(float CraftMastery, float Strength, const FDAPublicWorkSabotageRules& Rules)
{
	using namespace DAPublicWorksSabotagePrivate;
	const double Cap = FMath::Lerp(static_cast<double>(Rules.NoviceMaxCoins), static_cast<double>(FMath::Max(Rules.NoviceMaxCoins, Rules.MasterMaxCoins)),
		static_cast<double>(SabUnit(CraftMastery)));
	return FMath::Max<int64>(0, static_cast<int64>(FMath::RoundToDouble(Cap * FMath::Lerp(0.5, 1.0, static_cast<double>(SabUnit(Strength))))));
}

// ---- State ----

float FDAPublicWorksSabotage::GetAlertness(FName Region, double NowHours, const FDAPublicWorkSabotageRules& Rules) const
{
	const FDAPublicWorkDecaying* Found = Alertness.Find(Region);
	return Found ? Found->ValueAt(NowHours, Rules.AlertHalfLifeWorldHours) : 0.f;
}

float FDAPublicWorksSabotage::GetRecord(const FString& PlayerKey, double NowHours, const FDAPublicWorkSabotageRules& Rules) const
{
	const FDAPublicWorkDecaying* Found = Records.Find(PlayerKey);
	return Found ? Found->ValueAt(NowHours, Rules.RecordHalfLifeWorldHours) : 0.f;
}

float FDAPublicWorksSabotage::HarmRoomToday(FName WorkId, double NowHours, const FDAPublicWorkSabotageRules& Rules) const
{
	if (!(Rules.MaxHarmPerWorkPerWorldDay > 0.f))
	{
		return TNumericLimits<float>::Max();
	}
	const FDAPublicWorkSabotageState* State = States.Find(WorkId);
	const float Used = State && State->HarmDay == DAPublicWorksSabotagePrivate::SabDayOf(NowHours) ? State->HarmToday : 0.f;
	return FMath::Max(0.f, Rules.MaxHarmPerWorkPerWorldDay - Used);
}

void FDAPublicWorksSabotage::Record(FName WorkId, FName Region, const FString& PlayerKey, const FDAPublicWorkSabotageOutcome& Outcome, float AppliedEffect,
	float Potency, float Harm, double NowHours, const FDAPublicWorkSabotageRules& Rules)
{
	using namespace DAPublicWorksSabotagePrivate;
	if (WorkId.IsNone())
	{
		return;
	}
	const FDAPublicWorkSabotageKindRules& K = Rules.ForKind(Outcome.Kind);
	FDAPublicWorkSabotageState& State = States.FindOrAdd(WorkId);
	State.WorkId = WorkId;
	const float Applied = FMath::Max(0.f, SabFinite(AppliedEffect));
	switch (Outcome.Kind)
	{
	case EDAPublicWorkSabotageKind::Jam:
		State.JamUntilHours = FMath::Max(State.JamUntilHours, NowHours) + static_cast<double>(Applied);
		break;
	case EDAPublicWorkSabotageKind::Poison:
		State.PoisonDays = FMath::Max(0.f, State.PoisonDays) + Applied;
		State.PoisonPotency = FMath::Max(State.PoisonPotency, FMath::Max(0.f, SabFinite(Potency, 1.f)));
		break;
	case EDAPublicWorkSabotageKind::WeakenSupports:
		State.Weakness += Applied;
		break;
	default:
		break; // Smash and theft live in the works ledger.
	}
	const int64 Today = SabDayOf(NowHours);
	if (State.HarmDay != Today)
	{
		State.HarmDay = Today;
		State.HarmToday = 0.f;
	}
	const float SafeHarm = FMath::Max(0.f, SabFinite(Harm));
	State.HarmToday += SafeHarm;
	++State.TimesSabotaged;

	// The village knows when someone saw, or when the result is plain to see.
	const float Known = Outcome.WasSeen() ? 1.f : SabUnit(K.Visibility);
	if (Known > 0.f && SafeHarm > 0.f && !Region.IsNone())
	{
		Alertness.FindOrAdd(Region).Add(NowHours, FMath::Max(0.f, K.AlertPerHarm) * SafeHarm * Known, Rules.AlertHalfLifeWorldHours);
		State.Urgency.Add(NowHours, SafeHarm * Known, Rules.Repair.UrgencyHalfLifeWorldHours);
	}
	if (Outcome.Detection == EDAPublicWorkSabotageDetection::Identified && !PlayerKey.IsEmpty())
	{
		Records.FindOrAdd(PlayerKey).Add(NowHours, 1.f, Rules.RecordHalfLifeWorldHours);
	}
}

FDAPublicWorkOverlay FDAPublicWorksSabotage::OverlayFor(FName WorkId, double NowHours, const FDAPublicWorkSabotageRules& Rules) const
{
	using namespace DAPublicWorksSabotagePrivate;
	FDAPublicWorkOverlay Overlay;
	const FDAPublicWorkSabotageState* State = States.Find(WorkId);
	if (!State)
	{
		return Overlay;
	}
	if (State->JamUntilHours > NowHours)
	{
		Overlay.bJammed = true;
		Overlay.EffectScale *= SabUnit(Rules.JammedEffectShare);
	}
	if (State->PoisonDays > 0.f)
	{
		Overlay.bPoisoned = true;
		Overlay.EffectScale = 0.f;
	}
	if (State->Weakness > 0.f)
	{
		Overlay.HarmScale = 1.f + FMath::Max(0.f, Rules.WeaknessHarmBoost) * SabSaturate(State->Weakness, Rules.WeaknessScale);
	}
	const float Urgency = State->Urgency.ValueAt(NowHours, Rules.Repair.UrgencyHalfLifeWorldHours);
	if (Urgency > 0.f)
	{
		Overlay.FundingScale = 1.f + FMath::Max(0.f, Rules.Repair.UrgencyFundingBoost) * SabSaturate(Urgency, Rules.Repair.UrgencyScale);
	}
	return Overlay;
}

TArray<FDAPublicWorkSabotageReaction> FDAPublicWorksSabotage::StepDays(const FDAPublicWorkSabotageDayContext& Context, double NowHours,
	const FDAPublicWorkSabotageRules& Rules, TMap<FName, float>& OutSafety)
{
	using namespace DAPublicWorksSabotagePrivate;
	TArray<FDAPublicWorkSabotageReaction> Reactions;
	OutSafety.Reset();
	const int64 Today = SabDayOf(NowHours);
	const FDAPublicWorkSabotageRepairRules& Fix = Rules.Repair;

	TArray<FName> Ids;
	States.GetKeys(Ids);
	Ids.Sort(FNameLexicalLess());
	for (const FName Id : Ids)
	{
		FDAPublicWorkSabotageState& State = States[Id];
		if (State.LastReactedDay < 0 || State.LastReactedDay > Today)
		{
			State.LastReactedDay = Today; // First sight (or the clock went back): start counting from today.
			continue;
		}
		const int64 Days = FMath::Min<int64>(Today - State.LastReactedDay, SabMaxCatchUpDays);
		State.LastReactedDay = Today;
		if (Days <= 0)
		{
			continue;
		}
		const FName Region = Context.RegionOf ? Context.RegionOf(Id) : NAME_None;
		const int32 Villagers = Context.VillagersIn && !Region.IsNone() ? FMath::Max(0, Context.VillagersIn(Region)) : 0;
		const float Hands = SabSaturate(static_cast<float>(Villagers), Fix.VillagerScale);
		FDAPublicWorkSabotageReaction Reaction;
		Reaction.WorkId = Id;
		bool bReacted = false;

		if (State.JamUntilHours > NowHours && Hands > 0.f)
		{
			const double Before = State.JamUntilHours;
			State.JamUntilHours = FMath::Max(NowHours, State.JamUntilHours - static_cast<double>(FMath::Max(0.f, Fix.JamClearHoursPerDay) * Hands * Days));
			Reaction.JamHoursCleared = static_cast<float>(Before - State.JamUntilHours);
			bReacted |= Reaction.JamHoursCleared > 0.f;
		}

		if (State.PoisonDays > 0.f)
		{
			const float Potency = FMath::Max(0.25f, State.PoisonPotency);
			if (!Region.IsNone())
			{
				OutSafety.FindOrAdd(Region) += FMath::Max(0.f, Fix.PoisonSafetyPerDay) * Potency * static_cast<float>(FMath::Min<double>(Days, FMath::CeilToDouble(State.PoisonDays)));
			}
			// It fades a day per day on its own; villagers bail and lime it faster, a strong poison slower.
			const float Cleansed = FMath::Max(0.f, Fix.PoisonCleanseDaysPerDay) * Hands * static_cast<float>(Days) / Potency;
			const float Before = State.PoisonDays;
			State.PoisonDays = FMath::Max(0.f, State.PoisonDays - static_cast<float>(Days) - Cleansed);
			Reaction.PoisonDaysCleansed = Before - State.PoisonDays;
			if (State.PoisonDays <= 0.f)
			{
				State.PoisonPotency = 0.f;
			}
			bReacted = true;
		}

		if (State.Weakness > 0.f)
		{
			const EDAPublicWorkCondition Condition = Context.ConditionOf ? Context.ConditionOf(Id) : EDAPublicWorkCondition::Working;
			const float Alert = Region.IsNone() ? 0.f : GetAlertness(Region, NowHours, Rules);
			for (int64 Day = Today - Days + 1; Day <= Today; ++Day)
			{
				const float Points = Fix.DiscoverBasePoints + Fix.DiscoverVillagerPoints * Hands + Fix.DiscoverAlertPoints * SabSaturate(Alert, Rules.AlertnessScale)
					+ Fix.DiscoverSizePoints * SabSaturate(State.Weakness, Rules.WeaknessScale)
					+ (Condition == EDAPublicWorkCondition::Repairing ? Fix.DiscoverRepairingPoints : 0.f);
				FDASimRandom Random(FDASimRandom::Seed(SabStableHash(Id), static_cast<uint64>(Day), 0x46696E64ull /*"Find"*/));
				if (Random.Chance(static_cast<double>(SabLogistic(Points))))
				{
					Reaction.WeaknessFound = State.Weakness;
					Reaction.FoundDamage = FMath::Clamp(State.Weakness * FMath::Max(0.f, Fix.FoundDamagePerWeakness), 0.f, 100.f);
					const float Harm = HarmOf(EDAPublicWorkSabotageKind::WeakenSupports, State.Weakness, 0, 0, Rules);
					if (!Region.IsNone())
					{
						Alertness.FindOrAdd(Region).Add(NowHours, FMath::Max(0.f, Rules.WeakenSupports.AlertPerHarm) * Harm, Rules.AlertHalfLifeWorldHours);
					}
					State.Urgency.Add(NowHours, Harm, Fix.UrgencyHalfLifeWorldHours);
					State.Weakness = 0.f;
					bReacted = true;
					break;
				}
			}
		}
		if (bReacted)
		{
			Reactions.Add(Reaction);
		}
	}
	return Reactions;
}

TArray<FDAPublicWorkSabotageState> FDAPublicWorksSabotage::GetSortedStates() const
{
	TArray<FDAPublicWorkSabotageState> Out;
	States.GenerateValueArray(Out);
	Out.Sort([](const FDAPublicWorkSabotageState& A, const FDAPublicWorkSabotageState& B) { return A.WorkId.LexicalLess(B.WorkId); });
	return Out;
}

TArray<TPair<FName, FDAPublicWorkDecaying>> FDAPublicWorksSabotage::GetSortedAlertness() const
{
	TArray<TPair<FName, FDAPublicWorkDecaying>> Out;
	for (const TPair<FName, FDAPublicWorkDecaying>& Pair : Alertness)
	{
		Out.Add(Pair);
	}
	Out.Sort([](const TPair<FName, FDAPublicWorkDecaying>& A, const TPair<FName, FDAPublicWorkDecaying>& B) { return A.Key.LexicalLess(B.Key); });
	return Out;
}

TArray<TPair<FString, FDAPublicWorkDecaying>> FDAPublicWorksSabotage::GetSortedRecords() const
{
	TArray<TPair<FString, FDAPublicWorkDecaying>> Out;
	for (const TPair<FString, FDAPublicWorkDecaying>& Pair : Records)
	{
		Out.Add(Pair);
	}
	Out.Sort([](const TPair<FString, FDAPublicWorkDecaying>& A, const TPair<FString, FDAPublicWorkDecaying>& B) { return A.Key < B.Key; });
	return Out;
}

void FDAPublicWorksSabotage::Restore(TArray<FDAPublicWorkSabotageState>&& SavedStates, TArray<TPair<FName, FDAPublicWorkDecaying>>&& SavedAlertness,
	TArray<TPair<FString, FDAPublicWorkDecaying>>&& SavedRecords)
{
	States.Reset();
	Alertness.Reset();
	Records.Reset();
	for (FDAPublicWorkSabotageState& State : SavedStates)
	{
		const FName Id = State.WorkId;
		States.Add(Id, MoveTemp(State));
	}
	for (TPair<FName, FDAPublicWorkDecaying>& Pair : SavedAlertness)
	{
		Alertness.Add(Pair.Key, Pair.Value);
	}
	for (TPair<FString, FDAPublicWorkDecaying>& Pair : SavedRecords)
	{
		Records.Add(Pair.Key, Pair.Value);
	}
}

void FDAPublicWorksSabotage::Prune(double NowHours, const FDAPublicWorkSabotageRules& Rules)
{
	for (auto It = States.CreateIterator(); It; ++It)
	{
		// Keep today's harm count so the daily limit holds across a prune.
		if (It.Value().IsQuiet(NowHours, Rules.Repair.UrgencyHalfLifeWorldHours) && It.Value().HarmDay != DAPublicWorksSabotagePrivate::SabDayOf(NowHours))
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = Alertness.CreateIterator(); It; ++It)
	{
		if (It.Value().ValueAt(NowHours, Rules.AlertHalfLifeWorldHours) < 0.01f)
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = Records.CreateIterator(); It; ++It)
	{
		if (It.Value().ValueAt(NowHours, Rules.RecordHalfLifeWorldHours) < 0.01f)
		{
			It.RemoveCurrent();
		}
	}
}
